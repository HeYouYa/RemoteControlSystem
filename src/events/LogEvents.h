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
 * 当系统记录日志时触发，可用于实时监控或统计。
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

} // namespace RCS

#endif // RCS_LOG_EVENTS_H
