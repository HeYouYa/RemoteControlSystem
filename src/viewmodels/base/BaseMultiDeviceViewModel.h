#ifndef RCS_BASE_MULTI_DEVICE_VIEWMODEL_H
#define RCS_BASE_MULTI_DEVICE_VIEWMODEL_H

#include "BaseViewModel.h"
#include <QVariantList>
#include <QVariantMap>

namespace RCS {

/**
 * @brief 多设备管理 ViewModel 基类
 * 
 * 为管理多个同类设备的 ViewModel 提供通用功能：
 * - 设备状态列表管理
 * - 设备数量统计（总数/已连接数）
 * - 单个设备状态查询
 * - 设备列表刷新
 * - 状态消息
 * 
 * 继承自 BaseViewModel，拥有所有通用功能
 * 
 * 适用于：
 * - MotorsViewModel (多电机)
 * - CylindersViewModel (多油缸)
 * - CamerasViewModel (多相机)
 * - JoysticksViewModel (多手柄)
 */
class BaseMultiDeviceViewModel : public BaseViewModel
{
    Q_OBJECT
    
    // 所有设备状态列表
    Q_PROPERTY(QVariantList deviceStates READ deviceStates NOTIFY deviceStatesChanged)
    
    // 设备总数
    Q_PROPERTY(int deviceCount READ deviceCount NOTIFY deviceCountChanged)
    
    // 已连接设备数
    Q_PROPERTY(int connectedCount READ connectedCount NOTIFY connectedCountChanged)
    
    // 状态消息
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusMessageChanged)
    
public:
    explicit BaseMultiDeviceViewModel(int maxDeviceCount, QObject* parent = nullptr);
    virtual ~BaseMultiDeviceViewModel();
    
    // ========== 属性访问器 ==========
    
    /**
     * @brief 获取所有设备状态列表
     */
    QVariantList deviceStates() const { return m_deviceStates; }
    
    /**
     * @brief 获取设备总数
     */
    int deviceCount() const { return m_maxDeviceCount; }
    
    /**
     * @brief 获取已连接设备数
     */
    int connectedCount() const { return m_connectedCount; }
    
    /**
     * @brief 获取状态消息
     */
    QString statusMessage() const { return m_statusMessage; }
    
    // ========== QML 调用方法 ==========
    
    /**
     * @brief 获取指定设备的状态
     * @param deviceId 设备ID
     * @return 设备状态对象，无效ID返回空 QVariantMap
     */
    Q_INVOKABLE virtual QVariantMap getDeviceState(int deviceId) const;
    
    /**
     * @brief 检查设备ID是否有效
     * @param deviceId 设备ID
     * @return true 如果 ID 有效
     */
    Q_INVOKABLE bool isValidDeviceId(int deviceId) const;
    
    /**
     * @brief 检查指定设备是否已连接
     * @param deviceId 设备ID
     * @return true 如果设备已连接
     */
    Q_INVOKABLE virtual bool isDeviceConnected(int deviceId) const;
    
    /**
     * @brief 刷新设备列表
     * 子类应该重写此方法实现具体的刷新逻辑
     */
    Q_INVOKABLE virtual void refreshDevices();
    
signals:
    /**
     * @brief 设备状态列表变化信号
     */
    void deviceStatesChanged();
    
    /**
     * @brief 单个设备状态变化信号
     * @param deviceId 变化的设备ID
     */
    void deviceStateChanged(int deviceId);
    
    /**
     * @brief 设备总数变化信号
     */
    void deviceCountChanged();
    
    /**
     * @brief 已连接数量变化信号
     */
    void connectedCountChanged();
    
    /**
     * @brief 状态消息变化信号
     */
    void statusMessageChanged();
    
protected:
    /**
     * @brief 创建默认设备状态
     * 子类应该重写此方法返回特定设备类型的默认状态
     * @param deviceId 设备ID
     * @return 默认状态 QVariantMap
     */
    virtual QVariantMap createDefaultDeviceState(int deviceId) const;
    
    /**
     * @brief 更新设备状态
     * @param deviceId 设备ID
     * @param state 新状态
     */
    void updateDeviceState(int deviceId, const QVariantMap& state);
    
    /**
     * @brief 设置已连接设备数
     * @param count 已连接数量
     */
    void setConnectedCount(int count);
    
    /**
     * @brief 设置状态消息
     * @param message 状态消息
     */
    void setStatusMessage(const QString& message);
    
    /**
     * @brief 初始化设备状态列表
     * 使用默认状态填充所有设备
     */
    void initializeDeviceStates();
    
    // ========== 成员变量 ==========
    QVariantList m_deviceStates;    ///< 设备状态列表
    int m_maxDeviceCount;           ///< 最大设备数量
    int m_connectedCount;           ///< 已连接设备数
    QString m_statusMessage;        ///< 状态消息
};

} // namespace RCS

#endif // RCS_BASE_MULTI_DEVICE_VIEWMODEL_H
