#include "ManualModeViewModel.h"
#include "../devices/MotorsViewModel.h"
#include "../devices/CylindersViewModel.h"
#include "../devices/JoysticksViewModel.h"
#include "../../common/types/CoreTypes.h"
#include <QDebug>
#include <QThread>
#include <QFile>
#include <QTextStream>
#include <QDir>
#include <QElapsedTimer>

Q_LOGGING_CATEGORY(manualModeViewModel, "RCS.ManualModeViewModel")

namespace RCS {

ManualModeViewModel::ManualModeViewModel(QObject* parent)
    : QObject(parent)
    , m_motorsViewModel(nullptr)
    , m_cylindersViewModel(nullptr)
    , m_joysticksViewModel(nullptr)
    , m_isEnabled(false)
    , m_statusMessage(tr("手动模式未启用"))
    , m_sendTimer(nullptr)
    , m_motorLogStartTime(0)
    , m_motorLogInitialized(false)
    , m_motor1Command(0)
    , m_motor5Command(0)
{
    // 创建持续发送定时器
    m_sendTimer = new QTimer(this);
    m_sendTimer->setInterval(SEND_INTERVAL_MS);
    connect(m_sendTimer, &QTimer::timeout, this, &ManualModeViewModel::sendControlCommands);

    qCDebug(manualModeViewModel) << "创建 ManualModeViewModel，发送间隔:" << SEND_INTERVAL_MS << "ms";
}

ManualModeViewModel::~ManualModeViewModel()
{
    // 停止定时器
    if (m_sendTimer) {
        m_sendTimer->stop();
    }
    
    // 注意：cleanup() 应该在析构之前被调用
    // 如果 cleanup() 没有被调用，这里的断开操作可能会访问已删除的对象
    // 但我们仍然尝试断开，因为 Qt 的 disconnect 对已删除对象是安全的（会返回 false）
    if (m_joysticksViewModel) {
        disconnectJoystickSignals();
    }
    
    qCDebug(manualModeViewModel) << "销毁 ManualModeViewModel";
}

// ==================== 实验数据记录 ====================

void ManualModeViewModel::recordMotorResponseData(int motor1Cmd, int motor5Cmd)
{
    // 初始化文件（只执行一次）
    if (!m_motorLogInitialized) {
        QDir().mkpath(QDir::currentPath() + "/log");
        QString motorLogPath = QDir::currentPath() + "/log/motor_response_test.csv";
        QFile initFile(motorLogPath);
        if (initFile.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
            QTextStream out(&initFile);
            out << "timestamp,elapsed_ms,motor1_command,motor1_feedback_speed,motor5_command,motor5_feedback_speed\n";
            initFile.close();
        }
        m_motorLogInitialized = true;
        m_motorLogTimer.start();
        m_motorLogStartTime = m_motorLogTimer.elapsed();
    }

    // 获取当前电机反馈速度
    int motor1Speed = 0;
    int motor5Speed = 0;
    if (m_motorsViewModel) {
        QVariantMap m1State = m_motorsViewModel->getMotorState(1);
        QVariantMap m5State = m_motorsViewModel->getMotorState(5);
        motor1Speed = m1State.value("speed").toInt();
        motor5Speed = m5State.value("speed").toInt();
    }

    // 写入CSV（每次记录都写入当前所有电机的状态）
    QString motorLogPath = QDir::currentPath() + "/log/motor_response_test.csv";
    QFile motorLogFile(motorLogPath);
    if (motorLogFile.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
        QTextStream out(&motorLogFile);
        out << QDateTime::currentMSecsSinceEpoch() << ","
            << (m_motorLogTimer.elapsed() - m_motorLogStartTime) << ","
            << motor1Cmd << ","
            << motor1Speed << ","
            << motor5Cmd << ","
            << motor5Speed << "\n";
        motorLogFile.close();
    }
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

void ManualModeViewModel::cleanup()
{
    qCDebug(manualModeViewModel) << "清理 ManualModeViewModel";
    
    // 停止定时器
    if (m_sendTimer) {
        m_sendTimer->stop();
    }
    
    // 断开手柄事件信号（在依赖的 ViewModel 被删除之前）
    disconnectJoystickSignals();
    
    // 清空活动按钮状态
    m_activeButtons.clear();
    
    // 清空依赖指针，避免析构函数中访问已删除的对象
    m_motorsViewModel = nullptr;
    m_cylindersViewModel = nullptr;
    m_joysticksViewModel = nullptr;
    
    m_isEnabled = false;
    
    qCDebug(manualModeViewModel) << "ManualModeViewModel 清理完成";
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
    
    handleButtonPress(joystickId, button);
}

void ManualModeViewModel::onJoystickButtonReleased(int joystickId, int button)
{
    qCInfo(manualModeViewModel) << QString("收到按钮释放信号: js%1 btn%2, isEnabled=%3")
        .arg(joystickId).arg(button).arg(m_isEnabled);
    
    if (!m_isEnabled) {
        return;
    }
    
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
    
    // 记录活动按钮（包含 joystickId 用于后续获取轴值）
    QString key = QString("js%1_btn%2").arg(joystickId).arg(button);
    m_activeButtons[key] = mapping;
    
    // 判断是否需要持续发送
    bool needContinuousSend = true;
    
    if (mapping.targetType == DeviceMapping::Motor && m_motorsViewModel) {
        int currentMode = m_motorsViewModel->getCurrentControlMode(mapping.targetId);
        // 点动模式(mode=1)只发送一次，不需要持续发送
        // control_mode: 0=长动(速度控制，需持续发送), 1=点动(增量位置控制，只发一次), 2=力矩控制
        if (currentMode == 1) {
            needContinuousSend = false;
        }
    }
    
    // 立即发送一次控制指令
    sendControlCommandForButton(key, mapping);
    
    // 只有非点动模式才启动定时器持续发送
    if (needContinuousSend && !m_sendTimer->isActive()) {
        m_sendTimer->start();
    }
    
    // 更新状态消息
    if (mapping.targetType == DeviceMapping::Motor) {
        setStatusMessage(tr("电机 %1 控制中").arg(mapping.targetId));
    } else if (mapping.targetType == DeviceMapping::Cylinder) {
        setStatusMessage(tr("油缸 %1 控制中").arg(mapping.targetId));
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
    
    // 立即清除活动按钮，防止定时器继续发送控制指令
    m_activeButtons.remove(key);
    
    // 如果没有其他活动按钮，立即停止定时器
    if (m_activeButtons.isEmpty() && m_sendTimer->isActive()) {
        m_sendTimer->stop();
    }
    
    // 冗余发送停止指令（发送多次，带间隔，确保电机收到停止命令）
    // 由于下位机可能在处理大量控制指令，需要给它时间处理停止指令
    for (int i = 0; i < STOP_COMMAND_REPEAT_COUNT; ++i) {
        if (mapping.targetType == DeviceMapping::Motor) {
            if (m_motorsViewModel) {
                m_motorsViewModel->stopMotor(mapping.targetId);
            }
        } else if (mapping.targetType == DeviceMapping::Cylinder) {
            if (m_cylindersViewModel) {
                m_cylindersViewModel->stopCylinder(mapping.targetId);
            }
        }
        
        // 在停止指令之间添加短暂延迟（除了最后一次）
        // 这样可以确保下位机有时间处理每个停止指令
        if (i < STOP_COMMAND_REPEAT_COUNT - 1) {
            QThread::msleep(STOP_COMMAND_INTERVAL_MS);
        }
    }
    
    // ========== 【实验1：电机控制响应数据采集】==========
    // 松开按钮时清零对应的电机指令值
    if (mapping.targetType == DeviceMapping::Motor) {
        if (mapping.targetId == 1) {
            m_motor1Command = 0;
        } else if (mapping.targetId == 5) {
            m_motor5Command = 0;
        }
        // 记录松开按钮后的状态
        recordMotorResponseData(m_motor1Command, m_motor5Command);
    }
    // =================================================*

    setStatusMessage(tr("设备已停止"));
}

void ManualModeViewModel::handleAxisChange(int joystickId, int axis, double value)
{
    Q_UNUSED(joystickId);
    Q_UNUSED(axis);
    Q_UNUSED(value);
    
    // 轴值变化不直接发送控制指令
    // 控制指令由定时器持续发送，会自动读取最新轴值
    // 这样可以实时响应轴值变化，同时保持稳定的发送频率
}

void ManualModeViewModel::sendControlCommands()
{
    if (!m_isEnabled || m_activeButtons.isEmpty()) {
        // 没有活动按钮时停止定时器
        if (m_sendTimer->isActive()) {
            m_sendTimer->stop();
        }
        return;
    }
    
    if (!m_joysticksViewModel) {
        return;
    }
    
    // 遍历所有活动按钮，发送控制指令（跳过点动模式的电机）
    for (auto it = m_activeButtons.begin(); it != m_activeButtons.end(); ++it) {
        const QString& key = it.key();
        const DeviceMapping& mapping = it.value();
        
        // 点动模式的电机不在定时器中持续发送
        if (mapping.targetType == DeviceMapping::Motor && m_motorsViewModel) {
            int currentMode = m_motorsViewModel->getCurrentControlMode(mapping.targetId);
            if (currentMode == 1) {
                // 点动模式(mode=1)，跳过（只在按下时发送一次）
                continue;
            }
        }
        
        sendControlCommandForButton(key, mapping);
    }
}

void ManualModeViewModel::sendControlCommandForButton(const QString& key, const DeviceMapping& mapping)
{
    if (!m_joysticksViewModel) {
        return;
    }
    
    // 从 key 解析 joystickId: "js{joystickId}_btn{button}"
    int joystickId = key.mid(2, key.indexOf('_') - 2).toInt();
    
    // 获取当前轴值
    double axisValue = 0.0;
    if (mapping.controlAxis >= 0) {
        // 有指定控制轴，读取轴值
        axisValue = m_joysticksViewModel->getAxisValue(joystickId, mapping.controlAxis);
        
        // 安全检查：如果轴值在死区内，发送停止指令而不是控制指令
        if (qAbs(axisValue) < AXIS_DEADZONE) {
            if (mapping.targetType == DeviceMapping::Motor && m_motorsViewModel) {
                m_motorsViewModel->stopMotor(mapping.targetId);
            } else if (mapping.targetType == DeviceMapping::Cylinder && m_cylindersViewModel) {
                m_cylindersViewModel->stopCylinder(mapping.targetId);
            }
            return;
        }
    } else {
        // 无控制轴（controlAxis = -1），使用固定值 1.0
        axisValue = 1.0;
    }
    
    // 根据设备类型发送控制指令
    if (mapping.targetType == DeviceMapping::Motor) {
        controlMotor(mapping, axisValue);
    } else if (mapping.targetType == DeviceMapping::Cylinder) {
        controlCylinder(mapping, axisValue);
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
        int currentMode = m_motorsViewModel->getCurrentControlMode(mapping.targetId);
        
        // 根据临时控制模式调用对应的方法
        // control_mode: 0=长动(速度控制), 1=点动(增量位置控制), 2=力矩控制
        switch (currentMode) {
            case 0:  // 长动 (Speed) - 速度控制
                m_motorsViewModel->setMotorSpeed(mapping.targetId, controlValue);
                break;
            case 1:  // 点动 - 使用增量式位置控制
                m_motorsViewModel->jogMotor(mapping.targetId, controlValue);
                break;
            case 2:  // 力矩 (Torque)
                m_motorsViewModel->setMotorTorque(mapping.targetId, controlValue);
                break;
        default:
            qCWarning(manualModeViewModel) << QString("未知控制模式 %1，使用长动模式").arg(currentMode);
            m_motorsViewModel->setMotorSpeed(mapping.targetId, controlValue);
            break;
        }
    }

    // ========== 【实验1：电机控制响应数据采集】==========
    // 记录手柄指令值和电机反馈速度
    // 注意：每个电机独立记录指令值，避免数据混淆
    static bool motorLogInitialized = false;
    static QString motorLogPath = QDir::currentPath() + "/log/motor_response_test.csv";
    static QElapsedTimer motorTimer;
    static qint64 startTime = 0;

    // 根据当前控制的电机更新对应的指令值
    if (mapping.targetId == 1) {
        m_motor1Command = controlValue;
    } else if (mapping.targetId == 5) {
        m_motor5Command = controlValue;
    }

    // 记录电机响应数据
    recordMotorResponseData(m_motor1Command, m_motor5Command);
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
    // 获取配置的固定值（control_value 根据 control_mode 已经是对应的 speed_value/position_value/torque_value）
    qint16 fixedValue = params.control_value;
    
    // 方向系数：Forward=+1, Reverse=-1
    int directionCoeff = (mapping.action == DeviceMapping::Forward) ? 1 : -1;
    
    qint16 controlValue = 0;
    
    // 死区内返回0
    if (qAbs(axisValue) < AXIS_DEADZONE) {
        controlValue = 0;
    } else {
        if (mapping.useFixed) {
            // 固定值模式：使用配置的固定值，根据轴方向和动作决定正负
            int axisSign = (axisValue > 0) ? 1 : -1;
            controlValue = static_cast<qint16>(axisSign * directionCoeff * fixedValue);
        } else {
            // 比例模式：引入基于指数曲线(平方)的非线性平滑映射
            // 使得摇杆在微动时拥有更宽广的低速起调区（防抖微调），大幅推动时能够迅速响应达到满速（高速越移）
            double curveValue = axisValue * qAbs(axisValue);
            controlValue = static_cast<qint16>(curveValue * directionCoeff * fixedValue);
        }
    }
    
    // --- 【实验2：摇杆非线性映射数据采集】 ---
    // 只记录非线性比例模式（use_fixed=false）的数据
    // 三列：Raw_Input(硬件值/32767归一化后的轴值,-1~1) | Normalized_Output(x|x|曲线值) | Actual_Cmd(乘K后实际指令)
    if (!mapping.useFixed && mapping.targetType == DeviceMapping::Motor) {
        static bool fileInitialized = false;
        static QString filePath = QDir::currentPath() + "/log/joystick_mapping.csv";
        if (!fileInitialized) {
            QDir().mkpath(QDir::currentPath() + "/log");
            QFile file(filePath);
            if (file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
                QTextStream out(&file);
                out << "Raw_Input,Normalized_Output,Actual_Cmd\n";
                file.close();
            }
            fileInitialized = true;
        }
        
        // 归一化输出：x*|x| 曲线值（−1~1）
        double normalizedOutput = 0.0;
        if (qAbs(axisValue) >= AXIS_DEADZONE) {
            double curveValue = axisValue * qAbs(axisValue);
            int dirCoeff = (mapping.action == DeviceMapping::Forward) ? 1 : -1;
            normalizedOutput = curveValue * dirCoeff;
        }
        
        QFile file(filePath);
        if (file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
            QTextStream out(&file);
            out << QString::number(axisValue, 'f', 4) << ","
                << QString::number(normalizedOutput, 'f', 4) << ","
                << controlValue << "\n";   // 实际发给电机的整数指令（如 0~15）
            file.close();
        }
    }
    // ---------------------------------
    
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
