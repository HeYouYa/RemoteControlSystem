#pragma once

#include <QObject>
#include <QUdpSocket>
#include <QThread>
#include <QLoggingCategory>
#include <QDateTime>
#include <QHostAddress>
#include <QMutex>
#include "../../common/types/CoreTypes.h"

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
    QVariantMap getStatistics() const;
    void setMessageFilter(std::function<bool(const CommunicationMessage&)> filter);

signals:
    void stateChanged(ConnectionState newState);
    void messageReceived(const CommunicationMessage& message);
    void messageSent(const QString& messageId, const QByteArray& payload, bool success);
    void errorOccurred(const QString& error);

private slots:
    void onReadyRead();
    void onSocketError(QAbstractSocket::SocketError error);

private:
    ConnectionConfig m_config;
    ConnectionState m_state = ConnectionState::Disconnected;

    // Worker
    QThread* m_workerThread = nullptr;
    QUdpSocket* m_socket = nullptr;
    QHostAddress m_remoteAddress;
    quint16 m_remotePort = 0;

    std::function<bool(const CommunicationMessage&)> m_messageFilter;

    struct Statistics {
        int messagesSent = 0;
        int messagesReceived = 0;
        qint64 bytesSent = 0;
        qint64 bytesReceived = 0;
        int errorCount = 0;
        QDateTime connectedTime;
        QDateTime lastActivity;
    } m_stats;

    mutable QMutex m_mutex;

    void setState(ConnectionState s);
};

} // namespace RCS


