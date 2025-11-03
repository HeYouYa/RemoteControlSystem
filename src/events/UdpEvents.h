#pragma once

#include "common/base/BaseEvent.h"
#include "common/types/CoreTypes.h"
#include <QString>
#include <QByteArray>

namespace RCS {

/**
 * @brief UDP连接状态变化事件
 */
class UdpConnectionStateChangedEvent : public BaseEvent
{
    Q_OBJECT
    
public:
    explicit UdpConnectionStateChangedEvent(const QString& connectionId,
                                           ConnectionState newState)
        : BaseEvent("UDP_CONNECTION_STATE_CHANGED", "UdpConnection")
        , m_connectionId(connectionId)
        , m_newState(newState)
    {
    }
    
    // IEvent 接口实现
    QVariantMap getData() const override {
        QVariantMap data;
        data["connectionId"] = m_connectionId;
        data["newState"] = static_cast<int>(m_newState);
        return data;
    }
    
    // 业务 getter
    QString connectionId() const { return m_connectionId; }
    ConnectionState newState() const { return m_newState; }
    
private:
    QString m_connectionId;
    ConnectionState m_newState;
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

