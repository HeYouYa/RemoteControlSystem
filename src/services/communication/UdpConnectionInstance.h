#pragma once

#include <QObject>
#include <QThread>
#include <QTimer>
#include <QLoggingCategory>
#include <QDateTime>
#include <QHostAddress>
#include <QMutex>
#include "../../common/types/CoreTypes.h"
#include "../../infrastructure/udp/UdpManager.h"

Q_DECLARE_LOGGING_CATEGORY(udpConnection)

namespace RCS {

class UdpConnectionInstance : public QObject {
    Q_OBJECT
public:
    explicit UdpConnectionInstance(const ConnectionConfig& config, QObject* parent = nullptr);
    ~UdpConnectionInstance() override;

    bool connect();
    void disconnect();
    bool sendMessage(const CommunicationMessage& message);

    ConnectionState getState() const { return m_state; }
    ConnectionConfig getConfig() const { return m_config; }
    QString getConnectionId() const { return m_config.connectionId; }
    void setMessageFilter(std::function<bool(const CommunicationMessage&)> filter);

signals:
    void stateChanged(ConnectionState newState);
    void messageReceived(const CommunicationMessage& message);
    void messageSent(const QString& messageId, const QByteArray& payload, bool success);
    void errorOccurred(const QString& error);
    
    // 内部信号：用于跨线程通信
    void bindRequested(const UdpConfig& config);
    void sendDatagramRequested(const QByteArray& data, const QHostAddress& address, quint16 port, const QString& messageId);

private slots:
    void onSocketBound(bool success, const QString& errorMessage);
    void onDatagramReceived(const QByteArray& data, const QHostAddress& senderAddress, quint16 senderPort);
    void onDatagramSent(const QString& messageId, const QByteArray& data, bool success);
    void onSocketError(QAbstractSocket::SocketError error);
    void onSocketStatusChanged(bool isBound);

private:
    ConnectionConfig m_config;
    ConnectionState m_state = ConnectionState::Disconnected;

    // Worker 线程和 UDP 管理器
    QThread* m_workerThread = nullptr;
    UdpManager* m_udpManager = nullptr;
    
    // 远程地址配置
    QHostAddress m_remoteAddress;
    quint16 m_remotePort = 0;

    std::function<bool(const CommunicationMessage&)> m_messageFilter;
    mutable QMutex m_mutex;

    void setState(ConnectionState s);
    UdpConfig createUdpConfig() const;
    QString stateToString(ConnectionState state) const;
};

} // namespace RCS
