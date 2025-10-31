#pragma once

#include <QObject>
#include <QTimer>
#include <QMutex>
#include <QLoggingCategory>
#include <QThread>
#include "../../common/types/CoreTypes.h"
#include "../../infrastructure/serialport/SerialPortManager.h"
#include "../../infrastructure/serialport/MessageProtocol.h"

Q_DECLARE_LOGGING_CATEGORY(serialConnection)

namespace RCS {

/**
 * @brief 串口连接实例
 * 
 * 封装串口通信的具体实现，包括连接管理、消息收发等
 */
class SerialConnectionInstance : public QObject
{
    Q_OBJECT

public:
    explicit SerialConnectionInstance(const ConnectionConfig& config, QObject* parent = nullptr);
    ~SerialConnectionInstance() override;

    /**
     * @brief 建立连接
     * @return 是否成功
     */
    bool connect();

    /**
     * @brief 断开连接
     */
    void disconnect();

    /**
     * @brief 发送消息
     * @param message 要发送的消息
     * @return 是否成功
     */
    bool sendMessage(const CommunicationMessage& message);

    /**
     * @brief 获取连接状态
     * @return 连接状态
     */
    ConnectionState getState() const { return m_state; }

    /**
     * @brief 获取连接配置
     * @return 连接配置
     */
    ConnectionConfig getConfig() const { return m_config; }

    /**
     * @brief 获取连接ID
     * @return 连接ID
     */
    QString getConnectionId() const { return m_config.connectionId; }

    /**
     * @brief 获取统计信息
     * @return 统计信息
     */
    QVariantMap getStatistics() const;

    /**
     * @brief 重置统计信息
     */
    void resetStatistics();

    /**
     * @brief 设置消息过滤器
     * @param filter 过滤器函数
     */
    void setMessageFilter(std::function<bool(const CommunicationMessage&)> filter);

signals:
    /**
     * @brief 连接状态变化信号
     * @param newState 新状态
     */
    void stateChanged(ConnectionState newState);

    /**
     * @brief 消息接收信号
     * @param message 接收到的消息
     */
    void messageReceived(const CommunicationMessage& message);

    /**
     * @brief 消息发送完成信号
     * @param messageId 消息ID
     * @param success 是否成功
     */
    void messageSent(const QString& messageId, const QByteArray& payload, bool success);

    /**
     * @brief 连接错误信号
     * @param error 错误信息
     */
    void errorOccurred(const QString& error);

private slots:
    void onSerialDataReceived();
    void onSerialErrorOccurred(QSerialPort::SerialPortError error);
    void onSerialPortStatusChanged(bool isOpen);
    void onMessageDecoded(const CommunicationMessage& message);
    void onProtocolError(const QString& error);
    void onHeartbeatTimer();
    void onReconnectTimer();

private:
    // 配置和状态
    ConnectionConfig m_config;
    ConnectionState m_state = ConnectionState::Disconnected;
    
    // 核心组件
    SerialPortManager* m_serialManager = nullptr;
    MessageProtocol* m_protocol = nullptr;
    QThread* m_workerThread = nullptr; // 专用工作线程
    
    // 定时器
    QTimer* m_heartbeatTimer = nullptr;
    QTimer* m_reconnectTimer = nullptr;
    
    // 消息过滤器
    std::function<bool(const CommunicationMessage&)> m_messageFilter;
    
    // 统计信息
    struct Statistics {
        int messagesSent = 0;
        int messagesReceived = 0;
        int bytesSent = 0;
        int bytesReceived = 0;
        int errorCount = 0;
        int reconnectCount = 0;
        QDateTime connectedTime;
        QDateTime lastActivity;
        QDateTime lastHeartbeat;
    } m_stats;
    
    // 重连相关
    int m_reconnectAttempts = 0;
    bool m_shouldReconnect = false;
    
    // 线程安全
    mutable QMutex m_mutex;
    
    // 辅助方法
    void setState(ConnectionState newState);
    void updateStatistics(bool sent, int bytes);
    void startHeartbeat();
    void stopHeartbeat();
    void startReconnect();
    void stopReconnect();
    void sendHeartbeatMessage();
    SerialPortConfig createSerialConfig() const;
    QString stateToString(ConnectionState state) const;

    // 工具：在工作线程中调用成员对象方法
    template <typename Func, typename... Args>
    auto invokeInWorker(Func func, Args&&... args) const -> decltype((m_serialManager->*func)(std::forward<Args>(args)...)) {
        using ReturnT = decltype((m_serialManager->*func)(std::forward<Args>(args)...));
        ReturnT result{};
        QMetaObject::invokeMethod(m_serialManager, [this, &result, func, &args...](){
            result = (m_serialManager->*func)(std::forward<Args>(args)...);
        }, Qt::BlockingQueuedConnection);
        return result;
    }
};

} // namespace RCS
