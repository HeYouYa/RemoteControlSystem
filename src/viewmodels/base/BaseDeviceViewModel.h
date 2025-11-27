#ifndef RCS_BASE_DEVICE_VIEWMODEL_H
#define RCS_BASE_DEVICE_VIEWMODEL_H

#include "BaseViewModel.h"
#include <QDateTime>

namespace RCS {

/**
 * @brief 设备专用 ViewModel 基类
 * 
 * 为所有设备相关的 ViewModel 提供设备特有功能：
 * - 设备连接状态管理
 * - 设备启用/禁用控制
 * - 设备信息管理（名称、ID）
 * - 设备状态更新机制
 * - 设备重置功能
 * 
 * 继承自 BaseViewModel，拥有所有通用功能
 * 
 * 适用于：
 * - devices/ 下的所有设备类（MotorViewModel、CameraViewModel 等）
 * - testing/ 下的通信测试类（SerialTestViewModel、UdpTestViewModel）
 */
class BaseDeviceViewModel : public BaseViewModel
{
    Q_OBJECT
    
    // 设备连接状态
    Q_PROPERTY(bool isConnected READ isConnected NOTIFY connectedChanged)
    
    // 设备启用状态
    Q_PROPERTY(bool isEnabled READ isEnabled NOTIFY enabledChanged)
    
    // 设备名称
    Q_PROPERTY(QString deviceName READ deviceName NOTIFY deviceNameChanged)
    
    // 设备唯一标识
    Q_PROPERTY(QString deviceId READ deviceId NOTIFY deviceIdChanged)
    
    // 连接状态描述
    Q_PROPERTY(QString connectionStatus READ connectionStatus NOTIFY connectionStatusChanged)
    
    // 最后更新时间
    Q_PROPERTY(QDateTime lastUpdateTime READ lastUpdateTime NOTIFY lastUpdateTimeChanged)
    
public:
    explicit BaseDeviceViewModel(QObject* parent = nullptr);
    virtual ~BaseDeviceViewModel();
    
    // ========== 属性访问器 ==========
    
    /**
     * @brief 获取设备连接状态
     * @return true 表示设备已连接
     */
    bool isConnected() const { return m_isConnected; }
    
    /**
     * @brief 获取设备启用状态
     * @return true 表示设备已启用
     */
    bool isEnabled() const { return m_isEnabled; }
    
    /**
     * @brief 获取设备名称
     * @return 设备名称（如 "主摄像头"、"左侧电机"）
     */
    QString deviceName() const { return m_deviceName; }
    
    /**
     * @brief 获取设备唯一标识
     * @return 设备 ID（如 "motor_left"、"camera_1"）
     */
    QString deviceId() const { return m_deviceId; }
    
    /**
     * @brief 获取连接状态描述
     * @return 状态描述（如 "已连接"、"连接中"、"已断开"）
     */
    QString connectionStatus() const { return m_connectionStatus; }
    
    /**
     * @brief 获取最后更新时间
     * @return 最后一次状态更新的时间
     */
    QDateTime lastUpdateTime() const { return m_lastUpdateTime; }
    
public slots:
    /**
     * @brief 连接设备
     * 
     * 子类应该重写此方法实现具体的连接逻辑
     * 重写时应该调用基类的 connectDevice()
     */
    virtual void connectDevice();
    
    /**
     * @brief 断开设备连接
     * 
     * 子类应该重写此方法实现具体的断开逻辑
     * 重写时应该调用基类的 disconnectDevice()
     */
    virtual void disconnectDevice();
    
    /**
     * @brief 启用设备
     * 
     * 启用后设备可以接收控制指令
     */
    virtual void enableDevice();
    
    /**
     * @brief 禁用设备
     * 
     * 禁用后设备不响应控制指令（但保持连接）
     */
    virtual void disableDevice();
    
    /**
     * @brief 重置设备到初始状态
     * 
     * 子类应该重写此方法实现具体的重置逻辑
     */
    virtual void resetDevice();
    
    /**
     * @brief 更新设备状态
     * 
     * 子类应该重写此方法实现具体的状态读取逻辑
     * 重写时应该调用 updateLastUpdateTime()
     */
    virtual void updateStatus();
    
signals:
    /**
     * @brief 连接状态变化信号
     */
    void connectedChanged();
    
    /**
     * @brief 启用状态变化信号
     */
    void enabledChanged();
    
    /**
     * @brief 设备名称变化信号
     */
    void deviceNameChanged();
    
    /**
     * @brief 设备 ID 变化信号
     */
    void deviceIdChanged();
    
    /**
     * @brief 连接状态描述变化信号
     */
    void connectionStatusChanged();
    
    /**
     * @brief 最后更新时间变化信号
     */
    void lastUpdateTimeChanged();
    
    /**
     * @brief 设备状态已更新信号
     */
    void deviceStatusUpdated();
    
protected:
    /**
     * @brief 设置设备连接状态
     * @param connected 是否已连接
     */
    void setConnected(bool connected);
    
    /**
     * @brief 设置设备启用状态
     * @param enabled 是否已启用
     */
    void setEnabled(bool enabled);
    
    /**
     * @brief 设置设备名称
     * @param name 设备名称
     */
    void setDeviceName(const QString& name);
    
    /**
     * @brief 设置设备 ID
     * @param id 设备唯一标识
     */
    void setDeviceId(const QString& id);
    
    /**
     * @brief 设置连接状态描述
     * @param status 状态描述
     */
    void setConnectionStatus(const QString& status);
    
    /**
     * @brief 更新最后更新时间为当前时间
     */
    void updateLastUpdateTime();
    
private:
    bool m_isConnected;             ///< 设备连接状态
    bool m_isEnabled;               ///< 设备启用状态
    QString m_deviceName;           ///< 设备名称
    QString m_deviceId;             ///< 设备唯一标识
    QString m_connectionStatus;     ///< 连接状态描述
    QDateTime m_lastUpdateTime;     ///< 最后更新时间
};

} // namespace RCS

#endif // RCS_BASE_DEVICE_VIEWMODEL_H

