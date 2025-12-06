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
        });
    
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
    
    if (!m_initialized || !m_connected) {
        qCWarning(hardwareAITracker) << "AI跟踪器未初始化或未连接";
        emit errorOccurred("AI跟踪器未初始化或未连接");
        return false;
    }
    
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
    
    QRectF emptyBbox(0, 0, 0, 0);
    QByteArray command = AITrackingCodec::buildSetTrackingTargetCommand(
        emptyBbox, false, m_sequenceNumber++);
    
    locker.unlock();
    
    if (!sendCommand(command)) {
        qCWarning(hardwareAITracker) << "发送停止跟踪命令失败";
        emit errorOccurred("发送停止跟踪命令失败");
        return false;
    }
    
    if (m_timeoutTimer) {
        m_timeoutTimer->stop();
    }
    
    setState(AITrackingState::Idle);
    
    qCInfo(hardwareAITracker) << "停止跟踪命令已发送";
    return true;
}

bool HardwareAITracker::enableTrackingStream(bool enable)
{
    QMutexLocker locker(&m_mutex);
    
    qCDebug(hardwareAITracker) << "设置坐标流状态:" << enable;
    
    if (!m_initialized || !m_connected) {
        qCWarning(hardwareAITracker) << "AI跟踪器未初始化或未连接";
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
    
    qCInfo(hardwareAITracker) << "坐标流状态已设置:" << enable;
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
    
    qCDebug(hardwareAITracker) << "收到AI模块数据:" << data.size() << "字节";
    
    {
        QMutexLocker locker(&m_mutex);
        m_receiveBuffer.append(data);
    }
    
    processPacket(data);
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
        qCDebug(hardwareAITracker) << "数据包解析失败或CRC校验失败";
        return;
    }
    
    qCDebug(hardwareAITracker) << "解析数据包: cmdId=" << cmdId << "payload=" << payload.size() << "字节";
    
    switch (cmdId) {
    case AITrackingCodec::CMD_AI_COORD_STREAM: {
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

} // namespace RCS
