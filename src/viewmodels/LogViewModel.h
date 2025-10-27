#ifndef RCS_LOG_VIEWMODEL_H
#define RCS_LOG_VIEWMODEL_H

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QDateTime>
#include "../application/log/LogLevel.h"
#include "../infrastructure/database/LogRepository.h"

namespace RCS {

// 前向声明
class LogService;
class PermissionManager;
class UserService;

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
    void setLogService(LogService* logService);
    void setPermissionManager(PermissionManager* permissionManager);
    void setUserService(UserService* userService);
    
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
     * @brief 导出日志到文件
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
    
    LogService* m_logService;
    PermissionManager* m_permissionManager;
    UserService* m_userService;
    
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

