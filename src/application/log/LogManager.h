#pragma once

#include "LogLevel.h"
#include "LogFormatter.h"
#include <QObject>
#include <QString>
#include <QMutex>
#include <QFile>
#include <QTextStream>
#include <QTimer>
#include <QLoggingCategory>
#include <memory>

Q_DECLARE_LOGGING_CATEGORY(logManager)

namespace RCS {

// 前向声明
class LogRepository;
class IEventBus;

/**
 * @brief 日志配置
 */
struct LogConfig {
    LogLevel minLevel = LogLevel::Info;         // 最小日志级别
    LogTargets targets = LogTarget::Console;    // 输出目标
    QString logFilePath;                        // 日志文件路径
    QString pattern;                            // 格式模式
    int maxFileSize = 10;                       // 最大文件大小(MB)
    int maxFiles = 5;                           // 最大文件数量
    bool enableRotation = true;                 // 启用文件轮转
    bool enableAsync = false;                   // 启用异步写入
    int flushInterval = 1000;                   // 刷新间隔(ms)
    
    LogConfig() = default;
};

/**
 * @brief 日志管理器
 * 
 * 负责应用程序日志的统一管理，包括日志输出、格式化、文件轮转等功能
 */
class LogManager : public QObject {
    Q_OBJECT
    
public:
    explicit LogManager(QObject* parent = nullptr);
    virtual ~LogManager();
    
    /**
     * @brief 初始化日志管理器
     * @param config 日志配置
     * @return 初始化是否成功
     */
    bool initialize(const LogConfig& config = LogConfig());
    
    /**
     * @brief 关闭日志管理器
     */
    void shutdown();
    
    /**
     * @brief 设置日志配置
     * @param config 日志配置
     */
    void setConfig(const LogConfig& config);
    
    /**
     * @brief 获取日志配置
     * @return 日志配置
     */
    LogConfig getConfig() const { return m_config; }
    
    /**
     * @brief 写入日志
     * @param level 日志级别
     * @param category 日志类别
     * @param message 消息内容
     * @param file 文件名
     * @param line 行号
     * @param function 函数名
     */
    void writeLog(LogLevel level, LogCategory category, const QString& message,
                  const QString& file = QString(), int line = 0, const QString& function = QString());
    
    /**
     * @brief 写入调试日志
     * @param category 日志类别
     * @param message 消息内容
     * @param file 文件名
     * @param line 行号
     * @param function 函数名
     */
    void debug(LogCategory category, const QString& message,
               const QString& file = QString(), int line = 0, const QString& function = QString());
    
    /**
     * @brief 写入信息日志
     * @param category 日志类别
     * @param message 消息内容
     * @param file 文件名
     * @param line 行号
     * @param function 函数名
     */
    void info(LogCategory category, const QString& message,
              const QString& file = QString(), int line = 0, const QString& function = QString());
    
    /**
     * @brief 写入警告日志
     * @param category 日志类别
     * @param message 消息内容
     * @param file 文件名
     * @param line 行号
     * @param function 函数名
     */
    void warning(LogCategory category, const QString& message,
                 const QString& file = QString(), int line = 0, const QString& function = QString());
    
    /**
     * @brief 写入严重错误日志
     * @param category 日志类别
     * @param message 消息内容
     * @param file 文件名
     * @param line 行号
     * @param function 函数名
     */
    void critical(LogCategory category, const QString& message,
                  const QString& file = QString(), int line = 0, const QString& function = QString());
    
    /**
     * @brief 写入致命错误日志
     * @param category 日志类别
     * @param message 消息内容
     * @param file 文件名
     * @param line 行号
     * @param function 函数名
     */
    void fatal(LogCategory category, const QString& message,
               const QString& file = QString(), int line = 0, const QString& function = QString());
    
    // ==================== 业务日志方法 ====================
    
    /**
     * @brief 记录操作日志
     * @param userId 用户ID
     * @param operationType 操作类型
     * @param operationTarget 操作目标
     * @param result 操作结果
     * @param message 消息
     * @param durationMs 耗时（毫秒）
     */
    void logOperation(const QString& userId,
                     const QString& operationType,
                     const QString& operationTarget,
                     const QString& result,
                     const QString& message,
                     int durationMs = 0);
    
    /**
     * @brief 记录安全日志
     * @param eventType 事件类型
     * @param severity 严重程度
     * @param userId 用户ID
     * @param message 消息
     * @param details 详细信息
     */
    void logSecurity(const QString& eventType,
                    LogLevel severity,
                    const QString& userId,
                    const QString& message,
                    const QString& details = QString());
    
    /**
     * @brief 记录设备日志
     * @param deviceId 设备ID
     * @param deviceType 设备类型
     * @param eventType 事件类型
     * @param level 日志级别
     * @param message 消息
     * @param userId 用户ID
     */
    void logDevice(const QString& deviceId,
                  const QString& deviceType,
                  const QString& eventType,
                  LogLevel level,
                  const QString& message,
                  const QString& userId = QString());
    
