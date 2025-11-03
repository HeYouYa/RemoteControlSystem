#pragma once

#include <QObject>
#include <QTimer>
#include <QMutex>
#include <QMap>
#include <QLoggingCategory>
#include <memory>
#include "../../common/interfaces/ICommunicationService.h"
#include "../../core/event/EventBus.h"
#include "../../core/state/StateStore.h"
#include "SerialConnectionInstance.h"
#include "UdpConnectionInstance.h"

Q_DECLARE_LOGGING_CATEGORY(communicationService)

namespace RCS {

/**
 * @brief 通信服务实现
 * 
 * 提供统一的通信接口，支持多种通信协议
 */
class CommunicationService : public ICommunicationService
{
    Q_OBJECT
    
public:
    explicit CommunicationService(QObject* parent = nullptr);
    ~CommunicationService() override;
    
    // IService接口实现
    bool initialize() override;
    bool start() override { return initialize(); }
    void stop() override { shutdown(); }
    bool isRunning() const override { return m_isRunning; }
    QVariantMap getStatus() const override;
    
    // 自定义方法
    QString getName() const { return "CommunicationService"; }
    QString getVersion() const { return "1.0.0"; }
    void shutdown();
    // 配置热更
    bool reloadCommunicationConfigs();
    // 提供给 ViewModel 的只读触发接口（非QML调用）：请求立即发布一次当前状态快照到 StateStore
    void requestStateSnapshot() { publishState(); }
    
    // 核心架构依赖注入接口
    void setEventBus(IEventBus* eventBus) { m_eventBus = eventBus; }
    void setStateStore(IStateStore* stateStore) { m_stateStore = stateStore; }
    void setLogService(class LogService* logService);
    IEventBus* getEventBus() const { return m_eventBus; }
    IStateStore* getStateStore() const { return m_stateStore; }
    
    // ICommunicationService接口实现
    QString createConnection(const ConnectionConfig& config) override;
    bool closeConnection(const QString& connectionId) override;
    bool sendMessage(const QString& connectionId, const CommunicationMessage& message) override;
    int broadcastMessage(const CommunicationMessage& message, const QStringList& excludeConnections = {}) override;
    ConnectionState getConnectionState(const QString& connectionId) const override;
    QList<ConnectionInfo> getAllConnections() const override;
    void setMessageFilter(const QString& connectionId, std::function<bool(const CommunicationMessage&)> filter) override;
    QVariantMap getConnectionStatistics(const QString& connectionId) const override;

private slots:
    void onConnectionStateChanged(ConnectionState newState);
    void onConnectionMessageReceived(const CommunicationMessage& message);
    void onConnectionMessageSent(const QString& messageId, const QByteArray& payload, bool success);
    void onConnectionError(const QString& error);
    void onServiceHeartbeat();

private:
    // ✅ 核心架构依赖
    IEventBus* m_eventBus = nullptr;
    IStateStore* m_stateStore = nullptr;
    class LogService* m_logService = nullptr;
    
    // 连接管理
    mutable QMutex m_connectionsMutex;
    QMap<QString, std::shared_ptr<SerialConnectionInstance>> m_connections;
    QMap<QString, std::shared_ptr<UdpConnectionInstance>> m_udpConnections;
    QMap<QString, std::function<bool(const CommunicationMessage&)>> m_messageFilters;
    
    // 服务状态
    bool m_isRunning = false;
    
    // 心跳定时器
    QTimer* m_heartbeatTimer = nullptr;
    int m_heartbeatInterval = 60000; // 60秒
    bool m_verboseLogsEnabled = false;   // 详细日志开关
    int m_minHeartbeatLogMs = 10000;     // 心跳日志最小间隔
    mutable QDateTime m_lastHeartbeatLogAt; 
    mutable int m_lastActiveConnLogged = -1;
    
    // 统计信息
    struct ServiceStatistics {
        int totalConnections = 0;
        int activeConnections = 0;
        int totalMessagesSent = 0;
        int totalMessagesReceived = 0;
        int totalErrors = 0;
        QDateTime serviceStartTime;
        QDateTime lastActivity;
    } m_stats;
    // 汇总指标（跨连接）
    qint64 m_totalBytesSent = 0;
    qint64 m_totalBytesReceived = 0;
    int m_totalReconnects = 0; // 来自串口连接的重连累计（按需汇总）
    QString m_lastErrorText;
    QDateTime m_lastErrorAt;
    
    // 辅助方法
    std::shared_ptr<SerialConnectionInstance> createSerialConnection(const ConnectionConfig& config);
    void setupConnectionSignals(std::shared_ptr<SerialConnectionInstance> connection);
    QString generateConnectionId(CommunicationType type) const;
    void updateServiceStatistics(const QString& operation);
    void publishState();
    ConnectionInfo createConnectionInfo(std::shared_ptr<SerialConnectionInstance> connection) const;
    bool validateConnectionConfig(const ConnectionConfig& config) const;
};

} // namespace RCS
