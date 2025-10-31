#include "SerialConnectionInstance.h"
#include <QDebug>
#include <QUuid>
#include <QCoreApplication>
#include <QMetaObject>
#include <QTimer>

Q_LOGGING_CATEGORY(serialConnection, "RCS.SerialConnection")

namespace RCS {

SerialConnectionInstance::SerialConnectionInstance(const ConnectionConfig& config, QObject* parent)
    : QObject(parent)
    , m_config(config)
{
    qCDebug(serialConnection) << "创建串口连接实例:" << config.connectionId;
    // 创建工作线程
    m_workerThread = new QThread(this);
    m_workerThread->setObjectName(QString("SerialWorker[%1]").arg(config.connectionId));
    m_workerThread->start();

    // 创建串口管理器（隶属于当前对象，但迁移到工作线程）
    m_serialManager = new SerialPortManager();
    m_serialManager->moveToThread(m_workerThread);
    QObject::connect(m_serialManager, &SerialPortManager::dataReceived,
            this, &SerialConnectionInstance::onSerialDataReceived);
    QObject::connect(m_serialManager, &SerialPortManager::errorOccurred,
            this, &SerialConnectionInstance::onSerialErrorOccurred);
    QObject::connect(m_serialManager, &SerialPortManager::portStatusChanged,
            this, &SerialConnectionInstance::onSerialPortStatusChanged);
    
    // 创建协议处理器（迁移到工作线程，以在同一线程中编解码）
    m_protocol = new MessageProtocol();
    m_protocol->moveToThread(m_workerThread);
    QObject::connect(m_protocol, &MessageProtocol::messageDecoded,
            this, &SerialConnectionInstance::onMessageDecoded);
    QObject::connect(m_protocol, &MessageProtocol::protocolError,
            this, &SerialConnectionInstance::onProtocolError);
    
    // 创建定时器（挂到工作线程事件循环）
    m_heartbeatTimer = new QTimer();
    m_heartbeatTimer->moveToThread(m_workerThread);
    m_heartbeatTimer->setSingleShot(false);
    QObject::connect(m_heartbeatTimer, &QTimer::timeout, this, &SerialConnectionInstance::onHeartbeatTimer);
    
    m_reconnectTimer = new QTimer();
    m_reconnectTimer->moveToThread(m_workerThread);
    m_reconnectTimer->setSingleShot(true);
    QObject::connect(m_reconnectTimer, &QTimer::timeout, this, &SerialConnectionInstance::onReconnectTimer);
    
    // 初始化统计信息
    m_stats.connectedTime = QDateTime::currentDateTime();
    m_stats.lastActivity = m_stats.connectedTime;
}

SerialConnectionInstance::~SerialConnectionInstance()
{
    disconnect();
    qCDebug(serialConnection) << "销毁串口连接实例:" << m_config.connectionId;
    if (m_workerThread) {
        m_workerThread->quit();
        m_workerThread->wait(2000);
    }
}

bool SerialConnectionInstance::connect()
{
    qDebug() << "[DEBUG] === 开始简化连接流程 ===";
    
    // 简化：去掉互斥锁，避免潜在的死锁
    if (m_state == ConnectionState::Connected || m_state == ConnectionState::Connecting) {
        qCWarning(serialConnection) << "连接已存在或正在连接:" << m_config.connectionId;
        return false;
    }
    
    qCDebug(serialConnection) << "开始连接串口:" << m_config.connectionId;
    qDebug() << "[DEBUG] 设置状态为Connecting...";
    
    // 直接设置状态，不使用setState避免信号复杂性
    m_state = ConnectionState::Connecting;
    qDebug() << "[DEBUG] 状态已设置为Connecting，继续执行...";
    
    // 创建串口配置
    SerialPortConfig serialConfig = createSerialConfig();
    qCDebug(serialConnection) << "串口配置创建完成:" << serialConfig.portName << serialConfig.baudRate;
    qDebug() << "[DEBUG] 串口配置:" << serialConfig.portName << serialConfig.baudRate;
    
    // 尝试打开串口
    qCDebug(serialConnection) << "调用openPort...";
    qDebug() << "[DEBUG] 调用openPort...";
    
    bool openResult = false;
    QMetaObject::invokeMethod(m_serialManager, [this, serialConfig, &openResult]() mutable {
        openResult = m_serialManager->openPort(serialConfig);
    }, Qt::BlockingQueuedConnection);
    qDebug() << "[DEBUG] openPort返回结果:" << openResult;
    
    if (!openResult) {
        QString error = QString("串口连接失败: %1").arg(m_serialManager->getLastError());
        qCWarning(serialConnection) << error;
        qDebug() << "[DEBUG] 连接失败，设置状态为Disconnected";
        
        m_state = ConnectionState::Disconnected;
        emit errorOccurred(error);
        
        // 如果启用自动重连，开始重连
        if (m_config.autoReconnect) {
            startReconnect();
        }
        
        return false;
    }
    
    qDebug() << "[DEBUG] openPort成功！设置状态为Connected...";
    
    // 连接成功 - 直接设置状态
    m_state = ConnectionState::Connected;
    m_stats.connectedTime = QDateTime::currentDateTime();
    m_stats.lastActivity = m_stats.connectedTime;
    m_reconnectAttempts = 0;
    
    qDebug() << "[DEBUG] 状态已设置为Connected，发射信号...";
    
    // 直接发射信号
    emit stateChanged(ConnectionState::Connected);
    
    qDebug() << "[DEBUG] 信号已发射，启动心跳...";
    
    // 启动心跳
    startHeartbeat();
    
    qCDebug(serialConnection) << "串口连接成功:" << m_config.connectionId;
    qDebug() << "[DEBUG] === 连接流程完全成功！ ===";
    return true;
}

void SerialConnectionInstance::disconnect()
{
    qCDebug(serialConnection) << "断开串口连接:" << m_config.connectionId;
    
    bool shouldDisconnect = false;
    
    {
        QMutexLocker locker(&m_mutex);
        
        if (m_state == ConnectionState::Disconnected) {
            return;
        }
        
        shouldDisconnect = true;
        m_shouldReconnect = false;
        
        // 停止定时器
        stopHeartbeat();
        stopReconnect();
        
        // 清空协议缓冲区
        if (m_protocol) {
            m_protocol->clearReceiveBuffer();
        }
        
        // 设置状态为 Disconnected
        setState(ConnectionState::Disconnected);
    } // mutex 锁在这里释放
    
    // 在锁释放后关闭串口，避免死锁
    if (shouldDisconnect && m_serialManager) {
        QMetaObject::invokeMethod(m_serialManager, [this]() {
            m_serialManager->closePort();
        }, Qt::BlockingQueuedConnection);
    }
}

bool SerialConnectionInstance::sendMessage(const CommunicationMessage& message)
{
    QString messageId = message.messageId;
    bool success = false;
    QString errorMsg;
    
    {
        QMutexLocker locker(&m_mutex);
        
        if (m_state != ConnectionState::Connected) {
            qCWarning(serialConnection) << "连接未建立，无法发送消息:" << m_config.connectionId;
            // 不在这里发射信号，等待锁释放
            success = false;
        } else {
            // 编码消息
            QByteArray frameData;
            QMetaObject::invokeMethod(m_protocol, [this, &message, &frameData]() {
                frameData = m_protocol->encodeMessage(message);
            }, Qt::BlockingQueuedConnection);
            if (frameData.isEmpty()) {
                qCWarning(serialConnection) << "消息编码失败:" << messageId;
                success = false;
            } else {
                // 发送数据
                qint64 bytesWritten = -1;
                QMetaObject::invokeMethod(m_serialManager, [this, &frameData, &bytesWritten]() {
                    bytesWritten = m_serialManager->writeData(frameData);
                }, Qt::BlockingQueuedConnection);
                if (bytesWritten == -1) {
                    errorMsg = QString("发送消息失败: %1").arg(m_serialManager->getLastError());
                    qCWarning(serialConnection) << errorMsg;
                    m_stats.errorCount++;
                    success = false;
                } else {
                    // 更新统计信息
                    updateStatistics(true, bytesWritten);
                    m_stats.messagesSent++;
                    
                    qCDebug(serialConnection) << "消息发送成功:" << messageId 
                                             << "字节数:" << bytesWritten;
                    success = true;
                }
            }
        }
    } // mutex 锁在这里释放
    
    // 在锁释放后发射信号，避免死锁
    emit messageSent(messageId, message.payload, success);
    if (!success && !errorMsg.isEmpty()) {
        emit errorOccurred(errorMsg);
    }
    
    return success;
}

QVariantMap SerialConnectionInstance::getStatistics() const
{
    QMutexLocker locker(&m_mutex);
    
    QVariantMap stats;
    stats["connectionId"] = m_config.connectionId;
    stats["state"] = stateToString(m_state);
    stats["messagesSent"] = m_stats.messagesSent;
    stats["messagesReceived"] = m_stats.messagesReceived;
    stats["bytesSent"] = m_stats.bytesSent;
    stats["bytesReceived"] = m_stats.bytesReceived;
    stats["errorCount"] = m_stats.errorCount;
    stats["reconnectCount"] = m_stats.reconnectCount;
    stats["connectedTime"] = m_stats.connectedTime;
    stats["lastActivity"] = m_stats.lastActivity;
    stats["lastHeartbeat"] = m_stats.lastHeartbeat;
    
    // 添加串口统计信息
    if (m_serialManager) {
        SerialPortStatistics serialStats = m_serialManager->getStatistics();
        stats["serialBytesRead"] = serialStats.bytesRead;
        stats["serialBytesWritten"] = serialStats.bytesWritten;
        stats["serialReadOperations"] = serialStats.readOperations;
        stats["serialWriteOperations"] = serialStats.writeOperations;
        stats["serialErrorCount"] = serialStats.errorCount;
    }
    
    // 添加协议统计信息
    if (m_protocol) {
        QVariantMap protocolStats = m_protocol->getStatistics();
        stats["protocolStats"] = protocolStats;
    }
    
    return stats;
}

void SerialConnectionInstance::resetStatistics()
{
    QMutexLocker locker(&m_mutex);
    
    m_stats = Statistics();
    m_stats.connectedTime = QDateTime::currentDateTime();
    m_stats.lastActivity = m_stats.connectedTime;
    
    if (m_serialManager) {
        m_serialManager->resetStatistics();
    }
    
    if (m_protocol) {
        m_protocol->resetStatistics();
    }
    
    qCDebug(serialConnection) << "重置统计信息:" << m_config.connectionId;
}

void SerialConnectionInstance::setMessageFilter(std::function<bool(const CommunicationMessage&)> filter)
{
    QMutexLocker locker(&m_mutex);
    m_messageFilter = filter;
    qCDebug(serialConnection) << "设置消息过滤器:" << m_config.connectionId;
}

void SerialConnectionInstance::onSerialDataReceived()
{
    if (!m_serialManager || !m_protocol) {
        return;
    }
    
    // 读取所有可用数据
    QByteArray data = m_serialManager->readAll();
    if (data.isEmpty()) {
        return;
    }
    
    // 更新统计信息
    QMutexLocker locker(&m_mutex);
    updateStatistics(false, data.size());
    locker.unlock();
    
    // 处理原始数据
    m_protocol->processRawData(data);
}

void SerialConnectionInstance::onSerialErrorOccurred(QSerialPort::SerialPortError error)
{
    QString errorMsg;
    bool shouldReconnect = false;
    
    {
        QMutexLocker locker(&m_mutex);
        
        m_stats.errorCount++;
        errorMsg = QString("串口错误: %1").arg(static_cast<int>(error));
        
        qCWarning(serialConnection) << errorMsg << "连接:" << m_config.connectionId;
        
        // 如果是严重错误，断开连接并尝试重连
        if (error != QSerialPort::NoError && error != QSerialPort::TimeoutError) {
            setState(ConnectionState::Disconnected);
            
            if (m_config.autoReconnect) {
                shouldReconnect = true;
            }
        }
    } // mutex 锁在这里释放
    
    // 在锁释放后发射信号，避免死锁
    emit errorOccurred(errorMsg);
    
    if (shouldReconnect) {
        startReconnect();
    }
}

void SerialConnectionInstance::onSerialPortStatusChanged(bool isOpen)
{
    QMutexLocker locker(&m_mutex);
    
    if (isOpen) {
        if (m_state != ConnectionState::Connected) {
            setState(ConnectionState::Connected);
        }
    } else {
        if (m_state != ConnectionState::Disconnected) {
            setState(ConnectionState::Disconnected);
            
            if (m_config.autoReconnect && m_shouldReconnect) {
                startReconnect();
            }
        }
    }
}

void SerialConnectionInstance::onMessageDecoded(const CommunicationMessage& message)
{
    QMutexLocker locker(&m_mutex);
    
    // 应用消息过滤器
    if (m_messageFilter && !m_messageFilter(message)) {
        qCDebug(serialConnection) << "消息被过滤器拒绝:" << message.messageId;
        return;
    }
    
    // 更新统计信息
    m_stats.messagesReceived++;
    m_stats.lastActivity = QDateTime::currentDateTime();
    
    // 处理心跳消息
    if (message.type == MessageType::Heartbeat) {
        m_stats.lastHeartbeat = QDateTime::currentDateTime();
        qCDebug(serialConnection) << "收到心跳消息:" << m_config.connectionId;
        return;
    }
    
    locker.unlock();
    emit messageReceived(message);
}

void SerialConnectionInstance::onProtocolError(const QString& error)
{
    QString errorMsg;
    
    {
        QMutexLocker locker(&m_mutex);
        
        m_stats.errorCount++;
        errorMsg = QString("协议错误: %1").arg(error);
        
        qCWarning(serialConnection) << errorMsg << "连接:" << m_config.connectionId;
    } // mutex 锁在这里释放
    
    // 在锁释放后发射信号，避免死锁
    emit errorOccurred(errorMsg);
}

void SerialConnectionInstance::onHeartbeatTimer()
{
    sendHeartbeatMessage();
}

void SerialConnectionInstance::onReconnectTimer()
{
    QMutexLocker locker(&m_mutex);
    
    if (m_state == ConnectionState::Connected) {
        return; // 已经连接，无需重连
    }
    
    m_reconnectAttempts++;
    
    if (m_reconnectAttempts > m_config.maxReconnectAttempts) {
        qCWarning(serialConnection) << "重连次数超限，停止重连:" << m_config.connectionId;
        m_shouldReconnect = false;
        return;
    }
    
    qCDebug(serialConnection) << "尝试重连:" << m_config.connectionId 
                             << "第" << m_reconnectAttempts << "次";
    
    m_stats.reconnectCount++;
    locker.unlock();
    
    // 尝试重连
    if (connect()) {
        stopReconnect();
    } else {
        // 继续重连
        m_reconnectTimer->start(m_config.reconnectInterval);
    }
}

void SerialConnectionInstance::setState(ConnectionState newState)
{
    if (m_state != newState) {
        ConnectionState oldState = m_state;
        m_state = newState;
        
        qCDebug(serialConnection) << "连接状态变化:" << m_config.connectionId
                                 << stateToString(oldState) << "->" << stateToString(newState);
        
        qDebug() << "[DEBUG] 使用定时器延迟发射信号";
        
        // 使用定时器延迟发射信号，避免在同一调用栈中的死锁
        QTimer::singleShot(0, this, [this, newState]() {
            qDebug() << "[DEBUG] 延迟发射stateChanged信号:" << static_cast<int>(newState);
            emit stateChanged(newState);
        });
    }
}

void SerialConnectionInstance::updateStatistics(bool sent, int bytes)
{
    m_stats.lastActivity = QDateTime::currentDateTime();
    
    if (sent) {
        m_stats.bytesSent += bytes;
    } else {
        m_stats.bytesReceived += bytes;
    }
}

void SerialConnectionInstance::startHeartbeat()
{
    // 从配置中获取心跳间隔，默认0（禁用）
    int interval = m_config.parameters.value("heartbeatInterval", 0).toInt();
    
    if (interval > 0) {
        m_heartbeatTimer->start(interval);
        qCDebug(serialConnection) << "启动心跳:" << m_config.connectionId << "间隔:" << interval << "ms";
    } else {
        qCDebug(serialConnection) << "心跳已禁用:" << m_config.connectionId;
    }
}

void SerialConnectionInstance::stopHeartbeat()
{
    if (m_heartbeatTimer->isActive()) {
        m_heartbeatTimer->stop();
        qCDebug(serialConnection) << "停止心跳:" << m_config.connectionId;
    }
}

void SerialConnectionInstance::startReconnect()
{
    if (m_config.autoReconnect && !m_reconnectTimer->isActive()) {
        m_shouldReconnect = true;
        m_reconnectTimer->start(m_config.reconnectInterval);
        qCDebug(serialConnection) << "启动重连定时器:" << m_config.connectionId;
    }
}

void SerialConnectionInstance::stopReconnect()
{
    if (m_reconnectTimer->isActive()) {
        m_reconnectTimer->stop();
        m_shouldReconnect = false;
        qCDebug(serialConnection) << "停止重连定时器:" << m_config.connectionId;
    }
}

void SerialConnectionInstance::sendHeartbeatMessage()
{
    CommunicationMessage heartbeat;
    heartbeat.messageId = QUuid::createUuid().toString();
    heartbeat.type = MessageType::Heartbeat;
    heartbeat.sourceId = m_config.connectionId;
    heartbeat.timestamp = QDateTime::currentDateTime();
    heartbeat.payload = "HEARTBEAT";
    
    sendMessage(heartbeat);
}

SerialPortConfig SerialConnectionInstance::createSerialConfig() const
{
    SerialPortConfig config;
    
    // 从连接配置中提取串口参数
    QVariantMap params = m_config.parameters;
    
    config.portName = params.value("portName").toString();
    config.baudRate = static_cast<QSerialPort::BaudRate>(params.value("baudRate", QSerialPort::Baud9600).toInt());
    config.dataBits = static_cast<QSerialPort::DataBits>(params.value("dataBits", QSerialPort::Data8).toInt());
    config.parity = static_cast<QSerialPort::Parity>(params.value("parity", QSerialPort::NoParity).toInt());
    config.stopBits = static_cast<QSerialPort::StopBits>(params.value("stopBits", QSerialPort::OneStop).toInt());
    config.flowControl = static_cast<QSerialPort::FlowControl>(params.value("flowControl", QSerialPort::NoFlowControl).toInt());
    config.readTimeout = params.value("readTimeout", 1000).toInt();
    config.writeTimeout = params.value("writeTimeout", 1000).toInt();
    
    return config;
}

QString SerialConnectionInstance::stateToString(ConnectionState state) const
{
    switch (state) {
    case ConnectionState::Disconnected: return "Disconnected";
    case ConnectionState::Connecting: return "Connecting";
    case ConnectionState::Connected: return "Connected";
    case ConnectionState::Reconnecting: return "Reconnecting";
    case ConnectionState::Error: return "Error";
    default: return "Unknown";
    }
}

} // namespace RCS
