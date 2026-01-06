#ifndef RCS_SERIAL_CONNECTION_INSTANCE_H
#define RCS_SERIAL_CONNECTION_INSTANCE_H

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

    /**
     * @brief 原始数据接收信号
     * @param data 原始字节数据
     */
    void rawDataReceived(const QByteArray& data);
    
    /**
     * @brief 电机数据解码完成信号
     * @param connectionId 连接ID
     * @param units 解码后的数据单元列表
     */
    void motorDataUnitsDecoded(const QString& connectionId, const QList<ProtocolDataUnit>& units);
    
    /**
     * @brief 油缸数据解码完成信号
     * @param connectionId 连接ID
     * @param units 解码后的数据单元列表
     */
    void cylinderDataUnitsDecoded(const QString& connectionId, const QList<ProtocolDataUnit>& units);
    
    /**
     * @brief 轨迹反馈数据解码完成信号
     * @param status 执行状态 (0x01=Completed, 0x02=InitCompleted)
     */
    void trajectoryFeedbackReceived(quint8 status);
    
    /**
     * @brief 请求发送消息信号（内部使用）
     * @param message 待发送的消息
     */
    void sendMessageRequested(const CommunicationMessage& message);

    /**
     * @brief 请求连接信号（内部使用）
     * @param config 串口配置
     */
    void connectRequested(const SerialPortConfig& config);

private slots:
    void onPortOpened(bool success, const QString& errorMessage);
    void onSerialErrorOccurred(QSerialPort::SerialPortError error);
    void onSerialPortStatusChanged(bool isOpen);
    void onMessageDecoded(const CommunicationMessage& message);
    void onProtocolError(const QString& error);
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
    QTimer* m_reconnectTimer = nullptr;
    
    // 重连相关
    int m_reconnectAttempts = 0;
    bool m_shouldReconnect = false;
    
    // 线程安全
    mutable QMutex m_mutex;
    
    // 辅助方法
    void setState(ConnectionState newState);
    void startReconnect();
    void stopReconnect();
    SerialPortConfig createSerialConfig() const;
    QString stateToString(ConnectionState state) const;
};

} // namespace RCS

#endif // RCS_SERIAL_CONNECTION_INSTANCE_H
