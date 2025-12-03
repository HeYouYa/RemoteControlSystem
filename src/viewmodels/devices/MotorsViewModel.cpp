#include "MotorsViewModel.h"
#include "../../services/device/MotorService.h"
#include <QDebug>
#include <QtMath>

namespace RCS {

MotorsViewModel::MotorsViewModel(QObject* parent)
    : BaseMultiDeviceViewModel(MOTOR_COUNT, parent)
    , m_motorService(nullptr)
{
    // 基类构造函数已调用 initializeDeviceStates()
    // 使用 createDefaultDeviceState() 初始化 6 个电机状态
}

MotorsViewModel::~MotorsViewModel()
{
    cleanup();
}

// ========== 依赖注入 ==========

void MotorsViewModel::setMotorService(MotorService* service)
{
    if (m_motorService == service) {
        return;
    }
    
    // 断开旧服务的信号
    if (m_motorService) {
        disconnect(m_motorService, nullptr, this, nullptr);
    }
    
    m_motorService = service;
}

// ========== 重写基类方法 ==========

void MotorsViewModel::initialize()
{
    // 调用基类初始化
    BaseMultiDeviceViewModel::initialize();
    
    if (!m_motorService) {
        qWarning() << "MotorsViewModel::initialize - MotorService not set";
        return;
    }

    // 连接 MotorService 信号
    connect(m_motorService, &MotorService::motorStateChanged,
            this, &MotorsViewModel::onMotorStateChanged);

    // 从服务获取当前所有电机状态
    QList<quint8> motorIds = m_motorService->getAllMotorIds();
    for (quint8 motorId : motorIds) {
        if (isValidMotorId(motorId)) {
            MotorInfo info = m_motorService->getMotorState(motorId);
            onMotorStateChanged(motorId, info);
        }
    }
    
    qDebug() << "MotorsViewModel initialized with" << MOTOR_COUNT << "motors";
}

void MotorsViewModel::cleanup()
{
    // 断开服务信号
    if (m_motorService) {
        disconnect(m_motorService, nullptr, this, nullptr);
    }
    
    // 调用基类清理
    BaseMultiDeviceViewModel::cleanup();
}

void MotorsViewModel::refreshDevices()
{
    if (!m_motorService) {
        setStatusMessage(QStringLiteral("电机服务未设置"));
        return;
    }
    
    // 从服务获取当前所有电机状态
    QList<quint8> motorIds = m_motorService->getAllMotorIds();
    for (quint8 motorId : motorIds) {
        if (isValidMotorId(motorId)) {
            MotorInfo info = m_motorService->getMotorState(motorId);
            onMotorStateChanged(motorId, info);
        }
    }
    
    setStatusMessage(QStringLiteral("电机状态已刷新"));
}

// ========== 兼容旧 API ==========

QVariantMap MotorsViewModel::getMotorState(int motorId) const
{
    if (!isValidMotorId(motorId)) {
        qWarning() << "MotorsViewModel::getMotorState - Invalid motorId:" << motorId;
        return QVariantMap();
    }
    
    // motorId 1-6 对应 deviceId 0-5
    int deviceIndex = motorIdToDeviceIndex(motorId);
    return getDeviceState(deviceIndex);
}

MotorParams MotorsViewModel::getMotorParams(int motorId) const
{
    if (!isValidMotorId(motorId)) {
        qWarning() << "MotorsViewModel::getMotorParams - Invalid motorId:" << motorId;
        return MotorParams();  // 返回默认值，device_id = 0
    }
    
    if (!m_motorService) {
        qWarning() << "MotorsViewModel::getMotorParams - MotorService not set";
        return MotorParams();  // 返回默认值，device_id = 0
    }
    
    return m_motorService->getMotorParams(static_cast<quint8>(motorId));
}

// ========== 控制方法 ==========

void MotorsViewModel::setMotorSpeed(int motorId, int speed)
{
    if (!isValidMotorId(motorId)) {
        qWarning() << "MotorsViewModel::setMotorSpeed - Invalid motorId:" << motorId;
        return;
    }
    
    if (!m_motorService) {
        qWarning() << "MotorsViewModel::setMotorSpeed - MotorService not set";
        return;
    }
    
    m_motorService->controlMotor(static_cast<quint8>(motorId), 
                                  MotorControlType::Speed, 
                                  static_cast<qint16>(speed));
}

void MotorsViewModel::setMotorPosition(int motorId, int position)
{
    if (!isValidMotorId(motorId)) {
        qWarning() << "MotorsViewModel::setMotorPosition - Invalid motorId:" << motorId;
        return;
    }
    
    if (!m_motorService) {
        qWarning() << "MotorsViewModel::setMotorPosition - MotorService not set";
        return;
    }
    
    m_motorService->controlMotor(static_cast<quint8>(motorId), 
                                  MotorControlType::Position, 
                                  static_cast<qint16>(position));
}

void MotorsViewModel::setMotorTorque(int motorId, int torque)
{
    if (!isValidMotorId(motorId)) {
        qWarning() << "MotorsViewModel::setMotorTorque - Invalid motorId:" << motorId;
        return;
    }
    
    if (!m_motorService) {
        qWarning() << "MotorsViewModel::setMotorTorque - MotorService not set";
        return;
    }
    
    m_motorService->controlMotor(static_cast<quint8>(motorId), 
                                  MotorControlType::Torque, 
                                  static_cast<qint16>(torque));
}

void MotorsViewModel::stopMotor(int motorId)
{
    if (!isValidMotorId(motorId)) {
        qWarning() << "MotorsViewModel::stopMotor - Invalid motorId:" << motorId;
        return;
    }
    
    if (!m_motorService) {
        qWarning() << "MotorsViewModel::stopMotor - MotorService not set";
        return;
    }
    
    m_motorService->stopMotor(static_cast<quint8>(motorId));
}

void MotorsViewModel::stopAllMotors()
{
    if (!m_motorService) {
        qWarning() << "MotorsViewModel::stopAllMotors - MotorService not set";
        return;
    }
    
    for (int motorId = 1; motorId <= MOTOR_COUNT; ++motorId) {
        m_motorService->stopMotor(static_cast<quint8>(motorId));
    }
}

// ========== Protected 方法 ==========

QVariantMap MotorsViewModel::createDefaultDeviceState(int deviceId) const
{
    // deviceId 0-5 对应 motorId 1-6
    int motorId = deviceIndexToMotorId(deviceId);
    
    QVariantMap state;
    state[QStringLiteral("deviceId")] = deviceId;
    state[QStringLiteral("motorId")] = motorId;
    state[QStringLiteral("isConnected")] = false;
    state[QStringLiteral("name")] = QString("电机%1").arg(motorId);
    state[QStringLiteral("speed")] = 0.0;
    state[QStringLiteral("position")] = 0.0;
    state[QStringLiteral("torque")] = 0.0;
    state[QStringLiteral("voltage")] = 0.0;
    state[QStringLiteral("temperature")] = 0;
    state[QStringLiteral("isRunning")] = false;
    state[QStringLiteral("controlMode")] = QStringLiteral("speed");
    state[QStringLiteral("errorCode")] = 0;
    state[QStringLiteral("errorMessage")] = QString();
    return state;
}

// ========== 状态更新处理 ==========

void MotorsViewModel::onMotorStateChanged(quint8 motorId, const MotorInfo& info)
{
    if (!isValidMotorId(motorId)) {
        return;
    }
    
    int deviceIndex = motorIdToDeviceIndex(motorId);
    
    // 判断连接状态：收到状态更新信号表示电机已连接
    // 也可以通过 MotorService::getMotorStatus() 获取更准确的状态
    bool isConnected = true;  // 收到信号即表示连接
    if (m_motorService) {
        MotorStatus status = m_motorService->getMotorStatus(motorId);
        isConnected = (status != MotorStatus::Disconnected);
    }
    
    QVariantMap state;
    state[QStringLiteral("deviceId")] = deviceIndex;
    state[QStringLiteral("motorId")] = static_cast<int>(motorId);
    state[QStringLiteral("isConnected")] = isConnected;
    state[QStringLiteral("name")] = QString("电机%1").arg(motorId);
    state[QStringLiteral("speed")] = info.speed_rpm;
    state[QStringLiteral("position")] = info.position;
    state[QStringLiteral("torque")] = info.torque / 10.0;  // 转换为 N·m
    state[QStringLiteral("voltage")] = info.voltage;
    state[QStringLiteral("temperature")] = info.temperature;
    state[QStringLiteral("isRunning")] = (qAbs(info.speed_rpm) > 0.1);
    state[QStringLiteral("controlMode")] = QStringLiteral("speed");  // 默认模式
    state[QStringLiteral("errorCode")] = 0;
    state[QStringLiteral("errorMessage")] = QString();
    
    // 使用基类方法更新状态
    updateDeviceState(deviceIndex, state);
    
    // 发出兼容信号
    emit motorStateChanged(motorId);
    emit motorStatesChanged();
    
    // 更新连接计数
    int connected = 0;
    for (int i = 0; i < MOTOR_COUNT; ++i) {
        QVariantMap s = m_deviceStates.at(i).toMap();
        if (s.value(QStringLiteral("isConnected"), false).toBool()) {
            ++connected;
        }
    }
    setConnectedCount(connected);
}

// ========== Private 方法 ==========

bool MotorsViewModel::isValidMotorId(int motorId) const
{
    return motorId >= 1 && motorId <= MOTOR_COUNT;
}

int MotorsViewModel::motorIdToDeviceIndex(int motorId) const
{
    // motorId 1-6 对应 deviceIndex 0-5
    return motorId - 1;
}

int MotorsViewModel::deviceIndexToMotorId(int deviceIndex) const
{
    // deviceIndex 0-5 对应 motorId 1-6
    return deviceIndex + 1;
}

} // namespace RCS
