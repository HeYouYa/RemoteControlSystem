#include "CommunicationStatusViewModel.h"
#include "../../services/communication/CommunicationService.h"

namespace RCS {

// ========== 构造函数和析构函数 ==========

CommunicationStatusViewModel::CommunicationStatusViewModel(QObject* parent)
    : BaseViewModel(parent)
    , m_communicationService(nullptr)
    , m_allConnections()
    , m_serialConnections()
    , m_udpConnections()
    , m_totalConnections(0)
    , m_totalConnectedCount(0)
    , m_totalErrorCount(0)
    , m_serialCount(0)
    , m_serialConnectedCount(0)
    , m_serialHasError(false)
    , m_serialStatus(QStringLiteral("未连接"))
    , m_udpCount(0)
    , m_udpConnectedCount(0)
    , m_udpHasError(false)
    , m_udpStatus(QStringLiteral("未连接"))
    , m_totalBytesSent(0)
    , m_totalBytesReceived(0)
{
}

CommunicationStatusViewModel::~CommunicationStatusViewModel()
{
    cleanup();
}

// ========== 依赖注入 ==========

void CommunicationStatusViewModel::setCommunicationService(CommunicationService* service)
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
                this, &CommunicationStatusViewModel::onConnectionError);
        
        // 初始刷新状态
        refresh();
    }
    
    // 调用基类初始化
    initialize();
}


// ========== 属性访问器 ==========

QVariantList CommunicationStatusViewModel::allConnections() const
{
    return m_allConnections;
}

QVariantList CommunicationStatusViewModel::serialConnections() const
{
    return m_serialConnections;
}

QVariantList CommunicationStatusViewModel::udpConnections() const
{
    return m_udpConnections;
}

// ========== 公共槽函数 ==========

void CommunicationStatusViewModel::refresh()
{
    if (!m_communicationService) {
        return;
    }
    
    // 从 CommunicationService 获取所有连接信息
    QList<ConnectionInfo> connectionInfoList = m_communicationService->getAllConnections();
    
    // 转换为 QVariantList，同时分类为串口和 UDP
    QVariantList newAllConnections;
    QVariantList newSerialConnections;
    QVariantList newUdpConnections;
    qint64 totalSent = 0;
    qint64 totalReceived = 0;
    
    for (const ConnectionInfo& info : connectionInfoList) {
        QVariantMap connMap;
        connMap[QStringLiteral("connectionId")] = info.id;
        connMap[QStringLiteral("type")] = (info.type == CommunicationType::SerialPort) 
            ? QStringLiteral("serial") : QStringLiteral("udp");
        connMap[QStringLiteral("name")] = info.name;
        connMap[QStringLiteral("state")] = static_cast<int>(info.state);
        connMap[QStringLiteral("stateText")] = getStateText(info.state);
        connMap[QStringLiteral("isConnected")] = (info.state == ConnectionState::Connected);
        connMap[QStringLiteral("lastActivity")] = info.lastActivity;
        connMap[QStringLiteral("address")] = info.address;
        connMap[QStringLiteral("port")] = info.port;
        connMap[QStringLiteral("errorMessage")] = info.errorMessage;
        
        // 从参数中获取统计信息（如果有）
        qint64 bytesSent = info.parameters.value(QStringLiteral("bytesSent"), 0).toLongLong();
        qint64 bytesReceived = info.parameters.value(QStringLiteral("bytesReceived"), 0).toLongLong();
        int errorCount = info.parameters.value(QStringLiteral("errorCount"), 0).toInt();
        
        connMap[QStringLiteral("bytesSent")] = bytesSent;
        connMap[QStringLiteral("bytesReceived")] = bytesReceived;
        connMap[QStringLiteral("errorCount")] = errorCount;
        
        totalSent += bytesSent;
        totalReceived += bytesReceived;
        
        newAllConnections.append(connMap);
        
        // 分类到串口或 UDP 列表
        if (info.type == CommunicationType::SerialPort) {
            newSerialConnections.append(connMap);
        } else {
            newUdpConnections.append(connMap);
        }
    }
    
    // 更新所有连接列表
    if (m_allConnections != newAllConnections) {
        m_allConnections = newAllConnections;
        emit allConnectionsChanged();
    }
    
    // 更新串口连接列表
    if (m_serialConnections != newSerialConnections) {
        m_serialConnections = newSerialConnections;
        emit serialConnectionsChanged();
    }
    
    // 更新 UDP 连接列表
    if (m_udpConnections != newUdpConnections) {
        m_udpConnections = newUdpConnections;
        emit udpConnectionsChanged();
    }
    
    // 更新统计
    updateAllStats();
    updateSerialStatus();
    updateUdpStatus();
    
    // 更新全局统计
    if (m_totalBytesSent != totalSent) {
        m_totalBytesSent = totalSent;
        emit totalBytesSentChanged();
    }
    
    if (m_totalBytesReceived != totalReceived) {
        m_totalBytesReceived = totalReceived;
        emit totalBytesReceivedChanged();
    }
}

QVariantMap CommunicationStatusViewModel::getConnectionInfo(const QString& connectionId) const
{
    for (const QVariant& conn : m_allConnections) {
        QVariantMap connMap = conn.toMap();
        if (connMap.value(QStringLiteral("connectionId")).toString() == connectionId) {
            return connMap;
        }
    }
    
    return QVariantMap();
}

QVariantMap CommunicationStatusViewModel::getSerialConnectionInfo(int index) const
{
    if (index >= 0 && index < m_serialConnections.size()) {
        return m_serialConnections.at(index).toMap();
    }
    return QVariantMap();
}

QVariantMap CommunicationStatusViewModel::getUdpConnectionInfo(int index) const
{
    if (index >= 0 && index < m_udpConnections.size()) {
        return m_udpConnections.at(index).toMap();
    }
    return QVariantMap();
}


