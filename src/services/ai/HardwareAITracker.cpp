#include "HardwareAITracker.h"
#include "../../domain/devices/ai/codecs/AITrackingCodec.h"
#include "../communication/CommunicationService.h"
#include <QDebug>
#include <QDateTime>

Q_LOGGING_CATEGORY(hardwareAITracker, "RCS.HardwareAITracker")

namespace RCS {

HardwareAITracker::HardwareAITracker(QObject* parent)
    : QObject(parent)
{
    qCDebug(hardwareAITracker) << "创建硬件AI跟踪器";
    
    m_timeoutTimer = new QTimer(this);
    m_timeoutTimer->setInterval(TIMEOUT_MS);
    m_timeoutTimer->setSingleShot(true);
    connect(m_timeoutTimer, &QTimer::timeout, this, &HardwareAITracker::onTimeoutCheck);
    
    // 创建定时查询定时器
    m_pollTimer = new QTimer(this);
    m_pollTimer->setInterval(POLL_INTERVAL_MS);
    connect(m_pollTimer, &QTimer::timeout, this, &HardwareAITracker::onPollTimer);
}

HardwareAITracker::~HardwareAITracker()
{
    qCDebug(hardwareAITracker) << "销毁硬件AI跟踪器";
    shutdown();
}

void HardwareAITracker::setCommunicationService(CommunicationService* service)
{
    QMutexLocker locker(&m_mutex);
    m_commService = service;
    qCDebug(hardwareAITracker) << "设置通信服务:" << (service ? "有效" : "空");
}

bool HardwareAITracker::initialize(const QString& aiModuleIp, quint16 aiModulePort)
{
    QMutexLocker locker(&m_mutex);
    
    qCDebug(hardwareAITracker) << "初始化AI跟踪器:" << aiModuleIp << ":" << aiModulePort;
    
    if (m_initialized) {
        qCWarning(hardwareAITracker) << "AI跟踪器已初始化";
        return true;
    }
    
    if (!m_commService) {
        qCWarning(hardwareAITracker) << "通信服务未设置";
        emit errorOccurred("通信服务未设置");
        return false;
    }
    
    m_aiModuleIp = aiModuleIp;
    m_aiModulePort = aiModulePort;

    // 创建UDP连接配置
    ConnectionConfig config;
    config.connectionId = QString("UDP_AI_%1").arg(aiModulePort);
    config.type = CommunicationType::UDP;
    config.name = QString("AI模块 %1:%2").arg(aiModuleIp).arg(aiModulePort);
    config.parameters["remoteAddress"] = aiModuleIp;
    config.parameters["remotePort"] = static_cast<int>(aiModulePort);
    config.parameters["localPort"] = static_cast<int>(aiModulePort);
    
    // 创建UDP连接
    m_connectionId = m_commService->createConnection(config);
    if (m_connectionId.isEmpty()) {
        qCWarning(hardwareAITracker) << "创建UDP连接失败";
        emit errorOccurred("创建UDP连接失败");
        return false;
    }
    
    qCDebug(hardwareAITracker) << "UDP连接已创建:" << m_connectionId;
    
    // 注册数据回调
    m_aiCallbackId = m_commService->registerCameraDataCallback(
        [this](const QString& connectionId, const QByteArray& data) {
            if (connectionId == m_connectionId) {
                QMetaObject::invokeMethod(this, "onAIModuleDataReceived",
                    Qt::QueuedConnection,
                    Q_ARG(QString, connectionId),
                    Q_ARG(QByteArray, data));
            }
        },
        m_connectionId);
    
    if (m_aiCallbackId.isEmpty()) {
        qCWarning(hardwareAITracker) << "注册数据回调失败";
        m_commService->closeConnection(m_connectionId);
        m_connectionId.clear();
        emit errorOccurred("注册数据回调失败");
        return false;
    }
    
    qCDebug(hardwareAITracker) << "数据回调已注册:" << m_aiCallbackId;
    
    m_initialized = true;
    m_connected = true;
    m_sequenceNumber = 0;
    
    emit connectionStateChanged(true);
    
    qCInfo(hardwareAITracker) << "AI跟踪器初始化成功:" << aiModuleIp << ":" << aiModulePort;
    return true;
}

void HardwareAITracker::shutdown()
{
    QMutexLocker locker(&m_mutex);
    
    qCDebug(hardwareAITracker) << "关闭AI跟踪器";
    
    if (!m_initialized) {
        return;
    }
    
    if (m_timeoutTimer) {
        m_timeoutTimer->stop();
    }
    
    if (m_pollTimer) {
        m_pollTimer->stop();
    }
    
    if (m_commService && !m_aiCallbackId.isEmpty()) {
        m_commService->unregisterDeviceDataCallback(m_aiCallbackId);
        m_aiCallbackId.clear();
    }
    
    if (m_commService && !m_connectionId.isEmpty()) {
        m_commService->closeConnection(m_connectionId);
        m_connectionId.clear();
    }
    
    m_initialized = false;
    m_connected = false;
    m_streamEnabled = false;
    m_state = AITrackingState::Idle;
    m_receiveBuffer.clear();
    
    emit connectionStateChanged(false);
    
    qCInfo(hardwareAITracker) << "AI跟踪器已关闭";
}
bool HardwareAITracker::startTracking(const QRectF& bbox)
{
    QMutexLocker locker(&m_mutex);
    
    qCDebug(hardwareAITracker) << "启动跟踪:" << bbox;
    
    if (!m_initialized) {
        qCWarning(hardwareAITracker) << "AI跟踪器未初始化";
        emit errorOccurred("AI跟踪器未初始化");
        return false;
    }
    
    // 如果连接被标记为断开，但UDP连接实际还在，尝试恢复连接状态
    // 这解决了停止跟踪后超时导致m_connected被置为false的问题
    if (!m_connected && !m_connectionId.isEmpty()) {
        qCWarning(hardwareAITracker) << "检测到连接标记为断开，尝试恢复连接状态";
        m_connected = true;
        emit connectionStateChanged(true);
    }
    
    if (!m_connected) {
        qCWarning(hardwareAITracker) << "AI跟踪器未连接";
        emit errorOccurred("AI跟踪器未连接");
        return false;
    }
    
    // 步骤1: 先开启AI模式（确保AI识别功能已开启）
    QByteArray aiModeCmd = AITrackingCodec::buildSetAIModeCommand(true, m_sequenceNumber++);
    locker.unlock();
    
    if (!sendCommand(aiModeCmd)) {
        qCWarning(hardwareAITracker) << "发送开启AI模式命令失败";
        // 继续尝试，不中断流程
    } else {
        qCDebug(hardwareAITracker) << "AI模式开启命令已发送";
    }
    
    // 步骤2: 发送跟踪目标命令
    locker.relock();
    QByteArray command = AITrackingCodec::buildSetTrackingTargetCommand(
        bbox, true, m_sequenceNumber++);
    
    locker.unlock();
    
    if (!sendCommand(command)) {
        qCWarning(hardwareAITracker) << "发送跟踪命令失败";
        emit errorOccurred("发送跟踪命令失败");
        return false;
    }
    
    setState(AITrackingState::Recognizing);
    resetTimeoutTimer();
    
    // 开始定时查询跟踪状态和坐标流
    startPolling();
    
    qCInfo(hardwareAITracker) << "跟踪命令已发送:" << bbox;
    return true;
}

bool HardwareAITracker::stopTracking()
{
    QMutexLocker locker(&m_mutex);
    
    qCDebug(hardwareAITracker) << "停止跟踪";
    
    if (!m_initialized || !m_connected) {
        qCWarning(hardwareAITracker) << "AI跟踪器未初始化或未连接";
        return false;
    }
    
    // 先停止超时计时器，避免在停止跟踪后触发超时导致连接状态被设为false
    if (m_timeoutTimer) {
        m_timeoutTimer->stop();
    }
    
    // 停止定时查询
    stopPolling();
    
    QRectF emptyBbox(0, 0, 0, 0);
    QByteArray command = AITrackingCodec::buildSetTrackingTargetCommand(
        emptyBbox, false, m_sequenceNumber++);
    
    locker.unlock();
    
    if (!sendCommand(command)) {
        qCWarning(hardwareAITracker) << "发送停止跟踪命令失败";
        emit errorOccurred("发送停止跟踪命令失败");
        return false;
    }
    
    // 可选：关闭AI模式以节省资源（取决于协议要求）
    // QByteArray aiModeCmd = AITrackingCodec::buildSetAIModeCommand(false, m_sequenceNumber++);
    // sendCommand(aiModeCmd);
    
    setState(AITrackingState::Idle);
    
    qCInfo(hardwareAITracker) << "停止跟踪命令已发送";
    return true;
}

bool HardwareAITracker::enableTrackingStream(bool enable)
{
    QMutexLocker locker(&m_mutex);
    
    qCInfo(hardwareAITracker) << "🔵 enableTrackingStream 被调用, enable=" << enable 
                              << "m_initialized=" << m_initialized 
                              << "m_connected=" << m_connected;
    
    if (!m_initialized || !m_connected) {
        qCWarning(hardwareAITracker) << "⚠️ AI跟踪器未初始化或未连接，无法设置坐标流";
        return false;
    }
    
    QByteArray command = AITrackingCodec::buildSetCoordStreamCommand(
        enable, m_sequenceNumber++);
    
    locker.unlock();
    
    if (!sendCommand(command)) {
        qCWarning(hardwareAITracker) << "发送坐标流命令失败";
        emit errorOccurred("发送坐标流命令失败");
        return false;
    }
    
    {
        QMutexLocker locker2(&m_mutex);
        m_streamEnabled = enable;
    }
    
    qCInfo(hardwareAITracker) << "坐标流命令(CMD 0x09)已发送，启用:" << enable;
    return true;
}

AITrackingState HardwareAITracker::getState() const
{
    QMutexLocker locker(&m_mutex);
    return m_state;
}

AITrackingTargetInfo HardwareAITracker::getCurrentTarget() const
{
    QMutexLocker locker(&m_mutex);
    return m_currentTarget;
}

bool HardwareAITracker::isInitialized() const
{
    QMutexLocker locker(&m_mutex);
    return m_initialized;
}

bool HardwareAITracker::isConnected() const
{
    QMutexLocker locker(&m_mutex);
    return m_connected;
}

void HardwareAITracker::onAIModuleDataReceived(const QString& connectionId, const QByteArray& data)
{
    if (connectionId != m_connectionId) {
        return;
    }
    
    qCDebug(hardwareAITracker) << "收到AI模块数据:" << data.size() << "字节, 原始(HEX):" << data.toHex(' ');
    
    {
        QMutexLocker locker(&m_mutex);
        m_receiveBuffer.append(data);
    }
    
    // 处理粘包：循环从缓冲区提取完整的协议包
    processBuffer();
    resetTimeoutTimer();
}

void HardwareAITracker::onTimeoutCheck()
{
    qCWarning(hardwareAITracker) << "AI模块通信超时";
    
    {
        QMutexLocker locker(&m_mutex);
        m_connected = false;
    }
    
    emit connectionStateChanged(false);
    emit errorOccurred("AI模块通信超时");
    
    AITrackingState currentState = getState();
    if (currentState == AITrackingState::Tracking || 
        currentState == AITrackingState::Recognizing) {
        setState(AITrackingState::TrackingLost);
        emit trackingLost();
    }
}

void HardwareAITracker::processBuffer()
{
    // 循环处理缓冲区中的所有完整协议包（处理粘包）
    // 限制单次最多处理10个包，防止极端情况下阻塞主线程
    const int maxPacketsPerCall = 10;
    int processedCount = 0;
    
    while (processedCount < maxPacketsPerCall) {
        QByteArray buffer;
        {
            QMutexLocker locker(&m_mutex);
            buffer = m_receiveBuffer;
        }
        
        // 最小包长度: STX(2) + CTRL(1) + LEN(2) + SEQ(2) + CMD(1) + CRC(2) = 10
        if (buffer.size() < 10) {
            break;
        }
        
        // 查找帧头 0x55 0x66
        int startPos = -1;
        for (int i = 0; i < buffer.size() - 1; ++i) {
            if (static_cast<quint8>(buffer[i]) == 0x55 && 
                static_cast<quint8>(buffer[i + 1]) == 0x66) {
                startPos = i;
                break;
            }
        }
        
        if (startPos < 0) {
            // 没有找到帧头，清空缓冲区
            QMutexLocker locker(&m_mutex);
            m_receiveBuffer.clear();
            break;
        }
        
        // 丢弃帧头之前的数据
        if (startPos > 0) {
            QMutexLocker locker(&m_mutex);
            m_receiveBuffer.remove(0, startPos);
            buffer = m_receiveBuffer;
        }
        
        // 检查是否有足够的数据读取长度字段
        if (buffer.size() < 5) {
            break;  // 等待更多数据
        }
        
        // 读取LEN (小端序, 位于第3-4字节)
        quint16 payloadLen = static_cast<quint8>(buffer[3]) | 
                            (static_cast<quint8>(buffer[4]) << 8);
        
        // 完整包长度: STX(2) + CTRL(1) + LEN(2) + SEQ(2) + CMD(1) + DATA(payloadLen) + CRC(2)
        int packetLen = 10 + payloadLen;
        
        if (buffer.size() < packetLen) {
            break;  // 等待更多数据
        }
        
        // 提取一个完整的协议包
        QByteArray packet = buffer.left(packetLen);
        
        // 从缓冲区移除已处理的数据
        {
            QMutexLocker locker(&m_mutex);
            m_receiveBuffer.remove(0, packetLen);
        }
        
        // 处理这个包
        processPacket(packet);
        ++processedCount;
    }
    
    // 如果还有未处理的数据，延迟继续处理
    {
        QMutexLocker locker(&m_mutex);
        if (!m_receiveBuffer.isEmpty() && m_receiveBuffer.size() >= 10) {
            QMetaObject::invokeMethod(this, "processBuffer", Qt::QueuedConnection);
        }
    }
}

bool HardwareAITracker::sendCommand(const QByteArray& command)
{
    CommunicationService* service = nullptr;
    QString connId;
    
    {
        QMutexLocker locker(&m_mutex);
        service = m_commService;
        connId = m_connectionId;
    }
    
    if (!service || connId.isEmpty()) {
        qCWarning(hardwareAITracker) << "无法发送命令：通信服务或连接无效";
        return false;
    }
    
    CommunicationMessage message;
    message.messageId = QString("AI_CMD_%1").arg(QDateTime::currentMSecsSinceEpoch());
    message.payload = command;
    message.timestamp = QDateTime::currentDateTime();
    
    bool success = service->sendMessage(connId, message);
    
    if (success) {
        qCDebug(hardwareAITracker) << "命令已发送:" << command.toHex(' ');
    } else {
        qCWarning(hardwareAITracker) << "命令发送失败";
    }
    
    return success;
}

void HardwareAITracker::processPacket(const QByteArray& packet)
{
    quint8 cmdId = 0;
    QByteArray payload;
    
    if (!AITrackingCodec::parsePacket(packet, cmdId, payload)) {
        qCDebug(hardwareAITracker) << "数据包解析失败或CRC校验失败，原始数据:" << packet.toHex(' ');
        return;
    }
    
    qCDebug(hardwareAITracker) << "解析数据包: cmdId=0x" << QString::number(cmdId, 16).toUpper() 
                               << "(" << cmdId << ") payload=" << payload.size() << "字节";
    
    switch (cmdId) {
    case AITrackingCodec::CMD_AI_COORD_STREAM: {
        qCDebug(hardwareAITracker) << "收到坐标流数据 CMD 0x0A";
        // 跟踪坐标流数据（包含目标位置和跟踪状态）
        AITrackingTargetInfo target;
        if (AITrackingCodec::parseTrackingCoordStream(payload, target)) {
            {
                QMutexLocker locker(&m_mutex);
                m_currentTarget = target;
                m_connected = true;
            }
            
            AITrackingState newState = AITrackingState::Idle;
            switch (target.trackStatus) {
            case AITrackStatusCode::NormalAI:
            case AITrackStatusCode::NormalArbitrary:
                newState = AITrackingState::Tracking;
                break;
            case AITrackStatusCode::IntermittentLost:
                newState = AITrackingState::Tracking;
                break;
            case AITrackStatusCode::Lost:
                newState = AITrackingState::TrackingLost;
                break;
            case AITrackStatusCode::Cancelled:
                newState = AITrackingState::Idle;
                break;
            }
            
            setState(newState);
            emit trackingTargetUpdated(target);
            
            if (target.trackStatus == AITrackStatusCode::Lost) {
                emit trackingLost();
            }
            
            qCDebug(hardwareAITracker) << "跟踪目标更新: pos=(" << target.pos_x << "," << target.pos_y 
                                       << ") size=(" << target.pos_width << "x" << target.pos_height 
                                       << ") status=" << static_cast<int>(target.trackStatus);
        } else {
            qCWarning(hardwareAITracker) << "解析跟踪坐标流数据失败";
        }
        break;
    }
    
    case AITrackingCodec::CMD_AI_GET_AI_MODE: {
        // AI模式状态响应
        quint8 status = 0;
        if (AITrackingCodec::parseGetAIModeResponse(payload, status)) {
            bool enabled = (status == 1);
            qCDebug(hardwareAITracker) << "AI模式状态:" << (enabled ? "开启" : "关闭");
            emit aiModeStatusReceived(enabled);
        }
        break;
    }
    
    case AITrackingCodec::CMD_AI_GET_TRACKING_STATE: {
        // 跟踪状态响应 (0:无目标 1:正在跟踪)
        quint8 status = 0;
        if (AITrackingCodec::parseGetTrackingStateResponse(payload, status)) {
            bool isTracking = (status == 1);
            qCDebug(hardwareAITracker) << "跟踪状态:" << (isTracking ? "正在跟踪" : "无目标");
            emit trackingStatusReceived(isTracking);
            
            // 根据查询结果更新状态
            if (isTracking && m_state != AITrackingState::Tracking) {
                setState(AITrackingState::Tracking);
            } else if (!isTracking) {
                // 无目标状态，不更新坐标（保留原有跟踪框）
                // 只更新内部状态
                if (m_state == AITrackingState::Recognizing) {
                    // 识别中但查询显示无目标，可能目标丢失
                    setState(AITrackingState::TrackingLost);
                }
            }
        }
        break;
    }
    
    case AITrackingCodec::CMD_AI_GET_STREAM_STATUS: {
        // 坐标流状态响应 (0:关闭 1:输出中 2:AI识别未开启 3:跟踪目标未开启)
        quint8 status = 0;
        if (AITrackingCodec::parseGetStreamStatusResponse(payload, status)) {
            qCDebug(hardwareAITracker) << "坐标流状态:" << status 
                                       << "(0:关闭 1:输出中 2:AI未开启 3:跟踪未开启)";
            emit streamStatusReceived(status);
        }
        break;
    }
    
    case AITrackingCodec::CMD_AI_SET_AI_MODE:
    case AITrackingCodec::CMD_AI_SET_TRACKING_TARGET:
    case AITrackingCodec::CMD_AI_SET_STREAM_STATUS:
        qCDebug(hardwareAITracker) << "收到命令响应: cmdId=" << cmdId;
        break;
        
    default:
        qCDebug(hardwareAITracker) << "未知命令ID:" << cmdId;
        break;
    }
}

void HardwareAITracker::setState(AITrackingState newState)
{
    AITrackingState oldState;
    {
        QMutexLocker locker(&m_mutex);
        oldState = m_state;
        if (oldState == newState) {
            return;
        }
        m_state = newState;
    }
    
    qCDebug(hardwareAITracker) << "跟踪状态变化:" << static_cast<int>(oldState) 
                               << "->" << static_cast<int>(newState);
    
    emit trackingStateChanged(newState);
}

void HardwareAITracker::resetTimeoutTimer()
{
    if (m_timeoutTimer) {
        m_timeoutTimer->stop();
        m_timeoutTimer->start();
    }
}

// ========== 主动查询命令 ==========

bool HardwareAITracker::requestTrackingState()
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_initialized || !m_connected) {
        return false;
    }
    
    QByteArray command = AITrackingCodec::buildGetTrackingStateCommand(m_sequenceNumber++);
    locker.unlock();
    
    return sendCommand(command);
}

