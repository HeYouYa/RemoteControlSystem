#pragma once

#include "common/base/BaseCommand.h"
#include <QString>
#include <QByteArray>
#include <QVariantMap>

namespace RCS {

/**
 * @brief 串口连接命令
 */
class ConnectSerialCommand : public BaseCommand
{
    Q_OBJECT
    
public:
    explicit ConnectSerialCommand(const QString& connectionId, const QString& portName, int baudRate)
        : BaseCommand("CONNECT_SERIAL")
        , m_connectionId(connectionId)
        , m_portName(portName)
        , m_baudRate(baudRate)
    {
    }
    
    // ICommand 接口实现
    QVariantMap getPayload() const override {
        QVariantMap payload;
        payload["connectionId"] = m_connectionId;
        payload["portName"] = m_portName;
        payload["baudRate"] = m_baudRate;
        return payload;
    }
    
    // 业务 getter
    QString connectionId() const { return m_connectionId; }
    QString portName() const { return m_portName; }
    int baudRate() const { return m_baudRate; }
    
private:
    QString m_connectionId;
    QString m_portName;
    int m_baudRate;
};

/**
 * @brief 串口断开命令
 */
class DisconnectSerialCommand : public BaseCommand
{
    Q_OBJECT
    
public:
    explicit DisconnectSerialCommand(const QString& connectionId)
        : BaseCommand("DISCONNECT_SERIAL", connectionId)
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
 * @brief 串口发送数据命令
 */
class SendSerialDataCommand : public BaseCommand
{
    Q_OBJECT
    
public:
    explicit SendSerialDataCommand(const QString& connectionId, const QByteArray& data)
        : BaseCommand("SEND_SERIAL_DATA", connectionId)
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
