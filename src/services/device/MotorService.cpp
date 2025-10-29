#include "MotorService.h"
#include "../../common/interfaces/ICommunicationService.h"
#include "../../domain/devices/motor/codecs/MotorCodec.h"
#include "../../infrastructure/serialport/MessageProtocol.h"
#include "../../events/DeviceEvents.h"
#include "../../events/SerialEvents.h"
#include "../../services/log/LogService.h"
#include <QDebug>
#include <QUuid>
#include <QLoggingCategory>

Q_LOGGING_CATEGORY(motorService, "RCS.MotorService")

namespace RCS {

MotorService::MotorService(QObject* parent)
    : QObject(parent)
    , m_eventBus(nullptr)
    , m_stateStore(nullptr)
    , m_commService(nullptr)
    , m_logService(nullptr)
{
    qDebug() << "[MotorService] 创建电机服务";
}

MotorService::~MotorService()
{
    shutdown();
    qDebug() << "[MotorService] 销毁电机服务";
}

bool MotorService::initialize()
{
    qDebug() << "[MotorService] 初始化电机服务";
    
    if (!m_eventBus || !m_stateStore || !m_commService) {
        qWarning() << "[MotorService] 依赖注入未完成，无法初始化";
        return false;
    }
    
    // 订阅串口数据接收事件
    m_eventBus->subscribe("SERIAL_DATA_RECEIVED", [this](std::shared_ptr<IEvent> event) {
        auto dataEvent = std::dynamic_pointer_cast<SerialDataReceivedEvent>(event);
        if (dataEvent) {
            onSerialDataReceived(dataEvent->connectionId(), dataEvent->message());
        }
    });
    
    qDebug() << "[MotorService] 电机服务初始化完成";
    return true;
}

void MotorService::shutdown()
{
    QMutexLocker locker(&m_mutex);
    qDebug() << "[MotorService] 关闭电机服务，当前管理" << m_motors.size() << "个电机";
    m_motors.clear();
}

void MotorService::setEventBus(IEventBus* eventBus)
{
    m_eventBus = eventBus;
}

void MotorService::setStateStore(IStateStore* stateStore)
{
    m_stateStore = stateStore;
}

void MotorService::setCommunicationService(ICommunicationService* commService)
{
    m_commService = commService;
}

void MotorService::setLogService(LogService* logService)
{
    m_logService = logService;
    qDebug() << "[MotorService] LogService已注入";
}

void MotorService::setSerialConnection(const QString& connectionId)
{
    QMutexLocker locker(&m_mutex);
    m_serialConnectionId = connectionId;
    qDebug() << "[MotorService] 设置串口连接:" << connectionId;
}

bool MotorService::registerMotor(quint8 motorId, const MotorParams& params)
{
    QMutexLocker locker(&m_mutex);
    
    if (m_motors.contains(motorId)) {
        qWarning() << "[MotorService] 电机已注册:" << motorId;
        return false;
    }
    
    MotorState state;
    state.params = params;
    state.currentInfo = MotorInfo(); // 初始化为默认状态
    state.lastUpdateTime = QDateTime::currentDateTime();
    state.isCalibrating = false;
    
    m_motors.insert(motorId, state);
    
    qDebug() << "[MotorService] 注册电机:" << motorId << params.id;
    
    // 记录设备日志：注册电机
    if (m_logService) {
        m_logService->logDevice(QString::number(motorId), "motor", "registered",
                               LogLevel::Info, 
                               QString("注册电机: ID=%1, 名称=%2").arg(motorId).arg(params.id));
    }
    
    // 更新StateStore
    updateStateStore(motorId);
    
    return true;
}

void MotorService::unregisterMotor(quint8 motorId)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_motors.contains(motorId)) {
        qWarning() << "[MotorService] 电机未注册，无法注销:" << motorId;
        return;
    }
    
    m_motors.remove(motorId);
    qDebug() << "[MotorService] 注销电机:" << motorId;
    
    // TODO: 从StateStore移除（需要通过Action）
    // if (m_stateStore) {
    //     m_stateStore->removeState(QString("motor_%1").arg(motorId));
    // }
}

