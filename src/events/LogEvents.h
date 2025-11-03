#ifndef RCS_LOG_EVENTS_H
#define RCS_LOG_EVENTS_H

#include "../common/base/BaseEvent.h"
#include <QString>
#include <QVariantMap>
#include <QDateTime>

namespace RCS {

/**
 * @brief 日志记录事件
 * 
 * 当系统记录日志时触发，可用于实时监控或统计
 */
class LogRecordedEvent : public BaseEvent
{
    Q_OBJECT
    
public:
    explicit LogRecordedEvent(const QString& logType,
                             const QString& level,
                             const QString& message,
                             const QString& userId = QString())
        : BaseEvent("LOG_RECORDED", "LogService")
        , m_logType(logType)
        , m_level(level)
        , m_message(message)
        , m_userId(userId)
        , m_timestamp(QDateTime::currentDateTime())
    {
    }
    
    QString logType() const { return m_logType; }
    QString level() const { return m_level; }
    QString message() const { return m_message; }
    QString userId() const { return m_userId; }
    QDateTime timestamp() const { return m_timestamp; }
    
    QVariantMap getData() const override {
        QVariantMap data;
        data["logType"] = m_logType;
        data["level"] = m_level;
        data["message"] = m_message;
        data["userId"] = m_userId;
        data["timestamp"] = m_timestamp.toString(Qt::ISODate);
        return data;
    }
    
private:
    QString m_logType;
    QString m_level;
    QString m_message;
    QString m_userId;
    QDateTime m_timestamp;
};

/**
 * @brief 日志导出事件
 * 
 * 当日志导出完成时触发
 */
class LogExportedEvent : public BaseEvent
{
    Q_OBJECT
    
public:
    explicit LogExportedEvent(const QString& logType,
                             const QString& filePath,
                             int recordCount,
                             bool success)
        : BaseEvent("LOG_EXPORTED", "LogService")
        , m_logType(logType)
        , m_filePath(filePath)
        , m_recordCount(recordCount)
        , m_success(success)
    {
    }
    
    QString logType() const { return m_logType; }
    QString filePath() const { return m_filePath; }
    int recordCount() const { return m_recordCount; }
    bool success() const { return m_success; }
    
    QVariantMap getData() const override {
        QVariantMap data;
        data["logType"] = m_logType;
        data["filePath"] = m_filePath;
        data["recordCount"] = m_recordCount;
        data["success"] = m_success;
        return data;
    }
    
private:
    QString m_logType;
    QString m_filePath;
    int m_recordCount;
    bool m_success;
};

/**
 * @brief 日志清理事件
 * 
 * 当旧日志清理完成时触发
 */
class LogCleanedUpEvent : public BaseEvent
{
    Q_OBJECT
    
public:
    explicit LogCleanedUpEvent(const QString& logType,
                              int deletedCount)
        : BaseEvent("LOG_CLEANED_UP", "LogService")
        , m_logType(logType)
        , m_deletedCount(deletedCount)
    {
    }
    
    QString logType() const { return m_logType; }
    int deletedCount() const { return m_deletedCount; }
    
    QVariantMap getData() const override {
        QVariantMap data;
        data["logType"] = m_logType;
        data["deletedCount"] = m_deletedCount;
        return data;
    }
    
private:
    QString m_logType;
    int m_deletedCount;
};

} // namespace RCS

#endif // RCS_LOG_EVENTS_H

