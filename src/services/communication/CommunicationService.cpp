#include "CommunicationService.h"
#include <QDebug>
#include "../../events/SerialEvents.h"
#include "../../events/UdpEvents.h"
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
    publishState();
    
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
    publishState();
}

QVariantMap CommunicationService::getStatus() const
{
    QMutexLocker locker(&m_connectionsMutex);
    
    QVariantMap status;
    status["serviceName"] = getName();
    status["version"] = getVersion();
    status["isRunning"] = m_isRunning;
    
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
    std::shared_ptr<UdpConnectionInstance> udpConnection;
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
        case CommunicationType::UDP:
            udpConnection = std::make_shared<UdpConnectionInstance>(config, this);
            connect(udpConnection.get(), &UdpConnectionInstance::stateChanged, this, &CommunicationService::onConnectionStateChanged);
            connect(udpConnection.get(), &UdpConnectionInstance::messageReceived, this, &CommunicationService::onConnectionMessageReceived);
            connect(udpConnection.get(), &UdpConnectionInstance::messageSent, this, &CommunicationService::onConnectionMessageSent);
            connect(udpConnection.get(), &UdpConnectionInstance::errorOccurred, this, &CommunicationService::onConnectionError);
            break;
        default:
            qCWarning(communicationService) << "不支持的通信类型:" << static_cast<int>(config.type);
            return QString();
        }
        
        if (config.type == CommunicationType::SerialPort) {
            if (!connection) { qCWarning(communicationService) << "创建连接实例失败:" << config.connectionId; return QString(); }
            setupConnectionSignals(connection);
            m_connections[config.connectionId] = connection;
        } else if (config.type == CommunicationType::UDP) {
            if (!udpConnection) { qCWarning(communicationService) << "创建UDP连接失败:" << config.connectionId; return QString(); }
            m_udpConnections[config.connectionId] = udpConnection;
        }
        
        connectionId = config.connectionId;
    } // mutex 锁在这里释放
    
    // 在锁释放后尝试建立连接，避免死锁
    qCDebug(communicationService) << "尝试建立连接:" << connectionId;
    bool ok = false;
    if (config.type == CommunicationType::SerialPort) {
        ok = connection->connect();
    } else if (config.type == CommunicationType::UDP) {
        ok = udpConnection->connect();
    }
    if (!ok) {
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
    std::shared_ptr<UdpConnectionInstance> udpConnection;
    
    {
        QMutexLocker locker(&m_connectionsMutex);
        
        auto it = m_connections.find(connectionId);
        if (it != m_connections.end()) {
            connection = it.value();
            m_connections.erase(it);
            m_messageFilters.remove(connectionId);
        } else {
            auto itu = m_udpConnections.find(connectionId);
            if (itu == m_udpConnections.end()) {
                qCWarning(communicationService) << "连接不存在:" << connectionId;
                return false;
            }
            udpConnection = itu.value();
            m_udpConnections.erase(itu);
        }
    } // 释放锁
    
    // 在锁外断开连接
    if (connection) { connection->disconnect(); }
    if (udpConnection) { udpConnection->disconnect(); }
    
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
    if (it != m_connections.end()) {
        auto connection = it.value();
        locker.unlock();
        bool success = connection->sendMessage(message);
        if (success) {
            if (m_logService) {
                m_logService->logNetwork("serial", "send", LogLevel::Debug,
                                        QString("发送消息: %1, 大小: %2字节").arg(message.messageId).arg(message.payload.size()),
                                        message.payload.size(), 0);
            }
        } else {
            if (m_logService) {
                m_logService->logNetwork("serial", "send_failed", LogLevel::Warning,
                                        QString("发送消息失败: %1").arg(message.messageId));
            }
        }
        return success;
    }
    auto itu = m_udpConnections.find(connectionId);
    if (itu != m_udpConnections.end()) {
        auto udp = itu.value();
        locker.unlock();
        bool success = udp->sendMessage(message);
        return success;
    }
    qCWarning(communicationService) << "连接不存在:" << connectionId;
    return false;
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
    
    qCDebug(communicationService) << "广播完成，成功发送:" << successCount << "个连接";
    return successCount;
}

ConnectionState CommunicationService::getConnectionState(const QString& connectionId) const
{
    QMutexLocker locker(&m_connectionsMutex);
    auto it = m_connections.find(connectionId);
    if (it != m_connections.end()) return it.value()->getState();
    auto itu = m_udpConnections.find(connectionId);
    if (itu != m_udpConnections.end()) return itu.value()->getState();
    return ConnectionState::Disconnected;
}

