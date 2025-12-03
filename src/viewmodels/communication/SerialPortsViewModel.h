#ifndef RCS_SERIAL_PORTS_VIEWMODEL_H
#define RCS_SERIAL_PORTS_VIEWMODEL_H

#include "../base/BaseMultiDeviceViewModel.h"
#include <QJsonArray>
#include <QLoggingCategory>

Q_DECLARE_LOGGING_CATEGORY(serialPortsViewModel)

namespace RCS {

// 前向声明
class CommunicationService;

/**
 * @brief 多串口管理 ViewModel
 * 
 * 继承 BaseMultiDeviceViewModel，管理多个串口连接的状态、配置和数据收发。
 * 
 * 功能：
 * - 多串口连接管理（添加/移除/配置）
 * - 连接控制（连接/断开/批量操作）
 * - 数据收发（字节数组/十六进制字符串）
 * - 通信统计（发送/接收字节数、包数、错误数）
 * - 可用端口扫描
 * - 配置序列化（JSON）
 * 
 * Requirements: 1.1, 1.5, 1.6, 2.1-2.5, 3.1-3.5, 7.1-7.4, 8.1-8.3, 9.1-9.2
 */
class SerialPortsViewModel : public BaseMultiDeviceViewModel
{
    Q_OBJECT
    
    // ========== 可用端口 ==========
    Q_PROPERTY(QStringList availablePorts READ availablePorts NOTIFY availablePortsChanged)
    
public:
    explicit SerialPortsViewModel(int maxConnections = DEFAULT_MAX_CONNECTIONS, QObject* parent = nullptr);
    ~SerialPortsViewModel() override;
    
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
    
    // ========== 属性访问器 ==========
    
    /**
     * @brief 获取可用串口列表
     */
    QStringList availablePorts() const { return m_availablePorts; }
    
    // ========== 连接管理 ==========
    
    /**
     * @brief 添加新连接
     * @param config 连接配置 (portName, baudRate, dataBits, stopBits, parity)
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
     * @brief 连接指定串口
     * @param index 连接索引
     */
    Q_INVOKABLE void connectDevice(int index);
    
    /**
     * @brief 断开指定串口
     * @param index 连接索引
     */
    Q_INVOKABLE void disconnectDevice(int index);
    
    /**
     * @brief 连接所有已配置的串口
     */
    Q_INVOKABLE void connectAll();
    
    /**
     * @brief 断开所有活动连接
     */
    Q_INVOKABLE void disconnectAll();
    
    // ========== 数据收发 ==========
    
    /**
     * @brief 发送数据
     * @param index 连接索引
     * @param data 要发送的数据
     * @return 发送是否成功
     */
    Q_INVOKABLE bool sendData(int index, const QByteArray& data);
    
    /**
     * @brief 发送十六进制字符串
     * @param index 连接索引
     * @param hexString 十六进制字符串（如 "48 65 6C 6C 6F"）
     * @return 发送是否成功
     */
    Q_INVOKABLE bool sendHexString(int index, const QString& hexString);
    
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
    
    // ========== 端口扫描 ==========
    
    /**
     * @brief 刷新可用端口列表
     */
    Q_INVOKABLE void refreshAvailablePorts();
    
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
     * @brief 可用端口列表变化信号
     */
    void availablePortsChanged();
    
    /**
     * @brief 接收到数据信号
     * @param index 连接索引
     * @param data 接收到的数据
     */
    void dataReceived(int index, const QByteArray& data);
    
    /**
     * @brief 数据发送完成信号
     * @param index 连接索引
     * @param data 发送的数据
     * @param success 是否成功
     */
    void dataSent(int index, const QByteArray& data, bool success);
    
    // ========== 兼容信号 ==========
    void serialPortStatesChanged();
    void serialPortStateChanged(int index);
    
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
     * @brief 验证波特率是否有效
     * @param rate 波特率
     * @return 是否有效
     */
    bool isValidBaudRate(int rate) const;
    
    /**
     * @brief 验证数据位是否有效
     * @param bits 数据位
     * @return 是否有效
     */
    bool isValidDataBits(int bits) const;
    
    /**
     * @brief 验证停止位是否有效
     * @param bits 停止位
     * @return 是否有效
     */
    bool isValidStopBits(int bits) const;
    
    /**
     * @brief 验证校验位是否有效
     * @param parity 校验位
     * @return 是否有效
     */
    bool isValidParity(const QString& parity) const;
    
    /**
     * @brief 更新已连接计数
     */
    void updateConnectedCount();
    
    // ========== 成员变量 ==========
    CommunicationService* m_communicationService = nullptr;
    QStringList m_availablePorts;
    QStringList m_connectionIds;  // index -> connectionId 映射
};

} // namespace RCS

#endif // RCS_SERIAL_PORTS_VIEWMODEL_H
