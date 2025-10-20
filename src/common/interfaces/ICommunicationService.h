#pragma once

#include <QObject>
#include <QString>
#include <QByteArray>
#include <QVariantMap>
#include <memory>
#include "IService.h"
#include "../types/CoreTypes.h"

namespace RCS {

/**
 * @brief 通信协议类型
 */
enum class ProtocolType {
    TCP = 0,
    UDP,
    SerialPort,
    WebSocket,
    HTTP,
    Custom
};

/**
 * @brief 通信消息
 */
struct CommunicationMessage {
    QString messageId;           // 消息ID
    QString sourceId;            // 发送方ID
    QString targetId;            // 接收方ID
    QString messageType;         // 消息类型
    QByteArray payload;          // 消息载荷
    QVariantMap headers;         // 消息头
    QDateTime timestamp;         // 时间戳
    int priority = 0;            // 优先级
    
    CommunicationMessage() = default;
};

/**
 * @brief 连接配置
 */
struct ConnectionConfig {
    QString connectionId;        // 连接ID
    ProtocolType protocol;       // 协议类型
    QString host;                // 主机地址
    int port = 0;                // 端口号
    QVariantMap parameters;      // 协议特定参数
    int timeout = 5000;          // 超时时间(ms)
    int retryCount = 3;          // 重试次数
    bool autoReconnect = true;   // 自动重连
    
    ConnectionConfig() : protocol(ProtocolType::TCP) {}
};

/**
 * @brief 通信服务接口
 */
class ICommunicationService : public IService {
    Q_OBJECT
    
public:
    explicit ICommunicationService(QObject* parent = nullptr) : IService(parent) {}
    virtual ~ICommunicationService() = default;
    
    /**
     * @brief 创建连接
     * @param config 连接配置
     * @return 连接ID，失败返回空字符串
     */
    virtual QString createConnection(const ConnectionConfig& config) = 0;
    
    /**
     * @brief 关闭连接
     * @param connectionId 连接ID
     * @return 是否成功
     */
    virtual bool closeConnection(const QString& connectionId) = 0;
    
    /**
     * @brief 发送消息
     * @param connectionId 连接ID
     * @param message 消息
     * @return 是否成功发送
     */
    virtual bool sendMessage(const QString& connectionId, const CommunicationMessage& message) = 0;
    
    /**
     * @brief 广播消息
     * @param message 消息
     * @param excludeConnections 排除的连接ID列表
     * @return 成功发送的连接数量
     */
    virtual int broadcastMessage(const CommunicationMessage& message, const QStringList& excludeConnections = {}) = 0;
    
    /**
     * @brief 获取连接状态
     * @param connectionId 连接ID
     * @return 连接状态
     */
    virtual ConnectionState getConnectionState(const QString& connectionId) const = 0;
    
    /**
     * @brief 获取所有连接信息
     * @return 连接信息列表
     */
    virtual QList<ConnectionInfo> getAllConnections() const = 0;
    
    /**
     * @brief 设置消息过滤器
     * @param connectionId 连接ID
     * @param filter 过滤器函数
     */
    virtual void setMessageFilter(const QString& connectionId, std::function<bool(const CommunicationMessage&)> filter) = 0;
    
    /**
     * @brief 获取连接统计信息
     * @param connectionId 连接ID
     * @return 统计信息
     */
    virtual QVariantMap getConnectionStatistics(const QString& connectionId) const = 0;

signals:
    /**
     * @brief 连接状态变化信号
     * @param connectionId 连接ID
     * @param state 新状态
     */
    void connectionStateChanged(const QString& connectionId, ConnectionState state);
    
    /**
     * @brief 消息接收信号
     * @param connectionId 连接ID
     * @param message 接收到的消息
     */
    void messageReceived(const QString& connectionId, const CommunicationMessage& message);
    
    /**
     * @brief 消息发送完成信号
     * @param connectionId 连接ID
     * @param messageId 消息ID
     * @param success 是否成功
     */
    void messageSent(const QString& connectionId, const QString& messageId, bool success);
    
    /**
     * @brief 连接错误信号
     * @param connectionId 连接ID
     * @param error 错误信息
     */
    void connectionError(const QString& connectionId, const QString& error);
};

} // namespace RCS

Q_DECLARE_METATYPE(RCS::ProtocolType)
Q_DECLARE_METATYPE(RCS::CommunicationMessage)
Q_DECLARE_METATYPE(RCS::ConnectionConfig)
