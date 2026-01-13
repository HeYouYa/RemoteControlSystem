#include "UdpConnectionsViewModel.h"
#include "../../services/communication/CommunicationService.h"
#include <QJsonObject>
#include <QHostAddress>

Q_LOGGING_CATEGORY(udpConnectionsViewModel, "RCS.UdpConnectionsViewModel")

namespace RCS {

// ========== 构造函数和析构函数 ==========

UdpConnectionsViewModel::UdpConnectionsViewModel(int maxConnections, QObject* parent)
    : BaseMultiDeviceViewModel(maxConnections, parent)
    , m_communicationService(nullptr)
{
    qCDebug(udpConnectionsViewModel) << "创建 UdpConnectionsViewModel, maxConnections:" << maxConnections;
    
    // 初始化连接ID列表
    m_connectionIds.reserve(maxConnections);
    for (int i = 0; i < maxConnections; ++i) {
        m_connectionIds.append(QString());
    }
    
    // 连接基类信号到兼容信号
    connect(this, &BaseMultiDeviceViewModel::deviceStatesChanged,
            this, &UdpConnectionsViewModel::udpConnectionStatesChanged);
    connect(this, &BaseMultiDeviceViewModel::deviceStateChanged,
            this, &UdpConnectionsViewModel::udpConnectionStateChanged);
}

UdpConnectionsViewModel::~UdpConnectionsViewModel()
{
    qCDebug(udpConnectionsViewModel) << "销毁 UdpConnectionsViewModel";
    cleanup();
}

// ========== 依赖注入 ==========

void UdpConnectionsViewModel::setCommunicationService(CommunicationService* service)
{
    if (m_communicationService == service) {
        return;
    }
    
    // 断开旧服务的信号连接
    if (m_communicationService) {
        disconnect(m_communicationService, nullptr, this, nullptr);
    }
    
    m_communicationService = service;
    
    // 连接新服务的信号
    if (m_communicationService) {
        connect(m_communicationService, &CommunicationService::connectionStateChanged,
                this, [this](const QString& connectionId, ConnectionState state) {
                    onConnectionStateChanged(connectionId, static_cast<int>(state));
                });
        connect(m_communicationService, &CommunicationService::connectionError,
                this, &UdpConnectionsViewModel::onConnectionError);
        connect(m_communicationService, &CommunicationService::messageReceived,
                this, [this](const QString& connectionId, const CommunicationMessage& message) {
                    onMessageReceived(connectionId, message.payload);
                });
    }
    
    qCDebug(udpConnectionsViewModel) << "CommunicationService 已注入";
}

// ========== 重写基类方法 ==========

void UdpConnectionsViewModel::initialize()
{
    if (!m_communicationService) {
        qCWarning(udpConnectionsViewModel) << "CommunicationService 未注入，无法初始化";
        emitFailure("CommunicationService 未注入");
        return;
    }
    
    // 调用基类初始化
    BaseMultiDeviceViewModel::initialize();
    
    qCDebug(udpConnectionsViewModel) << "UdpConnectionsViewModel 初始化完成";
}

void UdpConnectionsViewModel::cleanup()
{
    // 断开所有连接
    disconnectAll();
    
    // 清理连接ID
    for (int i = 0; i < m_connectionIds.size(); ++i) {
        m_connectionIds[i].clear();
    }
    
    if (m_communicationService) {
        disconnect(m_communicationService, nullptr, this, nullptr);
    }
    
    BaseMultiDeviceViewModel::cleanup();
    qCDebug(udpConnectionsViewModel) << "UdpConnectionsViewModel 已清理";
}

void UdpConnectionsViewModel::refreshDevices()
{
    // UDP 没有端口扫描，只刷新状态
    for (int i = 0; i < m_connectionIds.size(); ++i) {
        if (!m_connectionIds[i].isEmpty()) {
            updateConnectionState(i);
        }
    }
    setStatusMessage("UDP 连接状态已刷新");
}


// ========== Protected ==========

QVariantMap UdpConnectionsViewModel::createDefaultDeviceState(int deviceId) const
{
    QVariantMap state;
    state[QStringLiteral("deviceId")] = deviceId;
    state[QStringLiteral("connectionId")] = QString();
    state[QStringLiteral("isConnected")] = false;
    state[QStringLiteral("name")] = QString("UDP%1").arg(deviceId);
    
    // UDP 配置
    state[QStringLiteral("localAddress")] = QStringLiteral("0.0.0.0");
    state[QStringLiteral("localPort")] = 0;
    state[QStringLiteral("remoteAddress")] = QString();
    state[QStringLiteral("remotePort")] = 0;
    
    // 统计信息
    state[QStringLiteral("bytesSent")] = static_cast<qint64>(0);
    state[QStringLiteral("bytesReceived")] = static_cast<qint64>(0);
    state[QStringLiteral("datagramsSent")] = 0;
    state[QStringLiteral("datagramsReceived")] = 0;
    state[QStringLiteral("errorCount")] = 0;
    state[QStringLiteral("lastError")] = QString();
    
    return state;
}


// ========== 连接管理 ==========

int UdpConnectionsViewModel::addConnection(const QVariantMap& config)
{
    if (!m_communicationService) {
        emitFailure("通信服务未设置");
        return -1;
    }
    
    // 查找空闲槽位
    int freeIndex = -1;
    for (int i = 0; i < m_connectionIds.size(); ++i) {
        if (m_connectionIds[i].isEmpty()) {
            freeIndex = i;
            break;
        }
    }
    
    if (freeIndex < 0) {
        emitFailure("连接数已满");
        return -1;
    }
    
    // 验证配置
    QString localAddress = config.value(QStringLiteral("localAddress"), QStringLiteral("0.0.0.0")).toString();
    int localPort = config.value(QStringLiteral("localPort"), 0).toInt();
    QString remoteAddress = config.value(QStringLiteral("remoteAddress")).toString();
    int remotePort = config.value(QStringLiteral("remotePort"), 0).toInt();
    
    if (!isValidPort(localPort)) {
        emitFailure(QString("无效的本地端口: %1").arg(localPort));
        return -1;
    }
    
    if (!isValidAddress(localAddress)) {
        emitFailure(QString("无效的本地地址: %1").arg(localAddress));
        return -1;
    }
    
    if (!remoteAddress.isEmpty() && !isValidAddress(remoteAddress)) {
        emitFailure(QString("无效的远程地址: %1").arg(remoteAddress));
        return -1;
    }
    
    if (remotePort != 0 && !isValidPort(remotePort)) {
        emitFailure(QString("无效的远程端口: %1").arg(remotePort));
        return -1;
    }
    
    // 创建连接配置
    ConnectionConfig connConfig;
    connConfig.connectionId = QString("UDP_TEST_%1").arg(freeIndex);  // 必须设置连接ID
    connConfig.type = CommunicationType::UDP;
    connConfig.name = QString("UDP_%1").arg(freeIndex);
    connConfig.parameters[QStringLiteral("localAddress")] = localAddress;
    connConfig.parameters[QStringLiteral("localPort")] = localPort;
    connConfig.parameters[QStringLiteral("remoteAddress")] = remoteAddress;
    connConfig.parameters[QStringLiteral("remotePort")] = remotePort;
    
    // 创建连接
    QString connectionId = m_communicationService->createConnection(connConfig);
    if (connectionId.isEmpty()) {
        emitFailure("创建连接失败");
        return -1;
    }
    
    // 保存连接ID
    m_connectionIds[freeIndex] = connectionId;
    
    // 更新设备状态
    QVariantMap state = m_deviceStates[freeIndex].toMap();
    state[QStringLiteral("connectionId")] = connectionId;
    state[QStringLiteral("localAddress")] = localAddress;
    state[QStringLiteral("localPort")] = localPort;
    state[QStringLiteral("remoteAddress")] = remoteAddress;
    state[QStringLiteral("remotePort")] = remotePort;
    state[QStringLiteral("name")] = QString("UDP - %1:%2").arg(localAddress).arg(localPort);
    
    updateDeviceState(freeIndex, state);
    
    qCDebug(udpConnectionsViewModel) << "添加连接:" << freeIndex << connectionId 
                                      << localAddress << ":" << localPort;
    return freeIndex;
}

bool UdpConnectionsViewModel::removeConnection(int index)
{
    if (!isValidIndex(index)) {
        return false;
    }
    
    QString connectionId = m_connectionIds[index];
    if (connectionId.isEmpty()) {
        return true;  // 已经是空的
    }
    
    // 先断开连接
    if (m_communicationService) {
        m_communicationService->closeConnection(connectionId);
    }
    
    // 清除连接ID
    m_connectionIds[index].clear();
    
    // 重置设备状态
    QVariantMap state = createDefaultDeviceState(index);
    updateDeviceState(index, state);
    
    updateConnectedCount();
    
    qCDebug(udpConnectionsViewModel) << "移除连接:" << index;
    return true;
}

bool UdpConnectionsViewModel::setConnectionConfig(int index, const QVariantMap& config)
{
    if (!isValidIndex(index)) {
        return false;
    }
    
    // 验证参数
    if (config.contains(QStringLiteral("localPort"))) {
        int localPort = config.value(QStringLiteral("localPort")).toInt();
        if (!isValidPort(localPort)) {
            emitFailure(QString("无效的本地端口: %1").arg(localPort));
            return false;
        }
    }
    
    if (config.contains(QStringLiteral("remotePort"))) {
        int remotePort = config.value(QStringLiteral("remotePort")).toInt();
        if (remotePort != 0 && !isValidPort(remotePort)) {
            emitFailure(QString("无效的远程端口: %1").arg(remotePort));
            return false;
        }
    }
    
    if (config.contains(QStringLiteral("localAddress"))) {
        QString localAddress = config.value(QStringLiteral("localAddress")).toString();
        if (!isValidAddress(localAddress)) {
            emitFailure(QString("无效的本地地址: %1").arg(localAddress));
            return false;
        }
    }
    
    if (config.contains(QStringLiteral("remoteAddress"))) {
        QString remoteAddress = config.value(QStringLiteral("remoteAddress")).toString();
        if (!remoteAddress.isEmpty() && !isValidAddress(remoteAddress)) {
            emitFailure(QString("无效的远程地址: %1").arg(remoteAddress));
            return false;
        }
    }
    
    // 更新状态
    QVariantMap state = m_deviceStates[index].toMap();
    
    for (auto it = config.constBegin(); it != config.constEnd(); ++it) {
        state[it.key()] = it.value();
    }
    
    // 更新名称
    QString localAddress = state.value(QStringLiteral("localAddress")).toString();
    int localPort = state.value(QStringLiteral("localPort")).toInt();
    state[QStringLiteral("name")] = QString("UDP - %1:%2").arg(localAddress).arg(localPort);
    
    updateDeviceState(index, state);
    
    qCDebug(udpConnectionsViewModel) << "更新配置:" << index;
    return true;
}

QVariantMap UdpConnectionsViewModel::getConnectionConfig(int index) const
{
    if (!isValidIndex(index)) {
        return QVariantMap();
    }
    
    QVariantMap state = m_deviceStates[index].toMap();
    QVariantMap config;
    
    config[QStringLiteral("localAddress")] = state.value(QStringLiteral("localAddress"));
    config[QStringLiteral("localPort")] = state.value(QStringLiteral("localPort"));
    config[QStringLiteral("remoteAddress")] = state.value(QStringLiteral("remoteAddress"));
    config[QStringLiteral("remotePort")] = state.value(QStringLiteral("remotePort"));
    
    return config;
}


// ========== 连接控制 ==========

void UdpConnectionsViewModel::connectDevice(int index)
{
    if (!m_communicationService) {
        emitFailure("通信服务未设置");
        return;
    }
    
    if (!isValidIndex(index)) {
        emitFailure("无效的索引");
        return;
    }
    
    QVariantMap state = m_deviceStates[index].toMap();
    if (state.value(QStringLiteral("isConnected")).toBool()) {
        return;  // 已连接
    }
    
    QString connectionId = m_connectionIds[index];
    
    // 如果连接不存在，根据当前配置创建连接
    if (connectionId.isEmpty()) {
        QString localAddress = state.value(QStringLiteral("localAddress"), QStringLiteral("0.0.0.0")).toString();
        int localPort = state.value(QStringLiteral("localPort"), 0).toInt();
        QString remoteAddress = state.value(QStringLiteral("remoteAddress")).toString();
        int remotePort = state.value(QStringLiteral("remotePort"), 0).toInt();
        
        // 验证本地端口
        if (localPort <= 0) {
            emitFailure("请先配置有效的本地端口");
            return;
        }
        
        // 创建连接配置
        ConnectionConfig connConfig;
        connConfig.connectionId = QString("UDP_TEST_%1").arg(index);  // 必须设置连接ID
        connConfig.type = CommunicationType::UDP;
        connConfig.name = QString("UDP_%1").arg(index);
        connConfig.parameters[QStringLiteral("localAddress")] = localAddress;
        connConfig.parameters[QStringLiteral("localPort")] = localPort;
        connConfig.parameters[QStringLiteral("remoteAddress")] = remoteAddress;
        connConfig.parameters[QStringLiteral("remotePort")] = remotePort;
        
        // 创建连接 - createConnection 会自动调用 connect 进行绑定
        connectionId = m_communicationService->createConnection(connConfig);
        if (connectionId.isEmpty()) {
            emitFailure("创建连接失败");
            return;
        }
        
        // 保存连接ID
        m_connectionIds[index] = connectionId;
        state[QStringLiteral("connectionId")] = connectionId;
        updateDeviceState(index, state);
        
        qCDebug(udpConnectionsViewModel) << "自动创建连接:" << index << connectionId;
        // createConnection 已经自动绑定，不需要再调用 connectConnection
        qCDebug(udpConnectionsViewModel) << "绑定 UDP 端口:" << index << connectionId;
        return;
    }
    
    // 连接已存在但未绑定，调用 connectConnection
    bool success = m_communicationService->connectConnection(connectionId);
    if (!success) {
        state[QStringLiteral("lastError")] = QStringLiteral("绑定端口失败");
        state[QStringLiteral("errorCount")] = state.value(QStringLiteral("errorCount")).toInt() + 1;
        updateDeviceState(index, state);
        emitFailure(QString("UDP%1绑定端口失败").arg(index));
    }
    
    qCDebug(udpConnectionsViewModel) << "绑定 UDP 端口:" << index << connectionId;
}

void UdpConnectionsViewModel::disconnectDevice(int index)
{
    if (!m_communicationService) {
        emitFailure("通信服务未设置");
        return;
    }
    
    if (!isValidIndex(index)) {
        return;
    }
    
    QString connectionId = m_connectionIds[index];
    if (connectionId.isEmpty()) {
        return;
    }
    
    QVariantMap state = m_deviceStates[index].toMap();
    
    bool success = m_communicationService->closeConnection(connectionId);
    if (success) {
        // 清空连接ID，下次绑定时会重新创建连接
        m_connectionIds[index].clear();
        
        state[QStringLiteral("isConnected")] = false;
        state[QStringLiteral("connectionId")] = QString();
        updateDeviceState(index, state);
        updateConnectedCount();
        emitSuccess(QString("UDP%1已关闭").arg(index));
    } else {
        emitFailure(QString("关闭UDP%1失败").arg(index));
    }
    
    qCDebug(udpConnectionsViewModel) << "关闭 UDP:" << index;
}

void UdpConnectionsViewModel::connectAll()
{
    for (int i = 0; i < m_connectionIds.size(); ++i) {
        if (!m_connectionIds[i].isEmpty()) {
            QVariantMap state = m_deviceStates[i].toMap();
            if (!state.value(QStringLiteral("isConnected")).toBool()) {
                connectDevice(i);
            }
        }
    }
    
    setStatusMessage("正在绑定所有 UDP 端口...");
}

void UdpConnectionsViewModel::disconnectAll()
{
    for (int i = 0; i < m_connectionIds.size(); ++i) {
        if (!m_connectionIds[i].isEmpty()) {
            QVariantMap state = m_deviceStates[i].toMap();
            if (state.value(QStringLiteral("isConnected")).toBool()) {
                disconnectDevice(i);
            }
        }
    }
    
    setStatusMessage("已关闭所有 UDP 连接");
}


// ========== 数据收发 ==========

bool UdpConnectionsViewModel::sendDatagram(int index, const QByteArray& data)
{
    if (!m_communicationService) {
        emitFailure("通信服务未设置");
        emit datagramSent(index, data, false);
        return false;
    }
    
    if (!isValidIndex(index)) {
        emitFailure("无效的索引");
        emit datagramSent(index, data, false);
        return false;
    }
    
    QString connectionId = m_connectionIds[index];
    if (connectionId.isEmpty()) {
        emitFailure("连接未配置");
        emit datagramSent(index, data, false);
        return false;
    }
    
    QVariantMap state = m_deviceStates[index].toMap();
    if (!state.value(QStringLiteral("isConnected")).toBool()) {
        emitFailure("UDP 未绑定");
        emit datagramSent(index, data, false);
        return false;
    }
    
    // 构建消息
    CommunicationMessage message;
    message.messageId = QString("msg_%1").arg(QDateTime::currentMSecsSinceEpoch());
    message.type = MessageType::Data;
    message.payload = data;
    message.timestamp = QDateTime::currentDateTime();
    
    // 发送消息
    bool success = m_communicationService->sendMessage(connectionId, message);
    
    if (success) {
        // 更新发送统计
        qint64 bytesSent = state.value(QStringLiteral("bytesSent")).toLongLong() + data.size();
        int datagramsSent = state.value(QStringLiteral("datagramsSent")).toInt() + 1;
        state[QStringLiteral("bytesSent")] = bytesSent;
        state[QStringLiteral("datagramsSent")] = datagramsSent;
        updateDeviceState(index, state);
    } else {
        int errorCount = state.value(QStringLiteral("errorCount")).toInt() + 1;
        state[QStringLiteral("errorCount")] = errorCount;
        state[QStringLiteral("lastError")] = QStringLiteral("发送数据报失败");
        updateDeviceState(index, state);
    }
    
    emit datagramSent(index, data, success);
    return success;
}

bool UdpConnectionsViewModel::sendDatagram(int index, const QByteArray& data, 
                                            const QString& address, int port)
{
    if (!m_communicationService) {
        emitFailure("通信服务未设置");
        emit datagramSent(index, data, false);
        return false;
    }
    
    if (!isValidIndex(index)) {
        emitFailure("无效的索引");
        emit datagramSent(index, data, false);
        return false;
    }
    
    if (!isValidAddress(address)) {
        emitFailure(QString("无效的目标地址: %1").arg(address));
        emit datagramSent(index, data, false);
        return false;
    }
    
    if (!isValidPort(port)) {
        emitFailure(QString("无效的目标端口: %1").arg(port));
        emit datagramSent(index, data, false);
        return false;
    }
    
    QString connectionId = m_connectionIds[index];
    if (connectionId.isEmpty()) {
        emitFailure("连接未配置");
        emit datagramSent(index, data, false);
        return false;
    }
    
    QVariantMap state = m_deviceStates[index].toMap();
    if (!state.value(QStringLiteral("isConnected")).toBool()) {
        emitFailure("UDP 未绑定");
        emit datagramSent(index, data, false);
        return false;
    }
    
    // 构建消息，包含目标地址信息
    CommunicationMessage message;
    message.messageId = QString("msg_%1").arg(QDateTime::currentMSecsSinceEpoch());
    message.type = MessageType::Data;
    message.payload = data;
    message.timestamp = QDateTime::currentDateTime();
    message.headers[QStringLiteral("targetAddress")] = address;
    message.headers[QStringLiteral("targetPort")] = port;
    
    // 发送消息
    bool success = m_communicationService->sendMessage(connectionId, message);
    
    if (success) {
        // 更新发送统计
        qint64 bytesSent = state.value(QStringLiteral("bytesSent")).toLongLong() + data.size();
        int datagramsSent = state.value(QStringLiteral("datagramsSent")).toInt() + 1;
        state[QStringLiteral("bytesSent")] = bytesSent;
        state[QStringLiteral("datagramsSent")] = datagramsSent;
        updateDeviceState(index, state);
    } else {
        int errorCount = state.value(QStringLiteral("errorCount")).toInt() + 1;
        state[QStringLiteral("errorCount")] = errorCount;
        state[QStringLiteral("lastError")] = QStringLiteral("发送数据报失败");
        updateDeviceState(index, state);
    }
    
    emit datagramSent(index, data, success);
    return success;
}

bool UdpConnectionsViewModel::sendDatagramString(int index, const QString& data, 
                                                  const QString& address, int port)
{
    // 使用 Latin1 编码转换，保留二进制数据（每个字符的低8位）
    QByteArray byteData = data.toLatin1();
    
    qCDebug(udpConnectionsViewModel) << "sendDatagramString: index=" << index 
                                      << "data.length=" << data.length()
                                      << "byteData.size=" << byteData.size()
                                      << "address=" << address << "port=" << port
                                      << "hex=" << byteData.toHex(' ');
    
    return sendDatagram(index, byteData, address, port);
}

// ========== 私有槽函数 ==========

void UdpConnectionsViewModel::onConnectionStateChanged(const QString& connectionId, int state)
{
    int index = findIndexByConnectionId(connectionId);
    if (index < 0) {
        return;
    }
    
    ConnectionState connState = static_cast<ConnectionState>(state);
    bool connected = (connState == ConnectionState::Connected);
    
    QVariantMap deviceState = m_deviceStates[index].toMap();
    deviceState[QStringLiteral("isConnected")] = connected;
    updateDeviceState(index, deviceState);
    
    updateConnectedCount();
    
    if (connected) {
        emitSuccess(QString("UDP%1已绑定").arg(index));
    }
    
    qCDebug(udpConnectionsViewModel) << "连接状态变化:" << index << connected;
}

void UdpConnectionsViewModel::onConnectionError(const QString& connectionId, const QString& error)
{
    int index = findIndexByConnectionId(connectionId);
    if (index < 0) {
        return;
    }
    
    QVariantMap state = m_deviceStates[index].toMap();
    int errorCount = state.value(QStringLiteral("errorCount")).toInt() + 1;
    state[QStringLiteral("errorCount")] = errorCount;
    state[QStringLiteral("lastError")] = error;
    updateDeviceState(index, state);
    
    emitFailure(QString("UDP%1错误: %2").arg(index).arg(error));
    qCWarning(udpConnectionsViewModel) << "连接错误:" << index << error;
}

void UdpConnectionsViewModel::onMessageReceived(const QString& connectionId, const QByteArray& data)
{
    // 只处理 UDP 测试连接的消息
    if (!connectionId.startsWith("UDP_TEST_")) {
        return;
    }
    
    int index = findIndexByConnectionId(connectionId);
    if (index < 0) {
        qCWarning(udpConnectionsViewModel) << "onMessageReceived: 未找到连接ID:" << connectionId;
        return;
    }
    
    qCDebug(udpConnectionsViewModel) << "onMessageReceived: index=" << index 
                                      << "data.size=" << data.size()
                                      << "hex=" << data.toHex(' ');
    
    // 更新接收统计
    QVariantMap state = m_deviceStates[index].toMap();
    qint64 bytesReceived = state.value(QStringLiteral("bytesReceived")).toLongLong() + data.size();
    int datagramsReceived = state.value(QStringLiteral("datagramsReceived")).toInt() + 1;
    state[QStringLiteral("bytesReceived")] = bytesReceived;
    state[QStringLiteral("datagramsReceived")] = datagramsReceived;
    updateDeviceState(index, state);
    
    // 发出数据接收信号（暂时不包含发送方信息，需要从 CommunicationService 扩展）
    emit datagramReceived(index, data, QString(), 0);
}


// ========== 统计管理 ==========

void UdpConnectionsViewModel::resetStatistics(int index)
{
    if (!isValidIndex(index)) {
        return;
    }
    
    QVariantMap state = m_deviceStates[index].toMap();
    state[QStringLiteral("bytesSent")] = static_cast<qint64>(0);
    state[QStringLiteral("bytesReceived")] = static_cast<qint64>(0);
    state[QStringLiteral("datagramsSent")] = 0;
    state[QStringLiteral("datagramsReceived")] = 0;
    state[QStringLiteral("errorCount")] = 0;
    state[QStringLiteral("lastError")] = QString();
    
    updateDeviceState(index, state);
    
    qCDebug(udpConnectionsViewModel) << "重置统计:" << index;
}

void UdpConnectionsViewModel::resetAllStatistics()
{
    for (int i = 0; i < m_deviceStates.size(); ++i) {
        resetStatistics(i);
    }
    
    setStatusMessage("已重置所有统计");
}


// ========== 配置序列化 ==========

QJsonArray UdpConnectionsViewModel::toJson() const
{
    QJsonArray array;
    
    for (int i = 0; i < m_deviceStates.size(); ++i) {
        if (m_connectionIds[i].isEmpty()) {
            continue;  // 跳过未配置的槽位
        }
        
        QVariantMap state = m_deviceStates[i].toMap();
        QJsonObject obj;
        
        obj[QStringLiteral("index")] = i;
        obj[QStringLiteral("connectionId")] = m_connectionIds[i];
        obj[QStringLiteral("type")] = QStringLiteral("udp");
        obj[QStringLiteral("localAddress")] = state.value(QStringLiteral("localAddress")).toString();
        obj[QStringLiteral("localPort")] = state.value(QStringLiteral("localPort")).toInt();
        obj[QStringLiteral("remoteAddress")] = state.value(QStringLiteral("remoteAddress")).toString();
        obj[QStringLiteral("remotePort")] = state.value(QStringLiteral("remotePort")).toInt();
        
        // 统计信息
        QJsonObject stats;
        stats[QStringLiteral("bytesSent")] = state.value(QStringLiteral("bytesSent")).toLongLong();
        stats[QStringLiteral("bytesReceived")] = state.value(QStringLiteral("bytesReceived")).toLongLong();
        stats[QStringLiteral("datagramsSent")] = state.value(QStringLiteral("datagramsSent")).toInt();
        stats[QStringLiteral("datagramsReceived")] = state.value(QStringLiteral("datagramsReceived")).toInt();
        stats[QStringLiteral("errorCount")] = state.value(QStringLiteral("errorCount")).toInt();
        stats[QStringLiteral("lastError")] = state.value(QStringLiteral("lastError")).toString();
        obj[QStringLiteral("statistics")] = stats;
        
        array.append(obj);
    }
    
    return array;
}

bool UdpConnectionsViewModel::fromJson(const QJsonArray& json)
{
    if (json.isEmpty()) {
        return true;  // 空数组是有效的
    }
    
    // 先清除所有现有连接
    for (int i = 0; i < m_connectionIds.size(); ++i) {
        if (!m_connectionIds[i].isEmpty()) {
            removeConnection(i);
        }
    }
    
    // 恢复连接
    for (const QJsonValue& value : json) {
        if (!value.isObject()) {
            continue;
        }
        
        QJsonObject obj = value.toObject();
        
        // 验证类型
        if (obj.value(QStringLiteral("type")).toString() != QStringLiteral("udp")) {
            continue;
        }
        
        // 验证必需字段
        if (!obj.contains(QStringLiteral("localPort"))) {
            qCWarning(udpConnectionsViewModel) << "JSON 缺少必需字段 localPort";
            continue;
        }
        
        // 构建配置
        QVariantMap config;
        config[QStringLiteral("localAddress")] = obj.value(QStringLiteral("localAddress")).toString(QStringLiteral("0.0.0.0"));
        config[QStringLiteral("localPort")] = obj.value(QStringLiteral("localPort")).toInt();
        config[QStringLiteral("remoteAddress")] = obj.value(QStringLiteral("remoteAddress")).toString();
        config[QStringLiteral("remotePort")] = obj.value(QStringLiteral("remotePort")).toInt(0);
        
        // 验证参数
        int localPort = config.value(QStringLiteral("localPort")).toInt();
        if (!isValidPort(localPort)) {
            qCWarning(udpConnectionsViewModel) << "无效的本地端口:" << localPort;
            continue;
        }
        
        // 添加连接
        int index = addConnection(config);
        if (index < 0) {
            qCWarning(udpConnectionsViewModel) << "添加连接失败";
        }
    }
    
    return true;
}

// ========== 辅助方法 ==========

void UdpConnectionsViewModel::updateConnectionState(int index)
{
    if (!isValidIndex(index) || !m_communicationService) {
        return;
    }
    
    QString connectionId = m_connectionIds[index];
    if (connectionId.isEmpty()) {
        return;
    }
    
    ConnectionState state = m_communicationService->getConnectionState(connectionId);
    bool connected = (state == ConnectionState::Connected);
    
    QVariantMap deviceState = m_deviceStates[index].toMap();
    if (deviceState.value(QStringLiteral("isConnected")).toBool() != connected) {
        deviceState[QStringLiteral("isConnected")] = connected;
        updateDeviceState(index, deviceState);
        updateConnectedCount();
    }
}

int UdpConnectionsViewModel::findIndexByConnectionId(const QString& connectionId) const
{
    for (int i = 0; i < m_connectionIds.size(); ++i) {
        if (m_connectionIds[i] == connectionId) {
            return i;
        }
    }
    return -1;
}

bool UdpConnectionsViewModel::isValidIndex(int index) const
{
    return index >= 0 && index < m_deviceStates.size();
}

bool UdpConnectionsViewModel::isValidPort(int port) const
{
    return port >= 0 && port <= 65535;
}

bool UdpConnectionsViewModel::isValidAddress(const QString& address) const
{
    if (address.isEmpty()) {
        return false;
    }
    
    // 允许 "0.0.0.0" 作为任意地址
    if (address == QStringLiteral("0.0.0.0")) {
        return true;
    }
    
    // 使用 QHostAddress 验证地址格式
    QHostAddress hostAddress;
    return hostAddress.setAddress(address);
}

void UdpConnectionsViewModel::updateConnectedCount()
{
    int count = 0;
    for (int i = 0; i < m_deviceStates.size(); ++i) {
        QVariantMap state = m_deviceStates[i].toMap();
        if (state.value(QStringLiteral("isConnected")).toBool()) {
            count++;
        }
    }
    setConnectedCount(count);
}

} // namespace RCS
