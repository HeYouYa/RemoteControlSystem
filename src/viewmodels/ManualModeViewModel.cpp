#include "ManualModeViewModel.h"
#include "JoystickViewModel.h"
#include "MotorTestViewModel.h"
#include "CylinderTestViewModel.h"
#include "../common/types/CoreTypes.h"
#include "../events/SystemEvents.h"
#include <QDebug>

Q_LOGGING_CATEGORY(manualModeViewModel, "RCS.ManualModeViewModel")

namespace RCS {

ManualModeViewModel::ManualModeViewModel(QObject* parent)
    : QObject(parent)
    , m_joystickViewModel(nullptr)
    , m_motorViewModel(nullptr)
    , m_cylinderViewModel(nullptr)
    , m_joystickService(nullptr)
    , m_eventBus(nullptr)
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

void ManualModeViewModel::setJoystickViewModel(JoystickViewModel* vm)
{
    if (m_joystickViewModel == vm) {
        return;
    }
    
    // 如果已启用，先断开旧的信号
    if (m_isEnabled && m_joystickViewModel) {
        disconnectJoystickSignals();
    }
    
    m_joystickViewModel = vm;
    
    // 如果已启用，连接新的信号
    if (m_isEnabled && m_joystickViewModel) {
        connectJoystickSignals();
    }
    
    qCDebug(manualModeViewModel) << "注入 JoystickViewModel:" << vm;
}

void ManualModeViewModel::setMotorViewModel(MotorTestViewModel* vm)
{
    m_motorViewModel = vm;
    qCDebug(manualModeViewModel) << "注入 MotorTestViewModel:" << vm;
}

void ManualModeViewModel::setCylinderViewModel(CylinderTestViewModel* vm)
{
    m_cylinderViewModel = vm;
    qCDebug(manualModeViewModel) << "注入 CylinderTestViewModel:" << vm;
}

void ManualModeViewModel::setJoystickService(JoystickService* service)
{
    m_joystickService = service;
    qCDebug(manualModeViewModel) << "注入 JoystickService:" << service;
}

void ManualModeViewModel::setEventBus(IEventBus* bus)
{
    m_eventBus = bus;
    qCDebug(manualModeViewModel) << "注入 EventBus:" << bus;
}

// ==================== 模式控制 ====================

void ManualModeViewModel::enable()
{
    if (m_isEnabled) {
        qCDebug(manualModeViewModel) << "手动模式已经启用";
        return;
    }
    
    if (!m_joystickViewModel) {
        qCWarning(manualModeViewModel) << "无法启用手动模式：JoystickViewModel 未注入";
        setStatusMessage(tr("错误：手柄视图模型未初始化"));
        return;
    }
    
    if (!m_joystickService) {
        qCWarning(manualModeViewModel) << "无法启用手动模式：JoystickService 未注入";
        setStatusMessage(tr("错误：手柄服务未初始化"));
        return;
    }
    
    // 连接手柄事件信号
    connectJoystickSignals();
    
    // 更新状态
    setIsEnabled(true);
    setStatusMessage(tr("手动模式已启用"));
    
    // 发布事件
    if (m_eventBus) {
        auto event = std::make_shared<SystemStateChangedEvent>("ManualModeEnabled");
        m_eventBus->publish(event);
    }
    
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
    
    // 发布事件
    if (m_eventBus) {
        auto event = std::make_shared<SystemStateChangedEvent>("ManualModeDisabled");
        m_eventBus->publish(event);
    }
    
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
    
    // 发布事件
    if (m_eventBus) {
        auto event = std::make_shared<SystemStateChangedEvent>("EmergencyStop");
        m_eventBus->publish(event);
    }
    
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
    if (!m_joystickService) {
        qCWarning(manualModeViewModel) << "JoystickService 未注入";
        return;
    }
    
    // 查询按钮映射
    DeviceMapping mapping = m_joystickService->getButtonMapping(joystickId, button);
    
    // 检查是否有映射
    if (mapping.targetId == 0) {
        qCDebug(manualModeViewModel) << QString("按钮 js%1_btn%2 没有映射").arg(joystickId).arg(button);
        return;
    }
    
    // 记录活动按钮
    QString key = QString("js%1_btn%2").arg(joystickId).arg(button);
    m_activeButtons[key] = mapping;
    
    // 根据映射类型控制设备
    if (mapping.targetType == DeviceMapping::Motor) {
        // 电机控制
        if (mapping.useFixed) {
            // 固定值模式：按钮按下时启动电机
            controlMotor(mapping, 1.0);
            setStatusMessage(tr("控制电机 %1 (固定值)").arg(mapping.targetId));
        } else {
            // 比例模式：等待轴事件
            qCDebug(manualModeViewModel) << QString("电机%1 进入比例模式，等待轴输入").arg(mapping.targetId);
            setStatusMessage(tr("电机 %1 等待轴输入").arg(mapping.targetId));
        }
    } else if (mapping.targetType == DeviceMapping::Cylinder) {
        // 油缸控制
        controlCylinder(mapping, 1);  // 1 = 按下
        QString actionStr = (mapping.action == DeviceMapping::Extend) ? tr("伸出") : tr("缩回");
        setStatusMessage(tr("控制油缸 %1 %2").arg(mapping.targetId).arg(actionStr));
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
    
    // 停止设备
    if (mapping.targetType == DeviceMapping::Motor) {
        if (m_motorViewModel) {
            m_motorViewModel->stopMotor(mapping.targetId);
            qCDebug(manualModeViewModel) << QString("停止电机 %1").arg(mapping.targetId);
        }
    } else if (mapping.targetType == DeviceMapping::Cylinder) {
        controlCylinder(mapping, 0);  // 0 = 释放
        qCDebug(manualModeViewModel) << QString("停止油缸 %1").arg(mapping.targetId);
    }
    
    // 清除活动按钮
    m_activeButtons.remove(key);
    
    setStatusMessage(tr("设备已停止"));
}

void ManualModeViewModel::handleAxisChange(int joystickId, int axis, double value)
{
    // 只处理控制轴（Y轴）
    if (axis != CONTROL_AXIS) {
        return;
    }
    
    // 应用死区
    if (qAbs(value) < AXIS_DEADZONE) {
        value = 0.0;
    }
    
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
    
    // 如果没有活动按钮，查询轴映射
    if (!hasActiveButton) {
        if (!m_joystickService) {
            return;
        }
        mapping = m_joystickService->getAxisMapping(joystickId, axis);
        if (mapping.targetId == 0) {
            return;  // 没有轴映射
        }
    }
    
    // 只处理电机（轴控制不适用于油缸）
    if (mapping.targetType == DeviceMapping::Motor) {
        controlMotor(mapping, value);
    }
}

void ManualModeViewModel::controlMotor(const DeviceMapping& mapping, double value)
{
    if (!m_motorViewModel) {
        qCWarning(manualModeViewModel) << "MotorTestViewModel 未注入";
        return;
    }
    
    // 获取电机参数
    MotorParams params = m_motorViewModel->getMotorParams(mapping.targetId);
    if (params.motorId == 0) {
        qCWarning(manualModeViewModel) << QString("电机 %1 未注册").arg(mapping.targetId);
        return;
    }
    
    // 计算控制值
    qint16 controlValue = calculateControlValue(mapping, value, params);
    
    // 控制电机
    if (controlValue == 0) {
        m_motorViewModel->stopMotor(mapping.targetId);
    } else {
        m_motorViewModel->controlMotor(mapping.targetId, params.controlType, controlValue);
    }
}

void ManualModeViewModel::controlCylinder(const DeviceMapping& mapping, int buttonState)
{
    if (!m_cylinderViewModel) {
        qCWarning(manualModeViewModel) << "CylinderTestViewModel 未注入";
        return;
    }
    
    if (buttonState == 1) {
        // 按下：执行动作
        if (mapping.action == DeviceMapping::Extend) {
            m_cylinderViewModel->extendCylinder(mapping.targetId);
        } else {
            m_cylinderViewModel->retractCylinder(mapping.targetId);
        }
    } else {
        // 释放：停止
        m_cylinderViewModel->stopCylinder(mapping.targetId);
    }
}

qint16 ManualModeViewModel::calculateControlValue(const DeviceMapping& mapping, double inputValue, const MotorParams& params)
{
    if (qAbs(inputValue) < AXIS_DEADZONE) {
        return 0;
    }
    
    qint16 controlValue = 0;
    
    if (mapping.useFixed) {
        // 固定值模式
        if (params.controlType == MotorControlType::Speed) {
            controlValue = static_cast<qint16>(params.maxSpeed * (inputValue > 0 ? 1 : -1));
        } else if (params.controlType == MotorControlType::Position) {
            controlValue = static_cast<qint16>(params.maxPosition * (inputValue > 0 ? 1 : -1));
        } else if (params.controlType == MotorControlType::Torque) {
            controlValue = static_cast<qint16>(params.maxTorque * (inputValue > 0 ? 1 : -1));
        }
    } else {
        // 比例模式
        if (params.controlType == MotorControlType::Speed) {
            controlValue = static_cast<qint16>(params.maxSpeed * inputValue);
        } else if (params.controlType == MotorControlType::Position) {
            controlValue = static_cast<qint16>(params.maxPosition * inputValue);
        } else if (params.controlType == MotorControlType::Torque) {
            controlValue = static_cast<qint16>(params.maxTorque * inputValue);
        }
    }
    
    return controlValue;
}

void ManualModeViewModel::stopAllActiveDevices()
{
    if (!m_motorViewModel || !m_cylinderViewModel) {
        return;
    }
    
    // 停止所有活动按钮控制的设备
    for (auto it = m_activeButtons.begin(); it != m_activeButtons.end(); ++it) {
        const DeviceMapping& mapping = it.value();
        
        if (mapping.targetType == DeviceMapping::Motor) {
            m_motorViewModel->stopMotor(mapping.targetId);
        } else if (mapping.targetType == DeviceMapping::Cylinder) {
            m_cylinderViewModel->stopCylinder(mapping.targetId);
        }
    }
    
    qCDebug(manualModeViewModel) << QString("已停止 %1 个活动设备").arg(m_activeButtons.size());
}

void ManualModeViewModel::connectJoystickSignals()
{
    if (!m_joystickViewModel) {
        return;
    }
    
    connect(m_joystickViewModel, &JoystickViewModel::buttonPressed,
            this, &ManualModeViewModel::onJoystickButtonPressed);
    connect(m_joystickViewModel, &JoystickViewModel::buttonReleased,
            this, &ManualModeViewModel::onJoystickButtonReleased);
    connect(m_joystickViewModel, &JoystickViewModel::axisChanged,
            this, &ManualModeViewModel::onJoystickAxisChanged);
    
    qCDebug(manualModeViewModel) << "已连接手柄事件信号";
}

void ManualModeViewModel::disconnectJoystickSignals()
{
    if (!m_joystickViewModel) {
        return;
    }
    
    disconnect(m_joystickViewModel, &JoystickViewModel::buttonPressed,
               this, &ManualModeViewModel::onJoystickButtonPressed);
    disconnect(m_joystickViewModel, &JoystickViewModel::buttonReleased,
               this, &ManualModeViewModel::onJoystickButtonReleased);
    disconnect(m_joystickViewModel, &JoystickViewModel::axisChanged,
               this, &ManualModeViewModel::onJoystickAxisChanged);
    
    qCDebug(manualModeViewModel) << "已断开手柄事件信号";
}

} // namespace RCS

