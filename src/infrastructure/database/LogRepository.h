#ifndef RCS_LOG_REPOSITORY_H
#define RCS_LOG_REPOSITORY_H

#include <QObject>
#include <QString>
#include <QDateTime>
#include <QSqlDatabase>
#include <QList>
#include <QMutex>
#include "../../application/log/LogLevel.h"

namespace RCS {

// 前向声明
struct LogEntry;
struct OperationLog;
struct SecurityLog;
struct DeviceLog;
struct NetworkLog;
struct PerformanceLog;
struct LogStatistics;

/**
 * @brief 日志条目结构
 */
struct LogEntry {
    QString logId;              // 日志ID
    LogLevel level;             // 日志级别
    LogCategory category;       // 日志分类
    QString message;            // 日志消息
    QString details;            // JSON格式详细信息
    QDateTime timestamp;        // 时间戳
    QString sourceFile;         // 源文件
    int sourceLine;             // 源行号
    QString sourceFunction;     // 源函数
    QString userId;             // 用户ID
    QString sessionId;          // 会话ID
    
    LogEntry() : level(LogLevel::Info), category(LogCategory::System), sourceLine(0) {}
};

/**
 * @brief 操作日志结构
 */
struct OperationLog {
    QString logId;
    QString userId;
    QString operationType;      // 操作类型
    QString operationTarget;    // 操作目标
    QString operationResult;    // 操作结果
    QString resultMessage;      // 结果消息
    QString details;            // JSON格式详细信息
    QDateTime timestamp;
    QString ipAddress;
    QString userAgent;
    int durationMs;             // 操作耗时
    
    OperationLog() : durationMs(0) {}
};

/**
 * @brief 安全日志结构
 */
struct SecurityLog {
    QString logId;
    QString eventType;          // 安全事件类型
    LogLevel severity;          // 严重程度
    QString userId;             // 相关用户ID
    QString targetUserId;       // 目标用户ID
    QString ipAddress;
    QString userAgent;
    QString details;            // JSON格式详细信息
    QDateTime timestamp;
    bool resolved;              // 是否已处理
    QString resolvedBy;         // 处理人ID
    QDateTime resolvedAt;       // 处理时间
    QString resolutionNote;     // 处理说明
    
    SecurityLog() : severity(LogLevel::Info), resolved(false) {}
};

/**
 * @brief 设备日志结构
 */
struct DeviceLog {
    QString logId;
    QString deviceId;
    QString deviceType;
    QString eventType;
    LogLevel level;
    QString message;
    QString details;
    QDateTime timestamp;
    QString userId;
    
    DeviceLog() : level(LogLevel::Info) {}
};

/**
 * @brief 网络日志结构
 */
struct NetworkLog {
    QString logId;
    QString connectionId;
    QString connectionType;
    QString eventType;
    LogLevel level;
    QString message;
    QString details;
    QDateTime timestamp;
    qint64 bytesSent;
    qint64 bytesReceived;
    int durationMs;
    
    NetworkLog() : level(LogLevel::Info), bytesSent(0), bytesReceived(0), durationMs(0) {}
};

/**
 * @brief 性能日志结构
 */
struct PerformanceLog {
    QString logId;
    QString metricType;
    QString metricName;
    double metricValue;
    QString metricUnit;
    LogLevel level;
    QString message;
    QString details;
    QDateTime timestamp;
    
    PerformanceLog() : metricValue(0.0), level(LogLevel::Info) {}
};

/**
 * @brief 日志统计信息
 */
struct LogStatistics {
    int totalCount;
    int warningCount;
    int criticalCount;
    QDateTime startTime;
    QDateTime endTime;
    
    LogStatistics() : totalCount(0), warningCount(0), criticalCount(0) {}
};

/**
 * @brief 日志数据访问层
 * 
 * 负责日志数据的数据库操作:
 * - 日志记录的插入
 * - 日志查询和过滤
 * - 日志统计
 * - 日志清理
 */
class LogRepository : public QObject
{
    Q_OBJECT
    
public:
    explicit LogRepository(QObject* parent = nullptr);
    ~LogRepository();
    
    /**
     * @brief 初始化日志仓储
     * @param dbPath 数据库路径
     * @return 初始化是否成功
     */
    bool initialize(const QString& dbPath);
    
    /**
     * @brief 关闭数据库连接
     */
    void close();
    
    // ==================== 系统日志操作 ====================
    
    /**
     * @brief 保存系统日志
     */
    bool saveSystemLog(const LogEntry& entry);
    
    /**
     * @brief 查询系统日志
     */
    QList<LogEntry> querySystemLogs(LogCategory category, 
                                   const QDateTime& startTime, 
                                   const QDateTime& endTime,
                                   LogLevel minLevel = LogLevel::Trace,
                                   int limit = 1000);
    
