#pragma once

#include <QTimer>
#include <QMutex>
#include <QMap>
#include <QPointer>
#include <QLoggingCategory>
#include <QJsonObject>
#include <memory>
#include "../../common/base/BaseService.h"
#include "../../common/types/CoreTypes.h"
#include "../../core/event/EventBus.h"
#include "SerialConnectionInstance.h"
#include "UdpConnectionInstance.h"

Q_DECLARE_LOGGING_CATEGORY(communicationService)

namespace RCS {

/**
 * @brief 通信服务配置参数
 */
struct CommunicationConfig {
    int timeout = 5000;              // 超时时间(ms)
    int maxRetry = 3;                // 最大重试次数
    int retryInterval = 1000;        // 重试间隔(ms)
    int maxBandwidth = 1048576;      // 最大带宽(bytes/s)
    
    // 串口配置
    int serialBaudRate = 115200;
    int serialDataBits = 8;
    int serialStopBits = 1;
    
    // UDP配置
    int udpBufferSize = 8192;
    int udpMaxPacketSize = 1472;
    
    CommunicationConfig() = default;
};

/**
 * @brief 通信服务
 *
 * 统一管理所有通信连接（串口、UDP等），提供高层次的通信抽象。
 *
 * 主要职责：
 * 1. 连接生命周期管理（创建、销毁、状态管理）
 * 2. 消息收发管理（发送、接收、回调）
 * 3. 设备数据分发（按设备类型分发已解析的数据）
 * 4. 事件发布与信号转发（EventBus + Qt信号）
 * 5. 底层组件协调（SerialConnectionInstance、MessageProtocol等）
 * 6. 配置管理（支持热更新）
 */
class CommunicationService : public BaseService
{
    Q_OBJECT
    
public:
    explicit CommunicationService(QObject* parent = nullptr);
    ~CommunicationService();
    
    // ========== 配置管理 ==========
    /**
     * @brief 重新加载通信配置（支持热更新）
     * @return 加载是否成功
     */
    bool reloadCommunicationConfigs();
    
    /**
     * @brief 获取当前通信配置
     * @return 当前配置
     */
    CommunicationConfig getCurrentConfig() const;
    
    // ========== 连接管理 ==========
    QString createConnection(const ConnectionConfig& config);
    bool closeConnection(const QString& connectionId);
    bool hasConnection(const QString& connectionId) const;
    bool connectConnection(const QString& connectionId);
    ConnectionState getConnectionState(const QString& connectionId) const;
    QList<ConnectionInfo> getAllConnections() const;
    
    // ========== 消息收发 ==========
    bool sendMessage(const QString& connectionId, const CommunicationMessage& message);
    int sendBatchMessages(const QString& connectionId, const QList<CommunicationMessage>& messages);
    
    // ========== 消息回调管理 ==========
    QString registerMessageCallback(
        const QString& connectionId,
        QObject* receiver,
        std::function<void(const CommunicationMessage&)> callback);
    void unregisterMessageCallback(const QString& callbackId);
    
    // ========== 设备数据回调接口 ==========
    /**
     * @brief 注册电机数据回调
     * @param callback 回调函数
     * @return 回调ID
     */
    QString registerMotorDataCallback(
        std::function<void(const QString&, const QList<ProtocolDataUnit>&)> callback);
    
    /**
     * @brief 注册油缸数据回调
     * @param callback 回调函数
     * @return 回调ID
     */
    QString registerCylinderDataCallback(
        std::function<void(const QString&, const QList<ProtocolDataUnit>&)> callback);
    
    /**
     * @brief 注册相机数据回调
     * @param callback 回调函数
     * @return 回调ID
     */
    QString registerCameraDataCallback(
        std::function<void(const QString&, const QByteArray&)> callback,
        const QString& connectionId = QString());
    
    /**
     * @brief 取消设备数据回调
     * @param callbackId 回调ID
     */
    void unregisterDeviceDataCallback(const QString& callbackId);

signals:
    /**
     * @brief 连接状态变化信号
     * @param connectionId 连接ID
     * @param connected 是否已连接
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
    
    /**
     * @brief 配置更新信号
     */
    void configurationUpdated();
    
