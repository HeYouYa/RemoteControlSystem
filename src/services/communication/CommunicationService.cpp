#include "CommunicationService.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QUuid>
#include <QHostAddress>

Q_LOGGING_CATEGORY(communicationService, "RCS.CommunicationService")

namespace RCS {

// ==================== ConnectionInstance ====================

ConnectionInstance::ConnectionInstance(const ConnectionConfig& config, QObject* parent)
    : QObject(parent), m_config(config)
{
    qCDebug(communicationService) << "创建连接实例:" << config.connectionId;
}

ConnectionInstance::~ConnectionInstance()
{
    qCDebug(communicationService) << "销毁连接实例:" << m_config.connectionId;
}

QVariantMap ConnectionInstance::getStatistics() const
{
    QMutexLocker locker(&m_statsMutex);
    
    QVariantMap stats;
    stats["messagesSent"] = m_stats.messagesSent;
    stats["messagesReceived"] = m_stats.messagesReceived;
    stats["bytesSent"] = m_stats.bytesSent;
    stats["bytesReceived"] = m_stats.bytesReceived;
    stats["errorCount"] = m_stats.errorCount;
    stats["lastActivity"] = m_stats.lastActivity;
    stats["connectedTime"] = m_stats.connectedTime;
    
    if (m_stats.connectedTime.isValid()) {
        stats["uptime"] = m_stats.connectedTime.secsTo(QDateTime::currentDateTime());
    }
    
    return stats;
}

void ConnectionInstance::resetStatistics()
{
    QMutexLocker locker(&m_statsMutex);
    m_stats = Statistics();
}

void ConnectionInstance::setState(ConnectionState newState)
{
    if (m_state != newState) {
        ConnectionState oldState = m_state;
        m_state = newState;
        
        QMutexLocker locker(&m_statsMutex);
        if (newState == ConnectionState::Connected) {
            m_stats.connectedTime = QDateTime::currentDateTime();
        }
        
        qCDebug(communicationService) << "连接状态变化:" << m_config.connectionId 
                                     << "从" << static_cast<int>(oldState) 
                                     << "到" << static_cast<int>(newState);
        
        emit stateChanged(newState);
    }
}

void ConnectionInstance::updateStatistics(bool sent, int bytes)
{
    QMutexLocker locker(&m_statsMutex);
    
    if (sent) {
        m_stats.messagesSent++;
        m_stats.bytesSent += bytes;
    } else {
        m_stats.messagesReceived++;
        m_stats.bytesReceived += bytes;
    }
    
    m_stats.lastActivity = QDateTime::currentDateTime();
}

// ==================== TcpConnectionInstance ====================

TcpConnectionInstance::TcpConnectionInstance(const ConnectionConfig& config, QObject* parent)
    : ConnectionInstance(config, parent)
{
    m_socket = new QTcpSocket(this);
    
    connect(m_socket, &QTcpSocket::connected, this, &TcpConnectionInstance::onConnected);
    connect(m_socket, &QTcpSocket::disconnected, this, &TcpConnectionInstance::onDisconnected);
    connect(m_socket, &QTcpSocket::readyRead, this, &TcpConnectionInstance::onReadyRead);
    connect(m_socket, QOverload<QAbstractSocket::SocketError>::of(&QAbstractSocket::error),
            this, &TcpConnectionInstance::onErrorOccurred);
}

TcpConnectionInstance::~TcpConnectionInstance()
{
    disconnect();
}

bool TcpConnectionInstance::connect()
{
    if (m_state == ConnectionState::Connected || m_state == ConnectionState::Connecting) {
        return true;
    }
    
    setState(ConnectionState::Connecting);
    
    qCInfo(communicationService) << "连接TCP服务器:" << m_config.host << ":" << m_config.port;
    
    m_socket->connectToHost(m_config.host, m_config.port);
    
    return m_socket->waitForConnected(m_config.timeout);
}

void TcpConnectionInstance::disconnect()
{
    if (m_socket && m_socket->state() != QAbstractSocket::UnconnectedState) {
        m_socket->disconnectFromHost();
        if (m_socket->state() != QAbstractSocket::UnconnectedState) {
            m_socket->waitForDisconnected(3000);
        }
    }
    setState(ConnectionState::Disconnected);
}

bool TcpConnectionInstance::sendMessage(const CommunicationMessage& message)
{
    if (m_state != ConnectionState::Connected || !m_socket) {
        return false;
    }
    
    QByteArray data = serializeMessage(message);
    qint64 bytesWritten = m_socket->write(data);
    
    bool success = (bytesWritten == data.size());
    if (success) {
        updateStatistics(true, data.size());
    } else {
        QMutexLocker locker(&m_statsMutex);
        m_stats.errorCount++;
    }
    
    emit messageSent(message.messageId, success);
    return success;
}

void TcpConnectionInstance::onConnected()
{
    qCInfo(communicationService) << "TCP连接已建立:" << m_config.connectionId;
    setState(ConnectionState::Connected);
}

void TcpConnectionInstance::onDisconnected()
{
    qCInfo(communicationService) << "TCP连接已断开:" << m_config.connectionId;
    setState(ConnectionState::Disconnected);
}

void TcpConnectionInstance::onReadyRead()
{
    m_receiveBuffer.append(m_socket->readAll());
    processReceivedData();
}

void TcpConnectionInstance::onErrorOccurred(QAbstractSocket::SocketError error)
{
    QString errorString = m_socket->errorString();
    qCWarning(communicationService) << "TCP连接错误:" << m_config.connectionId << errorString;
    
    QMutexLocker locker(&m_statsMutex);
    m_stats.errorCount++;
    
    setState(ConnectionState::Error);
    emit errorOccurred(errorString);
}

void TcpConnectionInstance::processReceivedData()
{
    // 简化的消息处理 - 假设每行是一个消息
    while (m_receiveBuffer.contains('\n')) {
        int index = m_receiveBuffer.indexOf('\n');
        QByteArray messageData = m_receiveBuffer.left(index);
        m_receiveBuffer.remove(0, index + 1);
        
        if (!messageData.isEmpty()) {
            CommunicationMessage message = deserializeMessage(messageData);
            updateStatistics(false, messageData.size());
            emit messageReceived(message);
        }
    }
}

QByteArray TcpConnectionInstance::serializeMessage(const CommunicationMessage& message)
{
    QJsonObject obj;
    obj["messageId"] = message.messageId;
    obj["sourceId"] = message.sourceId;
    obj["targetId"] = message.targetId;
    obj["messageType"] = message.messageType;
    obj["payload"] = QString::fromUtf8(message.payload.toBase64());
    obj["timestamp"] = message.timestamp.toString(Qt::ISODate);
    obj["priority"] = message.priority;
    
    QJsonDocument doc(obj);
    return doc.toJson(QJsonDocument::Compact) + "\n";
}

CommunicationMessage TcpConnectionInstance::deserializeMessage(const QByteArray& data)
{
    CommunicationMessage message;
    
    QJsonParseError error;
    QJsonDocument doc = QJsonDocument::fromJson(data, &error);
    
    if (error.error == QJsonParseError::NoError && doc.isObject()) {
        QJsonObject obj = doc.object();
        message.messageId = obj["messageId"].toString();
        message.sourceId = obj["sourceId"].toString();
        message.targetId = obj["targetId"].toString();
        message.messageType = obj["messageType"].toString();
        message.payload = QByteArray::fromBase64(obj["payload"].toString().toUtf8());
        message.timestamp = QDateTime::fromString(obj["timestamp"].toString(), Qt::ISODate);
        message.priority = obj["priority"].toInt();
    }
    
    return message;
}

// ==================== SerialConnectionInstance ====================

SerialConnectionInstance::SerialConnectionInstance(const ConnectionConfig& config, QObject* parent)
    : ConnectionInstance(config, parent)
{
    m_serialPort = new QSerialPort(this);
    
    connect(m_serialPort, &QSerialPort::readyRead, this, &SerialConnectionInstance::onReadyRead);
    connect(m_serialPort, QOverload<QSerialPort::SerialPortError>::of(&QSerialPort::error),
            this, &SerialConnectionInstance::onErrorOccurred);
}

SerialConnectionInstance::~SerialConnectionInstance()
{
    disconnect();
}

bool SerialConnectionInstance::connect()
{
    if (m_state == ConnectionState::Connected) {
        return true;
    }
    
    setState(ConnectionState::Connecting);
    
    // 从配置中获取串口参数
    QString portName = m_config.parameters.value("portName").toString();
    int baudRate = m_config.parameters.value("baudRate", 9600).toInt();
    
    m_serialPort->setPortName(portName);
    m_serialPort->setBaudRate(baudRate);
    m_serialPort->setDataBits(QSerialPort::Data8);
    m_serialPort->setParity(QSerialPort::NoParity);
    m_serialPort->setStopBits(QSerialPort::OneStop);
    
    if (m_serialPort->open(QIODevice::ReadWrite)) {
        setState(ConnectionState::Connected);
        qCInfo(communicationService) << "串口连接已建立:" << portName;
        return true;
    } else {
        setState(ConnectionState::Error);
        qCWarning(communicationService) << "串口连接失败:" << portName << m_serialPort->errorString();
        return false;
    }
}

void SerialConnectionInstance::disconnect()
{
    if (m_serialPort && m_serialPort->isOpen()) {
        m_serialPort->close();
    }
    setState(ConnectionState::Disconnected);
}

bool SerialConnectionInstance::sendMessage(const CommunicationMessage& message)
{
    if (m_state != ConnectionState::Connected || !m_serialPort || !m_serialPort->isOpen()) {
        return false;
    }
    
    QByteArray data = message.payload + "\n"; // 简化处理
    qint64 bytesWritten = m_serialPort->write(data);
    
    bool success = (bytesWritten == data.size());
    if (success) {
        updateStatistics(true, data.size());
    } else {
        QMutexLocker locker(&m_statsMutex);
        m_stats.errorCount++;
    }
    
    emit messageSent(message.messageId, success);
    return success;
}

void SerialConnectionInstance::onReadyRead()
{
    m_receiveBuffer.append(m_serialPort->readAll());
    processReceivedData();
}

void SerialConnectionInstance::onErrorOccurred(QSerialPort::SerialPortError error)
{
    if (error != QSerialPort::NoError) {
        QString errorString = m_serialPort->errorString();
        qCWarning(communicationService) << "串口错误:" << m_config.connectionId << errorString;
        
        QMutexLocker locker(&m_statsMutex);
        m_stats.errorCount++;
        
        setState(ConnectionState::Error);
        emit errorOccurred(errorString);
    }
}

void SerialConnectionInstance::processReceivedData()
{
    // 简化的消息处理
    while (m_receiveBuffer.contains('\n')) {
        int index = m_receiveBuffer.indexOf('\n');
        QByteArray messageData = m_receiveBuffer.left(index);
        m_receiveBuffer.remove(0, index + 1);
        
        if (!messageData.isEmpty()) {
            CommunicationMessage message;
            message.messageId = QUuid::createUuid().toString();
            message.sourceId = m_config.connectionId;
            message.messageType = "serial_data";
            message.payload = messageData;
            message.timestamp = QDateTime::currentDateTime();
            
            updateStatistics(false, messageData.size());
            emit messageReceived(message);
        }
    }
}

// ==================== CommunicationService ====================

CommunicationService::CommunicationService(QObject* parent)
    : ICommunicationService(parent)
{
    qCDebug(communicationService) << "创建通信服务";
    
    m_heartbeatTimer = new QTimer(this);
    connect(m_heartbeatTimer, &QTimer::timeout, this, &CommunicationService::onHeartbeatTimer);
}

CommunicationService::~CommunicationService()
{
    shutdown();
}

bool CommunicationService::initialize()
{
    if (m_isRunning) {
        return true;
    }
    
    qCInfo(communicationService) << "初始化通信服务";
    
    // 启动心跳检测
    m_heartbeatTimer->start(m_heartbeatInterval);
    
    m_isRunning = true;
    return true;
}

void CommunicationService::shutdown()
{
    if (!m_isRunning) {
        return;
    }
    
    qCInfo(communicationService) << "关闭通信服务";
    
    // 停止心跳检测
    m_heartbeatTimer->stop();
    
    // 关闭所有连接
    QMutexLocker locker(&m_connectionsMutex);
    for (auto& connection : m_connections) {
        connection->disconnect();
    }
    m_connections.clear();
    m_messageFilters.clear();
    
    m_isRunning = false;
}

bool CommunicationService::isRunning() const
{
    return m_isRunning;
}

QString CommunicationService::createConnection(const ConnectionConfig& config)
{
    QString connectionId = config.connectionId;
    if (connectionId.isEmpty()) {
        connectionId = generateConnectionId();
    }
    
    ConnectionConfig actualConfig = config;
    actualConfig.connectionId = connectionId;
    
    auto connection = createConnectionInstance(actualConfig);
    if (!connection) {
        qCWarning(communicationService) << "创建连接实例失败:" << connectionId;
        return QString();
    }
    
    setupConnectionSignals(connection);
    
    QMutexLocker locker(&m_connectionsMutex);
    m_connections[connectionId] = connection;
    
    qCInfo(communicationService) << "创建连接:" << connectionId;
    return connectionId;
}

bool CommunicationService::closeConnection(const QString& connectionId)
{
    QMutexLocker locker(&m_connectionsMutex);
    
    auto it = m_connections.find(connectionId);
    if (it == m_connections.end()) {
        return false;
    }
    
    it.value()->disconnect();
    m_connections.erase(it);
    m_messageFilters.remove(connectionId);
    
    qCInfo(communicationService) << "关闭连接:" << connectionId;
    return true;
}

bool CommunicationService::sendMessage(const QString& connectionId, const CommunicationMessage& message)
{
    QMutexLocker locker(&m_connectionsMutex);
    
    auto it = m_connections.find(connectionId);
    if (it == m_connections.end()) {
        return false;
    }
    
    return it.value()->sendMessage(message);
}

int CommunicationService::broadcastMessage(const CommunicationMessage& message, const QStringList& excludeConnections)
{
    QMutexLocker locker(&m_connectionsMutex);
    
    int successCount = 0;
    for (auto it = m_connections.begin(); it != m_connections.end(); ++it) {
        if (!excludeConnections.contains(it.key())) {
            if (it.value()->sendMessage(message)) {
                successCount++;
            }
        }
    }
    
    return successCount;
}

ConnectionState CommunicationService::getConnectionState(const QString& connectionId) const
{
    QMutexLocker locker(&m_connectionsMutex);
    
    auto it = m_connections.find(connectionId);
    if (it == m_connections.end()) {
        return ConnectionState::Disconnected;
    }
    
    return it.value()->getState();
}

QList<ConnectionInfo> CommunicationService::getAllConnections() const
{
    QMutexLocker locker(&m_connectionsMutex);
    
    QList<ConnectionInfo> connections;
    for (auto it = m_connections.begin(); it != m_connections.end(); ++it) {
        ConnectionInfo info;
        info.id = it.key();
        info.state = it.value()->getState();
        info.lastUpdate = QDateTime::currentDateTime();
        // 可以添加更多信息
        connections.append(info);
    }
    
    return connections;
}

void CommunicationService::setMessageFilter(const QString& connectionId, std::function<bool(const CommunicationMessage&)> filter)
{
    QMutexLocker locker(&m_connectionsMutex);
    m_messageFilters[connectionId] = filter;
}

QVariantMap CommunicationService::getConnectionStatistics(const QString& connectionId) const
{
    QMutexLocker locker(&m_connectionsMutex);
    
    auto it = m_connections.find(connectionId);
    if (it == m_connections.end()) {
        return QVariantMap();
    }
    
    return it.value()->getStatistics();
}

std::shared_ptr<ConnectionInstance> CommunicationService::createConnectionInstance(const ConnectionConfig& config)
{
    switch (config.protocol) {
    case ProtocolType::TCP:
        return std::make_shared<TcpConnectionInstance>(config);
    case ProtocolType::SerialPort:
        return std::make_shared<SerialConnectionInstance>(config);
    default:
        qCWarning(communicationService) << "不支持的协议类型:" << static_cast<int>(config.protocol);
        return nullptr;
    }
}

void CommunicationService::setupConnectionSignals(std::shared_ptr<ConnectionInstance> connection)
{
    connect(connection.get(), &ConnectionInstance::stateChanged,
            this, &CommunicationService::onConnectionStateChanged);
    connect(connection.get(), &ConnectionInstance::messageReceived,
            this, &CommunicationService::onConnectionMessageReceived);
    connect(connection.get(), &ConnectionInstance::messageSent,
            this, &CommunicationService::onConnectionMessageSent);
    connect(connection.get(), &ConnectionInstance::errorOccurred,
            this, &CommunicationService::onConnectionError);
}

QString CommunicationService::generateConnectionId() const
{
    return "conn_" + QUuid::createUuid().toString().remove('{').remove('}').remove('-');
}

void CommunicationService::onConnectionStateChanged(ConnectionState newState)
{
    ConnectionInstance* connection = qobject_cast<ConnectionInstance*>(sender());
    if (connection) {
        emit connectionStateChanged(connection->getConnectionId(), newState);
    }
}

void CommunicationService::onConnectionMessageReceived(const CommunicationMessage& message)
{
    ConnectionInstance* connection = qobject_cast<ConnectionInstance*>(sender());
    if (!connection) {
        return;
    }
    
    QString connectionId = connection->getConnectionId();
    
    // 应用消息过滤器
    QMutexLocker locker(&m_connectionsMutex);
    auto filterIt = m_messageFilters.find(connectionId);
    if (filterIt != m_messageFilters.end()) {
        if (!filterIt.value()(message)) {
            return; // 消息被过滤
        }
    }
    
    emit messageReceived(connectionId, message);
}

void CommunicationService::onConnectionMessageSent(const QString& messageId, bool success)
{
    ConnectionInstance* connection = qobject_cast<ConnectionInstance*>(sender());
    if (connection) {
        emit messageSent(connection->getConnectionId(), messageId, success);
    }
}

void CommunicationService::onConnectionError(const QString& error)
{
    ConnectionInstance* connection = qobject_cast<ConnectionInstance*>(sender());
    if (connection) {
        emit connectionError(connection->getConnectionId(), error);
    }
}

void CommunicationService::onHeartbeatTimer()
{
    performHeartbeatCheck();
}

void CommunicationService::performHeartbeatCheck()
{
    // 简化的心跳检测 - 可以扩展为发送心跳包等
    QMutexLocker locker(&m_connectionsMutex);
    
    QStringList disconnectedConnections;
    for (auto it = m_connections.begin(); it != m_connections.end(); ++it) {
        if (it.value()->getState() == ConnectionState::Error) {
            disconnectedConnections.append(it.key());
        }
    }
    
    // 清理错误连接
    for (const QString& connectionId : disconnectedConnections) {
        qCInfo(communicationService) << "清理错误连接:" << connectionId;
        m_connections.remove(connectionId);
        m_messageFilters.remove(connectionId);
    }
}

} // namespace RCS

#include "CommunicationService.moc"