// ========== 私有槽函数 ==========

void CommunicationStatusViewModel::onConnectionStateChanged(const QString& connectionId, int state)
{
    // 刷新所有状态
    refresh();
    
    // 发出连接状态变化信号
    emit connectionStateChanged(connectionId, state);
}

void CommunicationStatusViewModel::onConnectionError(const QString& connectionId, const QString& error)
{
    Q_UNUSED(error)
    
    // 刷新所有状态
    refresh();
    
    // 发出连接状态变化信号（错误状态）
    emit connectionStateChanged(connectionId, -1);  // -1 表示错误
}

// ========== 辅助方法 ==========

void CommunicationStatusViewModel::updateAllStats()
{
    int total = m_allConnections.size();
    int connected = 0;
    int errors = 0;
    
    for (const QVariant& conn : m_allConnections) {
        QVariantMap connMap = conn.toMap();
        int state = connMap.value(QStringLiteral("state")).toInt();
        
        if (state == static_cast<int>(ConnectionState::Connected)) {
            connected++;
        }
        
        // 检查是否有错误消息
        QString errorMsg = connMap.value(QStringLiteral("errorMessage")).toString();
        if (!errorMsg.isEmpty()) {
            errors++;
        }
    }
    
    // 更新总连接数
    if (m_totalConnections != total) {
        m_totalConnections = total;
        emit totalConnectionsChanged();
    }
    
    // 更新已连接数
    if (m_totalConnectedCount != connected) {
        m_totalConnectedCount = connected;
        emit totalConnectedCountChanged();
    }
    
    // 更新错误数
    if (m_totalErrorCount != errors) {
        m_totalErrorCount = errors;
        emit totalErrorCountChanged();
    }
}

void CommunicationStatusViewModel::updateSerialStatus()
{
    int serialCount = m_serialConnections.size();
    int serialConnectedCount = 0;
    bool serialHasError = false;
    
    for (const QVariant& conn : m_serialConnections) {
        QVariantMap connMap = conn.toMap();
        int state = connMap.value(QStringLiteral("state")).toInt();
        QString errorMsg = connMap.value(QStringLiteral("errorMessage")).toString();
        
        if (state == static_cast<int>(ConnectionState::Connected)) {
            serialConnectedCount++;
        }
        
        if (!errorMsg.isEmpty()) {
            serialHasError = true;
        }
    }
    
    // 更新串口总数
    if (m_serialCount != serialCount) {
        m_serialCount = serialCount;
        emit serialCountChanged();
    }
    
    // 更新串口已连接数
    bool wasConnected = m_serialConnectedCount > 0;
    if (m_serialConnectedCount != serialConnectedCount) {
        m_serialConnectedCount = serialConnectedCount;
        emit serialConnectedCountChanged();
        
        // 检查 serialConnected 是否变化
        bool isConnected = m_serialConnectedCount > 0;
        if (wasConnected != isConnected) {
            emit serialConnectedChanged();
        }
    }
    
    // 更新错误状态
    m_serialHasError = serialHasError;
    
    // 更新串口状态文本
    QString newStatus = generateStatusText(serialConnectedCount, serialCount, serialHasError);
    
    if (m_serialStatus != newStatus) {
        m_serialStatus = newStatus;
        emit serialStatusChanged();
    }
}

void CommunicationStatusViewModel::updateUdpStatus()
{
    int udpCount = m_udpConnections.size();
    int udpConnectedCount = 0;
    bool udpHasError = false;
    
    for (const QVariant& conn : m_udpConnections) {
        QVariantMap connMap = conn.toMap();
        int state = connMap.value(QStringLiteral("state")).toInt();
        QString errorMsg = connMap.value(QStringLiteral("errorMessage")).toString();
        
        if (state == static_cast<int>(ConnectionState::Connected)) {
            udpConnectedCount++;
        }
        
        if (!errorMsg.isEmpty()) {
            udpHasError = true;
        }
    }
    
    // 更新 UDP 总数
    if (m_udpCount != udpCount) {
        m_udpCount = udpCount;
        emit udpCountChanged();
    }
    
    // 更新 UDP 已连接数
    bool wasConnected = m_udpConnectedCount > 0;
    if (m_udpConnectedCount != udpConnectedCount) {
        m_udpConnectedCount = udpConnectedCount;
        emit udpConnectedCountChanged();
        
        // 检查 udpConnected 是否变化
        bool isConnected = m_udpConnectedCount > 0;
        if (wasConnected != isConnected) {
            emit udpConnectedChanged();
        }
    }
    
    // 更新错误状态
    m_udpHasError = udpHasError;
    
    // 更新 UDP 状态文本
    QString newStatus = generateStatusText(udpConnectedCount, udpCount, udpHasError);
    
    if (m_udpStatus != newStatus) {
        m_udpStatus = newStatus;
        emit udpStatusChanged();
    }
}

QString CommunicationStatusViewModel::generateStatusText(int connectedCount, int totalCount, bool hasError) const
{
    if (totalCount == 0) {
        return QStringLiteral("无连接");
    }
    
    if (hasError) {
        return QStringLiteral("错误");
    }
    
    if (connectedCount > 0) {
        // 格式: "已连接 (2/3)"
        return QStringLiteral("已连接 (%1/%2)").arg(connectedCount).arg(totalCount);
    }
    
    return QStringLiteral("未连接");
}

QString CommunicationStatusViewModel::getStateText(ConnectionState state) const
{
    switch (state) {
        case ConnectionState::Connected:
            return QStringLiteral("已连接");
        case ConnectionState::Disconnected:
        default:
            return QStringLiteral("未连接");
    }
}

} // namespace RCS
