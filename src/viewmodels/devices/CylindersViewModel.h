#ifndef RCS_CYLINDERS_VIEWMODEL_H
#define RCS_CYLINDERS_VIEWMODEL_H

#include "../base/BaseMultiDeviceViewModel.h"
#include "../../common/types/CoreTypes.h"

namespace RCS {

// 前向声明
class CylinderService;

/**
 * @brief 多油缸管理 ViewModel
 * 
 * 继承 BaseMultiDeviceViewModel，管理 6 个油缸的状态和控制
 * 提供统一的多油缸管理接口：
 * - 状态查询（单个/全部）
 * - 伸出控制
 * - 缩回控制
 * - 停止控制
 * - 传感器数据查询
 * 
 * 与 DeviceStatusViewModel 的职责划分：
 * - DeviceStatusViewModel: 聚合连接状态和计数
 * - CylindersViewModel: 详细状态和控制
 */
class CylindersViewModel : public BaseMultiDeviceViewModel
{
    Q_OBJECT
    
    // ========== 兼容旧属性 ==========
    Q_PROPERTY(QVariantList cylinderStates READ cylinderStates NOTIFY cylinderStatesChanged)
    
    // ========== 传感器数据属性 ==========
    Q_PROPERTY(QVariantMap sensorData READ sensorData NOTIFY sensorDataChanged)
    
public:
    explicit CylindersViewModel(QObject* parent = nullptr);
    ~CylindersViewModel() override;
    
    // ========== 常量 ==========
    static constexpr int CYLINDER_COUNT = 6;
    
    // ========== 依赖注入 ==========
    
    /**
     * @brief 设置油缸服务
     * @param service 油缸服务实例
     */
    void setCylinderService(CylinderService* service);
    
    // ========== 重写基类方法 ==========
    void initialize() override;
    void cleanup() override;
    void refreshDevices() override;
    
    // ========== 兼容旧 API ==========
    
    /**
     * @brief 获取指定油缸的状态 (兼容旧API)
     * @param cylinderId 油缸ID (1-6)
     * @return 油缸状态对象，无效ID返回空 QVariantMap
     */
    Q_INVOKABLE QVariantMap getCylinderState(int cylinderId) const;
    
    /**
     * @brief 获取所有油缸状态列表 (兼容旧API)
     * @return 包含 6 个油缸状态的 QVariantList
     */
    QVariantList cylinderStates() const { return deviceStates(); }
    
    // ========== 控制方法 ==========
    
    /**
     * @brief 伸出油缸
     * @param cylinderId 油缸ID (1-6)
     */
    Q_INVOKABLE void extendCylinder(int cylinderId);
    
    /**
     * @brief 缩回油缸
     * @param cylinderId 油缸ID (1-6)
     */
    Q_INVOKABLE void retractCylinder(int cylinderId);
    
    /**
     * @brief 停止指定油缸
     * @param cylinderId 油缸ID (1-6)
     * @return true 成功，false 失败
     */
    Q_INVOKABLE bool stopCylinder(int cylinderId);
    
    /**
     * @brief 停止所有油缸
     * @return 成功停止的油缸数量
     */
    Q_INVOKABLE int stopAllCylinders();
    
    // ========== 传感器数据查询 ==========
    
    /**
     * @brief 获取所有传感器数据（QML友好格式）
     * @return 传感器数据Map
     */
    QVariantMap sensorData() const;
    
    /**
     * @brief 获取指定油缸的接近开关状态（油缸2、3）
     * @param cylinderId 油缸ID
     * @return 是否触发
     */
    Q_INVOKABLE bool getProximitySensorState(int cylinderId) const;
    
    /**
     * @brief 获取指定油缸的距离传感器值（油缸5、6）
     * @param cylinderId 油缸ID
     * @return 距离值
     */
    Q_INVOKABLE int getDistanceSensorValue(int cylinderId) const;
    
    /**
     * @brief 获取指定油缸的位移传感器ADC值（油缸4、5、6）
     * @param cylinderId 油缸ID
     * @return ADC值
     */
    Q_INVOKABLE int getPositionSensorAdc(int cylinderId) const;
    
signals:
    // 兼容旧信号
    void cylinderStatesChanged();
    void cylinderStateChanged(int cylinderId);
    
    // 传感器数据变化信号
    void sensorDataChanged();
    
protected:
    /**
     * @brief 创建默认油缸状态
     * @param deviceId 设备ID (0-5)
     * @return 默认状态 QVariantMap
     */
    QVariantMap createDefaultDeviceState(int deviceId) const override;
    
private slots:
    /**
     * @brief 处理油缸状态变化
     * @param cylinderId 油缸ID
     * @param state 油缸状态
     */
    void onCylinderStateChanged(quint8 cylinderId, quint8 state);

    /**
     * @brief 处理传感器数据变化
     * @param sensorData 传感器数据
     */
    void onSensorDataChanged(const CylinderSensorData& sensorData);

    /**
     * @brief 处理油缸连接超时
     * @param cylinderId 油缸ID
     * @note 当 CylinderService 检测到油缸连接超时时调用
     */
    void onCylinderTimeout(quint8 cylinderId);
    
private:
    /**
     * @brief 验证油缸ID是否有效
     * @param cylinderId 油缸ID (1-6)
     * @return true 如果 ID 在 1-6 范围内
     */
    bool isValidCylinderId(int cylinderId) const;
    
    /**
     * @brief 将油缸ID转换为设备索引
     * @param cylinderId 油缸ID (1-6)
     * @return 设备索引 (0-5)
     */
    int cylinderIdToDeviceIndex(int cylinderId) const;
    
    /**
     * @brief 将设备索引转换为油缸ID
     * @param deviceIndex 设备索引 (0-5)
     * @return 油缸ID (1-6)
     */
    int deviceIndexToCylinderId(int deviceIndex) const;
    
    /**
     * @brief 将油缸状态枚举转换为字符串
     * @param state 油缸状态枚举值
     * @return 状态字符串
     */
    QString stateToString(quint8 state) const;
    
    /**
     * @brief 将油缸状态枚举转换为显示文本
     * @param state 油缸状态枚举值
     * @return 状态显示文本
     */
    QString stateToText(quint8 state) const;
    
    /**
     * @brief 刷新所有油缸的传感器配置（从 CylinderService 读取）
     * @note 用于在配置加载完成后更新传感器配置信息
     */
    void refreshSensorConfigs();
    
    // ========== 服务依赖 ==========
    CylinderService* m_cylinderService;
    
    // ========== 传感器数据缓存 ==========
    CylinderSensorData m_sensorData;
};

} // namespace RCS

#endif // RCS_CYLINDERS_VIEWMODEL_H
