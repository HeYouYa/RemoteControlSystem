#include "MotorDeviceInstance.h"
#include <QDebug>
#include <QThread>
#include <QtMath>

namespace RCS {

MotorDeviceInstance::MotorDeviceInstance(const DeviceInfo& info, QObject* parent)
    : DeviceInstance(info, parent)
{
    qCDebug(deviceInstance) << "创建电机设备实例:" << info.id;
    
    // 初始化电机默认配置
    m_config["maxSpeed"] = m_maxSpeed;
    m_config["minPosition"] = m_minPosition;
    m_config["maxPosition"] = m_maxPosition;
    m_config["homePosition"] = m_homePosition;
    m_config["positionTolerance"] = m_positionTolerance;
    
    // 创建运动控制定时器
    m_movementTimer = new QTimer(this);
    QObject::connect(m_movementTimer, &QTimer::timeout, this, &MotorDeviceInstance::onMovementTimer);
}

MotorDeviceInstance::~MotorDeviceInstance()
{
    if (m_movementTimer && m_movementTimer->isActive()) {
        m_movementTimer->stop();
    }
    qCDebug(deviceInstance) << "销毁电机设备实例:" << m_info.id;
}

DeviceOperationResult MotorDeviceInstance::connect()
{
    qCDebug(deviceInstance) << "连接电机设备:" << m_info.id;
    
    // 模拟连接过程
    setStatus(DeviceStatus::Connecting);
    
    // 这里应该是实际的设备连接逻辑
    QThread::msleep(100); // 模拟连接延迟
    
    setStatus(DeviceStatus::Connected);
    emitEvent("connected", QVariantMap(), ErrorLevel::Info);
    updateStatistics("connect", true);
    
    return DeviceOperationResult(true, "电机连接成功");
}

DeviceOperationResult MotorDeviceInstance::disconnect()
{
    qCDebug(deviceInstance) << "断开电机设备:" << m_info.id;
    
    // 停止运动
    if (m_isMoving) {
        stopMotor();
    }
    
    // 禁用电机
    enableMotor(false);
    
    // 停止监控
    if (m_isMonitoring) {
        stopMonitoring();
    }
    
    setStatus(DeviceStatus::Disconnected);
    emitEvent("disconnected", QVariantMap(), ErrorLevel::Info);
    updateStatistics("disconnect", true);
    
    return DeviceOperationResult(true, "电机断开成功");
}

DeviceOperationResult MotorDeviceInstance::sendCommand(const DeviceCommand& command)
{
    qCDebug(deviceInstance) << "电机执行命令:" << m_info.id << command.commandType;
    
    updateLastActivity();
    
    DeviceOperationResult result(false, "未知命令");
    
    if (command.commandType == "moveToPosition") {
        double position = command.parameters.value("position").toDouble();
        double speed = command.parameters.value("speed", m_maxSpeed).toDouble();
        result = moveToPosition(position, speed);
    }
    else if (command.commandType == "setSpeed") {
        double speed = command.parameters.value("speed").toDouble();
        result = setSpeed(speed);
    }
    else if (command.commandType == "home") {
        result = homeMotor();
    }
    else if (command.commandType == "stop") {
        result = stopMotor();
    }
    else if (command.commandType == "enable") {
        bool enable = command.parameters.value("enable", true).toBool();
        result = enableMotor(enable);
    }
    else if (command.commandType == "jog") {
        double distance = command.parameters.value("distance").toDouble();
        double newPosition = m_currentPosition + distance;
        result = moveToPosition(newPosition);
    }
    
    updateStatistics("command_" + command.commandType, result.success);
    
    // 异步发送命令完成信号
    QTimer::singleShot(0, [this, command, result]() {
        emit commandCompleted(command.commandId, result);
    });
    
    return result;
}

DeviceOperationResult MotorDeviceInstance::performSelfTest()
{
    qCDebug(deviceInstance) << "电机自检:" << m_info.id;
    
    setStatus(DeviceStatus::Initializing);
    
    // 模拟自检过程
    QThread::msleep(300);
    
    QVariantMap testResults;
    testResults["encoder"] = "OK";
    testResults["driver"] = "OK";
    testResults["communication"] = "OK";
    testResults["limits"] = "OK";
    testResults["currentPosition"] = m_currentPosition;
    testResults["isHomed"] = m_isHomed;
    
    setStatus(DeviceStatus::Connected);
    emitEvent("selfTestCompleted", testResults, ErrorLevel::Info);
    updateStatistics("selfTest", true);
    
    return DeviceOperationResult(true, "电机自检通过", testResults);
}

DeviceOperationResult MotorDeviceInstance::resetDevice()
{
    qCDebug(deviceInstance) << "重置电机设备:" << m_info.id;
    
    // 停止运动
    if (m_isMoving) {
        stopMotor();
    }
    
    // 重置状态
    m_currentPosition = 0.0;
    m_targetPosition = 0.0;
    m_currentSpeed = 0.0;
    m_isEnabled = false;
    m_isHomed = false;
    m_totalMoves = 0;
    m_totalDistance = 0.0;
    
    // 重置统计信息
    resetStatistics();
    
    emitEvent("deviceReset", QVariantMap(), ErrorLevel::Info);
    
    return DeviceOperationResult(true, "电机重置成功");
}

DeviceOperationResult MotorDeviceInstance::moveToPosition(double position, double speed)
{
    if (!m_isEnabled) {
        return DeviceOperationResult(false, "电机未使能");
    }
    
    if (!validatePosition(position)) {
        return DeviceOperationResult(false, QString("位置超出范围: %1 (范围: %2 ~ %3)")
                                    .arg(position).arg(m_minPosition).arg(m_maxPosition));
    }
    
    if (!validateSpeed(speed)) {
        return DeviceOperationResult(false, QString("速度超出范围: %1 (最大: %2)")
                                    .arg(speed).arg(m_maxSpeed));
    }
    
    if (m_isMoving) {
        // 停止当前运动
        stopMotor();
    }
    
    m_targetPosition = position;
    m_currentSpeed = speed;
    m_isMoving = true;
    m_lastMoveTime = QDateTime::currentDateTime();
    
    // 计算运动步长
    double distance = qAbs(m_targetPosition - m_currentPosition);
    m_movementStep = (m_targetPosition > m_currentPosition ? 1.0 : -1.0) * 
                     qMin(speed * (m_movementInterval / 1000.0), distance);
    
    setStatus(DeviceStatus::Running);
    
    // 启动运动定时器
    m_movementTimer->start(m_movementInterval);
    
    QVariantMap moveData;
    moveData["targetPosition"] = position;
    moveData["speed"] = speed;
    moveData["distance"] = distance;
    
    emitEvent("movementStarted", moveData, ErrorLevel::Info);
    
    qCDebug(deviceInstance) << "电机开始移动:" << m_info.id 
                           << "从" << m_currentPosition 
                           << "到" << position 
                           << "速度" << speed;
    
    return DeviceOperationResult(true, "运动开始", moveData);
}

DeviceOperationResult MotorDeviceInstance::setSpeed(double speed)
{
    if (!validateSpeed(speed)) {
        return DeviceOperationResult(false, QString("速度超出范围: %1 (最大: %2)")
                                    .arg(speed).arg(m_maxSpeed));
    }
    
    m_currentSpeed = speed;
    m_config["currentSpeed"] = speed;
    
    // 如果正在运动，更新运动步长
    if (m_isMoving) {
        double distance = qAbs(m_targetPosition - m_currentPosition);
        m_movementStep = (m_targetPosition > m_currentPosition ? 1.0 : -1.0) * 
                         qMin(speed * (m_movementInterval / 1000.0), distance);
    }
    
    QVariantMap data;
    data["speed"] = speed;
    emitEvent("speedChanged", data, ErrorLevel::Info);
    
    qCDebug(deviceInstance) << "电机速度设置:" << m_info.id << speed;
    
    return DeviceOperationResult(true, "速度设置成功");
}

DeviceOperationResult MotorDeviceInstance::homeMotor()
{
    qCDebug(deviceInstance) << "电机回零:" << m_info.id;
    
    if (!m_isEnabled) {
        return DeviceOperationResult(false, "电机未使能");
    }
    
    // 移动到零点位置
    auto result = moveToPosition(m_homePosition, m_maxSpeed * 0.5); // 回零使用较慢速度
    
    if (result.success) {
        m_isHomed = true;
        emitEvent("homed", QVariantMap(), ErrorLevel::Info);
        qCDebug(deviceInstance) << "电机回零完成:" << m_info.id;
    }
    
    return result;
}

DeviceOperationResult MotorDeviceInstance::stopMotor()
{
    if (!m_isMoving) {
        return DeviceOperationResult(false, "电机未在运动");
    }
    
    m_isMoving = false;
    m_movementTimer->stop();
    m_currentSpeed = 0.0;
    
    setStatus(DeviceStatus::Connected);
    
    QVariantMap stopData;
    stopData["stoppedAt"] = m_currentPosition;
    stopData["targetWas"] = m_targetPosition;
    
    emitEvent("movementStopped", stopData, ErrorLevel::Info);
    
    qCDebug(deviceInstance) << "电机停止运动:" << m_info.id << "位置:" << m_currentPosition;
    
    return DeviceOperationResult(true, "电机停止成功", stopData);
}

DeviceOperationResult MotorDeviceInstance::enableMotor(bool enable)
{
    if (m_isEnabled == enable) {
        return DeviceOperationResult(true, enable ? "电机已使能" : "电机已禁用");
    }
    
    if (!enable && m_isMoving) {
        // 禁用前先停止运动
        stopMotor();
    }
    
    m_isEnabled = enable;
    
    QVariantMap data;
    data["enabled"] = enable;
    emitEvent(enable ? "motorEnabled" : "motorDisabled", data, ErrorLevel::Info);
    
    qCDebug(deviceInstance) << "电机使能状态:" << m_info.id << (enable ? "使能" : "禁用");
    
    return DeviceOperationResult(true, enable ? "电机使能成功" : "电机禁用成功");
}

void MotorDeviceInstance::onMonitorTimer()
{
    // 调用基类方法更新基础监控数据
    DeviceInstance::onMonitorTimer();
    
    // 更新电机特有的监控数据
    QVariantMap metrics;
    metrics["currentPosition"] = m_currentPosition;
    metrics["targetPosition"] = m_targetPosition;
    metrics["currentSpeed"] = m_currentSpeed;
    metrics["isMoving"] = m_isMoving;
    metrics["isEnabled"] = m_isEnabled;
    metrics["isHomed"] = m_isHomed;
    metrics["totalMoves"] = m_totalMoves;
    metrics["totalDistance"] = m_totalDistance;
    
    QVariantMap status;
    status["temperature"] = 35.0 + (qrand() % 10 - 5); // 模拟温度变化
    status["current"] = m_isMoving ? (2.5 + (qrand() % 10) * 0.1) : 0.1; // 模拟电流
    status["voltage"] = 24.0 + (qrand() % 4 - 2) * 0.1; // 模拟电压
    
    updateMonitorData(metrics, status);
}

void MotorDeviceInstance::onMovementTimer()
{
    if (!m_isMoving) {
        return;
    }
    
    updateMovement();
    
    // 检查是否到达目标位置
    if (qAbs(m_currentPosition - m_targetPosition) <= m_positionTolerance) {
        completeMovement();
    }
}

bool MotorDeviceInstance::validatePosition(double position) const
{
    return position >= m_minPosition && position <= m_maxPosition;
}

bool MotorDeviceInstance::validateSpeed(double speed) const
{
    return speed > 0 && speed <= m_maxSpeed;
}

void MotorDeviceInstance::updateMovement()
{
    double oldPosition = m_currentPosition;
    
    // 更新位置
    m_currentPosition += m_movementStep;
    
    // 确保不超过目标位置
    if ((m_movementStep > 0 && m_currentPosition > m_targetPosition) ||
        (m_movementStep < 0 && m_currentPosition < m_targetPosition)) {
        m_currentPosition = m_targetPosition;
    }
    
    // 更新统计
    double distance = qAbs(m_currentPosition - oldPosition);
    m_totalDistance += distance;
    
    updateMotorStats();
}

void MotorDeviceInstance::completeMovement()
{
    m_isMoving = false;
    m_movementTimer->stop();
    m_currentSpeed = 0.0;
    m_totalMoves++;
    
    setStatus(DeviceStatus::Connected);
    
    QVariantMap completeData;
    completeData["finalPosition"] = m_currentPosition;
    completeData["targetPosition"] = m_targetPosition;
    completeData["moveTime"] = m_lastMoveTime.msecsTo(QDateTime::currentDateTime());
    
    emitEvent("movementCompleted", completeData, ErrorLevel::Info);
    
    qCDebug(deviceInstance) << "电机运动完成:" << m_info.id 
                           << "最终位置:" << m_currentPosition;
}

void MotorDeviceInstance::updateMotorStats()
{
    // 可以在这里添加更多电机统计逻辑
    // 例如：平均速度、运动时间统计等
}

} // namespace RCS