bool MotorService::controlMotor(quint8 motorId, MotorControlType controlType, qint16 value)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_motors.contains(motorId)) {
        QString error = QString("电机未注册: %1").arg(motorId);
        qWarning() << "[MotorService]" << error;
        publishMotorError(motorId, error);
        return false;
    }
    
    qDebug() << "[MotorService] 控制电机:" << motorId 
             << "类型:" << static_cast<int>(controlType)
             << "值:" << value;
    
    // 安全限制检查（简化版：直接截断超限值）
    qint16 safeValue = value;
    switch (controlType) {
    case MotorControlType::Speed:
        safeValue = checkSpeedLimit(motorId, value);
        break;
    case MotorControlType::Position:
        safeValue = checkPositionLimit(motorId, value);
        break;
    case MotorControlType::Torque:
        safeValue = checkTorqueLimit(motorId, static_cast<quint8>(value));
        break;
    case MotorControlType::Stop:
        // Stop命令无需检查
        break;
    }
    
    if (safeValue != value) {
        qCInfo(motorService) << QString("电机%1参数已调整: %2 -> %3")
            .arg(motorId).arg(value).arg(safeValue);
    }
    
    // 使用MotorCodec编码控制命令
    QByteArray payload = MotorCodec::encodeControl(motorId, 
        static_cast<quint8>(controlType), safeValue);
    
    // 构建数据单元
    ProtocolDataUnit unit = MotorCodec::buildDataUnit(motorId, 
        MotorCodec::DATATYPE_CONTROL_MOTOR, payload);
    
    // 打包成完整帧
    QByteArray dataUnit = MessageProtocol::packDataUnits({unit});
    
    // 发送
    bool success = sendMotorDataUnit(motorId, dataUnit);
    
    if (!success) {
        publishMotorError(motorId, "发送控制命令失败");
        
        // 记录设备日志：控制失败
        if (m_logService) {
            m_logService->logDevice(QString::number(motorId), "motor", "control_failed",
                                   LogLevel::Warning, "发送控制命令失败");
        }
    } else {
        // 记录设备日志：控制成功
        if (m_logService) {
            QString controlTypeStr;
            switch(controlType) {
                case MotorControlType::Speed: controlTypeStr = "速度"; break;
                case MotorControlType::Position: controlTypeStr = "位置"; break;
                case MotorControlType::Torque: controlTypeStr = "力矩"; break;
                case MotorControlType::Stop: controlTypeStr = "停止"; break;
            }
            m_logService->logDevice(QString::number(motorId), "motor", "control_success",
                                   LogLevel::Info, 
                                   QString("电机控制: %1=%2").arg(controlTypeStr).arg(safeValue));
        }
    }
    
    return success;
}

bool MotorService::stopMotor(quint8 motorId)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_motors.contains(motorId)) {
        QString error = QString("电机未注册: %1").arg(motorId);
        qWarning() << "[MotorService]" << error;
        publishMotorError(motorId, error);
        return false;
    }
    
    qDebug() << "[MotorService] 停止电机:" << motorId;
    
    // 使用MotorCodec编码停止命令
    QByteArray payload = MotorCodec::encodeStop(motorId);
    
    // 构建数据单元
    ProtocolDataUnit unit = MotorCodec::buildDataUnit(motorId, 
        MotorCodec::DATATYPE_STOP_MOTOR, payload);
    
    // 打包成完整帧
    QByteArray dataUnit = MessageProtocol::packDataUnits({unit});
    
    // 发送
    bool success = sendMotorDataUnit(motorId, dataUnit);
    
    if (!success) {
        publishMotorError(motorId, "发送停止命令失败");
        
        // 记录设备日志：停止失败
        if (m_logService) {
            m_logService->logDevice(QString::number(motorId), "motor", "stop_failed",
                                   LogLevel::Warning, "发送停止命令失败");
        }
    } else {
        // 记录设备日志：停止成功
        if (m_logService) {
            m_logService->logDevice(QString::number(motorId), "motor", "stopped",
                                   LogLevel::Info, QString("电机 %1 停止").arg(motorId));
        }
    }
    
    return success;
}

