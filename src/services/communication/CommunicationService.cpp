#include "CommunicationService.h"
#include <QDebug>
#include "../../events/ConfigEvents.h"
#include "../../application/config/ConfigurationManager.h"
#include <QUuid>
#include <QJsonArray>

Q_LOGGING_CATEGORY(communicationService, "RCS.CommunicationService")

namespace RCS {

CommunicationService::CommunicationService(QObject* parent)
    : BaseService("CommunicationService", parent)
{
    qCDebug(communicationService) << "创建通信服务";
}

CommunicationService::~CommunicationService()
{
    // BaseService 析构函数会自动调用 shutdown()
    qCDebug(communicationService) << "销毁通信服务";
}

// 实现 BaseService 的虚函数
bool CommunicationService::doInitialize()
{
    qCDebug(communicationService) << "初始化通信服务";
    
    // 1. 加载初始配置
    if (!loadConfigFromManager()) {
        logWarning("加载通信配置失败，使用默认配置");
        // 使用默认配置继续初始化
        applyConfiguration(CommunicationConfig());
    }
    
    // 2. 订阅配置更新事件（实现热更新）
    subscribeToConfigEvents();
    
    // 3. 从配置创建连接对象（但不建立连接）
    if (!configManager()) {
        logError("ConfigurationManager 未注入，无法创建连接");
        return false;
    }
    
    QJsonObject deviceConfig = configManager()->getDeviceConfig();
    if (deviceConfig.isEmpty()) {
        logWarning("设备配置为空，跳过连接创建");
        return true;
    }
    
    // 创建串口连接对象
    QJsonObject serialConfig = deviceConfig["serialport"].toObject();
    if (!serialConfig.isEmpty()) {
        QString portName = serialConfig["portname"].toString();
        if (!portName.isEmpty()) {
            ConnectionConfig config;
            config.connectionId = "SERIAL_MAIN";
            config.type = CommunicationType::SerialPort;
            config.name = "主串口";
            config.parameters["portName"] = portName;
            config.parameters["baudRate"] = serialConfig["baudrate"].toInt(115200);
            config.parameters["dataBits"] = serialConfig["databit"].toInt(8);
            config.parameters["stopBits"] = serialConfig["stopbit"].toInt(1);
            // 启用自动重连，支持热插拔
            config.autoReconnect = true;
            config.reconnectInterval = 3000;  // 3秒重连间隔
            config.maxReconnectAttempts = 20; // 最多重试10次
            
            if (createConnectionObject(config)) {
                logInfo(QString("串口连接对象已创建: %1 (%2)").arg(config.connectionId).arg(portName));
            } else {
                logWarning(QString("串口连接对象创建失败: %1").arg(portName));
            }
        }
    }
    
    // 创建相机UDP连接对象
    QJsonArray cameras = deviceConfig["cameras"].toArray();
    for (const QJsonValue& camValue : cameras) {
        QJsonObject camConfig = camValue.toObject();
        QString camId = camConfig["id"].toString();
        QString ip = camConfig["ip"].toString();
        int port = camConfig["port"].toInt();
        
        if (!camId.isEmpty() && !ip.isEmpty() && port > 0) {
            ConnectionConfig config;
            config.connectionId = QString("UDP_%1").arg(camId.toUpper());
            config.type = CommunicationType::UDP;
            config.name = QString("相机%1 UDP").arg(camId);
            config.parameters["remoteAddress"] = ip;
            config.parameters["remotePort"] = port;
            config.parameters["localPort"] = 0;  // 本地端口设为0，让系统自动分配
            
            if (createConnectionObject(config)) {
                logInfo(QString("UDP连接对象已创建: %1 (%2:%3)").arg(config.connectionId).arg(ip).arg(port));
            } else {
                logWarning(QString("UDP连接对象创建失败: %1 (%2:%3)").arg(camId).arg(ip).arg(port));
            }
        }
    }
    
    logInfo("通信服务初始化完成，所有连接对象已创建");
    return true;
}

bool CommunicationService::doStart()
{
    qCDebug(communicationService) << "启动通信服务";
    
    // 获取所有连接ID
    QStringList connectionIds;
    {
        QMutexLocker locker(&m_connectionsMutex);
        connectionIds = m_connections.keys() + m_udpConnections.keys();
    }
    
    // 建立所有连接
    int successCount = 0;
    for (const QString& connId : connectionIds) {
        if (connectConnection(connId)) {
            successCount++;
        }
    }
    
    logInfo(QString("通信服务已启动: %1/%2 个连接建立成功").arg(successCount).arg(connectionIds.size()));
    return successCount > 0 || connectionIds.isEmpty();  // 至少有一个成功或没有连接时返回true
}

void CommunicationService::doStop()
{
    qCDebug(communicationService) << "停止通信服务";
    
    // 停止所有连接（但不删除连接对象）
    QList<std::shared_ptr<SerialConnectionInstance>> serialConnections;
    QList<std::shared_ptr<UdpConnectionInstance>> udpConnections;
    
    {
        QMutexLocker locker(&m_connectionsMutex);
        
        // 复制连接列表
        for (auto& conn : m_connections) {
            serialConnections.append(conn);
        }
        for (auto& udp : m_udpConnections) {
            udpConnections.append(udp);
        }
    }
    
    // 在锁外断开所有连接
    for (auto& conn : serialConnections) {
        if (conn) {
            conn->disconnect();
            logInfo(QString("串口连接已断开: %1").arg(conn->getConnectionId()));
        }
    }
    
    for (auto& udp : udpConnections) {
        if (udp) {
            udp->disconnect();
            logInfo(QString("UDP连接已断开: %1").arg(udp->getConnectionId()));
        }
    }
    
    logInfo("通信服务已停止，所有连接已断开");
}

void CommunicationService::doShutdown()
{
    qCDebug(communicationService) << "关闭通信服务";
    
    // 删除所有连接对象和清理资源
    {
        QMutexLocker locker(&m_connectionsMutex);
        
        // 清空连接容器（智能指针会自动释放）
        m_connections.clear();
        m_udpConnections.clear();
        
        // 清空回调列表
        m_messageCallbacks.clear();
    }
    
    {
        QMutexLocker locker(&m_deviceDataCallbacksMutex);
        m_motorDataCallbacks.clear();
        m_cylinderDataCallbacks.clear();
    }
    
    logInfo("通信服务已完全关闭，所有连接对象已删除");
}

bool CommunicationService::createConnectionObject(const ConnectionConfig& config)
{
    qCDebug(communicationService) << "创建连接对象:" << config.connectionId << "类型:" << static_cast<int>(config.type);
    
    // 验证配置
    if (!validateConnectionConfig(config)) {
        qCWarning(communicationService) << "连接配置无效:" << config.connectionId;
        return false;
    }
    
    QMutexLocker locker(&m_connectionsMutex);
    
    // 检查连接ID是否已存在
    if (m_connections.contains(config.connectionId) || m_udpConnections.contains(config.connectionId)) {
        qCWarning(communicationService) << "连接ID已存在:" << config.connectionId;
        return false;
    }
    
    // 根据类型创建连接实例
    switch (config.type) {
    case CommunicationType::SerialPort: {
        auto connection = createSerialConnection(config);
        if (!connection) {
            qCWarning(communicationService) << "创建串口连接对象失败:" << config.connectionId;
            return false;
        }
        setupConnectionSignals(connection);
        m_connections[config.connectionId] = connection;
        break;
    }
    case CommunicationType::UDP: {
        auto udpConnection = std::make_shared<UdpConnectionInstance>(config, this);
        if (!udpConnection) {
            qCWarning(communicationService) << "创建UDP连接对象失败:" << config.connectionId;
            return false;
        }
        connect(udpConnection.get(), &UdpConnectionInstance::stateChanged, this, &CommunicationService::onConnectionStateChanged);
        connect(udpConnection.get(), &UdpConnectionInstance::messageReceived, this, &CommunicationService::onConnectionMessageReceived);
        connect(udpConnection.get(), &UdpConnectionInstance::messageSent, this, &CommunicationService::onConnectionMessageSent);
        connect(udpConnection.get(), &UdpConnectionInstance::errorOccurred, this, &CommunicationService::onConnectionError);
        m_udpConnections[config.connectionId] = udpConnection;
        break;
    }
    default:
        qCWarning(communicationService) << "不支持的通信类型:" << static_cast<int>(config.type);
        return false;
    }
    
    qCDebug(communicationService) << "连接对象创建成功:" << config.connectionId;
    return true;
}

bool CommunicationService::connectConnection(const QString& connectionId)
{
    qCDebug(communicationService) << "建立连接:" << connectionId;
    
    std::shared_ptr<SerialConnectionInstance> connection;
    std::shared_ptr<UdpConnectionInstance> udpConnection;
    
    {
        QMutexLocker locker(&m_connectionsMutex);
        
        // 获取连接对象
        if (m_connections.contains(connectionId)) {
            connection = m_connections[connectionId];
        } else if (m_udpConnections.contains(connectionId)) {
            udpConnection = m_udpConnections[connectionId];
        } else {
            qCWarning(communicationService) << "连接对象不存在:" << connectionId;
            return false;
        }
    }
    
    // 在锁外建立连接
    bool ok = false;
    if (connection) {
        ok = connection->connect();
        if (ok) {
            logInfo(QString("串口连接已建立: %1").arg(connectionId));
        } else {
            logWarning(QString("串口连接建立失败: %1").arg(connectionId));
        }
    } else if (udpConnection) {
        ok = udpConnection->connect();
        if (ok) {
            logInfo(QString("UDP连接已建立: %1").arg(connectionId));
        } else {
            logWarning(QString("UDP连接建立失败: %1").arg(connectionId));
        }
    }
    
    return ok;
}

QString CommunicationService::createConnection(const ConnectionConfig& config)
{
    qCDebug(communicationService) << "创建并建立连接:" << config.connectionId << "类型:" << static_cast<int>(config.type);
    
    // 先创建连接对象
    if (!createConnectionObject(config)) {
        qCWarning(communicationService) << "创建连接对象失败:" << config.connectionId;
        return QString();
    }
    
    // 然后建立连接
    if (!connectConnection(config.connectionId)) {
        qCWarning(communicationService) << "建立连接失败:" << config.connectionId;
        // 连接失败，但仍然返回连接ID，让上层处理错误状态
    }
    
    return config.connectionId;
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
    
    qCDebug(communicationService) << "连接关闭成功:" << connectionId;
    return true;
}

bool CommunicationService::hasConnection(const QString& connectionId) const
{
    QMutexLocker locker(&m_connectionsMutex);
    return m_connections.contains(connectionId) || m_udpConnections.contains(connectionId);
}

bool CommunicationService::sendMessage(const QString& connectionId, const CommunicationMessage& message)
{
    // 检查服务是否已启动
    if (!isRunning()) {
        logWarning(QString("通信服务未启动，无法发送消息到连接: %1").arg(connectionId));
        return false;
    }
    
    QMutexLocker locker(&m_connectionsMutex);
    
    auto it = m_connections.find(connectionId);
    if (it != m_connections.end()) {
        auto connection = it.value();
        locker.unlock();
        bool success = connection->sendMessage(message);
        if (success) {
            logDebug(QString("发送消息: %1, 大小: %2字节").arg(message.messageId).arg(message.payload.size()));
        } else {
            logWarning(QString("发送消息失败: %1").arg(message.messageId));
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

int CommunicationService::sendBatchMessages(const QString& connectionId, const QList<CommunicationMessage>& messages)
{
    int successCount = 0;
    for (const auto& message : messages) {
        if (sendMessage(connectionId, message)) {
            successCount++;
        }
    }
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
       
    // 在锁释放后发射信号，避免死锁
    emit connectionStateChanged(connectionId, newState);
    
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
            isUdp = true; 
        } else {
            return;
        }
    }
    
    // 调用注册的原始数据回调
    {
        QMutexLocker locker(&m_connectionsMutex);
        QList<CallbackInfo> matchedCallbacks;
        
        // 查找匹配此连接的回调
        for (const auto& info : m_messageCallbacks) {
            if (info.connectionId == connectionId && !info.receiver.isNull()) {
                matchedCallbacks.append(info);
            }
        }
        
        locker.unlock();
        
        // 在锁外调用回调
        for (const auto& info : matchedCallbacks) {
            if (info.callback) {
                info.callback(message);
            }
        }
    }
    
    // 在锁释放后发射信号，避免死锁
    emit messageReceived(connectionId, message);
    
    // UDP数据通过回调机制处理
    if (isUdp) {
        // 调用相机数据回调（UDP数据）
        QList<std::function<void(const QString&, const QByteArray&)>> cameraCallbacks;
        {
            QMutexLocker locker(&m_deviceDataCallbacksMutex);
            for (const auto& info : m_cameraDataCallbacks) {
                // 未指定connectionId表示全量订阅；否则仅匹配该连接
                if (info.connectionId.isEmpty() || info.connectionId == connectionId) {
                    cameraCallbacks.append(info.callback);
                }
            }
        }
        
        // 在锁外调用回调
        for (const auto& callback : cameraCallbacks) {
            callback(connectionId, message.payload);
        }
    }
    // 串口数据通过 onMotorDataUnitsDecoded/onCylinderDataUnitsDecoded 回调处理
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
    
    // 连接设备数据信号 - 接收下位机发送的电机/油缸实时数据
    // 数据流: 串口接收 → MessageProtocol解析 → SerialConnectionInstance转发 → 这里
    connect(connection.get(), &SerialConnectionInstance::motorDataUnitsDecoded,
            this, &CommunicationService::onMotorDataUnitsDecoded,
            Qt::QueuedConnection);
    connect(connection.get(), &SerialConnectionInstance::cylinderDataUnitsDecoded,
            this, &CommunicationService::onCylinderDataUnitsDecoded,
            Qt::QueuedConnection);
    
    // 连接轨迹反馈信号
    connect(connection.get(), &SerialConnectionInstance::trajectoryFeedbackReceived,
            this, &CommunicationService::onTrajectoryFeedbackReceived,
            Qt::QueuedConnection);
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

// ========== 配置管理实现 ==========

bool CommunicationService::loadConfigFromManager()
{
    if (!configManager()) {
        qCWarning(communicationService) << "ConfigurationManager 未注入";
        return false;
    }
    
    qCDebug(communicationService) << "从 ConfigurationManager 加载通信配置";
    
    QJsonObject deviceConfig = configManager()->getDeviceConfig();
    if (deviceConfig.isEmpty()) {
        qCWarning(communicationService) << "设备配置为空";
        return false;
    }
    
    // 解析配置
    CommunicationConfig config = parseConfigFromJson(deviceConfig);
    
    // 应用配置
    return applyConfiguration(config);
}

bool CommunicationService::reloadCommunicationConfigs()
{
    qCDebug(communicationService) << "重新加载通信配置";
    
    if (!loadConfigFromManager()) {
        logError("重新加载通信配置失败");
        return false;
    }
    
    logInfo("通信配置重新加载成功");
    return true;
}

CommunicationConfig CommunicationService::getCurrentConfig() const
{
    QMutexLocker locker(&m_configMutex);
    return m_currentConfig;
}

CommunicationConfig CommunicationService::parseConfigFromJson(const QJsonObject& json) const
{
    CommunicationConfig config;
    
    // 解析通信层通用配置（如果存在 communication 节点）
    QJsonObject commConfig = json["communication"].toObject();
    if (!commConfig.isEmpty()) {
        config.timeout = commConfig["timeout"].toInt(5000);
        config.maxRetry = commConfig["maxRetry"].toInt(3);
        config.retryInterval = commConfig["retryInterval"].toInt(1000);
        config.maxBandwidth = commConfig["maxBandwidth"].toInt(1048576);
        
        qCDebug(communicationService) << "通信层配置:"
                                      << "timeout=" << config.timeout
                                      << "maxRetry=" << config.maxRetry
                                      << "retryInterval=" << config.retryInterval
                                      << "maxBandwidth=" << config.maxBandwidth;
    } else {
        qCDebug(communicationService) << "未找到 communication 配置节点，使用默认值";
    }
    
    // 从 serialport 节点读取串口全局配置
    QJsonObject serialConfig = json["serialport"].toObject();
    if (!serialConfig.isEmpty()) {
        config.serialBaudRate = serialConfig["baudrate"].toInt(115200);
        config.serialDataBits = serialConfig["databit"].toInt(8);
        config.serialStopBits = serialConfig["stopbit"].toInt(1);
        
        qCDebug(communicationService) << "串口全局配置:"
                                      << "baudrate=" << config.serialBaudRate
                                      << "databit=" << config.serialDataBits
                                      << "stopbit=" << config.serialStopBits;
    }
    
    // UDP 配置在每个相机中，这里只设置默认值
    // 实际的 UDP 连接参数从 cameras 数组中的每个相机配置读取
    qCDebug(communicationService) << "UDP配置在各相机中独立配置";
    
    return config;
}

bool CommunicationService::applyConfiguration(const CommunicationConfig& config)
{
    QMutexLocker locker(&m_configMutex);
    
    qCDebug(communicationService) << "应用通信配置";
    
    // 保存配置
    m_currentConfig = config;
    
    // TODO: 将配置应用到现有连接
    // 例如：更新超时时间、重试次数等
    // 注意：某些配置可能需要重新创建连接才能生效
    
    logDebug(QString("配置已应用: timeout=%1ms, maxRetry=%2, retryInterval=%3ms")
             .arg(config.timeout)
             .arg(config.maxRetry)
             .arg(config.retryInterval));
    
    return true;
}

void CommunicationService::subscribeToConfigEvents()
{
    if (!eventBus()) {
        qCWarning(communicationService) << "EventBus 未注入，无法订阅配置事件";
        return;
    }
    
    // 订阅串口配置重载事件（类型化事件）
    eventBus()->subscribe("config.reloaded.serialport", [this](std::shared_ptr<IEvent> event) {
        qCDebug(communicationService) << "收到 config.reloaded.serialport 事件，存储新配置用于下次连接";
        if (reloadCommunicationConfigs()) {
            logInfo("串口配置已更新，将在下次连接时生效");
            emit configurationUpdated();
        } else {
            logWarning("串口配置更新失败");
        }
    });
    
    // 同时订阅通用配置重载事件（向后兼容）
    eventBus()->subscribe("CONFIG_RELOADED", [this](std::shared_ptr<IEvent> event) {
        auto configEvent = std::dynamic_pointer_cast<ConfigReloadedEvent>(event);
        if (configEvent && configEvent->success()) {
            qCDebug(communicationService) << "收到 CONFIG_RELOADED 事件，重新加载配置";
            if (reloadCommunicationConfigs()) {
                logInfo("通信配置已自动更新");
                emit configurationUpdated();
            } else {
                logWarning("通信配置自动更新失败");
            }
        }
    });
    
    qCDebug(communicationService) << "已订阅配置重载事件: config.reloaded.serialport, CONFIG_RELOADED";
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

// ========== 消息回调管理实现 ==========

QString CommunicationService::registerMessageCallback(
    const QString& connectionId,
    QObject* receiver,
    std::function<void(const CommunicationMessage&)> callback)
{
    if (!callback || !receiver) {
        qCWarning(communicationService) << "无效的回调或接收者";
        return QString();
    }
    
    QMutexLocker locker(&m_connectionsMutex);
    
    QString callbackId = QUuid::createUuid().toString();
    CallbackInfo info;
    info.connectionId = connectionId;
    info.receiver = receiver;
    info.callback = callback;
    
    m_messageCallbacks[callbackId] = info;
    
    qCDebug(communicationService) << "注册消息回调:" << callbackId << "连接:" << connectionId;
    return callbackId;
}

void CommunicationService::unregisterMessageCallback(const QString& callbackId)
{
    QMutexLocker locker(&m_connectionsMutex);
    
    if (m_messageCallbacks.remove(callbackId) > 0) {
        qCDebug(communicationService) << "取消消息回调:" << callbackId;
    } else {
        qCWarning(communicationService) << "回调ID不存在:" << callbackId;
    }
}

// ========== 设备数据回调接口实现（新增）==========

QString CommunicationService::registerMotorDataCallback(
    std::function<void(const QString&, const QList<ProtocolDataUnit>&)> callback)
{
    if (!callback) {
        qCWarning(communicationService) << "无效的电机数据回调";
        return QString();
    }
    
    QMutexLocker locker(&m_deviceDataCallbacksMutex);
    
    QString callbackId = QUuid::createUuid().toString();
    DeviceDataCallbackInfo info;
    info.callback = callback;
    
    m_motorDataCallbacks[callbackId] = info;
    
    qCDebug(communicationService) << "注册电机数据回调:" << callbackId;
    return callbackId;
}

QString CommunicationService::registerCylinderDataCallback(
    std::function<void(const QString&, const QList<ProtocolDataUnit>&)> callback)
{
    if (!callback) {
        qCWarning(communicationService) << "无效的油缸数据回调";
        return QString();
    }
    
    QMutexLocker locker(&m_deviceDataCallbacksMutex);
    
    QString callbackId = QUuid::createUuid().toString();
    DeviceDataCallbackInfo info;
    info.callback = callback;
    
    m_cylinderDataCallbacks[callbackId] = info;
    
    qCDebug(communicationService) << "注册油缸数据回调:" << callbackId;
    return callbackId;
}

QString CommunicationService::registerCameraDataCallback(
    std::function<void(const QString&, const QByteArray&)> callback,
    const QString& connectionId)
{
    if (!callback) {
        qCWarning(communicationService) << "无效的相机数据回调";
        return QString();
    }
    
    QMutexLocker locker(&m_deviceDataCallbacksMutex);
    
    QString callbackId = QUuid::createUuid().toString();
    CameraDataCallbackInfo info;
    info.connectionId = connectionId;
    info.callback = callback;
    
    m_cameraDataCallbacks[callbackId] = info;
    
    qCDebug(communicationService) << "注册相机数据回调:" << callbackId;
    return callbackId;
}

void CommunicationService::unregisterDeviceDataCallback(const QString& callbackId)
{
    QMutexLocker locker(&m_deviceDataCallbacksMutex);
    
    if (m_motorDataCallbacks.remove(callbackId) > 0) {
        qCDebug(communicationService) << "取消电机数据回调:" << callbackId;
        return;
    }
    
    if (m_cylinderDataCallbacks.remove(callbackId) > 0) {
        qCDebug(communicationService) << "取消油缸数据回调:" << callbackId;
        return;
    }
    
    if (m_cameraDataCallbacks.remove(callbackId) > 0) {
        qCDebug(communicationService) << "取消相机数据回调:" << callbackId;
        return;
    }
    
    qCWarning(communicationService) << "回调ID不存在:" << callbackId;
}

void CommunicationService::onMotorDataUnitsDecoded(
    const QString& connectionId,
    const QList<ProtocolDataUnit>& units)
{
    // 复制回调列表（避免在回调中修改列表导致死锁）
    QList<std::function<void(const QString&, const QList<ProtocolDataUnit>&)>> callbacks;
    {
        QMutexLocker locker(&m_deviceDataCallbacksMutex);
        for (const auto& info : m_motorDataCallbacks) {
            callbacks.append(info.callback);
        }
    }
    
    // 调用所有回调
    for (const auto& callback : callbacks) {
        callback(connectionId, units);
    }
}

void CommunicationService::onCylinderDataUnitsDecoded(
    const QString& connectionId,
    const QList<ProtocolDataUnit>& units)
{
    // 复制回调列表（避免在回调中修改列表导致死锁）
    QList<std::function<void(const QString&, const QList<ProtocolDataUnit>&)>> callbacks;
    {
        QMutexLocker locker(&m_deviceDataCallbacksMutex);
        for (const auto& info : m_cylinderDataCallbacks) {
            callbacks.append(info.callback);
        }
    }
    
    // 调用所有回调
    for (const auto& callback : callbacks) {
        callback(connectionId, units);
    }
}

void CommunicationService::onTrajectoryFeedbackReceived(quint8 status)
{
    qCInfo(communicationService) << "收到轨迹执行反馈, status:" << Qt::hex << status;
    
    // 转发信号到订阅者（AutoModeViewModel）
    emit trajectoryFeedbackReceived(status);
}

} // namespace RCS
