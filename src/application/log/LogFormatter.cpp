#include "LogFormatter.h"
#include <QJsonObject>
#include <QJsonDocument>
#include <QXmlStreamWriter>
#include <QThread>
#include <QCoreApplication>
#include <QRegularExpression>
#include <QFileInfo>

Q_LOGGING_CATEGORY(logFormatter, "RCS.Log.Formatter")

namespace RCS {

// 静态常量定义
const QString LogFormatter::DEFAULT_PATTERN = "[%{time}] [%{level}] [%{category}] %{message}";
const QString LogFormatter::SIMPLE_PATTERN = "%{time} %{level}: %{message}";
const QString LogFormatter::DETAILED_PATTERN = "[%{time}] [%{level}] [%{category}] [%{file}:%{line}] [%{function}] [%{thread}] %{message}";
const QString LogFormatter::DEFAULT_TIMESTAMP_FORMAT = "yyyy-MM-dd hh:mm:ss.zzz";

LogFormatter::LogFormatter(const QString& pattern)
    : m_pattern(pattern.isEmpty() ? DEFAULT_PATTERN : pattern)
    , m_timestampFormat(DEFAULT_TIMESTAMP_FORMAT)
{
    qCDebug(logFormatter) << "创建日志格式化器，模式:" << m_pattern;
}

void LogFormatter::setPattern(const QString& pattern)
{
    if (m_pattern != pattern) {
        m_pattern = pattern.isEmpty() ? DEFAULT_PATTERN : pattern;
        qCDebug(logFormatter) << "日志格式模式已更新:" << m_pattern;
    }
}

QString LogFormatter::format(LogLevel level, LogCategory category, 
                            const QString& message, const QDateTime& timestamp,
                            const QString& file, int line, const QString& function) const
{
    return replacePlaceholders(m_pattern, level, category, message, timestamp, file, line, function);
}

QString LogFormatter::formatTimestamp(const QDateTime& timestamp, const QString& format) const
{
    QString timeFormat = format.isEmpty() ? m_timestampFormat : format;
    return timestamp.toString(timeFormat);
}

QString LogFormatter::getDefaultPattern()
{
    return DEFAULT_PATTERN;
}

QString LogFormatter::getSimplePattern()
{
    return SIMPLE_PATTERN;
}

QString LogFormatter::getDetailedPattern()
{
    return DETAILED_PATTERN;
}

QString LogFormatter::replacePlaceholders(const QString& pattern, LogLevel level, LogCategory category,
                                         const QString& message, const QDateTime& timestamp,
                                         const QString& file, int line, const QString& function) const
{
    QString result = pattern;
    
    // 替换时间戳
    result.replace("%{time}", formatTimestamp(timestamp));
    
    // 替换日志级别
    result.replace("%{level}", LogUtils::levelToString(level));
    
    // 替换日志类别
    result.replace("%{category}", LogUtils::categoryToString(category));
    
    // 替换消息内容
    result.replace("%{message}", message);
    
    // 替换文件名
    if (!file.isEmpty()) {
        QFileInfo fileInfo(file);
        result.replace("%{file}", fileInfo.fileName());
    } else {
        result.replace("%{file}", "unknown");
    }
    
    // 替换行号
    result.replace("%{line}", QString::number(line));
    
    // 替换函数名
    result.replace("%{function}", function.isEmpty() ? "unknown" : function);
    
    // 替换线程ID
    result.replace("%{thread}", QString("0x%1").arg(reinterpret_cast<quintptr>(QThread::currentThreadId()), 0, 16));
    
    // 替换进程ID
    result.replace("%{pid}", QString::number(QCoreApplication::applicationPid()));
    
    return result;
}

// JsonLogFormatter 实现
JsonLogFormatter::JsonLogFormatter()
    : LogFormatter()
{
}

QString JsonLogFormatter::format(LogLevel level, LogCategory category, 
                                const QString& message, const QDateTime& timestamp,
                                const QString& file, int line, const QString& function) const
{
    QJsonObject jsonObj;
    
    jsonObj["timestamp"] = formatTimestamp(timestamp);
    jsonObj["level"] = LogUtils::levelToString(level);
    jsonObj["category"] = LogUtils::categoryToString(category);
    jsonObj["message"] = message;
    
    if (!file.isEmpty()) {
        QFileInfo fileInfo(file);
        jsonObj["file"] = fileInfo.fileName();
    }
    
    if (line > 0) {
        jsonObj["line"] = line;
    }
    
    if (!function.isEmpty()) {
        jsonObj["function"] = function;
    }
    
    jsonObj["thread"] = QString("0x%1").arg(reinterpret_cast<quintptr>(QThread::currentThreadId()), 0, 16);
    jsonObj["pid"] = QCoreApplication::applicationPid();
    
    QJsonDocument doc(jsonObj);
    return doc.toJson(QJsonDocument::Compact);
}

// XmlLogFormatter 实现
XmlLogFormatter::XmlLogFormatter()
    : LogFormatter()
{
}

QString XmlLogFormatter::format(LogLevel level, LogCategory category, 
                               const QString& message, const QDateTime& timestamp,
                               const QString& file, int line, const QString& function) const
{
    QString xmlString;
    QXmlStreamWriter writer(&xmlString);
    
    writer.writeStartElement("log");
    writer.writeAttribute("timestamp", formatTimestamp(timestamp));
    writer.writeAttribute("level", LogUtils::levelToString(level));
    writer.writeAttribute("category", LogUtils::categoryToString(category));
    
    if (!file.isEmpty()) {
        QFileInfo fileInfo(file);
        writer.writeAttribute("file", fileInfo.fileName());
    }
    
    if (line > 0) {
        writer.writeAttribute("line", QString::number(line));
    }
    
    if (!function.isEmpty()) {
        writer.writeAttribute("function", function);
    }
    
    writer.writeAttribute("thread", QString("0x%1").arg(reinterpret_cast<quintptr>(QThread::currentThreadId()), 0, 16));
    writer.writeAttribute("pid", QString::number(QCoreApplication::applicationPid()));
    
    writer.writeCharacters(message);
    writer.writeEndElement();
    
    return xmlString;
}

// LogUtils 实现
QString LogUtils::levelToString(LogLevel level)
{
    switch (level) {
    case LogLevel::Trace:
        return "TRACE";
    case LogLevel::Debug:
        return "DEBUG";
    case LogLevel::Info:
        return "INFO";
    case LogLevel::Warning:
        return "WARNING";
    case LogLevel::Critical:
        return "CRITICAL";
    case LogLevel::Fatal:
        return "FATAL";
    }
    return "UNKNOWN";
}

LogLevel LogUtils::stringToLevel(const QString& levelStr)
{
    QString upper = levelStr.toUpper();
    if (upper == "DEBUG") {
        return LogLevel::Debug;
    } else if (upper == "INFO") {
        return LogLevel::Info;
    } else if (upper == "WARNING" || upper == "WARN") {
        return LogLevel::Warning;
    } else if (upper == "CRITICAL" || upper == "ERROR") {
        return LogLevel::Critical;
    } else if (upper == "FATAL") {
        return LogLevel::Fatal;
    }
    return LogLevel::Info;
}

QString LogUtils::categoryToString(LogCategory category)
{
    switch (category) {
    case LogCategory::System:
        return "SYSTEM";
    case LogCategory::Application:
        return "APP";
    case LogCategory::Network:
        return "NETWORK";
    case LogCategory::Device:
        return "DEVICE";
    case LogCategory::User:
        return "USER";
    case LogCategory::Security:
        return "SECURITY";
    case LogCategory::Performance:
        return "PERF";
    case LogCategory::Debug:
        return "DEBUG";
    }
    return "UNKNOWN";
}

LogCategory LogUtils::stringToCategory(const QString& categoryStr)
{
    QString upper = categoryStr.toUpper();
    if (upper == "SYSTEM" || upper == "SYS") {
        return LogCategory::System;
    } else if (upper == "APPLICATION" || upper == "APP") {
        return LogCategory::Application;
    } else if (upper == "NETWORK" || upper == "NET") {
        return LogCategory::Network;
    } else if (upper == "DEVICE" || upper == "DEV") {
        return LogCategory::Device;
    } else if (upper == "USER") {
        return LogCategory::User;
    } else if (upper == "SECURITY" || upper == "SEC") {
        return LogCategory::Security;
    } else if (upper == "PERFORMANCE" || upper == "PERF") {
        return LogCategory::Performance;
    } else if (upper == "DEBUG" || upper == "DBG") {
        return LogCategory::Debug;
    }
    return LogCategory::Application;
}

QString LogUtils::targetToString(LogTarget target)
{
    switch (target) {
    case LogTarget::Console:
        return "CONSOLE";
    case LogTarget::File:
        return "FILE";
    case LogTarget::Network:
        return "NETWORK";
    case LogTarget::Database:
        return "DATABASE";
    case LogTarget::All:
        return "ALL";
    }
    return "UNKNOWN";
}

LogTarget LogUtils::stringToTarget(const QString& targetStr)
{
    QString upper = targetStr.toUpper();
    if (upper == "CONSOLE") {
        return LogTarget::Console;
    } else if (upper == "FILE") {
        return LogTarget::File;
    } else if (upper == "NETWORK") {
        return LogTarget::Network;
    } else if (upper == "DATABASE") {
        return LogTarget::Database;
    } else if (upper == "ALL") {
        return LogTarget::All;
    }
    return LogTarget::Console;
}

QString LogUtils::getCurrentTimestamp(const QString& format)
{
    QString timeFormat = format.isEmpty() ? "yyyy-MM-dd hh:mm:ss.zzz" : format;
    return QDateTime::currentDateTime().toString(timeFormat);
}

QString LogUtils::formatMessage(LogLevel level, LogCategory category, 
                               const QString& message, const QString& pattern)
{
    LogFormatter formatter(pattern);
    return formatter.format(level, category, message, QDateTime::currentDateTime());
}

} // namespace RCS