bool MotorService::calibrateMotor(quint8 motorId)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_motors.contains(motorId)) {
        QString error = QString("电机未注册: %1").arg(motorId);
        qWarning() << "[MotorService]" << error;
        publishMotorError(motorId, error);
        return false;
    }
    
    qDebug() << "[MotorService] 校准电机:" << motorId;
    
    // 标记为校准中
    m_motors[motorId].isCalibrating = true;
    
    // TODO: 实现具体的校准逻辑
    // 这里需要根据V1的校准协议来实现
    
    return true;
}

MotorInfo MotorService::getMotorState(quint8 motorId) const
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_motors.contains(motorId)) {
        qWarning() << "[MotorService] 获取状态失败，电机未注册:" << motorId;
        return MotorInfo();
    }
    
    return m_motors[motorId].currentInfo;
}

MotorParams MotorService::getMotorParams(quint8 motorId) const
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_motors.contains(motorId)) {
        qWarning() << "[MotorService] 获取参数失败，电机未注册:" << motorId;
        return MotorParams();
    }
    
    return m_motors[motorId].params;
}

QList<quint8> MotorService::getAllMotorIds() const
{
    QMutexLocker locker(&m_mutex);
    return m_motors.keys();
}

bool MotorService::isMotorRegistered(quint8 motorId) const
{
    QMutexLocker locker(&m_mutex);
    return m_motors.contains(motorId);
}

void MotorService::onSerialDataReceived(const QString& connectionId, const CommunicationMessage& message)
{
    // 解析数据单元
    QList<ProtocolDataUnit> units = MessageProtocol::parseDataUnits(message.payload);
    
    for (const auto& unit : units) {
        // 检查是否是电机反馈数据
        if (unit.dataType == MotorCodec::DATATYPE_MOTOR_FEEDBACK) {
            parseMotorFeedback(unit.deviceId, unit.data);
        }
    }
}

bool MotorService::sendMotorDataUnit(quint8 motorId, const QByteArray& dataUnit)
{
    if (!m_commService) {
        qWarning() << "[MotorService] CommunicationService未设置";
        return false;
    }
    
    // 这里假设已经有一个串口连接
    // 实际使用时需要根据配置获取正确的connectionId
    if (m_serialConnectionId.isEmpty()) {
        // 尝试获取活动的串口连接
        // TODO: 从配置或状态中获取
        qWarning() << "[MotorService] 串口连接ID未设置";
        return false;
    }
    
    CommunicationMessage msg;
    msg.messageId = QUuid::createUuid().toString();
    msg.payload = dataUnit;
    msg.timestamp = QDateTime::currentDateTime();
    
    return m_commService->sendMessage(m_serialConnectionId, msg);
}

void MotorService::parseMotorFeedback(quint8 motorId, const QByteArray& data)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_motors.contains(motorId)) {
        qWarning() << "[MotorService] 收到未注册电机的反馈数据:" << motorId;
        return;
    }
    
    // 使用MotorCodec解析反馈数据
    auto infoOpt = MotorCodec::parseFeedback(data);
    
    if (!infoOpt.has_value()) {
        QString error = QString("解析电机%1反馈数据失败").arg(motorId);
        qWarning() << "[MotorService]" << error;
        publishMotorError(motorId, error);
        return;
    }
    
    MotorInfo info = infoOpt.value();
    
    // 更新本地状态
    QDateTime now = QDateTime::currentDateTime();
    QDateTime lastUpdate = m_motors[motorId].lastUpdateTime;
    
    m_motors[motorId].currentInfo = info;
    m_motors[motorId].lastUpdateTime = now;
    
    // 节流：只在距离上次更新超过100ms时才打印日志和发布事件
    qint64 elapsedMs = lastUpdate.msecsTo(now);
    bool shouldUpdate = (elapsedMs >= 100);
    
    if (shouldUpdate) {
        qCDebug(motorService) << "电机" << motorId << "状态:"
                 << "速度=" << info.speed_rpm
                 << "位置=" << info.position
                 << "温度=" << info.temperature
                 << "电压=" << info.voltage
                 << "力矩=" << info.torque;
        
        // 温度保护检查
        checkTemperatureProtection(motorId, info.temperature);
        
        // 发布状态变化事件
        publishMotorStateChanged(motorId, info);
        
        // 更新StateStore
        updateStateStore(motorId);
    }
}

