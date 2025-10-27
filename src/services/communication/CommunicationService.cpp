#include "CommunicationService.h"
#include "../../events/SerialEvents.h"
#include "../log/LogService.h"
#include <QDebug>
#include <QUuid>

Q_LOGGING_CATEGORY(communicationService, "RCS.CommunicationService")

namespace RCS {

CommunicationService::CommunicationService(QObject* parent)
    : ICommunicationService(parent)
{
    qCDebug(communicationService) << "创建通信服务";
    
    // 创建心跳定时器
    m_heartbeatTimer = new QTimer(this);
    m_heartbeatTimer->setSingleShot(false);
    connect(m_heartbeatTimer, &QTimer::timeout, this, &CommunicationService::onServiceHeartbeat);
    
    // 初始化统计信息
    m_stats.serviceStartTime = QDateTime::currentDateTime();
    m_stats.lastActivity = m_stats.serviceStartTime;
}

CommunicationService::~CommunicationService()
{
    shutdown();
    qCDebug(communicationService) << "销毁通信服务";
}

void CommunicationService::setLogService(LogService* logService)
{
    m_logService = logService;
    qCDebug(communicationService) << "LogService已注入";
}

bool CommunicationService::initialize()
{
    if (m_isRunning) {
        qCWarning(communicationService) << "通信服务已经在运行";
        return true;
    }
    
    qCDebug(communicationService) << "初始化通信服务";
    
    // 启动心跳定时器
    m_heartbeatTimer->start(m_heartbeatInterval);
    
    m_isRunning = true;
    m_stats.serviceStartTime = QDateTime::currentDateTime();
    
    qCDebug(communicationService) << "通信服务初始化完成";
    return true;
}

void CommunicationService::shutdown()
{
    if (!m_isRunning) {
        return;
    }
    
    qCDebug(communicationService) << "关闭通信服务";
    
    // 停止心跳定时器
    if (m_heartbeatTimer) {
        m_heartbeatTimer->stop();
    }
    
    // 保存所有连接的引用
    QList<std::shared_ptr<SerialConnectionInstance>> connections;
    
    {
        QMutexLocker locker(&m_connectionsMutex);
        
        // 复制所有连接到临时列表
        for (auto& connection : m_connections) {
            connections.append(connection);
        }
        
        // 清空容器
        m_connections.clear();
        m_messageFilters.clear();
        
        m_isRunning = false;
    }  // 释放锁
    
    // 在锁外断开所有连接
    for (auto& connection : connections) {
        if (connection) {
            connection->disconnect();
        }
    }
    
    qCDebug(communicationService) << "通信服务已关闭";
}

QVariantMap CommunicationService::getStatus() const
{
    QMutexLocker locker(&m_connectionsMutex);
    
    QVariantMap status;
    status["serviceName"] = getName();
    status["version"] = getVersion();
    status["isRunning"] = m_isRunning;
    status["totalConnections"] = m_stats.totalConnections;
    status["activeConnections"] = m_stats.activeConnections;
    status["totalMessagesSent"] = m_stats.totalMessagesSent;
    status["totalMessagesReceived"] = m_stats.totalMessagesReceived;
    status["totalErrors"] = m_stats.totalErrors;
    status["serviceStartTime"] = m_stats.serviceStartTime;
    status["lastActivity"] = m_stats.lastActivity;
    
    // 添加连接列表
    QVariantList connectionList;
    for (const auto& connection : m_connections) {
        QVariantMap connInfo;
        connInfo["id"] = connection->getConnectionId();
        connInfo["state"] = static_cast<int>(connection->getState());
        connInfo["type"] = static_cast<int>(connection->getConfig().type);
        connectionList.append(connInfo);
    }
    status["connections"] = connectionList;
    
    return status;
}

QString CommunicationService::createConnection(const ConnectionConfig& config)
{
    qCDebug(communicationService) << "创建连接:" << config.connectionId << "类型:" << static_cast<int>(config.type);
    
    // 验证配置
    if (!validateConnectionConfig(config)) {
        qCWarning(communicationService) << "连接配置无效:" << config.connectionId;
        return QString();
    }
    
    std::shared_ptr<SerialConnectionInstance> connection;
    QString connectionId;
    
    {
        QMutexLocker locker(&m_connectionsMutex);
        
        // 检查连接ID是否已存在
        if (m_connections.contains(config.connectionId)) {
            qCWarning(communicationService) << "连接ID已存在:" << config.connectionId;
            return QString();
        }
        
        // 根据类型创建连接实例
        switch (config.type) {
        case CommunicationType::SerialPort:
            connection = createSerialConnection(config);
            break;
        default:
            qCWarning(communicationService) << "不支持的通信类型:" << static_cast<int>(config.type);
            return QString();
        }
        
        if (!connection) {
            qCWarning(communicationService) << "创建连接实例失败:" << config.connectionId;
            return QString();
        }
        
        // 设置信号连接
        setupConnectionSignals(connection);
        
        // 添加到连接列表
        m_connections[config.connectionId] = connection;
        m_stats.totalConnections++;
        
        updateServiceStatistics("createConnection");
        connectionId = config.connectionId;
    } // mutex 锁在这里释放
    
    // 在锁释放后尝试建立连接，避免死锁
    qCDebug(communicationService) << "尝试建立连接:" << connectionId;
    if (!connection->connect()) {
        qCWarning(communicationService) << "建立连接失败:" << connectionId;
        // 连接失败，但仍然返回连接ID，让上层处理错误状态
    }
    
    qCDebug(communicationService) << "连接创建成功:" << connectionId;
    return connectionId;
}

bool CommunicationService::closeConnection(const QString& connectionId)
{
    qCDebug(communicationService) << "关闭连接:" << connectionId;
    
    std::shared_ptr<SerialConnectionInstance> connection;
    
    {
        QMutexLocker locker(&m_connectionsMutex);
        
        auto it = m_connections.find(connectionId);
        if (it == m_connections.end()) {
            qCWarning(communicationService) << "连接不存在:" << connectionId;
            return false;
        }
        
        // 保存连接对象的引用
        connection = it.value();
        
        // 先从列表中移除，但对象还存在（shared_ptr）
        m_connections.erase(it);
        m_messageFilters.remove(connectionId);
        
        updateServiceStatistics("closeConnection");
    } // 释放锁
    
    // 在锁外断开连接
    if (connection) {
        connection->disconnect();
    }
    
    // 发布断开事件到 EventBus
    if (m_eventBus) {
        auto event = std::make_shared<SerialConnectionStateChangedEvent>(
            connectionId,
            ConnectionState::Disconnected
        );
        m_eventBus->publish(event);
    }
    
    qCDebug(communicationService) << "连接关闭成功:" << connectionId;
    return true;
}

bool CommunicationService::sendMessage(const QString& connectionId, const CommunicationMessage& message)
{
    QMutexLocker locker(&m_connectionsMutex);
    
    auto it = m_connections.find(connectionId);
    if (it == m_connections.end()) {
        qCWarning(communicationService) << "连接不存在:" << connectionId;
        return false;
    }
    
    auto connection = it.value();
    locker.unlock();
    
    bool success = connection->sendMessage(message);
    if (success) {
        QMutexLocker statsLocker(&m_connectionsMutex);
        m_stats.totalMessagesSent++;
        updateServiceStatistics("sendMessage");
        
        // 记录网络日志：发送成功
        if (m_logService) {
            m_logService->logNetwork("serial", "send", LogLevel::Debug,
                                    QString("发送消息: %1, 大小: %2字节")
                                    .arg(message.messageId).arg(message.payload.size()),
                                    message.payload.size(), 0);
        }
    } else {
        // 记录网络日志：发送失败
        if (m_logService) {
            m_logService->logNetwork("serial", "send_failed", LogLevel::Warning,
                                    QString("发送消息失败: %1").arg(message.messageId));
        }
    }
    
    return success;
}

int CommunicationService::broadcastMessage(const CommunicationMessage& message, const QStringList& excludeConnections)
{
    qCDebug(communicationService) << "广播消息:" << message.messageId << "排除连接数:" << excludeConnections.size();
    
    QMutexLocker locker(&m_connectionsMutex);
    
    int successCount = 0;
    
    for (const auto& connection : m_connections) {
        QString connId = connection->getConnectionId();
        
        // 检查是否在排除列表中
        if (excludeConnections.contains(connId)) {
            continue;
        }
        
        // 检查连接状态
        if (connection->getState() != ConnectionState::Connected) {
            continue;
        }
        
        // 发送消息
        if (connection->sendMessage(message)) {
            successCount++;
        }
    }
    
    m_stats.totalMessagesSent += successCount;
    updateServiceStatistics("broadcastMessage");
    
    qCDebug(communicationService) << "广播完成，成功发送:" << successCount << "个连接";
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
    
    for (const auto& connection : m_connections) {
        connections.append(createConnectionInfo(connection));
    }
    
    return connections;
}

void CommunicationService::setMessageFilter(const QString& connectionId, std::function<bool(const CommunicationMessage&)> filter)
{
    QMutexLocker locker(&m_connectionsMutex);
    
    auto it = m_connections.find(connectionId);
    if (it == m_connections.end()) {
        qCWarning(communicationService) << "连接不存在:" << connectionId;
        return;
    }
    
    // 设置连接级别的过滤器
    it.value()->setMessageFilter(filter);
    
    // 同时保存服务级别的过滤器
    m_messageFilters[connectionId] = filter;
    
    qCDebug(communicationService) << "设置消息过滤器:" << connectionId;
}

QVariantMap CommunicationService::getConnectionStatistics(const QString& connectionId) const
{
    QMutexLocker locker(&m_connectionsMutex);
    
    auto it = m_connections.find(connectionId);
    if (it == m_connections.end()) {
        qCWarning(communicationService) << "连接不存在:" << connectionId;
        return QVariantMap();
    }
    
    return it.value()->getStatistics();
}

void CommunicationService::onConnectionStateChanged(ConnectionState newState)
{
    qDebug() << "[CommunicationService] onConnectionStateChanged 开始";
    
    SerialConnectionInstance* connection = qobject_cast<SerialConnectionInstance*>(sender());
    if (!connection) {
        qDebug() << "[CommunicationService] sender 转换失败";
        return;
    }
    
    QString connectionId = connection->getConnectionId();
    
    qCDebug(communicationService) << "连接状态变化:" << connectionId << "新状态:" << static_cast<int>(newState);
    qDebug() << "[CommunicationService] 准备更新统计...";
    
    // 更新活跃连接数统计
    {
        qDebug() << "[CommunicationService] 尝试获取 m_connectionsMutex...";
        QMutexLocker locker(&m_connectionsMutex);
        qDebug() << "[CommunicationService] m_connectionsMutex 已获取";
        
        m_stats.activeConnections = 0;
        for (const auto& conn : m_connections) {
            if (conn->getState() == ConnectionState::Connected) {
                m_stats.activeConnections++;
            }
        }
        
        qDebug() << "[CommunicationService] 调用 updateServiceStatistics...";
        updateServiceStatistics("stateChanged");
        qDebug() << "[CommunicationService] updateServiceStatistics 完成";
    } // mutex 锁在这里释放
    
    qDebug() << "[CommunicationService] m_connectionsMutex 已释放，准备发射信号...";
    
    // 在锁释放后发射信号，避免死锁
    qDebug() << "[CommunicationService] 发射 connectionStateChanged 信号...";
    emit connectionStateChanged(connectionId, newState);
    qDebug() << "[CommunicationService] connectionStateChanged 信号已发射";
    
    // 发布事件到 EventBus
    if (m_eventBus) {
        qDebug() << "[CommunicationService] 准备发布事件到 EventBus...";
        auto event = std::make_shared<SerialConnectionStateChangedEvent>(
            connectionId,
            newState
        );
        m_eventBus->publish(event);
        qDebug() << "[CommunicationService] 事件已发布到 EventBus";
    }
    
    qDebug() << "[CommunicationService] onConnectionStateChanged 完成";
}

void CommunicationService::onConnectionMessageReceived(const CommunicationMessage& message)
{
    SerialConnectionInstance* connection = qobject_cast<SerialConnectionInstance*>(sender());
    if (!connection) {
        return;
    }
    
    QString connectionId = connection->getConnectionId();
    
    qCDebug(communicationService) << "收到消息:" << message.messageId << "来自连接:" << connectionId;
    
    // 更新统计信息
    {
        QMutexLocker locker(&m_connectionsMutex);
        m_stats.totalMessagesReceived++;
        updateServiceStatistics("messageReceived");
    } // mutex 锁在这里释放
    
    // 在锁释放后发射信号，避免死锁
    emit messageReceived(connectionId, message);
    
    // 发布事件到 EventBus
    if (m_eventBus) {
        auto event = std::make_shared<SerialDataReceivedEvent>(
            connectionId,
            message
        );
        m_eventBus->publish(event);
    }
}

void CommunicationService::onConnectionMessageSent(const QString& messageId, bool success)
{
    SerialConnectionInstance* connection = qobject_cast<SerialConnectionInstance*>(sender());
    if (!connection) {
        return;
    }
    
    QString connectionId = connection->getConnectionId();
    
    qCDebug(communicationService) << "消息发送完成:" << messageId << "连接:" << connectionId << "成功:" << success;
    
    if (!success) {
        QMutexLocker locker(&m_connectionsMutex);
        m_stats.totalErrors++;
        updateServiceStatistics("sendError");
    } // 如果有锁，在这里释放
    
    // 发射信号（没有持有锁）
    emit messageSent(connectionId, messageId, success);
    
    // 发布事件到 EventBus
    if (m_eventBus) {
        auto event = std::make_shared<SerialDataSentEvent>(
            connectionId,
            messageId,
            success
        );
        m_eventBus->publish(event);
    }
}

void CommunicationService::onConnectionError(const QString& error)
{
    SerialConnectionInstance* connection = qobject_cast<SerialConnectionInstance*>(sender());
    if (!connection) {
        return;
    }
    
    QString connectionId = connection->getConnectionId();
    
    qCWarning(communicationService) << "连接错误:" << connectionId << error;
    
    // 更新错误统计
    {
        QMutexLocker locker(&m_connectionsMutex);
        m_stats.totalErrors++;
        updateServiceStatistics("connectionError");
    } // mutex 锁在这里释放
    
    // 在锁释放后发射信号，避免死锁
    emit connectionError(connectionId, error);
    
    // 发布事件到 EventBus
    if (m_eventBus) {
        auto event = std::make_shared<SerialErrorEvent>(
            connectionId,
            error
        );
        m_eventBus->publish(event);
    }
}

void CommunicationService::onServiceHeartbeat()
{
    QMutexLocker locker(&m_connectionsMutex);
    
    // 更新活跃连接数
    m_stats.activeConnections = 0;
    for (const auto& connection : m_connections) {
        if (connection->getState() == ConnectionState::Connected) {
            m_stats.activeConnections++;
        }
    }
    
    qCDebug(communicationService) << "服务心跳 - 总连接:" << m_connections.size() 
                                 << "活跃连接:" << m_stats.activeConnections;
}

std::shared_ptr<SerialConnectionInstance> CommunicationService::createSerialConnection(const ConnectionConfig& config)
{
    try {
        auto connection = std::make_shared<SerialConnectionInstance>(config, this);
        return connection;
    } catch (const std::exception& e) {
        qCWarning(communicationService) << "创建串口连接失败:" << e.what();
        return nullptr;
    }
}

void CommunicationService::setupConnectionSignals(std::shared_ptr<SerialConnectionInstance> connection)
{
    connect(connection.get(), &SerialConnectionInstance::stateChanged,
            this, &CommunicationService::onConnectionStateChanged);
    connect(connection.get(), &SerialConnectionInstance::messageReceived,
            this, &CommunicationService::onConnectionMessageReceived);
    connect(connection.get(), &SerialConnectionInstance::messageSent,
            this, &CommunicationService::onConnectionMessageSent);
    connect(connection.get(), &SerialConnectionInstance::errorOccurred,
            this, &CommunicationService::onConnectionError);
}

QString CommunicationService::generateConnectionId(CommunicationType type) const
{
    QString prefix;
    switch (type) {
    case CommunicationType::SerialPort: prefix = "SERIAL"; break;
    case CommunicationType::TCP: prefix = "TCP"; break;
    case CommunicationType::UDP: prefix = "UDP"; break;
    case CommunicationType::WebSocket: prefix = "WS"; break;
    case CommunicationType::Bluetooth: prefix = "BT"; break;
    default: prefix = "CONN"; break;
    }
    
    return QString("%1_%2").arg(prefix).arg(QUuid::createUuid().toString().mid(1, 8).toUpper());
}

void CommunicationService::updateServiceStatistics(const QString& operation)
{
    Q_UNUSED(operation)
    m_stats.lastActivity = QDateTime::currentDateTime();
}

ConnectionInfo CommunicationService::createConnectionInfo(std::shared_ptr<SerialConnectionInstance> connection) const
{
    ConnectionInfo info;
    ConnectionConfig config = connection->getConfig();
    
    info.id = config.connectionId;
    info.state = connection->getState();
    info.type = config.type;
    info.name = config.name;
    
    // 从参数中提取地址信息
    if (config.type == CommunicationType::SerialPort) {
        info.address = config.parameters.value("portName").toString();
        info.port = config.parameters.value("baudRate", 9600).toInt();
    }
    
    // 从统计信息中获取时间信息
    QVariantMap stats = connection->getStatistics();
    info.connectedTime = stats.value("connectedTime").toDateTime();
    info.lastActivity = stats.value("lastActivity").toDateTime();
    
    return info;
}

bool CommunicationService::validateConnectionConfig(const ConnectionConfig& config) const
{
    if (config.connectionId.isEmpty()) {
        qCWarning(communicationService) << "连接ID不能为空";
        return false;
    }
    
    if (config.type == CommunicationType::Unknown) {
        qCWarning(communicationService) << "通信类型不能为未知";
        return false;
    }
    
    // 验证串口特定参数
    if (config.type == CommunicationType::SerialPort) {
        QString portName = config.parameters.value("portName").toString();
        if (portName.isEmpty()) {
            qCWarning(communicationService) << "串口名称不能为空";
            return false;
        }
    }
    
    return true;
}

} // namespace RCS