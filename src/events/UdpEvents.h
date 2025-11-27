#pragma once

#include "common/base/BaseEvent.h"
#include "common/types/CoreTypes.h"
#include <QString>
#include <QByteArray>

namespace RCS {

/**
 * @brief UDP连接状态变化事件
 * 
 * 遵循单一数据源原则：
 * - 事件只通知"发生了变化"，不携带状态数据
 * - 订阅者收到事件后，自己从 StateStore 拉取最新状态
 * - 避免事件携带的状态数据过期或不一致
 */
class UdpConnectionStateChangedEvent : public BaseEvent
{
    Q_OBJECT
    
public:
    explicit UdpConnectionStateChangedEvent(const QString& connectionId)
        : BaseEvent("UDP_CONNECTION_STATE_CHANGED", "UdpConnection")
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
 * @brief UDP数据接收事件
 */
class UdpDataReceivedEvent : public BaseEvent
{
    Q_OBJECT
    
public:
    explicit UdpDataReceivedEvent(const QString& connectionId,
                                 const QByteArray& data)
        : BaseEvent("UDP_DATA_RECEIVED", "UdpConnection")
        , m_connectionId(connectionId)
        , m_data(data)
    {
    }
    
    // IEvent 接口实现
    QVariantMap getData() const override {
        QVariantMap dataMap;
        dataMap["connectionId"] = m_connectionId;
        dataMap["dataSize"] = m_data.size();
        dataMap["data"] = QString(m_data.toHex());
        return dataMap;
    }
    
    // 业务 getter
    QString connectionId() const { return m_connectionId; }
    QByteArray data() const { return m_data; }
    
private:
    QString m_connectionId;
    QByteArray m_data;
};

/**
 * @brief UDP数据发送事件
 */
class UdpDataSentEvent : public BaseEvent
{
    Q_OBJECT
    
public:
    explicit UdpDataSentEvent(const QString& connectionId,
                             const QByteArray& data,
                             bool success)
        : BaseEvent("UDP_DATA_SENT", "UdpConnection")
        , m_connectionId(connectionId)
        , m_data(data)
        , m_success(success)
    {
    }
    
    // IEvent 接口实现
    QVariantMap getData() const override {
        QVariantMap dataMap;
        dataMap["connectionId"] = m_connectionId;
        dataMap["dataSize"] = m_data.size();
        dataMap["success"] = m_success;
        return dataMap;
    }
    
    // 业务 getter
    QString connectionId() const { return m_connectionId; }
    QByteArray data() const { return m_data; }
    bool success() const { return m_success; }
    
private:
    QString m_connectionId;
    QByteArray m_data;
    bool m_success;
};

} // namespace RCS