void MotorService::publishMotorStateChanged(quint8 motorId, const MotorInfo& info)
{
    if (!m_eventBus) {
        return;
    }
    
    auto event = std::make_shared<MotorStateChangedEvent>(motorId, info);
    m_eventBus->publish(event);
    
    // 同时发射Qt信号
    emit motorStateChanged(motorId, info);
}

void MotorService::publishMotorError(quint8 motorId, const QString& error)
{
    if (!m_eventBus) {
        return;
    }
    
    auto event = std::make_shared<MotorErrorEvent>(motorId, error);
    m_eventBus->publish(event);
    
    // 同时发射Qt信号
    emit motorError(motorId, error);
}

void MotorService::updateStateStore(quint8 motorId)
{
    // TODO: 使用Action/Reducer模式更新StateStore
    // 目前StateStore使用Redux模式，需要通过dispatch(action)来更新状态
    // 这里暂时注释，后续实现完整的Action系统后再启用
    
    Q_UNUSED(motorId);
    
    // if (!m_stateStore || !m_motors.contains(motorId)) {
    //     return;
    // }
    // 
    // const MotorState& state = m_motors[motorId];
    // 
    // // 创建UpdateMotorStateAction
    // auto action = std::make_shared<UpdateMotorStateAction>(motorId, state);
    // m_stateStore->dispatch(action);
}

// ==================== 安全限制检查（简化版）====================

qint16 MotorService::checkSpeedLimit(quint8 motorId, qint16 speed)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_motors.contains(motorId)) {
        return speed;
    }
    
    const MotorParams& params = m_motors[motorId].params;
    
    // 简单限制：超出范围则截断
    if (speed > params.max_speed) {
        qCWarning(motorService) << QString("电机%1速度超限: %2 > %3，已限制")
            .arg(motorId).arg(speed).arg(params.max_speed);
        return params.max_speed;
    }
    
    if (speed < params.min_speed) {
        qCWarning(motorService) << QString("电机%1速度超限: %2 < %3，已限制")
            .arg(motorId).arg(speed).arg(params.min_speed);
        return params.min_speed;
    }
    
    return speed;
}

qint16 MotorService::checkPositionLimit(quint8 motorId, qint16 position)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_motors.contains(motorId)) {
        return position;
    }
    
    const MotorParams& params = m_motors[motorId].params;
    
    // 简单限制：超出范围则截断
    if (position > params.max_position) {
        qCWarning(motorService) << QString("电机%1位置超限: %2 > %3，已限制")
            .arg(motorId).arg(position).arg(params.max_position);
        return params.max_position;
    }
    
    if (position < params.min_position) {
        qCWarning(motorService) << QString("电机%1位置超限: %2 < %3，已限制")
            .arg(motorId).arg(position).arg(params.min_position);
        return params.min_position;
    }
    
    return position;
}

quint8 MotorService::checkTorqueLimit(quint8 motorId, quint8 torque)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_motors.contains(motorId)) {
        return torque;
    }
    
    const MotorParams& params = m_motors[motorId].params;
    
    // 简单限制：超出范围则截断
    if (torque > params.max_torque) {
        qCWarning(motorService) << QString("电机%1力矩超限: %2 > %3，已限制")
            .arg(motorId).arg(torque).arg(params.max_torque);
        return params.max_torque;
    }
    
    return torque;
}

void MotorService::checkTemperatureProtection(quint8 motorId, qint8 temperature)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_motors.contains(motorId)) {
        return;
    }
    
    const MotorParams& params = m_motors[motorId].params;
    
    // 温度保护：超过阈值则自动停止电机
    if (temperature > params.max_temperature) {
        qCCritical(motorService) << QString("⚠️ 电机%1温度过高: %2°C > %3°C，自动停止！")
            .arg(motorId).arg(temperature).arg(params.max_temperature);
        
        // 释放锁后停止电机（避免递归锁定）
        locker.unlock();
        
        // 停止电机
        stopMotor(motorId);
        
        // 发布错误事件
        publishMotorError(motorId, QString("温度过高: %1°C，已自动停止").arg(temperature));
    }
}

} // namespace RCS

