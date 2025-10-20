#pragma once

#include <QObject>
#include <QTimer>
#include <QMutex>
#include <QThread>
#include <QNetworkAccessManager>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUdpSocket>
#include <QSerialPort>
#include <QWebSocket>
#include <QLoggingCategory>
#include "../../common/interfaces/ICommunicationService.h"

Q_DECLARE_LOGGING_CATEGORY(communicationService)

namespace RCS {

/**
 * @brief 连接实例
 */
class ConnectionInstance : public QObject {
    Q_OBJECT
    
public:
    explicit ConnectionInstance(const ConnectionConfig& config, QObject* parent = nullptr);
    virtual ~ConnectionInstance();
    
    // 基本操作
    virtual bool connect() = 0;
    virtual void disconnect() = 0;
    virtual bool sendMessage(const CommunicationMessage& message) = 0;
    
    // 状态查询
    ConnectionState getState() const { return m_state; }
    const ConnectionConfig& getConfig() const { return m_config; }
    QString getConnectionId() const { return m_config.connectionId; }
    
    // 统计信息
    QVariantMap getStatistics() const;
    void resetStatistics();

signals:
    void stateChanged(ConnectionState newState);
    void messageReceived(const CommunicationMessage& message);
    void messageSent(const QString& messageId, bool success);
    void errorOccurred(const QString& error);

protected:
    void setState(ConnectionState newState);
    void updateStatistics(bool sent, int bytes);
    
    ConnectionConfig m_config;
    ConnectionState m_state = ConnectionState::Disconnected;
    
    // 统计信息
    mutable QMutex m_statsMutex;
    struct Statistics {
        int messagesSent = 0;
        int messagesReceived = 0;
        int bytesSent = 0;
        int bytesReceived = 0;
        int errorCount = 0;
        QDateTime lastActivity;
        QDateTime connectedTime;
    } m_stats;
};

/**
 * @brief TCP连接实例
 */
class TcpConnectionInstance : public ConnectionInstance {
    Q_OBJECT
    
public:
    explicit TcpConnectionInstance(const ConnectionConfig& config, QObject* parent = nullptr);
    ~TcpConnectionInstance() override;
    
    bool connect() override;
    void disconnect() override;
    bool sendMessage(const CommunicationMessage& message) override;

private slots:
    void onConnected();
    void onDisconnected();
    void onReadyRead();
    void onErrorOccurred(QAbstractSocket::SocketError error);

private:
    QTcpSocket* m_socket = nullptr;
    QByteArray m_receiveBuffer;
    
    void processReceivedData();
    QByteArray serializeMessage(const CommunicationMessage& message);
    CommunicationMessage deserializeMessage(const QByteArray& data);
};

/**
 * @brief 串口连接实例
 */
class SerialConnectionInstance : public ConnectionInstance {
    Q_OBJECT
    
public:
    explicit SerialConnectionInstance(const ConnectionConfig& config, QObject* parent = nullptr);
    ~SerialConnectionInstance() override;
    
    bool connect() override;
    void disconnect() override;
    bool sendMessage(const CommunicationMessage& message) override;

private slots:
    void onReadyRead();
    void onErrorOccurred(QSerialPort::SerialPortError error);

private:
    QSerialPort* m_serialPort = nullptr;
    QByteArray m_receiveBuffer;
    
    void processReceivedData();
};

/**
 * @brief 通信服务实现
 */
class CommunicationService : public ICommunicationService {
    Q_OBJECT
    
public:
    explicit CommunicationService(QObject* parent = nullptr);
    ~CommunicationService() override;
    
    // IService接口实现
    bool initialize() override;
    void shutdown() override;
    bool isRunning() const override;
    QString getServiceName() const override { return "CommunicationService"; }
    
    // ICommunicationService接口实现
    QString createConnection(const ConnectionConfig& config) override;
    bool closeConnection(const QString& connectionId) override;
    bool sendMessage(const QString& connectionId, const CommunicationMessage& message) override;
    int broadcastMessage(const CommunicationMessage& message, const QStringList& excludeConnections = {}) override;
    ConnectionState getConnectionState(const QString& connectionId) const override;
    QList<ConnectionInfo> getAllConnections() const override;
    void setMessageFilter(const QString& connectionId, std::function<bool(const CommunicationMessage&)> filter) override;
    QVariantMap getConnectionStatistics(const QString& connectionId) const override;

private slots:
    void onConnectionStateChanged(ConnectionState newState);
    void onConnectionMessageReceived(const CommunicationMessage& message);
    void onConnectionMessageSent(const QString& messageId, bool success);
    void onConnectionError(const QString& error);
    void onHeartbeatTimer();

private:
    // 连接管理
    mutable QMutex m_connectionsMutex;
    QMap<QString, std::shared_ptr<ConnectionInstance>> m_connections;
    QMap<QString, std::function<bool(const CommunicationMessage&)>> m_messageFilters;
    
    // 心跳检测
    QTimer* m_heartbeatTimer = nullptr;
    int m_heartbeatInterval = 30000; // 30秒
    
    bool m_isRunning = false;
    
    // 辅助方法
    std::shared_ptr<ConnectionInstance> createConnectionInstance(const ConnectionConfig& config);
    void setupConnectionSignals(std::shared_ptr<ConnectionInstance> connection);
    QString generateConnectionId() const;
    void performHeartbeatCheck();
};

} // namespace RCS
