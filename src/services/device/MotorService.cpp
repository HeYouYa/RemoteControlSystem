#include "MotorService.h"
#include "../../domain/devices/motor/codecs/MotorCodec.h"
#include "../../infrastructure/serialport/MessageProtocol.h"
#include "../../events/DeviceEvents.h"
#include "../../events/SerialEvents.h"
#include "../../commands/SerialCommands.h"
#include "../../services/log/LogService.h"
#include "../../application/error/ErrorManager.h"
#include "../../application/error/ErrorCode.h"
#include <QDebug>
#include <QUuid>
#include <QLoggingCategory>
#include <QJsonObject>
#include <QTimer>

Q_LOGGING_CATEGORY(motorService, "RCS.MotorService")

namespace RCS {

MotorService::MotorService(QObject* parent)
    : QObject(parent)
    , m_eventBus(nullptr)
    , m_stateStore(nullptr)
    , m_commandBus(nullptr)
    , m_logService(nullptr)
    , m_errorManager(nullptr)
{
    qDebug() << "[MotorService] 创建电机服务";
    
    // 初始化批量刷新定时器（设备侧节流/合并）
    m_flushTimer.setInterval(FLUSH_INTERVAL_MS);
    m_flushTimer.setTimerType(Qt::PreciseTimer);
    connect(&m_flushTimer, &QTimer::timeout, this, &MotorService::flushPending);
}

MotorService::~MotorService()
{
    // 取消事件订阅
    if (m_eventBus && !m_dataSentSubscriptionId.isEmpty()) {
        m_eventBus->unsubscribe(m_dataSentSubscriptionId);
    }
    
    shutdown();
    qDebug() << "[MotorService] 销毁电机服务";
}

bool MotorService::initialize()
{
    qDebug() << "[MotorService] 初始化电机服务";
    
    if (!m_eventBus || !m_stateStore || !m_commandBus) {
        qWarning() << "[MotorService] 依赖注入未完成，无法初始化";
        return false;
    }
    
    // 启动批量刷新（限频输出）
    startFlushTimer();
    
    // 订阅串口数据接收事件
    m_eventBus->subscribe("SERIAL_DATA_RECEIVED", [this](std::shared_ptr<IEvent> event) {
        auto dataEvent = std::dynamic_pointer_cast<SerialDataReceivedEvent>(event);
        if (dataEvent) {
            onSerialDataReceived(dataEvent->connectionId(), dataEvent->message());
        }
    });
    
    // 订阅SERIAL_CONNECTION_STATE_CHANGED事件，自动记录第一个Connected的连接ID
    m_eventBus->subscribe("SERIAL_CONNECTION_STATE_CHANGED", [this](std::shared_ptr<IEvent> event) {
        auto stateEvent = std::dynamic_pointer_cast<SerialConnectionStateChangedEvent>(event);
        if (!stateEvent) {
            return;
        }
        if (m_serialConnectionId.isEmpty() && stateEvent->newState() == ConnectionState::Connected) {
            setSerialConnection(stateEvent->connectionId());
        }
    });
    
    // 订阅串口数据发送事件
    m_dataSentSubscriptionId = m_eventBus->subscribe(
        "SERIAL_DATA_SENT",
        [this](std::shared_ptr<IEvent> event) {
            onSerialDataSent(event);
        }
    );

    // 订阅配置重载事件（加载成功时也触发），主动重载电机参数
    m_eventBus->subscribe("CONFIG_RELOADED", [this](std::shared_ptr<IEvent> event) {
        Q_UNUSED(event);
        reloadMotorConfigs();
    });
    
    qDebug() << "[MotorService] 电机服务初始化完成";
    return true;
}

void MotorService::shutdown()
{
    QMutexLocker locker(&m_mutex);
    qDebug() << "[MotorService] 关闭电机服务，当前管理" << m_motors.size() << "个电机";
    stopFlushTimer();
    m_motors.clear();
    m_pendingInfos.clear();
}

void MotorService::setEventBus(IEventBus* eventBus)
{
    m_eventBus = eventBus;
}

void MotorService::setStateStore(IStateStore* stateStore)
{
    m_stateStore = stateStore;
}

void MotorService::setCommandBus(ICommandBus* commandBus)
{
    m_commandBus = commandBus;
}

void MotorService::setLogService(LogService* logService)
{
    m_logService = logService;
    qDebug() << "[MotorService] LogService已注入";
}

void MotorService::setErrorManager(ErrorManager* errorManager)
{
    m_errorManager = errorManager;
    qDebug() << "[MotorService] ErrorManager已注入";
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
    
    // 更新StateStore（避免重复加锁导致死锁，先释放本地锁）
    locker.unlock();
    // updateStateStore(motorId);
    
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
    // 检查电机是否注册
    {
        QMutexLocker locker(&m_mutex);
        if (!m_motors.contains(motorId)) {
            QString error = QString("电机未注册: %1").arg(motorId);
            qWarning() << "[MotorService]" << error;
            locker.unlock();
            publishMotorError(motorId, error);
            return false;
        }
    }
    
    // 检查电机连接状态
    if (!isMotorConnected(motorId)) {
        QString error = QString("电机%1未连接，无法发送控制指令").arg(motorId);
        qWarning() << "[MotorService]" << error;
        
        // 通过 ErrorManager 报告错误
        if (m_errorManager) {
            m_errorManager->reportError(ErrorCodes::MOTOR_NOT_CONNECTED,
                                       QString("电机%1未连接").arg(motorId));
        }
        
        publishMotorError(motorId, error);
        return false;
    }
    
    qDebug() << "[MotorService] 控制电机:" << motorId 
             << "类型:" << static_cast<int>(controlType)
             << "值:" << value;
    
    // 安全限制检查（这些函数内部会获取锁，所以在锁外调用）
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
    // 检查电机是否注册（使用局部作用域锁，避免死锁）
    {
        QMutexLocker locker(&m_mutex);
        if (!m_motors.contains(motorId)) {
            QString error = QString("电机未注册: %1").arg(motorId);
            qWarning() << "[MotorService]" << error;
            locker.unlock();  // 释放锁后再调用其他函数
            publishMotorError(motorId, error);
            return false;
        }
    }  // 锁在这里自动释放
    
    // 检查电机连接状态
    if (!isMotorConnected(motorId)) {
        QString error = QString("电机%1未连接，无法发送停止指令").arg(motorId);
        qWarning() << "[MotorService]" << error;
        
        // 通过 ErrorManager 报告错误
        if (m_errorManager) {
            m_errorManager->reportError(ErrorCodes::MOTOR_NOT_CONNECTED,
                                       QString("电机%1未连接").arg(motorId));
        }
        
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
    
    // 发送（在锁外调用，避免死锁）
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
    // 检查电机是否注册并标记校准状态（使用局部作用域锁）
    {
        QMutexLocker locker(&m_mutex);
        if (!m_motors.contains(motorId)) {
            QString error = QString("电机未注册: %1").arg(motorId);
            qWarning() << "[MotorService]" << error;
            locker.unlock();  // 释放锁后再调用其他函数
            publishMotorError(motorId, error);
            return false;
        }
        
        qDebug() << "[MotorService] 校准电机:" << motorId;
        
        // 标记为校准中
        m_motors[motorId].isCalibrating = true;
    }  // 锁在这里自动释放
    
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

RCS::MotorStatus MotorService::getMotorStatus(quint8 motorId) const
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_motors.contains(motorId)) {
        qWarning() << "[MotorService] 获取状态失败，电机未注册:" << motorId;
        return RCS::MotorStatus::Disconnected;
    }
    
    return m_motors[motorId].motorStatus;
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
    // 自动记录串口连接ID（用于发送数据）
    if (m_serialConnectionId.isEmpty() && !connectionId.isEmpty()) {
        m_serialConnectionId = connectionId;
        qDebug() << "[MotorService] 自动获取串口连接ID:" << connectionId;
    }
    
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
    if (!m_commandBus) {
        qWarning() << "[MotorService] CommandBus未设置";
        return false;
    }
    
    // 如果没有设置串口连接ID，尝试获取所有活动连接中的第一个串口连接
    if (m_serialConnectionId.isEmpty()) {
        qWarning() << "[MotorService] 串口连接ID未设置";
        qWarning() << "[MotorService] 请在串口测试界面连接串口后，MotorService会自动使用该连接";
        return false;
    }
    
    // 生成消息ID用于追踪
    QString messageId = QUuid::createUuid().toString();
    
    // 记录待确认的发送请求
    {
        QMutexLocker locker(&m_mutex);
        m_pendingSends[messageId] = motorId;
    }
    
    // 通过 CommandBus 发送数据
    auto cmd = std::make_shared<SendSerialDataCommand>(m_serialConnectionId, dataUnit);
    m_commandBus->execute(cmd);
    
    qCDebug(motorService) << "[MotorService] 发送电机" << motorId << "控制指令，等待确认:" << messageId;
    
    return true;
}

void MotorService::onSerialDataSent(std::shared_ptr<IEvent> event)
{
    auto sentEvent = std::dynamic_pointer_cast<SerialDataSentEvent>(event);
    if (!sentEvent || sentEvent->connectionId() != m_serialConnectionId) {
        return;
    }
    
    QString messageId = sentEvent->messageId();
    quint8 motorId = 0;
    
    // 检查是否是我们发送的消息
    {
        QMutexLocker locker(&m_mutex);
        if (!m_pendingSends.contains(messageId)) {
            return;
        }
        motorId = m_pendingSends.take(messageId);
    }
    
    if (sentEvent->success()) {
        // 发送成功
        qCDebug(motorService) << "[MotorService] 电机" << motorId << "控制指令发送成功";
        
        // 更新状态
        MotorInfo infoSnapshot;
        {
            QMutexLocker locker(&m_mutex);
            if (m_motors.contains(motorId)) {
                m_motors[motorId].lastUpdateTime = QDateTime::currentDateTime();
                infoSnapshot = m_motors[motorId].currentInfo;
            }
        }
        
        // 发布状态变化事件
        publishMotorStateChanged(motorId, infoSnapshot);
        
    } else {
        // 发送失败
        QString error = QString("控制指令发送失败");
        qCWarning(motorService) << "[MotorService] 电机" << motorId << error;
        
        // 发布错误事件
        publishMotorError(motorId, error);
        
        // 记录设备日志：发送失败
        if (m_logService) {
            m_logService->logDevice(QString::number(motorId), "motor", "send_failed",
                                   LogLevel::Warning, error);
        }
    }
}

void MotorService::parseMotorFeedback(quint8 motorId, const QByteArray& data)
{
    MotorInfo info;
    QDateTime now = QDateTime::currentDateTime();
    qint8 temperature = 0;
    RCS::MotorStatus newStatus = RCS::MotorStatus::Disconnected;
    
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
            // publishMotorError需要在锁外调用
            locker.unlock();
            publishMotorError(motorId, error);
            return;
        }
        
