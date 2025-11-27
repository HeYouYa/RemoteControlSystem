#pragma once

#include "common/base/BaseEvent.h"
#include "common/types/CoreTypes.h"
#include <QString>
#include <QByteArray>
#include <QStringList>
#include <QVariantMap>

namespace RCS {

/**
 * @brief 串口连接状态变化事件
 * 
 * 遵循单一数据源原则：
 * - 事件只通知"发生了变化"，不携带状态数据
 * - 订阅者收到事件后，自己从 StateStore 拉取最新状态
 * - 避免事件携带的状态数据过期或不一致
 */
class SerialConnectionStateChangedEvent : public BaseEvent
{
    Q_OBJECT
    
public:
    explicit SerialConnectionStateChangedEvent(const QString& connectionId)
        : BaseEvent("SERIAL_CONNECTION_STATE_CHANGED", "SerialConnection")
        , m_connectionId(connectionId)
    {
    }
    
    // IEvent 接口实现
    QVariantMap getData() const override {
        QVariantMap data;
        data["connectionId"] = m_connectionId;
        return data;
    }
    
    // 业务 getter
    QString connectionId() const { return m_connectionId; }
    
private:
    QString m_connectionId;
};

/**
 * @brief 串口数据发送事件
 */
class SerialDataSentEvent : public BaseEvent
{
    Q_OBJECT
    
public:
    explicit SerialDataSentEvent(const QString& connectionId, 
                                const QString& messageId,
                                const QByteArray& payload,
                                bool success)
        : BaseEvent("SERIAL_DATA_SENT", "SerialConnection")
        , m_connectionId(connectionId)
        , m_messageId(messageId)
        , m_payload(payload)
        , m_success(success)
    {
    }
    
    // IEvent 接口实现
    QVariantMap getData() const override {
        QVariantMap data;
        data["connectionId"] = m_connectionId;
        data["messageId"] = m_messageId;
        data["payload"] = m_payload;
        data["success"] = m_success;
        return data;
    }
    
    // 业务 getter
    QString connectionId() const { return m_connectionId; }
    QString messageId() const { return m_messageId; }
    QByteArray payload() const { return m_payload; }
    bool success() const { return m_success; }
    
private:
    QString m_connectionId;
    QString m_messageId;
    QByteArray m_payload;
    bool m_success;
};

/**
 * @brief 串口错误事件
 */
class SerialErrorEvent : public BaseEvent
{
    Q_OBJECT
    
public:
    explicit SerialErrorEvent(const QString& connectionId, const QString& errorMessage)
        : BaseEvent("SERIAL_ERROR", "SerialConnection")
        , m_connectionId(connectionId)
        , m_errorMessage(errorMessage)
    {
    }
    
    // IEvent 接口实现
    QVariantMap getData() const override {
        QVariantMap data;
        data["connectionId"] = m_connectionId;
        data["error"] = m_errorMessage;
        return data;
    }
    
    // 业务 getter
    QString connectionId() const { return m_connectionId; }
    QString errorMessage() const { return m_errorMessage; }
    
private:
    QString m_connectionId;
    QString m_errorMessage;
};

} // namespace RCS
