#ifndef RCS_LOG_VIEWMODEL_H
#define RCS_LOG_VIEWMODEL_H

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QDateTime>
#include "../../application/log/LogLevel.h"
#include "../../infrastructure/database/LogRepository.h"

namespace RCS {

// 前向声明
class PermissionManager;
class UserService;
class LogRepository;

/**
 * @brief 日志查看ViewModel
 * 
 * 负责日志查看界面的业务逻辑:
 * - 日志查询和过滤
 * - 日志类型切换
 * - 时间范围选择
 * - 日志导出
 */
class LogViewModel : public QObject
{
    Q_OBJECT
    
    // QML属性
    Q_PROPERTY(QVariantList logEntries READ logEntries NOTIFY logEntriesChanged)
    Q_PROPERTY(QString currentLogType READ currentLogType WRITE setCurrentLogType NOTIFY currentLogTypeChanged)
    Q_PROPERTY(QString currentUserId READ currentUserId NOTIFY currentUserIdChanged)
    Q_PROPERTY(int totalCount READ totalCount NOTIFY totalCountChanged)
    Q_PROPERTY(bool isLoading READ isLoading NOTIFY isLoadingChanged)
    Q_PROPERTY(QStringList userList READ userList NOTIFY userListChanged)
    Q_PROPERTY(QString filterUsername READ filterUsername WRITE setFilterUsername NOTIFY filterUsernameChanged)
    
public:
    explicit LogViewModel(QObject* parent = nullptr);
    ~LogViewModel();
    
    /**
     * @brief 设置依赖
     */
    void setPermissionManager(PermissionManager* permissionManager);
    void setUserService(UserService* userService);
    void setLogRepository(LogRepository* logRepository);
    
    // 属性访问器
    QVariantList logEntries() const { return m_logEntries; }
    QString currentLogType() const { return m_currentLogType; }
    QString currentUserId() const { return m_currentUserId; }
    int totalCount() const { return m_totalCount; }
    bool isLoading() const { return m_isLoading; }
    QStringList userList() const { return m_userList; }
    QString filterUsername() const { return m_filterUsername; }
    
    void setCurrentLogType(const QString& logType);
    void setFilterUsername(const QString& username);
    
public slots:
    /**
     * @brief 刷新日志列表
     * @param startDate 开始日期（YYYY-MM-DD格式）
     * @param endDate 结束日期
     */
    void refreshLogs(const QString& startDate = QString(), 
                    const QString& endDate = QString());
    
    /**
     * @brief 查询指定用户的操作日志
     * @param userId 用户ID
     */
    void queryUserOperations(const QString& userId);
    
    /**
     * @brief 查询指定设备的日志
     * @param deviceId 设备ID
     */
    void queryDeviceLogs(const QString& deviceId);
    
    /**
     * @brief 查询系统日志（包含权限检查）
     * @param category 日志类别
     * @param startTime 开始时间
     * @param endTime 结束时间
     * @param minLevel 最小日志级别
     * @param limit 最大返回数量
     */
    void querySystemLogs(LogCategory category,
                        const QDateTime& startTime,
                        const QDateTime& endTime,
                        LogLevel minLevel = LogLevel::Info,
                        int limit = 1000);
    
    /**
     * @brief 查询操作日志（包含权限检查）
     * @param targetUserId 目标用户ID（为空则查询所有）
     * @param startTime 开始时间
     * @param endTime 结束时间
     * @param limit 最大返回数量
     */
    void queryOperationLogs(const QString& targetUserId,
                           const QDateTime& startTime,
                           const QDateTime& endTime,
                           int limit = 1000);
    
    /**
     * @brief 查询安全日志（包含权限检查 - 仅Developer角色）
     * @param startTime 开始时间
     * @param endTime 结束时间
     * @param limit 最大返回数量
     */
    void querySecurityLogs(const QDateTime& startTime,
                          const QDateTime& endTime,
                          int limit = 1000);
    
    /**
     * @brief 查询网络日志（包含权限检查）
     * @param connectionType 连接类型（为空则查询所有）
     * @param startTime 开始时间
     * @param endTime 结束时间
     * @param limit 最大返回数量
     */
    void queryNetworkLogs(const QString& connectionType,
                         const QDateTime& startTime,
                         const QDateTime& endTime,
                         int limit = 1000);
    
