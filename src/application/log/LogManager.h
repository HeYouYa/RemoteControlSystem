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
     * @brief 获取单例实例
     * @return 日志管理器实例
     */
    static LogManager* instance();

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
    
    // 线程安全
    mutable QMutex m_mutex;
    
    // 单例
    static LogManager* s_instance;
    static QMutex s_instanceMutex;
};

// 便利宏定义
#define LOG_DEBUG(category, message) \
    RCS::LogManager::instance()->debug(category, message, __FILE__, __LINE__, Q_FUNC_INFO)

#define LOG_INFO(category, message) \
    RCS::LogManager::instance()->info(category, message, __FILE__, __LINE__, Q_FUNC_INFO)

#define LOG_WARNING(category, message) \
    RCS::LogManager::instance()->warning(category, message, __FILE__, __LINE__, Q_FUNC_INFO)

#define LOG_CRITICAL(category, message) \
    RCS::LogManager::instance()->critical(category, message, __FILE__, __LINE__, Q_FUNC_INFO)

#define LOG_FATAL(category, message) \
    RCS::LogManager::instance()->fatal(category, message, __FILE__, __LINE__, Q_FUNC_INFO)

} // namespace RCS

Q_DECLARE_METATYPE(RCS::LogConfig)