bool HardwareAITracker::requestStreamStatus()
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_initialized || !m_connected) {
        return false;
    }
    
    QByteArray command = AITrackingCodec::buildGetStreamStatusCommand(m_sequenceNumber++);
    locker.unlock();
    
    return sendCommand(command);
}

bool HardwareAITracker::requestAIMode()
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_initialized || !m_connected) {
        return false;
    }
    
    QByteArray command = AITrackingCodec::buildGetAIModeCommand(m_sequenceNumber++);
    locker.unlock();
    
    return sendCommand(command);
}

// ========== 定时查询 ==========

void HardwareAITracker::startPolling()
{
    if (m_pollTimer && !m_pollTimer->isActive()) {
        m_pollTimer->start();
        qCDebug(hardwareAITracker) << "开始定时查询跟踪状态";
    }
}

void HardwareAITracker::stopPolling()
{
    if (m_pollTimer && m_pollTimer->isActive()) {
        m_pollTimer->stop();
        qCDebug(hardwareAITracker) << "停止定时查询";
    }
}

void HardwareAITracker::onPollTimer()
{
    // 交替查询跟踪状态和坐标流状态
    static int pollCounter = 0;
    
    if (pollCounter % 2 == 0) {
        // 查询跟踪状态
        requestTrackingState();
    } else {
        // 查询坐标流状态（会包含目标坐标）
        requestStreamStatus();
    }
    
    pollCounter++;
}

} // namespace RCS