    /**
     * @brief 查询性能日志（包含权限检查）
     * @param metricType 指标类型（为空则查询所有）
     * @param startTime 开始时间
     * @param endTime 结束时间
     * @param limit 最大返回数量
     */
    void queryPerformanceLogs(const QString& metricType,
                             const QDateTime& startTime,
                             const QDateTime& endTime,
                             int limit = 1000);
    
    /**
     * @brief 获取日志统计信息（包含权限检查）
     * @param logType 日志类型（system/operation/security/device/network/performance）
     * @param startTime 开始时间
     * @param endTime 结束时间
     * @return 日志统计信息（QVariantMap格式）
     */
    QVariantMap getLogStatistics(const QString& logType,
                                const QDateTime& startTime,
                                const QDateTime& endTime);
    
    /**
     * @brief 获取用户操作统计（包含权限检查）
     * @param targetUserId 目标用户ID
     * @param startTime 开始时间
     * @param endTime 结束时间
     * @return 统计信息（QVariantMap格式）
     */
    QVariantMap getUserOperationStatistics(const QString& targetUserId,
                                          const QDateTime& startTime,
                                          const QDateTime& endTime);
    
    /**
     * @brief 导出日志到文件（包含权限检查）
     * @param logType 日志类型
     * @param filePath 导出文件路径
     * @param startTime 开始时间
     * @param endTime 结束时间
     * @return 导出是否成功
     */
    bool exportLogsToFile(const QString& logType,
                         const QString& filePath,
                         const QDateTime& startTime,
                         const QDateTime& endTime);
    
    /**
     * @brief 导出日志到文件（使用当前筛选条件）
     * @param filePath 文件路径
     * @return 是否成功
     */
    bool exportLogs(const QString& filePath);
    
    /**
     * @brief 清空当前日志列表
     */
    void clearLogs();
    
signals:
    /**
     * @brief 日志条目变化信号
     */
    void logEntriesChanged();
    
    /**
     * @brief 当前日志类型变化信号
     */
    void currentLogTypeChanged();
    
    /**
     * @brief 当前用户ID变化信号
     */
    void currentUserIdChanged();
    
    /**
     * @brief 总数变化信号
     */
    void totalCountChanged();
    
    /**
     * @brief 加载状态变化信号
     */
    void isLoadingChanged();
    
    /**
     * @brief 用户列表变化信号
     */
    void userListChanged();
    
    /**
     * @brief 筛选用户名变化信号
     */
    void filterUsernameChanged();
    
    /**
     * @brief 操作完成信号
     */
    void operationCompleted(bool success, const QString& message);
    
private:
    /**
     * @brief 转换LogEntry为QVariantMap
     */
    QVariantMap logEntryToVariant(const LogEntry& entry);
    
    /**
     * @brief 转换OperationLog为QVariantMap
     */
    QVariantMap operationLogToVariant(const OperationLog& log);
    
    /**
     * @brief 转换SecurityLog为QVariantMap
     */
    QVariantMap securityLogToVariant(const SecurityLog& log);
    
    /**
     * @brief 转换DeviceLog为QVariantMap
     */
    QVariantMap deviceLogToVariant(const DeviceLog& log);
    
    /**
     * @brief 转换NetworkLog为QVariantMap
     */
    QVariantMap networkLogToVariant(const NetworkLog& log);
    
    /**
     * @brief 转换PerformanceLog为QVariantMap
     */
    QVariantMap performanceLogToVariant(const PerformanceLog& log);
    
    /**
     * @brief 获取日志级别文本
     */
    QString getLevelText(LogLevel level);
    
    /**
     * @brief 获取日志级别颜色
     */
    QString getLevelColor(LogLevel level);
    
    /**
     * @brief 获取用户名（通过userId查询）
     */
    QString getUsernameById(const QString& userId);
    
    /**
     * @brief 检查查询权限
     * @param logType 日志类型
     * @return 是否有权限
     */
    bool checkQueryPermission(const QString& logType);
    
    /**
     * @brief 检查导出权限
     * @return 是否有权限
     */
    bool checkExportPermission();
    
    PermissionManager* m_permissionManager;
    UserService* m_userService;
    LogRepository* m_logRepository;
    
    QVariantList m_logEntries;
    QString m_currentLogType;        // "system", "operation", "security", "device", "network", "performance"
    QString m_currentUserId;
    int m_totalCount;
    bool m_isLoading;
    QStringList m_userList;          // 用户列表（用于筛选）
    QString m_filterUsername;        // 筛选的用户名
    
    // 查询参数
    QDateTime m_startTime;
    QDateTime m_endTime;
};

} // namespace RCS

#endif // RCS_LOG_VIEWMODEL_H