QList<ConnectionInfo> CommunicationService::getAllConnections() const
{
    QMutexLocker locker(&m_connectionsMutex);
    QList<ConnectionInfo> connections;
    for (const auto& connection : m_connections) {
        connections.append(createConnectionInfo(connection));
    }
    for (const auto& udp : m_udpConnections) {
        ConnectionInfo info;
        info.id = udp->getConfig().connectionId;
        info.state = udp->getState();
        info.type = CommunicationType::UDP;
        info.name = udp->getConfig().name;
        info.address = udp->getConfig().parameters.value("remoteAddress").toString();
        info.port = udp->getConfig().parameters.value("remotePort", 0).toInt();
        connections.append(info);
    }
    return connections;
}

void CommunicationService::setMessageFilter(const QString& connectionId, std::function<bool(const CommunicationMessage&)> filter)
{
    QMutexLocker locker(&m_connectionsMutex);
    auto it = m_connections.find(connectionId);
    if (it != m_connections.end()) {
        it.value()->setMessageFilter(filter);
        m_messageFilters[connectionId] = filter;
        qCDebug(communicationService) << "设置消息过滤器:" << connectionId;
        return;
    }
    auto itu = m_udpConnections.find(connectionId);
    if (itu != m_udpConnections.end()) {
        itu.value()->setMessageFilter(filter);
        m_messageFilters[connectionId] = filter;
        qCDebug(communicationService) << "设置消息过滤器(UDP):" << connectionId;
        return;
    }
    qCWarning(communicationService) << "连接不存在:" << connectionId;
}

void CommunicationService::onConnectionStateChanged(ConnectionState newState)
{
    qCDebug(communicationService) << "onConnectionStateChanged 开始";
    
    QString connectionId;
    
    // 尝试转换为串口连接
    SerialConnectionInstance* serialConn = qobject_cast<SerialConnectionInstance*>(sender());
    if (serialConn) {
        connectionId = serialConn->getConnectionId();
    } else {
        // 尝试转换为 UDP 连接
        UdpConnectionInstance* udpConn = qobject_cast<UdpConnectionInstance*>(sender());
        if (udpConn) {
            connectionId = udpConn->getConnectionId();
        } else {
            qCDebug(communicationService) << "sender 转换失败";
            return;
        }
    }
    
    publishState();
       
    // 在锁释放后发射信号，避免死锁
    emit connectionStateChanged(connectionId, newState);
    
    // 发布事件到 EventBus
    if (m_eventBus) {
        auto event = std::make_shared<SerialConnectionStateChangedEvent>(
            connectionId,
            newState
        );
        m_eventBus->publish(event);
    }
    
    qCDebug(communicationService) << "onConnectionStateChanged 完成";
}

void CommunicationService::onConnectionMessageReceived(const CommunicationMessage& message)
{
    QString connectionId;
    bool isUdp = false;
    
    // 尝试转换为串口连接
    SerialConnectionInstance* serialConn = qobject_cast<SerialConnectionInstance*>(sender());
    if (serialConn) {
        connectionId = serialConn->getConnectionId();
        isUdp = false;
    } else {
        // 尝试转换为 UDP 连接
        UdpConnectionInstance* udpConn = qobject_cast<UdpConnectionInstance*>(sender());
        if (udpConn) {
            connectionId = udpConn->getConnectionId();
            isUdp = true;  // ✅ 标记为UDP
        } else {
            return;
        }
    }
    
    // 在锁释放后发射信号，避免死锁
    emit messageReceived(connectionId, message);
    
    // ✅ 修复：根据连接类型发布不同的事件
    if (m_eventBus) {
        if (isUdp) {
            // UDP数据发布为UdpDataReceivedEvent
            auto event = std::make_shared<UdpDataReceivedEvent>(
                connectionId,
                message.payload
            );
            m_eventBus->publish(event);
            qCDebug(communicationService) << "发布UDP数据接收事件:" << connectionId << message.payload.size() << "字节";
        } else {
            // 串口数据发布为SerialDataReceivedEvent
            auto event = std::make_shared<SerialDataReceivedEvent>(
                connectionId,
                message
            );
            m_eventBus->publish(event);
        }
    }
}

void CommunicationService::onConnectionMessageSent(const QString& messageId, const QByteArray& payload, bool success)
{
    QString connectionId;
    
    // 尝试转换为串口连接
    SerialConnectionInstance* serialConn = qobject_cast<SerialConnectionInstance*>(sender());
    if (serialConn) {
        connectionId = serialConn->getConnectionId();
    } else {
        // 尝试转换为 UDP 连接
        UdpConnectionInstance* udpConn = qobject_cast<UdpConnectionInstance*>(sender());
        if (udpConn) {
            connectionId = udpConn->getConnectionId();
        } else {
            return;
        }
    }
    
    qCDebug(communicationService) << "消息发送完成:" << messageId << "连接:" << connectionId << "成功:" << success;
    
    // 发射信号（没有持有锁）
    emit messageSent(connectionId, messageId, success);
    
    // 发布事件到 EventBus
    if (m_eventBus) {
        auto event = std::make_shared<SerialDataSentEvent>(
            connectionId,
            messageId,
            payload,
            success
        );
        m_eventBus->publish(event);
    }
}

