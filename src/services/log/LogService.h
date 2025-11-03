#ifndef RCS_LOG_SERVICE_H
#define RCS_LOG_SERVICE_H

#include "../../common/types/CoreTypes.h"
#include "../../application/log/LogLevel.h"
#include "../../core/event/EventBus.h"
#include "../../infrastructure/database/LogRepository.h"
#include <QObject>
#include <QMap>
#include <QMutex>

namespace RCS {

// 前向声明
class PermissionManager;
class IStateStore;

/**
 * @brief 日志服务
 * 
 * 负责日志管理的业务逻辑，包括:
 * - 日志记录（系统、操作、安全、设备、网络、性能）
 * - 日志查询（包含权限检查）
 * - 日志导出
 * - 日志统计
 * - 日志清理
 */
class LogService : public QObject
{
    Q_OBJECT
    
public:
    explicit LogService(QObject* parent = nullptr);
    ~LogService();
    
    // ==================== 基础服务方法 ====================
    bool initialize();
    void shutdown();
    bool isInitialized() const { return m_initialized; }
    
    // ==================== 依赖注入 ====================
    void setLogRepository(LogRepository* repository);
    void setEventBus(IEventBus* eventBus);
    void setStateStore(IStateStore* stateStore) { m_stateStore = stateStore; }
    void setPermissionManager(PermissionManager* permissionManager);
    
    // ==================== 日志记录方法 ====================
    
    /**
     * @brief 记录系统日志
     */
    void logSystem(LogLevel level, LogCategory category, 
                  const QString& message, 
                  const QString& details = QString(),
                  const QString& userId = QString());
    
    /**
     * @brief 记录操作日志
     */
    void logOperation(const QString& userId,
                     const QString& operationType,
                     const QString& operationTarget,
                     const QString& result,
                     const QString& message,
                     int durationMs = 0);
    
    /**
     * @brief 记录安全日志
     */
    void logSecurity(const QString& eventType,
                    LogLevel severity,
                    const QString& userId,
                    const QString& message,
                    const QString& details = QString());
    
    /**
     * @brief 记录设备日志
     */
    void logDevice(const QString& deviceId,
                  const QString& deviceType,
                  const QString& eventType,
                  LogLevel level,
                  const QString& message,
                  const QString& userId = QString());
    
    /**
     * @brief 记录网络日志
     */
    void logNetwork(const QString& connectionType,
                   const QString& eventType,
                   LogLevel level,
                   const QString& message,
                   qint64 bytesSent = 0,
                   qint64 bytesReceived = 0);
    
    /**
     * @brief 记录性能日志
     */
    void logPerformance(const QString& metricType,
                       const QString& metricName,
                       double metricValue,
                       const QString& metricUnit);
    
    // ==================== 日志查询方法（包含权限检查）====================
    
    /**
     * @brief 查询系统日志
     * @param requestUserId 请求用户ID（用于权限检查）
     */
    QList<LogEntry> querySystemLogs(const QString& requestUserId,
                                   LogCategory category,
                                   const QDateTime& startTime,
                                   const QDateTime& endTime,
                                   LogLevel minLevel = LogLevel::Info,
                                   int limit = 1000);
    
    /**
     * @brief 查询操作日志
     */
    QList<OperationLog> queryOperationLogs(const QString& requestUserId,
                                          const QString& targetUserId,
                                          const QDateTime& startTime,
                                          const QDateTime& endTime,
                                          int limit = 1000);
    
    /**
     * @brief 查询安全日志（仅Developer）
     */
    QList<SecurityLog> querySecurityLogs(const QString& requestUserId,
                                        const QDateTime& startTime,
                                        const QDateTime& endTime,
                                        int limit = 1000);
    
    /**
     * @brief 查询设备日志
     */
    QList<DeviceLog> queryDeviceLogs(const QString& requestUserId,
                                    const QString& deviceId,
                                    const QDateTime& startTime,
                                    const QDateTime& endTime,
                                    int limit = 1000);
    
    /**
     * @brief 查询网络日志
     */
    QList<NetworkLog> queryNetworkLogs(const QString& requestUserId,
                                      const QString& connectionType,
                                      const QDateTime& startTime,
                                      const QDateTime& endTime,
                                      int limit = 1000);
    
    /**
     * @brief 查询性能日志
     */
    QList<PerformanceLog> queryPerformanceLogs(const QString& requestUserId,
                                              const QString& metricType,
                                              const QDateTime& startTime,
                                              const QDateTime& endTime,
                                              int limit = 1000);
    
    // ==================== 统计方法 ====================
    
    /**
     * @brief 获取日志统计信息
     */
    LogStatistics getLogStatistics(const QString& requestUserId,
                                  const QString& logType,
                                  const QDateTime& startTime,
                                  const QDateTime& endTime);
    
    /**
     * @brief 获取用户操作统计
     */
    QVariantMap getUserOperationStatistics(const QString& requestUserId,
                                          const QString& targetUserId,
                                          const QDateTime& startTime,
                                          const QDateTime& endTime);
    
    // ==================== 导出方法 ====================
    
    /**
     * @brief 导出日志到文件
     */
    bool exportLogsToFile(const QString& requestUserId,
                         const QString& logType,
                         const QString& filePath,
                         const QDateTime& startTime,
                         const QDateTime& endTime);
    
    // ==================== 维护方法 ====================
    
    /**
     * @brief 清理旧日志
     */
    int cleanupOldLogs(const QString& logType, const QDateTime& beforeDate);
    bool reloadLogConfigs();
    // 供上层触发一次状态发布（只读快照）
    void requestStatePublish();
    
signals:
    /**
     * @brief 日志写入信号
     */
    void logWritten(const QString& logType, const QString& message);
    
    /**
     * @brief 权限被拒绝信号
     */
    void permissionDenied(const QString& userId, const QString& reason);
    
private:
    // ==================== 权限检查（内部方法）====================
    bool canAccessLogCategory(const QString& userId, LogCategory category);
    bool canViewUserOperations(const QString& viewerId, const QString& targetUserId);
    UserRole getUserRole(const QString& userId);
    
    // ==================== 辅助方法 ====================
    QString generateUuid() const;
    QString logLevelToString(LogLevel level) const;
    QString logCategoryToString(LogCategory category) const;
    void publishLogEvent(const QString& eventType, const QVariantMap& data);
    void initializeCategoryRoles();
    void publishState();
    
    // ==================== 成员变量 ====================
    LogRepository* m_repository;
    IEventBus* m_eventBus;
    PermissionManager* m_permissionManager;
    IStateStore* m_stateStore = nullptr;
    mutable QMutex m_mutex;
    bool m_initialized;
    
    // 日志分类的最小角色要求
    QMap<LogCategory, UserRole> m_categoryMinRole;
};

} // namespace RCS

#endif // RCS_LOG_SERVICE_H