    /**
     * @brief 轨迹执行反馈信号
     * @param status 执行状态 (0x01=Completed, 0x02=InitCompleted)
     */
    void trajectoryFeedbackReceived(quint8 status);

private slots:
    void onConnectionStateChanged(ConnectionState newState);
    void onConnectionMessageReceived(const CommunicationMessage& message);
    void onConnectionMessageSent(const QString& messageId, const QByteArray& payload, bool success);
    void onConnectionError(const QString& error);
    
    // 设备数据槽函数
    void onMotorDataUnitsDecoded(const QString& connectionId, const QList<ProtocolDataUnit>& units);
    void onCylinderDataUnitsDecoded(const QString& connectionId, const QList<ProtocolDataUnit>& units);
    void onTrajectoryFeedbackReceived(quint8 status);

protected:
    // 实现 BaseService 的虚函数
    bool doInitialize() override;
    bool doStart() override;
    void doStop() override;
    void doShutdown() override;

private:
    // ========== 配置管理 ==========
    /**
     * @brief 订阅配置重载事件
     * @note 订阅 "config.reloaded.serialport" 事件，当串口配置更新时存储新配置用于下次连接
     */
    void subscribeToConfigEvents();
    
    /**
     * @brief 从 ConfigurationManager 加载配置
     * @return 加载是否成功
     */
    bool loadConfigFromManager();
    
    /**
     * @brief 应用配置到服务
     * @param config 配置对象
     * @return 应用是否成功
     */
    bool applyConfiguration(const CommunicationConfig& config);
    
    /**
     * @brief 从 JSON 解析配置
     * @param json JSON 配置对象
     * @return 解析后的配置
     */
    CommunicationConfig parseConfigFromJson(const QJsonObject& json) const;
    
    // 当前配置
    CommunicationConfig m_currentConfig;
    mutable QMutex m_configMutex;
    
    // ========== 连接管理 ==========
    mutable QMutex m_connectionsMutex;
    QMap<QString, std::shared_ptr<SerialConnectionInstance>> m_connections;
    QMap<QString, std::shared_ptr<UdpConnectionInstance>> m_udpConnections;
    
    // ========== 回调管理 ==========
    struct CallbackInfo {
        QString connectionId;
        QPointer<QObject> receiver;  // 使用 QPointer 自动处理对象销毁
        std::function<void(const CommunicationMessage&)> callback;
    };
    QMap<QString, CallbackInfo> m_messageCallbacks;  // callbackId -> CallbackInfo
    
    // 设备数据回调管理
    struct DeviceDataCallbackInfo {
        std::function<void(const QString&, const QList<ProtocolDataUnit>&)> callback;
    };
    QMap<QString, DeviceDataCallbackInfo> m_motorDataCallbacks;     // callbackId -> callback
    QMap<QString, DeviceDataCallbackInfo> m_cylinderDataCallbacks;  // callbackId -> callback
    
    // 相机数据回调管理
    struct CameraDataCallbackInfo {
        QString connectionId;  // 如果为空表示接受所有连接的数据
        std::function<void(const QString&, const QByteArray&)> callback;
    };
    QMap<QString, CameraDataCallbackInfo> m_cameraDataCallbacks;    // callbackId -> callback
    
    mutable QMutex m_deviceDataCallbacksMutex;
    
    // ========== 辅助方法 ==========
    bool createConnectionObject(const ConnectionConfig& config);  // 只创建连接对象，不建立连接
    std::shared_ptr<SerialConnectionInstance> createSerialConnection(const ConnectionConfig& config);
    void setupConnectionSignals(std::shared_ptr<SerialConnectionInstance> connection);
    QString generateConnectionId(CommunicationType type) const;
    ConnectionInfo createConnectionInfo(std::shared_ptr<SerialConnectionInstance> connection) const;
    bool validateConnectionConfig(const ConnectionConfig& config) const;
};

} // namespace RCS