        info = infoOpt.value();
        temperature = info.temperature;
        
        // 更新本地状态
        m_motors[motorId].currentInfo = info;
        m_motors[motorId].lastUpdateTime = now;
        
        // 更新电机状态枚举
        newStatus = updateMotorStatus(motorId, info);
        
        // 合并到待发布缓存（last-write-wins）
        m_pendingInfos[motorId] = info;
        
    } // 锁在这里释放
    
    // 在锁释放后执行保护逻辑（无需限频）
    checkTemperatureProtection(motorId, temperature);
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
    // ✅ 临时禁用StateStore更新，避免崩溃
    // 这是为了隔离问题：如果禁用后不再崩溃，说明问题确实在StateStore更新链路
    Q_UNUSED(motorId);
    return;
    
    /* 原有代码已注释
    if (!m_stateStore) {
        return;
    }
    
    QMutexLocker locker(&m_mutex);
    if (!m_motors.contains(motorId)) {
        return;
    }
    
    const auto& state = m_motors[motorId];
    const auto& info = state.currentInfo;
    
    // ✅ 去重优化：检查是否与上次更新到StateStore的状态相同
    static QMap<quint8, MotorInfo> lastStateStoreInfo;
    if (lastStateStoreInfo.contains(motorId)) {
        const MotorInfo& lastInfo = lastStateStoreInfo[motorId];
        // 如果状态完全相同，跳过StateStore更新
        if (lastInfo.speed_rpm == info.speed_rpm &&
            lastInfo.position == info.position &&
            lastInfo.torque == info.torque &&
            lastInfo.voltage == info.voltage &&
            lastInfo.temperature == info.temperature &&
            lastInfo.status_bits == info.status_bits) {
            return;  // 状态未变化，跳过更新
        }
    }
    
    QVariantMap stateData;
    stateData["motorId"] = motorId;
    stateData["speed_rpm"] = info.speed_rpm;
    stateData["position"] = info.position;
    stateData["torque"] = info.torque;
    stateData["voltage"] = info.voltage;
    stateData["temperature"] = info.temperature;
    stateData["isCalibrating"] = state.isCalibrating;
    stateData["lastUpdateTime"] = state.lastUpdateTime;
    
    QString stateKey = QString("motor_%1").arg(motorId);
    
    // ✅ 关键修复：释放锁后再调用StateStore，避免死锁
    locker.unlock();
    
    // ✅ 使用QMetaObject::invokeMethod确保在主线程中更新StateStore
    QMetaObject::invokeMethod(m_stateStore, [this, stateKey, stateData]() {
        m_stateStore->updateDeviceState(stateKey, stateData);
    }, Qt::QueuedConnection);
    
    // ✅ 记录本次更新的状态，用于下次去重
    lastStateStoreInfo[motorId] = info;
    */
}

