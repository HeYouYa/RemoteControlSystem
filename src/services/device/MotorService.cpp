#include "MotorService.h"
#include "../../services/communication/CommunicationService.h"
#include "../../domain/devices/motor/codecs/MotorCodec.h"
#include "../../infrastructure/serialport/MessageProtocol.h"
#include "../../events/ConfigEvents.h"
#include "../../application/error/ErrorCode.h"
#include "../../application/error/ErrorManager.h"
#include "../../application/config/ConfigurationManager.h"
#include <QDebug>
#include <QUuid>
#include <QLoggingCategory>
#include <QJsonObject>
#include <QTimer>

Q_LOGGING_CATEGORY(motorService, "RCS.MotorService")

namespace RCS {

MotorService::MotorService(QObject* parent)
    : BaseService("MotorService", parent)
    , m_communicationService(nullptr)
{
    qDebug() << "[MotorService] 创建电机服务";
    
    // 初始化批量刷新定时器（设备侧节流/合并）
    m_flushTimer.setInterval(FLUSH_INTERVAL_MS);
    m_flushTimer.setTimerType(Qt::PreciseTimer);
    connect(&m_flushTimer, &QTimer::timeout, this, &MotorService::flushPending);
}

MotorService::~MotorService()
{
    // 取消设备数据回调
    if (m_communicationService && !m_motorDataCallbackId.isEmpty()) {
        m_communicationService->unregisterDeviceDataCallback(m_motorDataCallbackId);
    }
    
    qDebug() << "[MotorService] 销毁电机服务";
}

// ========== BaseService 生命周期实现 ==========

bool MotorService::doInitialize()
{
    logInfo("初始化电机服务");
    
    if (!m_communicationService) {
        logError("CommunicationService 未注入，无法初始化");
        return false;
    }
    
    // 启动批量刷新（限频输出）
    startFlushTimer();
    
    // 注册电机数据回调
    m_motorDataCallbackId = m_communicationService->registerMotorDataCallback(
        [this](const QString& connectionId, const QList<ProtocolDataUnit>& units) {
            onMotorDataReceived(connectionId, units);
        }
    );
    
    logDebug(QString("电机数据回调已注册: %1").arg(m_motorDataCallbackId));
    
    // 订阅配置重载事件
    subscribeToConfigEvents();
    
    // 初始化时加载配置
    reloadMotorConfigs();
    
    logInfo("电机服务初始化完成");
    return true;
}

bool MotorService::doStart()
{
    logInfo("启动电机服务");
    
    // 如果数据回调已被取消（登出后重新登录的情况），需要重新注册
    if (m_motorDataCallbackId.isEmpty() && m_communicationService) {
        m_motorDataCallbackId = m_communicationService->registerMotorDataCallback(
            [this](const QString& connectionId, const QList<ProtocolDataUnit>& units) {
                onMotorDataReceived(connectionId, units);
            }
        );
        logInfo(QString("电机数据回调已重新注册: %1").arg(m_motorDataCallbackId));
    }
    
    // 启动批量刷新定时器
    startFlushTimer();
    
    // 清空串口连接ID，等待重新获取
    m_serialConnectionId.clear();
    
    logInfo("电机服务已启动,可以开始控制电机");
    return true;
}

void MotorService::doStop()
{
    logInfo("停止电机服务");
    
    // 取消设备数据回调，防止服务停止后仍收到数据
    if (m_communicationService && !m_motorDataCallbackId.isEmpty()) {
        m_communicationService->unregisterDeviceDataCallback(m_motorDataCallbackId);
        m_motorDataCallbackId.clear();
        logDebug("电机数据回调已取消");
    }
    
    // 停止所有超时定时器
    stopAllTimeoutTimers();
    
    // 停止批量刷新定时器
    stopFlushTimer();
    
    // 停止所有电机
    QMutexLocker locker(&m_mutex);
    for (auto it = m_motors.begin(); it != m_motors.end(); ++it) {
        locker.unlock();
        stopMotor(it.key());
        locker.relock();
    }
}

void MotorService::doShutdown()
{
    // 停止所有超时定时器
    stopAllTimeoutTimers();
    
    QMutexLocker locker(&m_mutex);
    logInfo(QString("关闭电机服务，当前管理 %1 个电机").arg(m_motors.size()));
    stopFlushTimer();
    m_motors.clear();
    m_pendingInfos.clear();
}

void MotorService::setCommunicationService(CommunicationService* communicationService)
{
    m_communicationService = communicationService;
    logDebug("CommunicationService 已注入");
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
    
    m_motors.insert(motorId, state);
    
    logInfo(QString("注册电机: ID=%1, 名称=%2").arg(motorId).arg(params.id));
    
    locker.unlock();
    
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
}

bool MotorService::controlMotor(quint8 motorId, MotorControlType controlType, qint16 value)
{
    // 检查服务是否已启动
    if (!isRunning()) {
        QString error = QString("电机服务未启动，无法控制电机%1").arg(motorId);
        qWarning() << "[MotorService]" << error;
        publishMotorError(motorId, error);
        return false;
    }
    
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
        if (errorManager()) {
            errorManager()->reportError(ErrorCodes::MOTOR_NOT_CONNECTED,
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
    
    qCDebug(motorService) << "电机控制载荷大小:" << payload.size() << "字节, 内容:" << payload.toHex();
    
    // 构建数据单元
    ProtocolDataUnit unit = MotorCodec::buildDataUnit(motorId, 
        MotorCodec::DATATYPE_CONTROL_MOTOR, payload);
    
    // 打包成完整帧
    QByteArray dataUnit = MessageProtocol::packDataUnits({unit});
    
    qCDebug(motorService) << "打包后数据单元大小:" << dataUnit.size() << "字节, 内容:" << dataUnit.toHex();
    
    // 发送
    bool success = sendMotorDataUnit(motorId, dataUnit);
    
    if (!success) {
        publishMotorError(motorId, "发送控制命令失败");
        logWarning(QString("电机%1控制命令发送失败").arg(motorId));
    } else {
        QString controlTypeStr;
        switch(controlType) {
            case MotorControlType::Speed: controlTypeStr = "速度"; break;
            case MotorControlType::Position: controlTypeStr = "位置"; break;
            case MotorControlType::Torque: controlTypeStr = "力矩"; break;
            case MotorControlType::Stop: controlTypeStr = "停止"; break;
        }
        logDebug(QString("电机%1控制成功: %2=%3").arg(motorId).arg(controlTypeStr).arg(safeValue));
    }
    
    return success;
}

bool MotorService::stopMotor(quint8 motorId)
{
    // 检查服务是否已启动
    if (!isRunning()) {
        QString error = QString("电机服务未启动，无法停止电机%1").arg(motorId);
        qWarning() << "[MotorService]" << error;
        publishMotorError(motorId, error);
        return false;
    }
    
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
        if (errorManager()) {
            errorManager()->reportError(ErrorCodes::MOTOR_NOT_CONNECTED,
                                       QString("电机%1未连接").arg(motorId));
        }
        
        publishMotorError(motorId, error);
        return false;
    }
    
    qDebug() << "[MotorService] 停止电机:" << motorId;
    
    // 与V1保持一致：发送速度=0的控制命令来停止电机
    // 而不是使用单独的停止命令类型
    QByteArray payload = MotorCodec::encodeControl(motorId, 
        static_cast<quint8>(MotorControlType::Speed), 0);
    
    qCDebug(motorService) << "电机停止载荷大小:" << payload.size() << "字节, 内容:" << payload.toHex();
    
    // 构建数据单元（使用控制电机类型，而非停止类型）
    ProtocolDataUnit unit = MotorCodec::buildDataUnit(motorId,
        MotorCodec::DATATYPE_CONTROL_MOTOR, payload);
    
    // 打包成完整帧
    QByteArray dataUnit = MessageProtocol::packDataUnits({unit});
    
    qCDebug(motorService) << "打包后数据单元大小:" << dataUnit.size() << "字节, 内容:" << dataUnit.toHex();
    
    // 发送（在锁外调用，避免死锁）
    bool success = sendMotorDataUnit(motorId, dataUnit);
    
    if (!success) {
        publishMotorError(motorId, "发送停止命令失败");
        logWarning(QString("电机%1停止命令发送失败").arg(motorId));
    } else {
        logDebug(QString("电机%1已停止").arg(motorId));
    }
    
    return success;
}

bool MotorService::jogMotor(quint8 motorId, qint16 increment)
{
    // 检查服务是否已启动
    if (!isRunning()) {
        QString error = QString("电机服务未启动，无法点动电机%1").arg(motorId);
        qWarning() << "[MotorService]" << error;
        publishMotorError(motorId, error);
        return false;
    }
    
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
        QString error = QString("电机%1未连接，无法发送点动指令").arg(motorId);
        qWarning() << "[MotorService]" << error;
        
        if (errorManager()) {
            errorManager()->reportError(ErrorCodes::MOTOR_NOT_CONNECTED,
                                       QString("电机%1未连接").arg(motorId));
        }
        
        publishMotorError(motorId, error);
        return false;
    }
    
    // 获取当前位置（使用四舍五入，避免截断误差）
    qint16 currentPosition = 0;
    {
        QMutexLocker locker(&m_mutex);
        float posFloat = m_motors[motorId].currentInfo.position;
        // 四舍五入：正数加0.5后截断，负数减0.5后截断
        currentPosition = static_cast<qint16>(posFloat >= 0 ? posFloat + 0.5f : posFloat - 0.5f);
    }
    
    // 计算目标位置 = 当前位置 + 增量
    qint16 targetPosition = currentPosition + increment;
    
    qCDebug(motorService) << QString("电机%1点动: 当前=%2, 增量=%3, 目标=%4")
        .arg(motorId).arg(currentPosition).arg(increment).arg(targetPosition);
    
    // 通过位置控制发送
    return controlMotor(motorId, MotorControlType::Position, targetPosition);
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

void MotorService::onMotorDataReceived(const QString& connectionId, const QList<ProtocolDataUnit>& units)
{
    // 自动记录串口连接ID（用于发送数据）
    if (m_serialConnectionId.isEmpty() && !connectionId.isEmpty()) {
        m_serialConnectionId = connectionId;
        qDebug() << "[MotorService] 自动获取串口连接ID:" << connectionId;
        
        // 发射信号通知其他服务（如油缸服务）
        qDebug() << "[MotorService] 发射 serialConnectionIdAcquired 信号";
        emit serialConnectionIdAcquired(connectionId);
    }
    
    // 直接处理已分类的电机数据单元
    for (const auto& unit : units) {
        parseMotorFeedback(unit.deviceId, unit.data);
    }
}

bool MotorService::sendMotorDataUnit(quint8 motorId, const QByteArray& dataUnit)
{
    // 如果没有设置串口连接ID，尝试获取所有活动连接中的第一个串口连接
    if (m_serialConnectionId.isEmpty()) {
        qWarning() << "[MotorService] 串口连接ID未设置";
        qWarning() << "[MotorService] 请在串口测试界面连接串口后，MotorService会自动使用该连接";
        return false;
    }
    
    if (!m_communicationService) {
        qWarning() << "[MotorService] CommunicationService 未注入";
        return false;
    }
    
    // 构建消息
    CommunicationMessage message;
    message.payload = dataUnit;
    message.timestamp = QDateTime::currentDateTime();
    
    // 直接通过 CommunicationService 发送数据
    bool success = m_communicationService->sendMessage(m_serialConnectionId, message);
    
    if (success) {
        qCDebug(motorService) << "[MotorService] 发送电机" << motorId << "控制指令成功";
    } else {
        qCWarning(motorService) << "[MotorService] 发送电机" << motorId << "控制指令失败";
    }
    
    return success;
}

void MotorService::parseMotorFeedback(quint8 motorId, const QByteArray& data)
{
    MotorInfo info;
    QDateTime now = QDateTime::currentDateTime();
    QDateTime receiveTime = now;  // 记录接收时间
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
        
        // 记录接收时间（用于数据记录）
        m_motorReceiveTimes[motorId] = receiveTime;
        
    } // 锁在这里释放
    
    // 收到数据，重置超时定时器（在锁外调用）
    startTimeoutTimer(motorId);
    
    // 在锁释放后执行保护逻辑（无需限频）
    checkTemperatureProtection(motorId, temperature);
}

void MotorService::publishMotorStateChanged(quint8 motorId, const MotorInfo& info)
{
    QDateTime emitTime = QDateTime::currentDateTime();  // 记录发射时间
    QDateTime receiveTime;
    
    // 获取接收时间（如果存在）
    {
        QMutexLocker locker(&m_mutex);
        receiveTime = m_motorReceiveTimes.value(motorId);
    }
    
    // 调用数据记录回调（如果已设置）
    if (m_dataLoggingCallback) {
        m_dataLoggingCallback(motorId, info, receiveTime, emitTime);
    }
    
    // 只发射Qt信号（ViewModel通过信号槽连接）
    emit motorStateChanged(motorId, info);
}

void MotorService::publishMotorError(quint8 motorId, const QString& error)
{
    // 只发射Qt信号（ViewModel通过信号槽连接）
    emit motorError(motorId, error);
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
                m_lastPublishTime[motorId] = now;
                m_lastPublishedInfo[motorId] = info;
                publishedCount++;
            }
            continue;
        }
        
        // 有显著变化，发布事件与更新状态存储
        publishMotorStateChanged(motorId, info);
        m_lastPublishTime[motorId] = now;
        m_lastPublishedInfo[motorId] = info;
        publishedCount++;
    }
    
    // 批量发布统计（降低日志频率）
    if (publishedCount > 0) {
        static QDateTime lastLogTime;
        if (!lastLogTime.isValid() || lastLogTime.msecsTo(now) > 1000) {
            // qCDebug(motorService) << "批量发布" << publishedCount << "个电机状态更新";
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

void MotorService::setDataLoggingCallback(std::function<void(quint8, const MotorInfo&, const QDateTime&, const QDateTime&)> callback)
{
    QMutexLocker locker(&m_mutex);
    m_dataLoggingCallback = callback;
}

bool MotorService::reloadMotorConfigs()
{
    logDebug("重新加载电机配置");
    
    if (!configManager()) {
        logWarning("ConfigurationManager 未注入，无法加载配置");
        return false;
    }
    
    // 从 ConfigurationManager 获取设备配置
    QJsonObject deviceConfig = configManager()->getDeviceConfig();
    if (deviceConfig.isEmpty()) {
        logWarning("设备配置为空");
        return false;
    }
    
    // 获取 motors 配置节点
    QJsonObject motorsConfig = deviceConfig["motors"].toObject();
    if (motorsConfig.isEmpty()) {
        logWarning("配置文件中没有 motors 节点");
        return false;
    }
    
    QMutexLocker locker(&m_mutex);
    
    // 对1..6进行对齐：不存在则注册，存在则更新参数
    int updatedCount = 0;
    for (quint8 i = 1; i <= 6; ++i) {
        QString motorKey = QString("motor_%1").arg(i);
        QJsonObject motorObj = motorsConfig[motorKey].toObject();
        if (motorObj.isEmpty()) {
            // 配置中缺少该电机：保留现状，仅告警
            if (m_motors.contains(i)) {
                logWarning(QString("配置中未找到电机%1，保持已注册状态").arg(i));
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
            logDebug(QString("电机%1已按配置注册").arg(i));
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
                logInfo(QString("电机%1参数变更: %2").arg(i).arg(diffs.join(", ")));
            } else {
                logDebug(QString("电机%1配置已更新（无参数差异）").arg(i));
            }
        }
    }
    
    logInfo(QString("配置重载完成，已更新 %1 个电机").arg(updatedCount));
    
    return true;
}

void MotorService::subscribeToConfigEvents()
{
    if (!eventBus()) {
        logWarning("EventBus 未注入，无法订阅配置事件");
        return;
    }
    
    // 订阅电机配置重载事件（类型化事件）
    eventBus()->subscribe("config.reloaded.motor", [this](std::shared_ptr<IEvent> event) {
        logDebug("收到 config.reloaded.motor 事件，重新加载电机配置");
        reloadMotorConfigs();
    });
    
    // 同时订阅通用配置重载事件（向后兼容）
    eventBus()->subscribe("CONFIG_RELOADED", [this](std::shared_ptr<IEvent> event) {
        logDebug("收到 CONFIG_RELOADED 事件，重新加载电机配置");
        reloadMotorConfigs();
    });
    
    logDebug("已订阅配置重载事件: config.reloaded.motor, CONFIG_RELOADED");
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
    QDateTime now = QDateTime::currentDateTime();
    qint64 elapsed = state.lastUpdateTime.msecsTo(now);
    
    return elapsed < CONNECTION_TIMEOUT_MS;
}

// ==================== 连接状态检测（超时触发式）====================

void MotorService::startTimeoutTimer(quint8 motorId)
{
    // 如果定时器已存在，重置它
    if (m_timeoutTimers.contains(motorId)) {
        m_timeoutTimers[motorId]->start();  // 重新开始计时
        return;
    }
    
    // 创建新的超时定时器
    QTimer* timer = new QTimer(this);
    timer->setSingleShot(true);  // 单次触发
    timer->setInterval(CONNECTION_TIMEOUT_MS);
    
    connect(timer, &QTimer::timeout, this, [this, motorId]() {
        onMotorTimeout(motorId);
    });
    
    m_timeoutTimers[motorId] = timer;
    timer->start();
    
    qCDebug(motorService) << QString("电机%1超时定时器已启动").arg(motorId);
}

void MotorService::stopTimeoutTimer(quint8 motorId)
{
    if (m_timeoutTimers.contains(motorId)) {
        QTimer* timer = m_timeoutTimers.take(motorId);
        timer->stop();
        delete timer;
        
        qCDebug(motorService) << QString("电机%1超时定时器已停止").arg(motorId);
    }
}

void MotorService::stopAllTimeoutTimers()
{
    for (auto it = m_timeoutTimers.begin(); it != m_timeoutTimers.end(); ++it) {
        it.value()->stop();
        delete it.value();
    }
    m_timeoutTimers.clear();
    
    qCDebug(motorService) << "所有电机超时定时器已停止";
}

void MotorService::onMotorTimeout(quint8 motorId)
{
    qCWarning(motorService) << QString("电机%1连接超时，标记为断开").arg(motorId);
    
    MotorInfo disconnectedInfo;
    
    {
        QMutexLocker locker(&m_mutex);
        
        if (!m_motors.contains(motorId)) {
            return;
        }
        
        // 更新状态为断开
        m_motors[motorId].motorStatus = MotorStatus::Disconnected;
        
        // 获取当前信息用于发布（保留最后的数据，但状态为断开）
        disconnectedInfo = m_motors[motorId].currentInfo;
    }
    
    // 发布状态变化信号，通知 ViewModel 更新 UI
    emit motorStateChanged(motorId, disconnectedInfo);
    
    // 清理定时器（已触发，不再需要）
    if (m_timeoutTimers.contains(motorId)) {
        QTimer* timer = m_timeoutTimers.take(motorId);
        delete timer;
    }
}

} // namespace RCS

