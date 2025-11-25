#pragma once

#include "common/base/BaseCommand.h"
#include <QString>
#include <QByteArray>
#include <QVariantMap>

namespace RCS {

/**
 * @brief UDP连接命令
 */
class ConnectUdpCommand : public BaseCommand
{
    Q_OBJECT
    
public:
    explicit ConnectUdpCommand(const QString& connectionId, 
                              const QString& remoteAddress, 
                              quint16 remotePort,
                              quint16 localPort = 0)
        : BaseCommand("CONNECT_UDP")
        , m_connectionId(connectionId)
        , m_remoteAddress(remoteAddress)
        , m_remotePort(remotePort)
        , m_localPort(localPort)
    {
    }
    
    // ICommand 接口实现
    QVariantMap getPayload() const override {
        QVariantMap payload;
        payload["connectionId"] = m_connectionId;
        payload["remoteAddress"] = m_remoteAddress;
        payload["remotePort"] = m_remotePort;
        payload["localPort"] = m_localPort;
        return payload;
    }
    
    // 业务 getter
    QString connectionId() const { return m_connectionId; }
    QString remoteAddress() const { return m_remoteAddress; }
    quint16 remotePort() const { return m_remotePort; }
    quint16 localPort() const { return m_localPort; }
    
private:
    QString m_connectionId;
    QString m_remoteAddress;
    quint16 m_remotePort;
    quint16 m_localPort;
};

/**
 * @brief UDP断开命令
 */
class DisconnectUdpCommand : public BaseCommand
{
    Q_OBJECT
    
public:
    explicit DisconnectUdpCommand(const QString& connectionId)
        : BaseCommand("DISCONNECT_UDP", connectionId)
        , m_connectionId(connectionId)
    {
    }
    
    // ICommand 接口实现
    QVariantMap getPayload() const override {
        QVariantMap payload;
        payload["connectionId"] = m_connectionId;
        return payload;
    }
    
    // 业务 getter
    QString connectionId() const { return m_connectionId; }
    
private:
    QString m_connectionId;
};

/**
 * @brief UDP发送数据命令
 */
class SendUdpDataCommand : public BaseCommand
{
    Q_OBJECT
    
public:
    explicit SendUdpDataCommand(const QString& connectionId, const QByteArray& data)
        : BaseCommand("SEND_UDP_DATA", connectionId)
        , m_connectionId(connectionId)
        , m_data(data)
    {
    }
    
    // ICommand 接口实现
    QVariantMap getPayload() const override {
        QVariantMap payload;
        payload["connectionId"] = m_connectionId;
        payload["data"] = m_data;
        payload["dataSize"] = m_data.size();
        return payload;
    }
    
    // 业务 getter
    QString connectionId() const { return m_connectionId; }
    QByteArray data() const { return m_data; }
    
private:
    QString m_connectionId;
    QByteArray m_data;
};

} // namespace RCS