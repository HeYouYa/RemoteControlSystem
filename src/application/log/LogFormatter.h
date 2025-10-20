#pragma once

#include "LogLevel.h"
#include <QString>
#include <QDateTime>
#include <QLoggingCategory>

Q_DECLARE_LOGGING_CATEGORY(logFormatter)

namespace RCS {

/**
 * @brief 日志格式化器
 * 
 * 负责将日志消息格式化为指定的输出格式
 */
class LogFormatter {
public:
    /**
     * @brief 构造函数
     * @param pattern 格式模式字符串
     */
    explicit LogFormatter(const QString& pattern = QString());
    
    /**
     * @brief 析构函数
     */
    virtual ~LogFormatter() = default;
    
    /**
     * @brief 设置格式模式
     * @param pattern 格式模式字符串
     * 
     * 支持的占位符：
     * %{time}     - 时间戳
     * %{level}    - 日志级别
     * %{category} - 日志类别
     * %{message}  - 消息内容
     * %{file}     - 文件名
     * %{line}     - 行号
     * %{function} - 函数名
     * %{thread}   - 线程ID
     * %{pid}      - 进程ID
     */
    void setPattern(const QString& pattern);
    
    /**
     * @brief 获取格式模式
     * @return 格式模式字符串
     */
    QString getPattern() const { return m_pattern; }
    
    /**
     * @brief 格式化日志消息
     * @param level 日志级别
     * @param category 日志类别
     * @param message 消息内容
     * @param timestamp 时间戳
     * @param file 文件名
     * @param line 行号
     * @param function 函数名
     * @return 格式化后的消息
     */
    virtual QString format(LogLevel level, LogCategory category, 
                          const QString& message, const QDateTime& timestamp,
                          const QString& file = QString(), int line = 0,
                          const QString& function = QString()) const;
    
    /**
     * @brief 格式化时间戳
     * @param timestamp 时间戳
     * @param format 时间格式
     * @return 格式化后的时间字符串
     */
    QString formatTimestamp(const QDateTime& timestamp, const QString& format = QString()) const;
    
    /**
     * @brief 获取默认格式模式
     * @return 默认格式模式
     */
    static QString getDefaultPattern();
    
    /**
     * @brief 获取简单格式模式
     * @return 简单格式模式
     */
    static QString getSimplePattern();
    
    /**
     * @brief 获取详细格式模式
     * @return 详细格式模式
     */
    static QString getDetailedPattern();

protected:
    /**
     * @brief 替换占位符
     * @param pattern 模式字符串
     * @param level 日志级别
     * @param category 日志类别
     * @param message 消息内容
     * @param timestamp 时间戳
     * @param file 文件名
     * @param line 行号
     * @param function 函数名
     * @return 替换后的字符串
     */
    QString replacePlaceholders(const QString& pattern, LogLevel level, LogCategory category,
                               const QString& message, const QDateTime& timestamp,
                               const QString& file, int line, const QString& function) const;

private:
    QString m_pattern;              // 格式模式
    QString m_timestampFormat;      // 时间戳格式
    
    // 默认格式模式
    static const QString DEFAULT_PATTERN;
    static const QString SIMPLE_PATTERN;
    static const QString DETAILED_PATTERN;
    static const QString DEFAULT_TIMESTAMP_FORMAT;
};

/**
 * @brief JSON格式化器
 */
class JsonLogFormatter : public LogFormatter {
public:
    explicit JsonLogFormatter();
    
    QString format(LogLevel level, LogCategory category, 
                  const QString& message, const QDateTime& timestamp,
                  const QString& file = QString(), int line = 0,
                  const QString& function = QString()) const override;
};

/**
 * @brief XML格式化器
 */
class XmlLogFormatter : public LogFormatter {
public:
    explicit XmlLogFormatter();
    
    QString format(LogLevel level, LogCategory category, 
                  const QString& message, const QDateTime& timestamp,
                  const QString& file = QString(), int line = 0,
                  const QString& function = QString()) const override;
};

} // namespace RCS
