#include "ManualModeViewModel.h"
#include "../devices/MotorsViewModel.h"
#include "../devices/CylindersViewModel.h"
#include "../devices/JoysticksViewModel.h"
#include "../../common/types/CoreTypes.h"
#include <QDebug>

Q_LOGGING_CATEGORY(manualModeViewModel, "RCS.ManualModeViewModel")

namespace RCS {

ManualModeViewModel::ManualModeViewModel(QObject* parent)
    : QObject(parent)
    , m_motorsViewModel(nullptr)
    , m_cylindersViewModel(nullptr)
    , m_joysticksViewModel(nullptr)
    , m_isEnabled(false)
    , m_statusMessage(tr("手动模式未启用"))
{
    qCDebug(manualModeViewModel) << "创建 ManualModeViewModel";
}

ManualModeViewModel::~ManualModeViewModel()
{
    disable();
    qCDebug(manualModeViewModel) << "销毁 ManualModeViewModel";
}

// ==================== 依赖注入 ====================

void ManualModeViewModel::setMotorsViewModel(MotorsViewModel* vm)
{
    m_motorsViewModel = vm;
    qCDebug(manualModeViewModel) << "注入 MotorsViewModel:" << vm;
}

void ManualModeViewModel::setCylindersViewModel(CylindersViewModel* vm)
{
    m_cylindersViewModel = vm;
    qCDebug(manualModeViewModel) << "注入 CylindersViewModel:" << vm;
}

void ManualModeViewModel::setJoysticksViewModel(JoysticksViewModel* vm)
{
    if (m_joysticksViewModel == vm) {
        return;
    }
    
    // 如果已启用，先断开旧的信号
    if (m_isEnabled && m_joysticksViewModel) {
        disconnectJoystickSignals();
    }
    
    m_joysticksViewModel = vm;
    
    // 如果已启用，连接新的信号
    if (m_isEnabled && m_joysticksViewModel) {
        connectJoystickSignals();
    }
    
    qCDebug(manualModeViewModel) << "注入 JoysticksViewModel:" << vm;
}

// ==================== 模式控制 ====================

void ManualModeViewModel::enable()
{
    if (m_isEnabled) {
        qCDebug(manualModeViewModel) << "手动模式已经启用";
        return;
    }
    
    if (!m_joysticksViewModel) {
        qCWarning(manualModeViewModel) << "无法启用手动模式：JoysticksViewModel 未注入";
        setStatusMessage(tr("错误：手柄视图模型未初始化"));
        return;
    }
    
    // 连接手柄事件信号
    connectJoystickSignals();
    
    // 更新状态
    setIsEnabled(true);
    setStatusMessage(tr("手动模式已启用"));
    
    qCInfo(manualModeViewModel) << "手动模式已启用";
}

void ManualModeViewModel::disable()
{
    if (!m_isEnabled) {
        qCDebug(manualModeViewModel) << "手动模式已经禁用";
        return;
    }
    
    // 停止所有设备
    stopAllActiveDevices();
    
    // 断开手柄事件信号
    disconnectJoystickSignals();
    
    // 清除状态
    m_activeButtons.clear();
    
    // 更新状态
    setIsEnabled(false);
    setStatusMessage(tr("手动模式已禁用"));
    
    qCInfo(manualModeViewModel) << "手动模式已禁用";
}

void ManualModeViewModel::emergencyStop()
{
    qCWarning(manualModeViewModel) << "执行紧急停止";
    
    // 立即停止所有设备
    stopAllActiveDevices();
    
    // 清除状态
    m_activeButtons.clear();
    
    // 更新状态消息
    setStatusMessage(tr("紧急停止"));
    
    qCCritical(manualModeViewModel) << "紧急停止已执行";
}

// ==================== 手柄事件处理 ====================

void ManualModeViewModel::onJoystickButtonPressed(int joystickId, int button)
{
    if (!m_isEnabled) {
        return;
    }
    
    qCDebug(manualModeViewModel) << QString("手柄%1 按钮%2 按下").arg(joystickId).arg(button);
    handleButtonPress(joystickId, button);
}

void ManualModeViewModel::onJoystickButtonReleased(int joystickId, int button)
{
    if (!m_isEnabled) {
        return;
    }
    
    qCDebug(manualModeViewModel) << QString("手柄%1 按钮%2 释放").arg(joystickId).arg(button);
    handleButtonRelease(joystickId, button);
}

void ManualModeViewModel::onJoystickAxisChanged(int joystickId, int axis, double value)
{
    if (!m_isEnabled) {
        return;
    }
    
    // 轴事件频繁，只在调试时输出
    // qCDebug(manualModeViewModel) << QString("手柄%1 轴%2 = %3").arg(joystickId).arg(axis).arg(value);
    handleAxisChange(joystickId, axis, value);
}

// ==================== 内部方法 ====================

void ManualModeViewModel::setIsEnabled(bool enabled)
{
    if (m_isEnabled == enabled) {
        return;
    }
    m_isEnabled = enabled;
    emit isEnabledChanged();
}

void ManualModeViewModel::setStatusMessage(const QString& message)
{
    if (m_statusMessage == message) {
        return;
    }
    m_statusMessage = message;
    emit statusMessageChanged();
}

void ManualModeViewModel::handleButtonPress(int joystickId, int button)
{
    if (!m_joysticksViewModel) {
        qCWarning(manualModeViewModel) << "JoysticksViewModel 未注入";
        return;
    }
    
    // 从 JoysticksViewModel 查询按钮映射 (Requirements 6.5)
    DeviceMapping mapping = m_joysticksViewModel->getButtonMapping(joystickId, button);
    
    // 检查是否有映射
    if (mapping.targetId == 0) {
        qCDebug(manualModeViewModel) << QString("按钮 js%1_btn%2 没有映射").arg(joystickId).arg(button);
        return;
    }
    
    // 记录活动按钮
    QString key = QString("js%1_btn%2").arg(joystickId).arg(button);
    m_activeButtons[key] = mapping;
    
    // 按钮按下时只记录映射，等待轴值变化来控制设备
    // 控制指令在 handleAxisChange 中根据轴值发送
    if (mapping.targetType == DeviceMapping::Motor) {
        qCDebug(manualModeViewModel) << QString("电机%1 已激活，等待轴输入").arg(mapping.targetId);
        setStatusMessage(tr("电机 %1 已激活").arg(mapping.targetId));
    } else if (mapping.targetType == DeviceMapping::Cylinder) {
        qCDebug(manualModeViewModel) << QString("油缸%1 已激活，等待轴输入").arg(mapping.targetId);
        setStatusMessage(tr("油缸 %1 已激活").arg(mapping.targetId));
    }
}

void ManualModeViewModel::handleButtonRelease(int joystickId, int button)
{
    QString key = QString("js%1_btn%2").arg(joystickId).arg(button);
    
    // 检查是否有活动按钮
    if (!m_activeButtons.contains(key)) {
        return;
    }
    
    DeviceMapping mapping = m_activeButtons[key];
    
    // 按钮松开时停止设备
    if (mapping.targetType == DeviceMapping::Motor) {
        if (m_motorsViewModel) {
            m_motorsViewModel->stopMotor(mapping.targetId);
            qCDebug(manualModeViewModel) << QString("停止电机 %1").arg(mapping.targetId);
        }
    } else if (mapping.targetType == DeviceMapping::Cylinder) {
        if (m_cylindersViewModel) {
            m_cylindersViewModel->stopCylinder(mapping.targetId);
            qCDebug(manualModeViewModel) << QString("停止油缸 %1").arg(mapping.targetId);
        }
    }
    
    // 清除活动按钮
    m_activeButtons.remove(key);
    
    setStatusMessage(tr("设备已停止"));
}

void ManualModeViewModel::handleAxisChange(int joystickId, int axis, double value)
{
    // 检查是否有活动按钮（按钮+轴组合模式）
    DeviceMapping mapping;
    bool hasActiveButton = false;
    
    // 查找当前手柄的活动按钮
    for (auto it = m_activeButtons.begin(); it != m_activeButtons.end(); ++it) {
        const QString& key = it.key();
        if (key.startsWith(QString("js%1_").arg(joystickId))) {
            mapping = it.value();
            hasActiveButton = true;
            break;
        }
    }
    
    // 如果没有活动按钮，不处理轴事件（需要按钮+轴组合）
    if (!hasActiveButton) {
        return;
    }
    
    // 只处理映射配置中指定的控制轴
    if (mapping.controlAxis != axis) {
        return;
    }
    
    // 根据目标类型控制设备
    if (mapping.targetType == DeviceMapping::Motor) {
        controlMotor(mapping, value);
    } else if (mapping.targetType == DeviceMapping::Cylinder) {
        controlCylinder(mapping, value);
    }
}

void ManualModeViewModel::controlMotor(const DeviceMapping& mapping, double axisValue)
{
    if (!m_motorsViewModel) {
        qCWarning(manualModeViewModel) << "MotorsViewModel 未注入";
        return;
    }
    
    // 从 MotorsViewModel 获取电机参数
    MotorParams params = m_motorsViewModel->getMotorParams(mapping.targetId);
    if (params.device_id == 0) {
        qCWarning(manualModeViewModel) << QString("电机 %1 未注册").arg(mapping.targetId);
        return;
    }
    
    // 计算控制值
    qint16 controlValue = calculateControlValue(mapping, axisValue, params);
    
    // 通过 MotorsViewModel 控制电机
    if (controlValue == 0) {
        m_motorsViewModel->stopMotor(mapping.targetId);
    } else {
        // 获取临时控制模式（Requirements 3.4, 4.2）
        // 使用 getCurrentControlMode 获取临时模式而非配置模式
        int currentMode = m_motorsViewModel->getCurrentControlMode(mapping.targetId);
        
        // 根据临时控制模式调用对应的方法
        // control_mode: 0=点动(位置控制), 1=长动(速度控制), 2=力矩控制
        switch (currentMode) {
            case 0:  // 点动 (Position)
                m_motorsViewModel->setMotorPosition(mapping.targetId, controlValue);
                break;
            case 1:  // 长动 (Speed)
                m_motorsViewModel->setMotorSpeed(mapping.targetId, controlValue);
                break;
            case 2:  // 力矩 (Torque)
                m_motorsViewModel->setMotorTorque(mapping.targetId, controlValue);
                break;
            default:
                qCWarning(manualModeViewModel) << QString("未知控制模式 %1，使用点动模式").arg(currentMode);
                m_motorsViewModel->setMotorPosition(mapping.targetId, controlValue);
                break;
        }
    }
}

void ManualModeViewModel::controlCylinder(const DeviceMapping& mapping, double axisValue)
{
    if (!m_cylindersViewModel) {
        qCWarning(manualModeViewModel) << "CylindersViewModel 未注入";
        return;
    }
    
    // 应用死区判断
    if (qAbs(axisValue) < AXIS_DEADZONE) {
        // 死区内：停止油缸
        m_cylindersViewModel->stopCylinder(mapping.targetId);
        return;
    }
    
    // 根据轴值和动作决定伸出/缩回
    // 前推 (axisValue > 死区): action=Extend→伸出, action=Retract→缩回
    // 后推 (axisValue < -死区): action=Extend→缩回, action=Retract→伸出
    bool shouldExtend = false;
    
    if (axisValue > AXIS_DEADZONE) {
        // 前推
        shouldExtend = (mapping.action == DeviceMapping::Extend);
    } else {
        // 后推 (axisValue < -AXIS_DEADZONE)
        shouldExtend = (mapping.action == DeviceMapping::Retract);
    }
    
    if (shouldExtend) {
        m_cylindersViewModel->extendCylinder(mapping.targetId);
    } else {
        m_cylindersViewModel->retractCylinder(mapping.targetId);
    }
}

qint16 ManualModeViewModel::calculateControlValue(const DeviceMapping& mapping, double axisValue, const MotorParams& params)
{
    // 死区内返回0
    if (qAbs(axisValue) < AXIS_DEADZONE) {
        return 0;
    }
    
    // 获取配置的固定值（control_value 根据 control_mode 已经是对应的 speed_value/position_value/torque_value）
    qint16 fixedValue = params.control_value;
    
    // 方向系数：Forward=+1, Reverse=-1
    // 前推(axisValue>0) + Forward → 正值
    // 前推(axisValue>0) + Reverse → 负值
    // 后推(axisValue<0) + Forward → 负值
    // 后推(axisValue<0) + Reverse → 正值
    int directionCoeff = (mapping.action == DeviceMapping::Forward) ? 1 : -1;
    
    qint16 controlValue = 0;
    
    if (mapping.useFixed) {
        // 固定值模式：使用配置的固定值，根据轴方向和动作决定正负
        // sign(axisValue) * directionCoeff * fixedValue
        int axisSign = (axisValue > 0) ? 1 : -1;
        controlValue = static_cast<qint16>(axisSign * directionCoeff * fixedValue);
    } else {
        // 比例模式：轴值 * 方向系数 * 固定值
        controlValue = static_cast<qint16>(axisValue * directionCoeff * fixedValue);
    }
    
    return controlValue;
}

void ManualModeViewModel::stopAllActiveDevices()
{
    if (!m_motorsViewModel || !m_cylindersViewModel) {
        return;
    }
    
    // 停止所有活动按钮控制的设备
    for (auto it = m_activeButtons.begin(); it != m_activeButtons.end(); ++it) {
        const DeviceMapping& mapping = it.value();
        
        if (mapping.targetType == DeviceMapping::Motor) {
            m_motorsViewModel->stopMotor(mapping.targetId);
        } else if (mapping.targetType == DeviceMapping::Cylinder) {
            m_cylindersViewModel->stopCylinder(mapping.targetId);
        }
    }
    
    qCDebug(manualModeViewModel) << QString("已停止 %1 个活动设备").arg(m_activeButtons.size());
}

void ManualModeViewModel::connectJoystickSignals()
{
    if (!m_joysticksViewModel) {
        return;
    }
    
    // 连接 JoysticksViewModel 的信号 (Requirements 6.7)
    connect(m_joysticksViewModel, &JoysticksViewModel::buttonPressed,
            this, &ManualModeViewModel::onJoystickButtonPressed);
    connect(m_joysticksViewModel, &JoysticksViewModel::buttonReleased,
            this, &ManualModeViewModel::onJoystickButtonReleased);
    connect(m_joysticksViewModel, &JoysticksViewModel::axisChanged,
            this, &ManualModeViewModel::onJoystickAxisChanged);
    
    qCDebug(manualModeViewModel) << "已连接 JoysticksViewModel 事件信号";
}

void ManualModeViewModel::disconnectJoystickSignals()
{
    if (!m_joysticksViewModel) {
        return;
    }
    
    // 断开 JoysticksViewModel 的信号 (Requirements 6.7)
    disconnect(m_joysticksViewModel, &JoysticksViewModel::buttonPressed,
               this, &ManualModeViewModel::onJoystickButtonPressed);
    disconnect(m_joysticksViewModel, &JoysticksViewModel::buttonReleased,
               this, &ManualModeViewModel::onJoystickButtonReleased);
    disconnect(m_joysticksViewModel, &JoysticksViewModel::axisChanged,
               this, &ManualModeViewModel::onJoystickAxisChanged);
    
    qCDebug(manualModeViewModel) << "已断开 JoysticksViewModel 事件信号";
}

} // namespace RCS
