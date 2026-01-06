#ifndef RCS_MOTORS_VIEWMODEL_H
#define RCS_MOTORS_VIEWMODEL_H

#include "../base/BaseMultiDeviceViewModel.h"
#include "../../common/types/CoreTypes.h"
#include <QMap>

namespace RCS {

// 前向声明
class MotorService;

/**
 * @brief 多电机管理 ViewModel
 *
 * 继承 BaseMultiDeviceViewModel，管理 6 个电机的状态和控制
 * 提供统一的多电机管理接口：
 * - 状态查询（单个/全部）
 * - 速度控制
 * - 位置控制
 * - 力矩控制
 * - 停止控制
 * - 临时控制模式管理
 *
 * 与 DeviceStatusViewModel 的职责划分：
 * - DeviceStatusViewModel: 聚合连接状态和计数
 * - MotorsViewModel: 详细状态和控制
 */
class MotorsViewModel : public BaseMultiDeviceViewModel
{
    Q_OBJECT

    // ========== 兼容旧属性 ==========
    Q_PROPERTY(QVariantList motorStates READ motorStates NOTIFY motorStatesChanged)

public:
    explicit MotorsViewModel(QObject* parent = nullptr);
    ~MotorsViewModel() override;

    // ========== 常量 ==========
    static constexpr int MOTOR_COUNT = 6;

    // ========== 依赖注入 ==========

    /**
     * @brief 设置电机服务
     * @param service 电机服务实例
     */
    void setMotorService(MotorService* service);

    // ========== 重写基类方法 ==========
    void initialize() override;
    void cleanup() override;
    void refreshDevices() override;

    // ========== 兼容旧 API ==========

    /**
     * @brief 获取指定电机的状态 (兼容旧API)
     * @param motorId 电机ID (1-6)
     * @return 电机状态对象，无效ID返回空 QVariantMap
     */
    Q_INVOKABLE QVariantMap getMotorState(int motorId) const;

    /**
     * @brief 获取所有电机状态列表 (兼容旧API)
     * @return 包含 6 个电机状态的 QVariantList
     */
    QVariantList motorStates() const { return deviceStates(); }

    /**
     * @brief 获取电机参数
     * @param motorId 电机ID (1-6)
     * @return 电机参数结构，无效ID返回默认 MotorParams（device_id = 0）
     * @note 用于 ManualModeViewModel 获取电机限位参数进行控制值计算
     */
    Q_INVOKABLE MotorParams getMotorParams(int motorId) const;

    // ========== 控制方法 ==========

    /**
     * @brief 设置电机速度
     * @param motorId 电机ID (1-6)
     * @param speed 目标速度
     */
    Q_INVOKABLE void setMotorSpeed(int motorId, int speed);

    /**
     * @brief 设置电机位置
     * @param motorId 电机ID (1-6)
     * @param position 目标位置
     * @return true 成功发送指令，false 失败（未连接等）
     */
    Q_INVOKABLE bool setMotorPosition(int motorId, int position);

    /**
     * @brief 设置电机力矩
     * @param motorId 电机ID (1-6)
     * @param torque 目标力矩
     */
    Q_INVOKABLE void setMotorTorque(int motorId, int torque);

    /**
     * @brief 停止指定电机
     * @param motorId 电机ID (1-6)
     * @return true 成功，false 失败（未连接等）
     */
    Q_INVOKABLE bool stopMotor(int motorId);

    /**
     * @brief 点动控制电机（增量式位置控制）
     * @param motorId 电机ID (1-6)
     * @param increment 位置增量（正值正转，负值反转）
     * @note 目标位置 = 当前位置 + increment
     */
    Q_INVOKABLE void jogMotor(int motorId, int increment);

    /**
     * @brief 停止所有电机
     * @return 成功停止的电机数量
     */
    Q_INVOKABLE int stopAllMotors();

    // ========== 临时控制模式方法 ==========

    /**
     * @brief 获取电机的当前控制模式（临时模式优先）
     * @param motorId 电机ID (1-6)
     * @return 控制模式: 0=长动(速度), 1=点动(位置), 2=力矩
     * @note 如果设置了临时模式则返回临时模式，否则返回配置文件中的模式
     */
    Q_INVOKABLE int getCurrentControlMode(int motorId) const;

    /**
     * @brief 设置电机的临时控制模式（不保存到配置文件）
     * @param motorId 电机ID (1-6)
     * @param mode 控制模式: 0=长动(速度), 1=点动(位置), 2=力矩
     */
    Q_INVOKABLE void setCurrentControlMode(int motorId, int mode);

    /**
     * @brief 重置所有临时控制模式为配置默认值
     * @note 用于登出时清除所有临时模式设置
     */
    Q_INVOKABLE void resetAllControlModes();

signals:
    // 兼容旧信号
    void motorStatesChanged();
    void motorStateChanged(int motorId);

    // 临时控制模式变化信号
    void controlModeChanged(int motorId, int mode);

protected:
    /**
     * @brief 创建默认电机状态
     * @param deviceId 设备ID (0-5)
     * @return 默认状态 QVariantMap
     */
    QVariantMap createDefaultDeviceState(int deviceId) const override;

private slots:
    /**
     * @brief 处理电机状态变化
     * @param motorId 电机ID
     * @param info 电机状态信息
     */
    void onMotorStateChanged(quint8 motorId, const MotorInfo& info);

private:
    /**
     * @brief 验证电机ID是否有效
     * @param motorId 电机ID (1-6)
     * @return true 如果 ID 在 1-6 范围内
     */
    bool isValidMotorId(int motorId) const;

    /**
     * @brief 将电机ID转换为设备索引
     * @param motorId 电机ID (1-6)
     * @return 设备索引 (0-5)
     */
    int motorIdToDeviceIndex(int motorId) const;

    /**
     * @brief 将设备索引转换为电机ID
     * @param deviceIndex 设备索引 (0-5)
     * @return 电机ID (1-6)
     */
    int deviceIndexToMotorId(int deviceIndex) const;

    // ========== 服务依赖 ==========
    MotorService* m_motorService;

    // ========== 临时控制模式存储 ==========
    /**
     * @brief 临时控制模式缓存 (motorId -> mode)
     * @note 存储用户在操作界面临时切换的控制模式
     *       不保存到配置文件，登出时重置
     */
    QMap<int, int> m_temporaryControlModes;
};

} // namespace RCS

#endif // RCS_MOTORS_VIEWMODEL_H
