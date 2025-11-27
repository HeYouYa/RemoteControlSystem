#ifndef RCS_MANUAL_MODE_VIEWMODEL_H
#define RCS_MANUAL_MODE_VIEWMODEL_H

#include <QObject>
#include <QString>
#include <QMap>
#include <QLoggingCategory>
#include "../services/input/JoystickService.h"

Q_DECLARE_LOGGING_CATEGORY(manualModeViewModel)

namespace RCS {

class JoystickViewModel;
class MotorTestViewModel;
class CylinderTestViewModel;
class JoystickService;
class IEventBus;

/**
 * @brief 手动模式专用ViewModel
 * 
 * 职责：
 * - 处理手柄输入事件（按钮、轴）
 * - 根据映射配置控制设备（电机、油缸）
 * - 管理手动模式下的设备状态
 * - 提供手动控制的业务逻辑
 * 
 * 设计原则：
 * - 单一职责：只负责手动模式的业务逻辑
 * - 依赖注入：通过setter注入所需的ViewModel和服务
 * - 事件驱动：监听手柄事件，控制设备
 */
class ManualModeViewModel : public QObject {
    Q_OBJECT
    
    Q_PROPERTY(bool isEnabled READ isEnabled NOTIFY isEnabledChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusMessageChanged)
    
public:
    explicit ManualModeViewModel(QObject* parent = nullptr);
    ~ManualModeViewModel() override;
    
    // ==================== 依赖注入 ====================
    void setJoystickViewModel(JoystickViewModel* vm);
    void setMotorViewModel(MotorTestViewModel* vm);
    void setCylinderViewModel(CylinderTestViewModel* vm);
    void setJoystickService(JoystickService* service);
    void setEventBus(IEventBus* bus);
    
    // ==================== 模式控制 ====================
    /**
     * @brief 启用手动模式
     * 
     * 执行流程：
     * 1. 连接手柄事件信号
     * 2. 更新状态为启用
     * 3. 发布模式切换事件
     */
    Q_INVOKABLE void enable();
    
    /**
     * @brief 禁用手动模式
     * 
     * 执行流程：
     * 1. 断开手柄事件信号
     * 2. 停止所有正在控制的设备
     * 3. 更新状态为禁用
     * 4. 发布模式切换事件
     */
    Q_INVOKABLE void disable();
    
    /**
     * @brief 紧急停止
     * 
     * 执行流程：
     * 1. 立即停止所有设备
     * 2. 清除活动按钮状态
     * 3. 发布紧急停止事件
     */
    Q_INVOKABLE void emergencyStop();
    
    // ==================== 属性访问器 ====================
    bool isEnabled() const { return m_isEnabled; }
    QString statusMessage() const { return m_statusMessage; }
    
signals:
    void isEnabledChanged();
    void statusMessageChanged();
    
private slots:
    // ==================== 手柄事件处理 ====================
    /**
     * @brief 处理按钮按下事件
     * @param joystickId 手柄ID
     * @param button 按钮编号
     */
    void onJoystickButtonPressed(int joystickId, int button);
    
    /**
     * @brief 处理按钮释放事件
     * @param joystickId 手柄ID
     * @param button 按钮编号
     */
    void onJoystickButtonReleased(int joystickId, int button);
    
    /**
     * @brief 处理轴变化事件
     * @param joystickId 手柄ID
     * @param axis 轴编号
     * @param value 轴值（-1.0 ~ 1.0）
     */
    void onJoystickAxisChanged(int joystickId, int axis, double value);
    
private:
    // ==================== 内部方法 ====================
    void setIsEnabled(bool enabled);
    void setStatusMessage(const QString& message);
    
    /**
     * @brief 处理按钮按下的业务逻辑
     * 
     * 执行流程：
     * 1. 查询按钮映射配置
     * 2. 根据映射类型（电机/油缸）执行控制
     * 3. 记录活动按钮状态
     * 4. 更新状态消息
     */
    void handleButtonPress(int joystickId, int button);
    
    /**
     * @brief 处理按钮释放的业务逻辑
     * 
     * 执行流程：
     * 1. 检查是否有活动按钮
     * 2. 停止对应的设备
     * 3. 清除活动按钮状态
     * 4. 更新状态消息
     */
    void handleButtonRelease(int joystickId, int button);
    
    /**
     * @brief 处理轴变化的业务逻辑
     * 
     * 执行流程：
     * 1. 检查是否有活动按钮（按钮+轴组合模式）
     * 2. 查询轴映射配置（如果没有活动按钮）
     * 3. 应用死区过滤
     * 4. 计算控制值
     * 5. 控制设备
     */
    void handleAxisChange(int joystickId, int axis, double value);
    
    /**
     * @brief 控制电机
     * @param mapping 设备映射配置
     * @param value 输入值（按钮=1.0，轴=-1.0~1.0）
     */
    void controlMotor(const DeviceMapping& mapping, double value);
    
    /**
     * @brief 控制油缸
     * @param mapping 设备映射配置
     * @param buttonState 按钮状态（1=按下，0=释放）
     */
    void controlCylinder(const DeviceMapping& mapping, int buttonState);
    
    /**
     * @brief 计算电机控制值
     * @param mapping 设备映射配置
     * @param inputValue 输入值（-1.0 ~ 1.0）
     * @param params 电机参数
     * @return 控制值（根据电机参数范围计算）
     */
    qint16 calculateControlValue(const DeviceMapping& mapping, double inputValue, const MotorParams& params);
    
    /**
     * @brief 停止所有正在控制的设备
     */
    void stopAllActiveDevices();
    
    /**
     * @brief 连接手柄事件信号
     */
    void connectJoystickSignals();
    
    /**
     * @brief 断开手柄事件信号
     */
    void disconnectJoystickSignals();
    
    // ==================== 依赖对象 ====================
    JoystickViewModel* m_joystickViewModel;
    MotorTestViewModel* m_motorViewModel;
    CylinderTestViewModel* m_cylinderViewModel;
    JoystickService* m_joystickService;
    IEventBus* m_eventBus;
    
    // ==================== 状态 ====================
    bool m_isEnabled;
    QString m_statusMessage;
    
    /**
     * @brief 活动按钮状态
     * 
     * key: "js{joystickId}_btn{button}"
     * value: DeviceMapping
     * 
     * 用途：
     * - 记录当前按下的按钮及其映射
     * - 在按钮释放时停止对应设备
     * - 在按钮+轴组合模式下，轴事件使用此映射
     */
    QMap<QString, DeviceMapping> m_activeButtons;
    
    // ==================== 常量 ====================
    static constexpr double AXIS_DEADZONE = 0.1;    // 轴死区阈值（10%）
    static constexpr int CONTROL_AXIS = 1;          // 控制轴编号（Y轴）
};

} // namespace RCS

#endif // RCS_MANUAL_MODE_VIEWMODEL_H