void CommunicationService::onConnectionError(const QString& error)
{
    QString connectionId;
    
    // 尝试转换为串口连接
    SerialConnectionInstance* serialConn = qobject_cast<SerialConnectionInstance*>(sender());
    if (serialConn) {
        connectionId = serialConn->getConnectionId();
    } else {
        // 尝试转换为 UDP 连接
        UdpConnectionInstance* udpConn = qobject_cast<UdpConnectionInstance*>(sender());
        if (udpConn) {
            connectionId = udpConn->getConnectionId();
        } else {
            return;
        }
    }
    
    qCWarning(communicationService) << "连接错误:" << connectionId << error;
    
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
    // 先在锁内计算必要的快照，然后释放锁，最后进行日志与状态发布，避免递归锁定
    int active = 0;
    int total = 0;
    {
        QMutexLocker locker(&m_connectionsMutex);
        total = m_connections.size();
        for (const auto& connection : m_connections) {
            if (connection->getState() == ConnectionState::Connected) {
                active++;
            }
        }
    }
    // 心跳日志节流（无需持锁，使用快照值）
    if (m_verboseLogsEnabled) {
        const qint64 delta = m_lastHeartbeatLogAt.isValid() ? m_lastHeartbeatLogAt.msecsTo(QDateTime::currentDateTime()) : m_minHeartbeatLogMs+1;
        if (delta >= m_minHeartbeatLogMs || m_lastActiveConnLogged != active) {
            m_lastHeartbeatLogAt = QDateTime::currentDateTime();
            m_lastActiveConnLogged = active;
            qCDebug(communicationService) << "服务心跳 - 总连接:" << total
                                         << "活跃连接:" << active;
        }
    }
    publishState();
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
    case CommunicationType::UDP: prefix = "UDP"; break;
    default: prefix = "CONN"; break;
    }
    
    return QString("%1_%2").arg(prefix).arg(QUuid::createUuid().toString().mid(1, 8).toUpper());
}

bool CommunicationService::reloadCommunicationConfigs()
{
    // 预留：从 application.json 拉取通信层参数（超时/限速/重传），此处示意直接返回true
    qCDebug(communicationService) << "[CommunicationService] reloadCommunicationConfigs";
    return true;
}

void CommunicationService::publishState()
{
    if (!m_stateStore) {
        return;
    }
    QVariantMap data;
    {
        QMutexLocker locker(&m_connectionsMutex);
        data["serviceName"] = getName();
        data["isRunning"] = m_isRunning;
        data["connectionCount"] = m_connections.size();
    }
    m_stateStore->updateDeviceState("serial", data);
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

QVariantMap CommunicationService::getConnectionStatistics(const QString& connectionId) const
{
    Q_UNUSED(connectionId)
    // 统计功能已删除，返回空的统计信息
    QVariantMap stats;
    stats["available"] = false;
    stats["reason"] = "Statistics feature has been removed for performance optimization";
    return stats;
}

bool CommunicationService::connectDirectReceiver(const QString& connectionId, QObject* receiver, const char* slot)
{
    if (!receiver || !slot) {
        qCWarning(communicationService) << "无效的接收者或槽函数";
        return false;
    }
    
    QMutexLocker locker(&m_connectionsMutex);
    
    // 优先查找 UDP 连接（因为直接连接主要用于 UDP）
    if (m_udpConnections.contains(connectionId)) {
        auto connection = m_udpConnections[connectionId];
        
        // 使用旧式信号槽语法（SIGNAL/SLOT 宏）以兼容字符串槽
        QObject::connect(connection.get(), SIGNAL(messageReceived(const RCS::CommunicationMessage&)),
                        receiver, slot, Qt::QueuedConnection);
        
        qCInfo(communicationService) << "UDP直接连接已建立:" << connectionId
                                     << "→" << receiver->metaObject()->className();
        return true;
    }
    
    // 也支持串口连接的直接连接
    if (m_connections.contains(connectionId)) {
        auto connection = m_connections[connectionId];
        
        QObject::connect(connection.get(), SIGNAL(messageReceived(const RCS::CommunicationMessage&)),
                        receiver, slot, Qt::QueuedConnection);
        
        qCInfo(communicationService) << "串口直接连接已建立:" << connectionId
                                     << "→" << receiver->metaObject()->className();
        return true;
    }
    
    qCWarning(communicationService) << "连接不存在，无法建立直接连接:" << connectionId;
    return false;
}

} // namespace RCS
