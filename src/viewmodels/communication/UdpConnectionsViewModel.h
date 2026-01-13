#ifndef RCS_UDP_CONNECTIONS_VIEWMODEL_H
#define RCS_UDP_CONNECTIONS_VIEWMODEL_H

#include "../base/BaseMultiDeviceViewModel.h"
#include <QJsonArray>
#include <QLoggingCategory>

Q_DECLARE_LOGGING_CATEGORY(udpConnectionsViewModel)

namespace RCS {

// 前向声明
class CommunicationService;

/**
 * @brief 多 UDP 连接管理 ViewModel
 * 
 * 继承 BaseMultiDeviceViewModel，管理多个 UDP 连接的状态、配置和数据收发。
 * 
 * 功能：
 * - 多 UDP 连接管理（添加/移除/配置）
 * - 连接控制（绑定/关闭/批量操作）
 * - 数据收发（数据报发送/接收）
 * - 通信统计（发送/接收字节数、数据报数、错误数）
 * - 配置序列化（JSON）
 * 
 */
class UdpConnectionsViewModel : public BaseMultiDeviceViewModel
{
    Q_OBJECT
    
public:
    explicit UdpConnectionsViewModel(int maxConnections = DEFAULT_MAX_CONNECTIONS, QObject* parent = nullptr);
    ~UdpConnectionsViewModel() override;
    
    // ========== 常量 ==========
    static constexpr int DEFAULT_MAX_CONNECTIONS = 4;
    
    // ========== 依赖注入 ==========
    
    /**
     * @brief 设置通信服务
     * @param service 通信服务实例
     */
    void setCommunicationService(CommunicationService* service);
    
    // ========== 重写基类方法 ==========
    void initialize() override;
    void cleanup() override;
    void refreshDevices() override;

    // ========== 连接管理 ==========
    
    /**
     * @brief 添加新连接
     * @param config 连接配置 (localAddress, localPort, remoteAddress, remotePort)
     * @return 新连接的索引，失败返回 -1
     */
    Q_INVOKABLE int addConnection(const QVariantMap& config);
    
    /**
     * @brief 移除连接
     * @param index 连接索引
     * @return 是否成功
     */
    Q_INVOKABLE bool removeConnection(int index);
    
    /**
     * @brief 设置连接配置
     * @param index 连接索引
     * @param config 新配置
     * @return 是否成功
     */
    Q_INVOKABLE bool setConnectionConfig(int index, const QVariantMap& config);
    
    /**
     * @brief 获取连接配置
     * @param index 连接索引
     * @return 配置 QVariantMap，无效索引返回空
     */
    Q_INVOKABLE QVariantMap getConnectionConfig(int index) const;
    
    // ========== 连接控制 ==========
    
    /**
     * @brief 绑定指定 UDP 端口
     * @param index 连接索引
     */
    Q_INVOKABLE void connectDevice(int index);
    
    /**
     * @brief 关闭指定 UDP 套接字
     * @param index 连接索引
     */
    Q_INVOKABLE void disconnectDevice(int index);
    
    /**
     * @brief 绑定所有已配置的 UDP 端口
     */
    Q_INVOKABLE void connectAll();
    
    /**
     * @brief 关闭所有活动连接
     */
    Q_INVOKABLE void disconnectAll();
    
    // ========== 数据收发 ==========
    
    /**
     * @brief 发送数据报到默认远程地址
     * @param index 连接索引
     * @param data 要发送的数据
     * @return 发送是否成功
     */
    Q_INVOKABLE bool sendDatagram(int index, const QByteArray& data);
    
    /**
     * @brief 发送数据报到指定地址
     * @param index 连接索引
     * @param data 要发送的数据
     * @param address 目标地址
     * @param port 目标端口
     * @return 发送是否成功
     */
    Q_INVOKABLE bool sendDatagram(int index, const QByteArray& data, 
                                   const QString& address, int port);
    
    /**
     * @brief 发送数据报到指定地址（QString 版本，用于 QML）
     * @param index 连接索引
     * @param data 要发送的数据（QString，会转换为 Latin1 以保留二进制数据）
     * @param address 目标地址
     * @param port 目标端口
     * @return 发送是否成功
     */
    Q_INVOKABLE bool sendDatagramString(int index, const QString& data, 
                                        const QString& address, int port);
    
    // ========== 统计管理 ==========
    
    /**
     * @brief 重置指定连接的统计
     * @param index 连接索引
     */
    Q_INVOKABLE void resetStatistics(int index);
    
    /**
     * @brief 重置所有连接的统计
     */
    Q_INVOKABLE void resetAllStatistics();
    
    // ========== 配置序列化 ==========
    
    /**
     * @brief 将所有连接配置序列化为 JSON 数组
     * @return JSON 数组
     */
    Q_INVOKABLE QJsonArray toJson() const;
    
    /**
     * @brief 从 JSON 数组恢复所有连接配置
     * @param json JSON 数组
     * @return 解析是否成功
     */
    Q_INVOKABLE bool fromJson(const QJsonArray& json);
    
signals:
    /**
     * @brief 接收到数据报信号
     * @param index 连接索引
     * @param data 接收到的数据
     * @param senderAddress 发送方地址
     * @param senderPort 发送方端口
     */
    void datagramReceived(int index, const QByteArray& data, 
                          const QString& senderAddress, int senderPort);
    
    /**
     * @brief 数据报发送完成信号
     * @param index 连接索引
     * @param data 发送的数据
     * @param success 是否成功
     */
    void datagramSent(int index, const QByteArray& data, bool success);
    
    // ========== 兼容信号 ==========
    void udpConnectionStatesChanged();
    void udpConnectionStateChanged(int index);
    
protected:
    /**
     * @brief 创建默认设备状态
     * @param deviceId 设备ID
     * @return 默认状态 QVariantMap
     */
    QVariantMap createDefaultDeviceState(int deviceId) const override;
    
private slots:
    /**
     * @brief 处理连接状态变化
     * @param connectionId 连接ID
     * @param state 新状态
     */
    void onConnectionStateChanged(const QString& connectionId, int state);
    
    /**
     * @brief 处理连接错误
     * @param connectionId 连接ID
     * @param error 错误信息
     */
    void onConnectionError(const QString& connectionId, const QString& error);
    
    /**
     * @brief 处理消息接收
     * @param connectionId 连接ID
     * @param data 接收到的数据
     */
    void onMessageReceived(const QString& connectionId, const QByteArray& data);
    
private:
    // ========== 辅助方法 ==========
    
    /**
     * @brief 更新连接状态
     * @param index 连接索引
     */
    void updateConnectionState(int index);
    
    /**
     * @brief 根据连接ID查找索引
     * @param connectionId 连接ID
     * @return 索引，未找到返回 -1
     */
    int findIndexByConnectionId(const QString& connectionId) const;
    
    /**
     * @brief 检查索引是否有效
     * @param index 索引
     * @return 是否有效
     */
    bool isValidIndex(int index) const;
    
    /**
     * @brief 验证端口是否有效
     * @param port 端口号
     * @return 是否有效 (0-65535)
     */
    bool isValidPort(int port) const;
    
    /**
     * @brief 验证地址是否有效
     * @param address IP 地址字符串
     * @return 是否有效
     */
    bool isValidAddress(const QString& address) const;
    
    /**
     * @brief 更新已连接计数
     */
    void updateConnectedCount();
    
    // ========== 成员变量 ==========
    CommunicationService* m_communicationService = nullptr;
    QStringList m_connectionIds;  // index -> connectionId 映射
};

} // namespace RCS

#endif // RCS_UDP_CONNECTIONS_VIEWMODEL_H
