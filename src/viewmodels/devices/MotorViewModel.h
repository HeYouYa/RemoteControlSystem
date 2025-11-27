#ifndef RCS_MOTOR_VIEWMODEL_H
#define RCS_MOTOR_VIEWMODEL_H

#include "../base/BaseDeviceViewModel.h"
#include "../../common/types/CoreTypes.h"

namespace RCS {

// 前向声明
class MotorService;

/**
 * @brief 电机设备 ViewModel
 * 
 * 负责单个电机的状态管理和控制
 * 提供电机的基础功能：
 * - 速度控制
 * - 位置控制
 * - 力矩控制
 * - 状态监控
 * 
 * 继承自 BaseDeviceViewModel，拥有设备通用功能
 */
class MotorViewModel : public BaseDeviceViewModel
{
    Q_OBJECT
    
    // ========== 电机标识 ==========
    
    // 电机ID (1-6)
    Q_PROPERTY(quint8 motorId READ motorId WRITE setMotorId NOTIFY motorIdChanged)
    
    // ========== 控制参数 ==========
    
    // 目标速度
    Q_PROPERTY(int targetSpeed READ targetSpeed WRITE setTargetSpeed NOTIFY targetSpeedChanged)
    
    // 目标位置
    Q_PROPERTY(int targetPosition READ targetPosition WRITE setTargetPosition NOTIFY targetPositionChanged)
    
    // 目标力矩
    Q_PROPERTY(int targetTorque READ targetTorque WRITE setTargetTorque NOTIFY targetTorqueChanged)
    
    // 控制模式
    Q_PROPERTY(QString controlMode READ controlMode WRITE setControlMode NOTIFY controlModeChanged)
    
    // ========== 当前状态 ==========
    
    // 当前速度
    Q_PROPERTY(double currentSpeed READ currentSpeed NOTIFY currentSpeedChanged)
    
    // 当前位置
    Q_PROPERTY(double currentPosition READ currentPosition NOTIFY currentPositionChanged)
    
    // 当前力矩
    Q_PROPERTY(double currentTorque READ currentTorque NOTIFY currentTorqueChanged)
    
    // 当前电压
    Q_PROPERTY(double currentVoltage READ currentVoltage NOTIFY currentVoltageChanged)
    
    // 当前温度
    Q_PROPERTY(int currentTemperature READ currentTemperature NOTIFY currentTemperatureChanged)
    
    // ========== 运行状态 ==========
    
    // 是否正在运行
    Q_PROPERTY(bool isRunning READ isRunning NOTIFY isRunningChanged)
    
public:
    /**
     * @brief 构造函数
     * @param motorId 电机ID (1-6)，对应 MotorService 中的 motorId
     * @param parent 父对象
     */
    explicit MotorViewModel(quint8 motorId = 1, QObject* parent = nullptr);
    virtual ~MotorViewModel();
    
    // ========== 依赖注入 ==========
    
    /**
     * @brief 设置电机服务
     * @param service 电机服务实例
     */
    void setMotorService(MotorService* service);
    
    // ========== 属性访问器 ==========
    
    quint8 motorId() const { return m_motorId; }
    void setMotorId(quint8 id);
    
    int targetSpeed() const { return m_targetSpeed; }
    void setTargetSpeed(int speed);
    
    int targetPosition() const { return m_targetPosition; }
    void setTargetPosition(int position);
    
    int targetTorque() const { return m_targetTorque; }
    void setTargetTorque(int torque);
    
    QString controlMode() const { return m_controlMode; }
    void setControlMode(const QString& mode);
    
    double currentSpeed() const { return m_currentSpeed; }
    double currentPosition() const { return m_currentPosition; }
    double currentTorque() const { return m_currentTorque; }
    double currentVoltage() const { return m_currentVoltage; }
    int currentTemperature() const { return m_currentTemperature; }
    
    bool isRunning() const { return m_isRunning; }
    
public slots:
    // ========== 基础控制 ==========
    
    /**
     * @brief 启动电机
     * 
     * 根据当前控制模式启动电机
     */
    void start();
    
    /**
     * @brief 停止电机
     */
    void stop();
    
    /**
     * @brief 急停
     */
    void emergencyStop();
    
    // ========== 重写基类方法 ==========
    
    void initialize() override;
    void cleanup() override;
    void connectDevice() override;
    void disconnectDevice() override;
    void resetDevice() override;
    void updateStatus() override;
    
signals:
    // ========== 电机标识信号 ==========
    void motorIdChanged();
    
    // ========== 控制参数变化信号 ==========
    void targetSpeedChanged();
    void targetPositionChanged();
    void targetTorqueChanged();
    void controlModeChanged();
    
    // ========== 状态变化信号 ==========
    void currentSpeedChanged();
    void currentPositionChanged();
    void currentTorqueChanged();
    void currentVoltageChanged();
    void currentTemperatureChanged();
    void isRunningChanged();
    
protected:
    /**
     * @brief 设置当前速度
     * @param speed 速度值
     */
    void setCurrentSpeed(double speed);
    
    /**
     * @brief 设置当前位置
     * @param position 位置值
     */
    void setCurrentPosition(double position);
    
    /**
     * @brief 设置当前力矩
     * @param torque 力矩值
     */
    void setCurrentTorque(double torque);
    
    /**
     * @brief 设置当前电压
     * @param voltage 电压值
     */
    void setCurrentVoltage(double voltage);
    
    /**
     * @brief 设置当前温度
     * @param temperature 温度值
     */
    void setCurrentTemperature(int temperature);
    
    /**
     * @brief 设置运行状态
     * @param running 是否正在运行
     */
    void setRunning(bool running);
    
    /**
     * @brief 处理电机状态变化
     * @param info 电机状态信息
     */
    void onMotorStateChanged(const MotorInfo& info);
    
private:
    // ========== 服务依赖 ==========
    MotorService* m_motorService;
    
    // ========== 电机标识 ==========
    quint8 m_motorId;           ///< 电机ID (1-6)
    
    // ========== 控制参数 ==========
    int m_targetSpeed;          ///< 目标速度
    int m_targetPosition;       ///< 目标位置
    int m_targetTorque;         ///< 目标力矩
    QString m_controlMode;      ///< 控制模式: "speed", "position", "torque"
    
    // ========== 当前状态 ==========
    double m_currentSpeed;      ///< 当前速度
    double m_currentPosition;   ///< 当前位置
    double m_currentTorque;     ///< 当前力矩
    double m_currentVoltage;    ///< 当前电压
    int m_currentTemperature;   ///< 当前温度
    
    // ========== 运行状态 ==========
    bool m_isRunning;           ///< 是否正在运行
};

} // namespace RCS

#endif // RCS_MOTOR_VIEWMODEL_H

