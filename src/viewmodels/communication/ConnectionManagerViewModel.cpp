#include "ConnectionManagerViewModel.h"
#include "../../services/communication/CommunicationService.h"
#include "../../infrastructure/serialport/SerialPortManager.h"
#include <QSerialPortInfo>
#include <QUuid>

namespace RCS {

// ========== 构造函数和析构函数 ==========

ConnectionManagerViewModel::ConnectionManagerViewModel(QObject* parent)
    : BaseViewModel(parent)
    , m_communicationService(nullptr)
    , m_availablePorts()
    , m_serialConnectionIds()
    , m_udpConnectionIds()
{
}

ConnectionManagerViewModel::~ConnectionManagerViewModel()
{
    cleanup();
}

// ========== 依赖注入 ==========

void ConnectionManagerViewModel::setCommunicationService(CommunicationService* service)
{
    if (m_communicationService == service) {
        return;
    }
    
    m_communicationService = service;
    
    // 初始化时刷新可用端口列表
    if (m_communicationService) {
        refreshAvailablePorts();
        updateConnectionLists();
    }
    
    // 调用基类初始化
    initialize();
}

// ========== 属性访问器 ==========

QStringList ConnectionManagerViewModel::allConnectionIds() const
{
    QStringList all;
    all.append(m_serialConnectionIds);
    all.append(m_udpConnectionIds);
    return all;
}

int ConnectionManagerViewModel::totalConnectionCount() const
{
    return m_serialConnectionIds.size() + m_udpConnectionIds.size();
}


// ========== 串口连接管理 ==========

QString ConnectionManagerViewModel::createSerialConnection(const QString& portName, int baudRate)
{
    QVariantMap config;
    config[QStringLiteral("portName")] = portName;
    config[QStringLiteral("baudRate")] = baudRate;
    config[QStringLiteral("dataBits")] = 8;
    config[QStringLiteral("stopBits")] = 1;
    config[QStringLiteral("parity")] = QStringLiteral("None");
    
    return createSerialConnection(config);
}

QString ConnectionManagerViewModel::createSerialConnection(const QVariantMap& config)
{
    if (!m_communicationService) {
        QString error = QStringLiteral("CommunicationService 未设置");
        setErrorMessage(error);
        emit connectionError(error);
        return QString();
    }
    
    // 从配置中提取参数
    QString portName = config.value(QStringLiteral("portName")).toString();
    int baudRate = config.value(QStringLiteral("baudRate"), 115200).toInt();
    int dataBits = config.value(QStringLiteral("dataBits"), 8).toInt();
    int stopBits = config.value(QStringLiteral("stopBits"), 1).toInt();
    QString parity = config.value(QStringLiteral("parity"), QStringLiteral("None")).toString();
    
    // 验证参数
    if (portName.isEmpty()) {
        QString error = QStringLiteral("端口名称不能为空");
        setErrorMessage(error);
        emit connectionError(error);
        return QString();
    }
    
    if (baudRate <= 0) {
        QString error = QStringLiteral("波特率必须大于0");
        setErrorMessage(error);
        emit connectionError(error);
        return QString();
    }
    
    // 构建 ConnectionConfig
    ConnectionConfig connConfig;
    connConfig.type = CommunicationType::SerialPort;
    connConfig.name = portName;
    connConfig.parameters[QStringLiteral("portName")] = portName;
    connConfig.parameters[QStringLiteral("baudRate")] = baudRate;
    connConfig.parameters[QStringLiteral("dataBits")] = dataBits;
    connConfig.parameters[QStringLiteral("stopBits")] = stopBits;
    connConfig.parameters[QStringLiteral("parity")] = parity;
    
    // 调用 CommunicationService 创建连接
    QString connectionId = m_communicationService->createConnection(connConfig);
    
    if (connectionId.isEmpty()) {
        QString error = QStringLiteral("创建串口连接失败");
        setErrorMessage(error);
        emit connectionError(error);
        return QString();
    }
    
    // 添加到串口连接列表
    addSerialConnectionId(connectionId);
    
    // 发出连接创建成功信号
    emit connectionCreated(connectionId, QStringLiteral("serial"));
    clearError();
    
    return connectionId;
}


// ========== UDP 连接管理 ==========

QString ConnectionManagerViewModel::createUdpConnection(const QString& localAddress, int localPort,
                                                        const QString& remoteAddress, int remotePort)
{
    QVariantMap config;
    config[QStringLiteral("localAddress")] = localAddress;
    config[QStringLiteral("localPort")] = localPort;
    config[QStringLiteral("remoteAddress")] = remoteAddress;
    config[QStringLiteral("remotePort")] = remotePort;
    
    return createUdpConnection(config);
}

QString ConnectionManagerViewModel::createUdpConnection(const QVariantMap& config)
{
    if (!m_communicationService) {
        QString error = QStringLiteral("CommunicationService 未设置");
        setErrorMessage(error);
        emit connectionError(error);
        return QString();
    }
    
    // 从配置中提取参数
    QString localAddress = config.value(QStringLiteral("localAddress"), QStringLiteral("0.0.0.0")).toString();
    int localPort = config.value(QStringLiteral("localPort"), 0).toInt();
    QString remoteAddress = config.value(QStringLiteral("remoteAddress")).toString();
    int remotePort = config.value(QStringLiteral("remotePort"), 0).toInt();
    
    // 验证端口范围
    if (localPort < 0 || localPort > 65535) {
        QString error = QStringLiteral("本地端口必须在 0-65535 范围内");
        setErrorMessage(error);
        emit connectionError(error);
        return QString();
    }
    
    if (remotePort < 0 || remotePort > 65535) {
        QString error = QStringLiteral("远程端口必须在 0-65535 范围内");
        setErrorMessage(error);
        emit connectionError(error);
        return QString();
    }
    
    // 构建 ConnectionConfig
    ConnectionConfig connConfig;
    connConfig.type = CommunicationType::UDP;
    connConfig.name = QStringLiteral("%1:%2").arg(localAddress).arg(localPort);
    connConfig.parameters[QStringLiteral("localAddress")] = localAddress;
    connConfig.parameters[QStringLiteral("localPort")] = localPort;
    connConfig.parameters[QStringLiteral("remoteAddress")] = remoteAddress;
    connConfig.parameters[QStringLiteral("remotePort")] = remotePort;
    
    // 调用 CommunicationService 创建连接
    QString connectionId = m_communicationService->createConnection(connConfig);
    
    if (connectionId.isEmpty()) {
        QString error = QStringLiteral("创建 UDP 连接失败");
        setErrorMessage(error);
        emit connectionError(error);
        return QString();
    }
    
    // 添加到 UDP 连接列表
    addUdpConnectionId(connectionId);
    
    // 发出连接创建成功信号
    emit connectionCreated(connectionId, QStringLiteral("udp"));
    clearError();
    
    return connectionId;
}


// ========== 通用连接管理 ==========

bool ConnectionManagerViewModel::deleteConnection(const QString& connectionId)
{
    if (!m_communicationService) {
        QString error = QStringLiteral("CommunicationService 未设置");
        setErrorMessage(error);
        emit connectionError(error);
        return false;
    }
    
    if (connectionId.isEmpty()) {
        QString error = QStringLiteral("连接ID不能为空");
        setErrorMessage(error);
        emit connectionError(error);
        return false;
    }
    
    // 检查连接是否存在
    if (!m_communicationService->hasConnection(connectionId)) {
        QString error = QStringLiteral("连接不存在: %1").arg(connectionId);
        setErrorMessage(error);
        emit connectionError(error);
        return false;
    }
    
    // 先断开连接再移除
    bool success = m_communicationService->closeConnection(connectionId);
    
    if (success) {
        // 从连接列表中移除
        removeConnectionId(connectionId);
        emit connectionDeleted(connectionId);
        clearError();
    } else {
        QString error = QStringLiteral("删除连接失败: %1").arg(connectionId);
        setErrorMessage(error);
        emit connectionError(error);
    }
    
    return success;
}

bool ConnectionManagerViewModel::deleteAllSerialConnections()
{
    if (!m_communicationService) {
        QString error = QStringLiteral("CommunicationService 未设置");
        setErrorMessage(error);
        emit connectionError(error);
        return false;
    }
    
    bool allSuccess = true;
    
    // 复制列表以避免在迭代时修改
    QStringList connectionIds = m_serialConnectionIds;
    
    for (const QString& connectionId : connectionIds) {
        if (!deleteConnection(connectionId)) {
            allSuccess = false;
        }
    }
    
    return allSuccess;
}

bool ConnectionManagerViewModel::deleteAllUdpConnections()
{
    if (!m_communicationService) {
        QString error = QStringLiteral("CommunicationService 未设置");
        setErrorMessage(error);
        emit connectionError(error);
        return false;
    }
    
    bool allSuccess = true;
    
    // 复制列表以避免在迭代时修改
    QStringList connectionIds = m_udpConnectionIds;
    
    for (const QString& connectionId : connectionIds) {
        if (!deleteConnection(connectionId)) {
            allSuccess = false;
        }
    }
    
    return allSuccess;
}

bool ConnectionManagerViewModel::deleteAllConnections()
{
    bool serialSuccess = deleteAllSerialConnections();
    bool udpSuccess = deleteAllUdpConnections();
    
    return serialSuccess && udpSuccess;
}

bool ConnectionManagerViewModel::hasConnection(const QString& connectionId) const
{
    if (!m_communicationService) {
        return false;
    }
    
    return m_communicationService->hasConnection(connectionId);
}


QString ConnectionManagerViewModel::getConnectionType(const QString& connectionId) const
{
    if (m_serialConnectionIds.contains(connectionId)) {
        return QStringLiteral("serial");
    }
    
    if (m_udpConnectionIds.contains(connectionId)) {
        return QStringLiteral("udp");
    }
    
    return QString();
}

// ========== 端口扫描 ==========

void ConnectionManagerViewModel::refreshAvailablePorts()
{
    QStringList newPorts;
    QList<QSerialPortInfo> availablePorts = SerialPortManager::getAvailablePorts();
    
    for (const auto& portInfo : availablePorts) {
        newPorts.append(portInfo.portName());
    }
    
    if (m_availablePorts != newPorts) {
        m_availablePorts = newPorts;
        emit availablePortsChanged();
    }
}

// ========== 辅助方法 ==========

void ConnectionManagerViewModel::updateConnectionLists()
{
    if (!m_communicationService) {
        return;
    }
    
    // 从 CommunicationService 获取所有连接
    QList<ConnectionInfo> connections = m_communicationService->getAllConnections();
    
    QStringList newSerialIds;
    QStringList newUdpIds;
    
    for (const ConnectionInfo& info : connections) {
        if (info.type == CommunicationType::SerialPort) {
            newSerialIds.append(info.id);
        } else if (info.type == CommunicationType::UDP) {
            newUdpIds.append(info.id);
        }
    }
    
    bool serialChanged = (m_serialConnectionIds != newSerialIds);
    bool udpChanged = (m_udpConnectionIds != newUdpIds);
    
    if (serialChanged) {
        int oldCount = m_serialConnectionIds.size();
        m_serialConnectionIds = newSerialIds;
        emit serialConnectionIdsChanged();
        if (oldCount != m_serialConnectionIds.size()) {
            emit serialConnectionCountChanged();
        }
    }
    
    if (udpChanged) {
        int oldCount = m_udpConnectionIds.size();
        m_udpConnectionIds = newUdpIds;
        emit udpConnectionIdsChanged();
        if (oldCount != m_udpConnectionIds.size()) {
            emit udpConnectionCountChanged();
        }
    }
    
    if (serialChanged || udpChanged) {
        emit allConnectionIdsChanged();
        emit totalConnectionCountChanged();
    }
}

void ConnectionManagerViewModel::addSerialConnectionId(const QString& connectionId)
{
    if (!m_serialConnectionIds.contains(connectionId)) {
        m_serialConnectionIds.append(connectionId);
        emit serialConnectionIdsChanged();
        emit serialConnectionCountChanged();
        emit allConnectionIdsChanged();
        emit totalConnectionCountChanged();
    }
}

void ConnectionManagerViewModel::addUdpConnectionId(const QString& connectionId)
{
    if (!m_udpConnectionIds.contains(connectionId)) {
        m_udpConnectionIds.append(connectionId);
        emit udpConnectionIdsChanged();
        emit udpConnectionCountChanged();
        emit allConnectionIdsChanged();
        emit totalConnectionCountChanged();
    }
}

bool ConnectionManagerViewModel::removeConnectionId(const QString& connectionId)
{
    bool removed = false;
    
    if (m_serialConnectionIds.removeOne(connectionId)) {
        emit serialConnectionIdsChanged();
        emit serialConnectionCountChanged();
        removed = true;
    }
    
    if (m_udpConnectionIds.removeOne(connectionId)) {
        emit udpConnectionIdsChanged();
        emit udpConnectionCountChanged();
        removed = true;
    }
    
    if (removed) {
        emit allConnectionIdsChanged();
        emit totalConnectionCountChanged();
    }
    
    return removed;
}

} // namespace RCS