void MotorService::startFlushTimer()
{
    if (!m_flushTimer.isActive()) {
        m_flushTimer.start();
    }
}

void MotorService::stopFlushTimer()
{
    if (m_flushTimer.isActive()) {
        m_flushTimer.stop();
    }
}

void MotorService::flushPending()
{
    // 将待发布的最新状态，按最小发布间隔限频后发布/入库
    QMap<quint8, MotorInfo> batch;
    {
        QMutexLocker locker(&m_mutex);
        if (m_pendingInfos.isEmpty()) return;
        batch = m_pendingInfos;
        m_pendingInfos.clear();
    }
    
    const QDateTime now = QDateTime::currentDateTime();
    int publishedCount = 0;
    
    for (auto it = batch.begin(); it != batch.end(); ++it) {
        quint8 motorId = it.key();
        const MotorInfo& info = it.value();
        
        // 优化检查是否达到最小发布间隔
        QDateTime last = m_lastPublishTime.value(motorId);
        if (last.isValid() && last.msecsTo(now) < MIN_PUBLISH_INTERVAL_MS) {
            // 未达到最小发布间隔，合并回等待队列
            QMutexLocker locker(&m_mutex);
            m_pendingInfos[motorId] = info;
            continue;
        }
        
        // 检查是否有显著变化
        MotorInfo lastInfo = m_lastPublishedInfo.value(motorId);
        if (!hasSignificantChange(lastInfo, info)) {
            // 无显著变化，跳过发布（但更新时间戳，避免长时间不发布）
            if (!last.isValid() || last.msecsTo(now) >= MIN_PUBLISH_INTERVAL_MS * 10) {
                // 超过10倍间隔（1秒）强制发布一次
                publishMotorStateChanged(motorId, info);
                // updateStateStore(motorId);
                m_lastPublishTime[motorId] = now;
                m_lastPublishedInfo[motorId] = info;
                publishedCount++;
            }
            continue;
        }
        
        // 有显著变化，发布事件与更新状态存储
        publishMotorStateChanged(motorId, info);
        // updateStateStore(motorId);
        m_lastPublishTime[motorId] = now;
        m_lastPublishedInfo[motorId] = info;
        publishedCount++;
        
        // 降低日志频率（每10次发布输出一次）
        static int logCounter = 0;
        if (++logCounter % 10 == 0) {
            qCDebug(motorService) << "电机" << motorId << "状态"
                     << " 速度=" << info.speed_rpm
                     << " 位置=" << info.position
                     << " 温度=" << info.temperature;
        }
    }
    
    // 批量发布统计（降低日志频率）
    if (publishedCount > 0) {
        static QDateTime lastLogTime;
        if (!lastLogTime.isValid() || lastLogTime.msecsTo(now) > 1000) {
            qCDebug(motorService) << "批量发布" << publishedCount << "个电机状态更新";
            lastLogTime = now;
        }
    }
}

