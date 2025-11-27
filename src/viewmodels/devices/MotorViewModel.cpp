#include "MotorViewModel.h"
#include "../../services/device/MotorService.h"
#include "../../common/types/CoreTypes.h"
#include <QtMath>

namespace RCS {

MotorViewModel::MotorViewModel(quint8 motorId, QObject* parent)
    : BaseDeviceViewModel(parent)
    , m_motorService(nullptr)
    , m_motorId(motorId)
    , m_targetSpeed(0)
    , m_targetPosition(0)
    , m_targetTorque(0)
    , m_controlMode(QStringLiteral("speed"))
    , m_currentSpeed(0.0)
    , m_currentPosition(0.0)
    , m_currentTorque(0.0)
    , m_currentVoltage(0.0)
    , m_currentTemperature(0)
    , m_isRunning(false)
{
    // 设置默认设备信息
    setDeviceName(QString("电机%1").arg(m_motorId));
    setDeviceId(QString("motor_%1").arg(m_motorId));
}

MotorViewModel::~MotorViewModel()
{
    cleanup();
}

// ========== 依赖注入 ==========

void MotorViewModel::setMotorService(MotorService* service)
{
    if (m_motorService == service) {
        return;
    }
    
    // 断开旧服务的信号
    if (m_motorService) {
        disconnect(m_motorService, nullptr, this, nullptr);
    }
    
    m_motorService = service;
    
    // 连接新服务的信号
    if (m_motorService) {
        // 监听电机状态变化 - 只监听当前 motorId 的状态
        connect(m_motorService, &MotorService::motorStateChanged,
                this, [this](quint8 motorId, const MotorInfo& info) {
            if (motorId == m_motorId) {
                onMotorStateChanged(info);
            }
        });
        
        // 监听电机错误 - 只监听当前 motorId 的错误
        connect(m_motorService, &MotorService::motorError,
                this, [this](quint8 motorId, const QString& error) {
            if (motorId == m_motorId) {
                emitFailure(QString("电机%1错误: %2").arg(m_motorId).arg(error));
            }
        });
    }
}

void MotorViewModel::setMotorId(quint8 id)
{
    if (m_motorId == id) {
        return;
    }
    
    m_motorId = id;
    
    // 更新设备名称和ID
    setDeviceName(QString("电机%1").arg(m_motorId));
    setDeviceId(QString("motor_%1").arg(m_motorId));
    
    emit motorIdChanged();
}

// ========== 属性设置器 ==========

void MotorViewModel::setTargetSpeed(int speed)
{
    if (m_targetSpeed == speed) {
        return;
    }
    
    m_targetSpeed = speed;
    emit targetSpeedChanged();
}

void MotorViewModel::setTargetPosition(int position)
{
    if (m_targetPosition == position) {
        return;
    }
    
    m_targetPosition = position;
    emit targetPositionChanged();
}

void MotorViewModel::setTargetTorque(int torque)
{
    if (m_targetTorque == torque) {
        return;
    }
    
    m_targetTorque = torque;
    emit targetTorqueChanged();
}

void MotorViewModel::setControlMode(const QString& mode)
{
    if (m_controlMode == mode) {
        return;
    }
    
    // 验证控制模式
    if (mode != "speed" && mode != "position" && mode != "torque") {
        emitFailure(QStringLiteral("无效的控制模式: %1").arg(mode));
        return;
    }
    
    m_controlMode = mode;
    emit controlModeChanged();
}

// ========== 基础控制 ==========

void MotorViewModel::start()
{
    // 检查初始化状态（来自 BaseViewModel）
    if (!isInitialized()) {
        emitFailure(QStringLiteral("电机未初始化"));
        return;
    }
    
    // 检查连接状态（来自 BaseDeviceViewModel）
    if (!isConnected()) {
        emitFailure(QStringLiteral("电机未连接"));
        return;
    }
    
    // 检查启用状态（来自 BaseDeviceViewModel）
    if (!isEnabled()) {
        emitFailure(QStringLiteral("电机已禁用"));
        return;
    }
    
    // 检查是否已经在运行
    if (m_isRunning) {
        emitFailure(QStringLiteral("电机已在运行"));
        return;
    }
    
    // 检查服务依赖
    if (!m_motorService) {
        emitFailure(QStringLiteral("电机服务未设置"));
        return;
    }
    
    // 设置加载状态（来自 BaseViewModel）
    setLoadingState(true);
    
    // 根据控制模式调用不同的服务方法
    bool success = false;
    
    if (m_controlMode == "speed") {
        success = m_motorService->controlMotor(m_motorId, MotorControlType::Speed, m_targetSpeed);
    } else if (m_controlMode == "position") {
        success = m_motorService->controlMotor(m_motorId, MotorControlType::Position, m_targetPosition);
    } else if (m_controlMode == "torque") {
        success = m_motorService->controlMotor(m_motorId, MotorControlType::Torque, m_targetTorque);
    }
    
    setLoadingState(false);
    
    if (success) {
        setRunning(true);
        updateLastUpdateTime(); // 来自 BaseDeviceViewModel
        emitSuccess(QStringLiteral("电机启动成功"));
    } else {
        emitFailure(QStringLiteral("电机启动失败"));
    }
}

void MotorViewModel::stop()
{
    if (!m_isRunning) {
        return;
    }
    
    if (!m_motorService) {
        emitFailure(QStringLiteral("电机服务未设置"));
        return;
    }
    
    setLoadingState(true);
    
    // 调用服务停止电机
    bool success = m_motorService->stopMotor(m_motorId);
    
    setLoadingState(false);
    
    if (success) {
        setRunning(false);
        updateLastUpdateTime();
        emitSuccess(QStringLiteral("电机已停止"));
    } else {
        emitFailure(QStringLiteral("电机停止失败"));
    }
}

void MotorViewModel::emergencyStop()
{
    if (!m_motorService) {
        emitFailure(QStringLiteral("电机服务未设置"));
        return;
    }
    
    // 急停不检查状态，直接执行
    m_motorService->stopMotor(m_motorId);
    
    setRunning(false);
    setEnabled(false);
    updateLastUpdateTime();
    emitSuccess(QString("电机%1急停").arg(m_motorId));
}

// ========== 重写基类方法 ==========

void MotorViewModel::initialize()
{
    // 调用基类初始化（来自 BaseViewModel）
    BaseDeviceViewModel::initialize();
    
    // 电机特定的初始化
    setControlMode(QStringLiteral("speed"));
    setTargetSpeed(0);
    setTargetPosition(0);
    setTargetTorque(0);
    
    emitSuccess(QStringLiteral("电机初始化完成"));
}

void MotorViewModel::cleanup()
{
    // 清理电机特定资源
    if (m_isRunning) {
        stop();
    }
    
    // 重置状态
    setCurrentSpeed(0.0);
    setCurrentPosition(0.0);
    setCurrentTorque(0.0);
    setCurrentVoltage(0.0);
    setCurrentTemperature(0);
    setRunning(false);
    
    // 调用基类清理（来自 BaseViewModel）
    BaseDeviceViewModel::cleanup();
}

void MotorViewModel::connectDevice()
{
    // 调用基类连接（来自 BaseDeviceViewModel）
    BaseDeviceViewModel::connectDevice();
    
    if (!m_motorService) {
        emitFailure(QStringLiteral("电机服务未设置"));
        setConnectionStatus(QStringLiteral("连接失败"));
        return;
    }
    
    setLoadingState(true);
    
    // 检查电机是否已注册
    bool success = m_motorService->isMotorRegistered(m_motorId);
    
    setLoadingState(false);
    
    if (success) {
        setConnected(true); // 会自动更新 connectionStatus 为 "已连接"
        emitSuccess(QString("电机%1连接成功").arg(m_motorId));
        
        // 连接成功后立即更新一次状态
        updateStatus();
    } else {
        setConnected(false);
        emitFailure(QString("电机%1未注册或连接失败").arg(m_motorId));
    }
}

void MotorViewModel::disconnectDevice()
{
    // 先停止电机
    if (m_isRunning) {
        stop();
    }
    
    // 调用基类断开（来自 BaseDeviceViewModel）
    BaseDeviceViewModel::disconnectDevice();
    
    if (!m_motorService) {
        setConnected(false);
        return;
    }
    
    // 注意：MotorService 中电机是通过 registerMotor/unregisterMotor 管理的
    // 这里的 disconnect 只是 ViewModel 层面的断开，不注销电机
    
    setConnected(false); // 会自动设置 enabled = false 和 connectionStatus = "已断开"
    emitSuccess(QString("电机%1已断开").arg(m_motorId));
}

void MotorViewModel::resetDevice()
{
    // 调用基类重置（来自 BaseDeviceViewModel）
    BaseDeviceViewModel::resetDevice();
    
    // 重置电机特定状态
    setTargetSpeed(0);
    setTargetPosition(0);
    setTargetTorque(0);
    setControlMode(QStringLiteral("speed"));
    
    setCurrentSpeed(0.0);
    setCurrentPosition(0.0);
    setCurrentTorque(0.0);
    setCurrentVoltage(0.0);
    setCurrentTemperature(0);
    setRunning(false);
    
    emitSuccess(QStringLiteral("电机已重置"));
}

void MotorViewModel::updateStatus()
{
    if (!m_motorService) {
        return;
    }
    
    if (!isConnected()) {
        return;
    }
    
    // 从服务读取电机状态
    MotorInfo info = m_motorService->getMotorState(m_motorId);
    onMotorStateChanged(info);
    
    // 调用基类更新（来自 BaseDeviceViewModel）
    // 会更新 lastUpdateTime 并发送 deviceStatusUpdated 信号
    BaseDeviceViewModel::updateStatus();
}

// ========== Protected 方法 ==========

void MotorViewModel::setCurrentSpeed(double speed)
{
    if (qFuzzyCompare(m_currentSpeed, speed)) {
        return;
    }
    
    m_currentSpeed = speed;
    emit currentSpeedChanged();
}

void MotorViewModel::setCurrentPosition(double position)
{
    if (qFuzzyCompare(m_currentPosition, position)) {
        return;
    }
    
    m_currentPosition = position;
    emit currentPositionChanged();
}

void MotorViewModel::setCurrentTorque(double torque)
{
    if (qFuzzyCompare(m_currentTorque, torque)) {
        return;
    }
    
    m_currentTorque = torque;
    emit currentTorqueChanged();
}

void MotorViewModel::setCurrentVoltage(double voltage)
{
    if (qFuzzyCompare(m_currentVoltage, voltage)) {
        return;
    }
    
    m_currentVoltage = voltage;
    emit currentVoltageChanged();
}

void MotorViewModel::setCurrentTemperature(int temperature)
{
    if (m_currentTemperature == temperature) {
        return;
    }
    
    m_currentTemperature = temperature;
    emit currentTemperatureChanged();
}

void MotorViewModel::setRunning(bool running)
{
    if (m_isRunning == running) {
        return;
    }
    
    m_isRunning = running;
    emit isRunningChanged();
}

// ========== Private 方法 ==========

void MotorViewModel::onMotorStateChanged(const MotorInfo& info)
{
    // 更新所有状态
    setCurrentSpeed(info.speed_rpm);
    setCurrentPosition(info.position);
    setCurrentTorque(info.torque / 10.0);  // 转换为 N·m
    setCurrentVoltage(info.voltage);
    setCurrentTemperature(info.temperature);
    
    // 根据速度判断运行状态
    bool running = (qAbs(info.speed_rpm) > 0.1);
    setRunning(running);
    
    // 更新最后更新时间
    updateLastUpdateTime();
}

} // namespace RCS