    /**
     * @brief 按用户查询系统日志
     */
    QList<LogEntry> querySystemLogsByUser(const QString& userId,
                                         const QDateTime& startTime,
                                         const QDateTime& endTime,
                                         int limit = 1000);
    
    // ==================== 操作日志操作 ====================
    
    /**
     * @brief 保存操作日志
     */
    bool saveOperationLog(const OperationLog& log);
    
    /**
     * @brief 查询操作日志
     */
    QList<OperationLog> queryOperationLogs(const QString& userId,
                                          const QDateTime& startTime,
                                          const QDateTime& endTime,
                                          int limit = 1000);
    
    /**
     * @brief 按操作类型查询
     */
    QList<OperationLog> queryOperationLogsByType(const QString& operationType,
                                                const QDateTime& startTime,
                                                const QDateTime& endTime,
                                                int limit = 1000);
    
    // ==================== 安全日志操作 ====================
    
    /**
     * @brief 保存安全日志
     */
    bool saveSecurityLog(const SecurityLog& log);
    
    /**
     * @brief 查询安全日志
     */
    QList<SecurityLog> querySecurityLogs(const QString& eventType,
                                        const QDateTime& startTime,
                                        const QDateTime& endTime,
                                        int limit = 1000);
    
    /**
     * @brief 查询未处理的安全日志
     */
    QList<SecurityLog> queryUnresolvedSecurityLogs(int limit = 100);
    
    /**
     * @brief 标记安全日志已处理
     */
    bool markSecurityLogResolved(const QString& logId,
                                const QString& resolvedBy,
                                const QString& resolutionNote);
    
    // ==================== 设备日志操作 ====================
    
    /**
     * @brief 保存设备日志
     */
    bool saveDeviceLog(const DeviceLog& log);
    
    /**
     * @brief 查询设备日志
     */
    QList<DeviceLog> queryDeviceLogs(const QString& deviceId,
                                    const QDateTime& startTime,
                                    const QDateTime& endTime,
                                    int limit = 1000);
    
    /**
     * @brief 按设备类型查询
     */
    QList<DeviceLog> queryDeviceLogsByType(const QString& deviceType,
                                          const QDateTime& startTime,
                                          const QDateTime& endTime,
                                          int limit = 1000);
    
    // ==================== 网络日志操作 ====================
    
    /**
     * @brief 保存网络日志
     */
    bool saveNetworkLog(const NetworkLog& log);
    
    /**
     * @brief 查询网络日志
     */
    QList<NetworkLog> queryNetworkLogs(const QString& connectionType,
                                      const QDateTime& startTime,
                                      const QDateTime& endTime,
                                      int limit = 1000);
    
    // ==================== 性能日志操作 ====================
    
    /**
     * @brief 保存性能日志
     */
    bool savePerformanceLog(const PerformanceLog& log);
    
    /**
     * @brief 查询性能日志
     */
    QList<PerformanceLog> queryPerformanceLogs(const QString& metricType,
                                              const QDateTime& startTime,
                                              const QDateTime& endTime,
                                              int limit = 1000);
    
    // ==================== 统计和维护 ====================
    
    /**
     * @brief 获取日志统计信息
     */
    LogStatistics getLogStatistics(const QString& logType,
                                  const QDateTime& startTime,
                                  const QDateTime& endTime);
    
    /**
     * @brief 清理旧日志
     * @param logType 日志类型
     * @param beforeDate 清理此日期之前的日志
     * @return 清理的记录数
     */
    int cleanupOldLogs(const QString& logType, const QDateTime& beforeDate);
    
    /**
     * @brief 获取数据库大小
     */
    qint64 getDatabaseSize() const;
    
    /**
     * @brief 检查数据库连接是否正常
     */
    bool isConnected() const;
    
signals:
    /**
     * @brief 日志保存失败信号
     */
    void logSaveFailed(const QString& errorMessage);
    
    /**
     * @brief 数据库错误信号
     */
    void databaseError(const QString& errorMessage);
    
private:
    /**
     * @brief 初始化数据库表
     */
    bool initializeTables();
    
    /**
     * @brief 生成UUID
     */
    QString generateUuid() const;
    
    /**
     * @brief 执行SQL文件
     */
    bool executeSqlFile(const QString& filePath);
    
    QSqlDatabase m_database;
    mutable QMutex m_mutex;
    bool m_isInitialized;
    QString m_dbPath;
};

} // namespace RCS

// Qt元类型声明
Q_DECLARE_METATYPE(RCS::LogEntry)
Q_DECLARE_METATYPE(RCS::OperationLog)
Q_DECLARE_METATYPE(RCS::SecurityLog)
Q_DECLARE_METATYPE(RCS::DeviceLog)
Q_DECLARE_METATYPE(RCS::NetworkLog)
Q_DECLARE_METATYPE(RCS::PerformanceLog)
Q_DECLARE_METATYPE(RCS::LogStatistics)

#endif // RCS_LOG_REPOSITORY_H