    /**
     * @brief 记录网络日志
     * @param connectionType 连接类型
     * @param eventType 事件类型
     * @param level 日志级别
     * @param message 消息
     * @param bytesSent 发送字节数
     * @param bytesReceived 接收字节数
     */
    void logNetwork(const QString& connectionType,
                   const QString& eventType,
                   LogLevel level,
                   const QString& message,
                   qint64 bytesSent = 0,
                   qint64 bytesReceived = 0);
    
    /**
     * @brief 记录性能日志
     * @param metricType 指标类型
     * @param metricName 指标名称
     * @param metricValue 指标值
     * @param metricUnit 指标单位
     */
    void logPerformance(const QString& metricType,
                       const QString& metricName,
                       double metricValue,
                       const QString& metricUnit);
    
    /**
     * @brief 设置日志格式化器
     * @param formatter 格式化器
     */
    void setFormatter(std::unique_ptr<LogFormatter> formatter);
    
    /**
     * @brief 获取日志格式化器
     * @return 格式化器指针
     */
    LogFormatter* getFormatter() const { return m_formatter.get(); }
    
    /**
     * @brief 刷新日志缓冲区
     */
    void flush();
    
    /**
     * @brief 轮转日志文件
     * @return 轮转是否成功
     */
    bool rotateLogFile();
    
    /**
     * @brief 清理旧日志文件
     */
    void cleanupOldLogs();
    
    /**
     * @brief 获取当前日志文件大小
     * @return 文件大小(字节)
     */
    qint64 getCurrentLogFileSize() const;
    
    /**
     * @brief 检查是否需要轮转日志文件
     * @return 如果需要轮转返回true
     */
    bool needsRotation() const;
    
    /**
     * @brief 设置最小日志级别
     * @param level 最小级别
     */
    void setMinLogLevel(LogLevel level);
    
    /**
     * @brief 获取最小日志级别
     * @return 最小级别
     */
    LogLevel getMinLogLevel() const { return m_config.minLevel; }
    
    /**
     * @brief 启用或禁用日志输出
     * @param enabled 是否启用
     */
    void setEnabled(bool enabled);
    
    /**
     * @brief 检查日志输出是否启用
     * @return 如果启用返回true
     */
    bool isEnabled() const { return m_enabled; }
    
    /**
     * @brief 检查是否已初始化
     * @return 如果已初始化返回true
     */
    bool isInitialized() const { return m_isInitialized; }
    
    /**
     * @brief 设置日志仓储（用于数据库持久化）
     * @param repository 日志仓储实例
     */
    void setLogRepository(LogRepository* repository);
    
    /**
     * @brief 设置事件总线（用于发布日志事件）
     * @param eventBus 事件总线实例
     */
    void setEventBus(IEventBus* eventBus);

signals:
    /**
     * @brief 日志写入信号
     * @param level 日志级别
     * @param category 日志类别
     * @param message 消息内容
     * @param timestamp 时间戳
     */
    void logWritten(LogLevel level, LogCategory category, const QString& message, const QDateTime& timestamp);
    
    /**
     * @brief 日志文件轮转信号
     * @param oldFile 旧文件路径
     * @param newFile 新文件路径
     */
    void logFileRotated(const QString& oldFile, const QString& newFile);
    
    /**
     * @brief 日志错误信号
     * @param errorMessage 错误信息
     */
    void logError(const QString& errorMessage);

private slots:
    void onFlushTimer();

private:
    // 初始化方法
    bool initializeLogFile();
    bool initializeConsoleOutput();
    void setupFlushTimer();
    
    // 输出方法
    void writeToConsole(const QString& formattedMessage);
    void writeToFile(const QString& formattedMessage);
    void writeToNetwork(const QString& formattedMessage);
    void writeToDatabase(const QString& formattedMessage);
    
    // 文件管理
    QString generateRotatedFileName() const;
    QStringList getLogFiles() const;
    void removeOldestLogFile();
    
    // 辅助方法
    bool shouldLog(LogLevel level) const;
    QString getDefaultLogFilePath() const;
    void ensureLogDirectory();
    QString generateUuid() const;
    void publishLogEvent(const QString& eventType, const QVariantMap& data);
    
    // 配置和状态
    LogConfig m_config;
    bool m_isInitialized = false;
    bool m_enabled = true;
    
    // 格式化器
    std::unique_ptr<LogFormatter> m_formatter;
    
    // 文件输出
    std::unique_ptr<QFile> m_logFile;
    std::unique_ptr<QTextStream> m_logStream;
    
    // 定时器
    QTimer* m_flushTimer = nullptr;
    
    // 依赖注入
    LogRepository* m_logRepository = nullptr;
    IEventBus* m_eventBus = nullptr;
    
    // 线程安全
    mutable QMutex m_mutex;
};

} // namespace RCS

Q_DECLARE_METATYPE(RCS::LogConfig)