bool MotorService::hasSignificantChange(const MotorInfo& oldInfo, const MotorInfo& newInfo) const
{
    // 速度变化超过2 RPM
    if (qAbs(oldInfo.speed_rpm - newInfo.speed_rpm) > SIGNIFICANT_CHANGE_THRESHOLD) {
        return true;
    }
    
    // 位置变化超过2度
    if (qAbs(oldInfo.position - newInfo.position) > SIGNIFICANT_CHANGE_THRESHOLD) {
        return true;
    }
    
    // 温度变化超过2度
    if (qAbs(oldInfo.temperature - newInfo.temperature) > 2) {
        return true;
    }
    
    // 力矩变化超过2
    if (qAbs(oldInfo.torque - newInfo.torque) > SIGNIFICANT_CHANGE_THRESHOLD) {
        return true;
    }
    
    // 电压变化超过0.5V
    if (qAbs(oldInfo.voltage - newInfo.voltage) > 0.5) {
        return true;
    }
    
    // 状态位变化
    if (oldInfo.status_bits != newInfo.status_bits) {
        return true;
    }
    
    return false;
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

bool MotorService::reloadMotorConfigs()
{
    qCDebug(motorService) << "[MotorService] 重新加载电机配置（从StateStore读取规范化快照）";

    if (!m_stateStore) {
        qCWarning(motorService) << "[MotorService] StateStore 未注入，无法从状态读取配置";
        return false;
    }

    QVariant devicesSection = m_stateStore->getState([](const QVariantMap& s){
        return s.value("config").toMap().value("devices").toMap().value("data");
    });
    QJsonObject deviceConfig = QJsonObject::fromVariantMap(devicesSection.toMap());
    if (deviceConfig.isEmpty()) {
        qCWarning(motorService) << "[MotorService] StateStore 中没有设备配置，跳过";
        return false;
    }

    QJsonObject motorsConfig = deviceConfig["motors"].toObject();
    if (motorsConfig.isEmpty()) {
        qCWarning(motorService) << "[MotorService] 配置文件中没有 motors 节点";
        return false;
    }
    
    QMutexLocker locker(&m_mutex);
    
    // 对1..6进行对齐：不存在则注册，存在则更新参数
    int updatedCount = 0;
    for (quint8 i = 1; i <= 6; ++i) {
        QString motorKey = QString("motor%1").arg(i);
        QJsonObject motorObj = motorsConfig[motorKey].toObject();
        if (motorObj.isEmpty()) {
            // 配置中缺少该电机：保留现状，仅告警
            if (m_motors.contains(i)) {
                qCWarning(motorService) << QString("[MotorService] 配置中未找到电机%1，保持已注册状态").arg(i);
            }
            continue;
        }
        
        // 组装参数（用于注册或更新）
        MotorParams newParams;
        newParams.id = QString("Motor_%1").arg(i);
        newParams.device_id = static_cast<quint8>(motorObj["device_id"].toInt(i));
        newParams.max_speed = static_cast<qint16>(motorObj["max_speed"].toInt(newParams.max_speed));
        newParams.min_speed = static_cast<qint16>(motorObj["min_speed"].toInt(newParams.min_speed));
        newParams.max_position = static_cast<qint16>(motorObj["max_position"].toInt(newParams.max_position));
        newParams.min_position = static_cast<qint16>(motorObj["min_position"].toInt(newParams.min_position));
        newParams.max_torque = static_cast<quint8>(motorObj["max_torque"].toInt(newParams.max_torque));
        newParams.max_temperature = static_cast<qint8>(motorObj["max_temperature"].toInt(newParams.max_temperature));
        newParams.control_mode = static_cast<quint8>(motorObj["control_mode"].toInt(newParams.control_mode));
        
        qint16 speedValue = static_cast<qint16>(motorObj["speed_value"].toInt(0));
        qint16 positionValue = static_cast<qint16>(motorObj["position_value"].toInt(0));
        qint16 torqueValue = static_cast<qint16>(motorObj["torque_value"].toInt(0));
        switch (newParams.control_mode) {
            case 0: newParams.control_value = speedValue; break;
            case 1: newParams.control_value = positionValue; break;
            case 2: newParams.control_value = torqueValue; break;
            default: newParams.control_value = speedValue; break;
        }
        
        if (!m_motors.contains(i)) {
            // 未注册 → 注册
            locker.unlock();
            registerMotor(i, newParams);
            locker.relock();
            updatedCount++;
            qCDebug(motorService) << QString("[MotorService] 电机%1已按配置注册").arg(i);
        } else {
            // 已注册 → 更新参数（最小化热更：仅参数更新，无需重连）
            MotorParams& params = m_motors[i].params;
            QStringList diffs;
            if (params.max_speed != newParams.max_speed) diffs << QString("max_speed: %1->%2").arg(params.max_speed).arg(newParams.max_speed);
            if (params.min_speed != newParams.min_speed) diffs << QString("min_speed: %1->%2").arg(params.min_speed).arg(newParams.min_speed);
            if (params.max_position != newParams.max_position) diffs << QString("max_position: %1->%2").arg(params.max_position).arg(newParams.max_position);
            if (params.min_position != newParams.min_position) diffs << QString("min_position: %1->%2").arg(params.min_position).arg(newParams.min_position);
            if (params.max_torque != newParams.max_torque) diffs << QString("max_torque: %1->%2").arg(params.max_torque).arg(newParams.max_torque);
            if (params.max_temperature != newParams.max_temperature) diffs << QString("max_temperature: %1->%2").arg(params.max_temperature).arg(newParams.max_temperature);
            if (params.control_mode != newParams.control_mode) diffs << QString("control_mode: %1->%2").arg(params.control_mode).arg(newParams.control_mode);
            if (params.control_value != newParams.control_value) diffs << QString("control_value: %1->%2").arg(params.control_value).arg(newParams.control_value);
            params = newParams;
            updatedCount++;
            if (!diffs.isEmpty()) {
                qCInfo(motorService) << QString("[MotorService] 电机%1参数变更: ").arg(i) << diffs.join(", ");
            } else {
                qCDebug(motorService) << QString("[MotorService] 电机%1配置已更新（无参数差异）").arg(i);
            }
        }
    }
    
    qCInfo(motorService) << QString("[MotorService] 配置重载完成，已更新%1个电机").arg(updatedCount);
    
    if (m_logService) {
        m_logService->logSystem(LogLevel::Info, LogCategory::System,
                               QString("电机配置已重载，更新%1个电机").arg(updatedCount));
    }
    
    return true;
}

MotorStatus MotorService::updateMotorStatus(quint8 motorId, const MotorInfo& info)
{
    // 注意：调用此函数时必须已持有 m_mutex 锁
    
    if (!m_motors.contains(motorId)) {
        return MotorStatus::Disconnected;
    }
    
    MotorStatus oldStatus = m_motors[motorId].motorStatus;
    MotorStatus newStatus = MotorStatus::Disconnected;
    
    // 获取电机参数
    const MotorParams& params = m_motors[motorId].params;
    
    // 1. 检查温度保护
    if (info.temperature > params.max_temperature) {
        newStatus = MotorStatus::Error;
    }
    // 2. 检查速度判断正反转
    else if (info.speed_rpm > 0.5f) {  // 速度 > 0.5 RPM 视为正转
        newStatus = MotorStatus::Forward;
    }
    else if (info.speed_rpm < -0.5f) {  // 速度 < -0.5 RPM 视为反转
        newStatus = MotorStatus::Reverse;
    }
    else {
        // 速度接近0，视为待机
        newStatus = MotorStatus::Idle;
    }
    
    // 更新状态
    m_motors[motorId].motorStatus = newStatus;
    
    // 如果状态发生变化，记录日志
    if (oldStatus != newStatus) {
        QString oldStatusStr, newStatusStr;
        switch (oldStatus) {
            case MotorStatus::Disconnected: oldStatusStr = "未连接"; break;
            case MotorStatus::Idle: oldStatusStr = "待机"; break;
            case MotorStatus::Forward: oldStatusStr = "正转"; break;
            case MotorStatus::Reverse: oldStatusStr = "反转"; break;
            case MotorStatus::Error: oldStatusStr = "错误"; break;
        }
        switch (newStatus) {
            case MotorStatus::Disconnected: newStatusStr = "未连接"; break;
            case MotorStatus::Idle: newStatusStr = "待机"; break;
            case MotorStatus::Forward: newStatusStr = "正转"; break;
            case MotorStatus::Reverse: newStatusStr = "反转"; break;
            case MotorStatus::Error: newStatusStr = "错误"; break;
        }
        
        qCInfo(motorService) << QString("[MotorService] 电机%1状态变化: %2 -> %3 (速度=%4 RPM)")
            .arg(motorId).arg(oldStatusStr).arg(newStatusStr).arg(info.speed_rpm);
    }
    
    return newStatus;
}

bool MotorService::isMotorConnected(quint8 motorId) const
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_motors.contains(motorId)) {
        return false;
    }
    
    const MotorState& state = m_motors[motorId];
    
    // 检查超时：如果超过3秒未收到数据，视为未连接
    static const int CONNECTION_TIMEOUT_MS = 3000;
    QDateTime now = QDateTime::currentDateTime();
    qint64 elapsed = state.lastUpdateTime.msecsTo(now);
    
    return elapsed < CONNECTION_TIMEOUT_MS;
}

} // namespace RCS

