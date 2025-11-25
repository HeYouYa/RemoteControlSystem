#include "CylinderService.h"
#include "../../domain/devices/cylinder/codecs/CylinderCodec.h"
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

Q_LOGGING_CATEGORY(cylinderService, "RCS.CylinderService")

namespace RCS {

CylinderService::CylinderService(QObject* parent)
    : QObject(parent)
    , m_eventBus(nullptr)
    , m_stateStore(nullptr)
    , m_commandBus(nullptr)
    , m_logService(nullptr)
    , m_errorManager(nullptr)
    , m_timeoutCheckTimer(nullptr)
{
    qCDebug(cylinderService) << "[CylinderService] 创建油缸服务";
}

CylinderService::~CylinderService()
{
    // 取消事件订阅
    if (m_eventBus && !m_dataSentSubscriptionId.isEmpty()) {
        m_eventBus->unsubscribe(m_dataSentSubscriptionId);
    }
    
    shutdown();
    qCDebug(cylinderService) << "[CylinderService] 销毁油缸服务";
}

bool CylinderService::initialize()
{
    qCDebug(cylinderService) << "[CylinderService] 初始化油缸服务";
    
    if (!m_eventBus || !m_stateStore || !m_commandBus) {
        qCWarning(cylinderService) << "[CylinderService] 依赖注入未完成，无法初始化";
        return false;
    }
    
    // 启动批量刷新定时器（设备侧节流/合并）
    m_flushTimer.setInterval(FLUSH_INTERVAL_MS);
    m_flushTimer.setTimerType(Qt::PreciseTimer);
    connect(&m_flushTimer, &QTimer::timeout, this, &CylinderService::flushPending);
    startFlushTimer();
    
    // 订阅串口数据接收事件
    m_eventBus->subscribe("SERIAL_DATA_RECEIVED", [this](std::shared_ptr<IEvent> event) {
        auto dataEvent = std::dynamic_pointer_cast<SerialDataReceivedEvent>(event);
        if (dataEvent) {
            onSerialDataReceived(dataEvent->connectionId(), dataEvent->message());
        }
    });
    // 订阅连接状态变化，自动记录第一个Connected的连接ID
    m_eventBus->subscribe("SERIAL_CONNECTION_STATE_CHANGED", [this](std::shared_ptr<IEvent> event) {
        auto stateEvent = std::dynamic_pointer_cast<SerialConnectionStateChangedEvent>(event);
        if (!stateEvent) {
            return;
        }
        if (m_serialConnectionId.isEmpty() && stateEvent->newState() == ConnectionState::Connected) {
            m_serialConnectionId = stateEvent->connectionId();
            qCDebug(cylinderService) << "[CylinderService] 自动获取串口连接ID:" << m_serialConnectionId;
        }
    });
    
    // 订阅串口数据发送事件
    m_dataSentSubscriptionId = m_eventBus->subscribe(
        "SERIAL_DATA_SENT",
        [this](std::shared_ptr<IEvent> event) {
            onSerialDataSent(event);
        }
    );
    
    // 创建超时检测定时器
    m_timeoutCheckTimer = new QTimer(this);
    m_timeoutCheckTimer->setInterval(TIMEOUT_CHECK_INTERVAL);
    connect(m_timeoutCheckTimer, &QTimer::timeout, this, &CylinderService::onTimeoutCheck);
    m_timeoutCheckTimer->start();

    // 订阅配置重载事件（加载成功时也触发），主动重载油缸参数
    if (m_eventBus) {
        m_eventBus->subscribe("CONFIG_RELOADED", [this](std::shared_ptr<IEvent> event) {
            Q_UNUSED(event);
            reloadCylinderConfigs();
        });
    }
    
    qCDebug(cylinderService) << "[CylinderService] 油缸服务初始化完成";
    return true;
}

void CylinderService::shutdown()
{
    qCDebug(cylinderService) << "[CylinderService] 关闭油缸服务";
    
    // 停止所有油缸
    QMutexLocker locker(&m_mutex);
    for (auto it = m_cylinders.begin(); it != m_cylinders.end(); ++it) {
        locker.unlock();
        stopCylinder(it.key());
        locker.relock();
    }
    
    // 停止超时检测定时器
    if (m_timeoutCheckTimer) {
        m_timeoutCheckTimer->stop();
    }
    stopFlushTimer();
    
    // 清空油缸数据
    m_cylinders.clear();
    m_pendingPositions.clear();
    m_pendingStates.clear();
}

// ========== 依赖注入 ==========

void CylinderService::setEventBus(IEventBus* eventBus)
{
    m_eventBus = eventBus;
}

void CylinderService::setStateStore(IStateStore* stateStore)
{
    m_stateStore = stateStore;
}

void CylinderService::setCommandBus(ICommandBus* commandBus)
{
    m_commandBus = commandBus;
}

void CylinderService::setLogService(LogService* logService)
{
    m_logService = logService;
    qCDebug(cylinderService) << "[CylinderService] LogService已注入";
}

void CylinderService::setErrorManager(ErrorManager* errorManager)
{
    m_errorManager = errorManager;
    qCDebug(cylinderService) << "[CylinderService] ErrorManager已注入";
}

void CylinderService::setSerialConnection(const QString& connectionId)
{
    QMutexLocker locker(&m_mutex);
    m_serialConnectionId = connectionId;
    qCDebug(cylinderService) << "[CylinderService] 设置串口连接:" << connectionId;
}

// ========== 油缸管理 ==========

bool CylinderService::registerCylinder(quint8 cylinderId, const CylinderParams& params)
{
    QMutexLocker locker(&m_mutex);
    
    if (cylinderId < 1 || cylinderId > 6) {
        qCWarning(cylinderService) << "[CylinderService] 无效的油缸ID:" << cylinderId;
        return false;
    }
    
    if (m_cylinders.contains(cylinderId)) {
        qCWarning(cylinderService) << "[CylinderService] 油缸" << cylinderId << "已注册";
        return false;
    }
    
    CylinderRuntimeState state;
    state.params = params;
    state.currentState = CylinderStateEnum::IDLE;
    state.currentPosition = 0.0f;
    state.lastUpdateTime = QDateTime::currentDateTime();
    
    m_cylinders[cylinderId] = state;
    
    qCDebug(cylinderService) << "[CylinderService] 油缸" << cylinderId << "注册成功:"
                            << params.id
                            << (params.hasPositionSensor ? "(有传感器)" : "(无传感器)");
    
    if (m_logService) {
        m_logService->logSystem(LogLevel::Info, LogCategory::System,
                               QString("油缸%1注册: %2").arg(cylinderId).arg(params.id));
    }
    
    return true;
}

void CylinderService::unregisterCylinder(quint8 cylinderId)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_cylinders.contains(cylinderId)) {
        qCWarning(cylinderService) << "[CylinderService] 油缸" << cylinderId << "未注册";
        return;
    }
    
    m_cylinders.remove(cylinderId);
    qCDebug(cylinderService) << "[CylinderService] 油缸" << cylinderId << "已注销";
}

QList<quint8> CylinderService::getAllCylinderIds() const
{
    QMutexLocker locker(&m_mutex);
    return m_cylinders.keys();
}

bool CylinderService::isCylinderRegistered(quint8 cylinderId) const
{
    QMutexLocker locker(&m_mutex);
    return m_cylinders.contains(cylinderId);
}

// ========== 油缸控制 ==========

bool CylinderService::extendCylinder(quint8 cylinderId)
{
    // 检查油缸是否注册并更新状态（使用局部作用域锁）
    {
        QMutexLocker locker(&m_mutex);
        
        if (!m_cylinders.contains(cylinderId)) {
            qCWarning(cylinderService) << "[CylinderService] 油缸" << cylinderId << "未注册";
            return false;
        }
        
        auto& state = m_cylinders[cylinderId];
        
        qCDebug(cylinderService) << "[CylinderService] 伸出油缸" << cylinderId;
        
        // 更新状态
        state.currentState = CylinderStateEnum::EXTENDING;
        state.operationStartTime = QDateTime::currentDateTime();
        state.isOperating = true;
    }  // 锁在这里自动释放
    
    // 发送控制命令（在锁外调用）
    bool success = sendCylinderCommand(cylinderId, CylinderControlType::EXTEND);
    
    if (success) {
        publishCylinderStateChanged(cylinderId);
        
        if (m_logService) {
            m_logService->logSystem(LogLevel::Info, LogCategory::Device,
                                   QString("油缸%1开始伸出").arg(cylinderId));
        }
    } else {
        // 发送失败，更新状态
        {
            QMutexLocker locker(&m_mutex);
            if (m_cylinders.contains(cylinderId)) {
                auto& state = m_cylinders[cylinderId];
                state.currentState = CylinderStateEnum::ERROR;
                state.isOperating = false;
            }
        }
        
        publishCylinderError(cylinderId, "伸出命令发送失败");
    }
    
    return success;
}

bool CylinderService::retractCylinder(quint8 cylinderId)
{
    // 检查油缸是否注册并更新状态（使用局部作用域锁）
    {
        QMutexLocker locker(&m_mutex);
        
        if (!m_cylinders.contains(cylinderId)) {
            qCWarning(cylinderService) << "[CylinderService] 油缸" << cylinderId << "未注册";
            return false;
        }
        
        auto& state = m_cylinders[cylinderId];
        
        qCDebug(cylinderService) << "[CylinderService] 缩回油缸" << cylinderId;
        
        // 更新状态
        state.currentState = CylinderStateEnum::RETRACTING;
        state.operationStartTime = QDateTime::currentDateTime();
        state.isOperating = true;
    }  // 锁在这里自动释放
    
    // 发送控制命令（在锁外调用）
    bool success = sendCylinderCommand(cylinderId, CylinderControlType::RETRACT);
    
    if (success) {
        publishCylinderStateChanged(cylinderId);
        
        if (m_logService) {
            m_logService->logSystem(LogLevel::Info, LogCategory::Device,
                                   QString("油缸%1开始缩回").arg(cylinderId));
        }
    } else {
        // 发送失败，更新状态
        {
            QMutexLocker locker(&m_mutex);
            if (m_cylinders.contains(cylinderId)) {
                auto& state = m_cylinders[cylinderId];
                state.currentState = CylinderStateEnum::ERROR;
                state.isOperating = false;
            }
        }
        
        publishCylinderError(cylinderId, "缩回命令发送失败");
    }
    
    return success;
}

bool CylinderService::stopCylinder(quint8 cylinderId)
{
    // 检查油缸是否注册并更新状态（使用局部作用域锁，避免死锁）
    {
        QMutexLocker locker(&m_mutex);
        
        if (!m_cylinders.contains(cylinderId)) {
            qCWarning(cylinderService) << "[CylinderService] 油缸" << cylinderId << "未注册";
            return false;
        }
        
        auto& state = m_cylinders[cylinderId];
        
        qCDebug(cylinderService) << "[CylinderService] 停止油缸" << cylinderId;
        
        // 更新状态
        state.currentState = CylinderStateEnum::IDLE;
        state.isOperating = false;
        state.operationStartTime = QDateTime();
    }  // 锁在这里自动释放
    
    // 发送停止命令（在锁外调用，避免死锁）
    bool success = sendCylinderCommand(cylinderId, CylinderControlType::STOP);
    
    if (success) {
        publishCylinderStateChanged(cylinderId);
        
        if (m_logService) {
            m_logService->logSystem(LogLevel::Info, LogCategory::Device,
                                   QString("油缸%1已停止").arg(cylinderId));
        }
    }
    
    return success;
}

// ========== 状态查询 ==========

CylinderStateEnum CylinderService::getCylinderState(quint8 cylinderId) const
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_cylinders.contains(cylinderId)) {
        return CylinderStateEnum::ERROR;
    }
    
    return m_cylinders[cylinderId].currentState;
}

CylinderParams CylinderService::getCylinderParams(quint8 cylinderId) const
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_cylinders.contains(cylinderId)) {
        return CylinderParams();
    }
    
    return m_cylinders[cylinderId].params;
}

float CylinderService::getCylinderPosition(quint8 cylinderId) const
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_cylinders.contains(cylinderId)) {
        return 0.0f;
    }
    
    return m_cylinders[cylinderId].currentPosition;
}

bool CylinderService::hasSensor(quint8 cylinderId) const
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_cylinders.contains(cylinderId)) {
        return false;
    }
    
    return m_cylinders[cylinderId].params.hasPositionSensor;
}

// ========== 配置管理 ==========

bool CylinderService::reloadCylinderConfigs()
{
    qCDebug(cylinderService) << "[CylinderService] 重新加载油缸配置（从StateStore读取规范化快照）";

    if (!m_stateStore) {
        qCWarning(cylinderService) << "[CylinderService] StateStore 未注入，无法从状态读取配置";
        return false;
    }

    QVariant devicesSection = m_stateStore->getState([](const QVariantMap& s){
        return s.value("config").toMap().value("devices").toMap().value("data");
    });
    QJsonObject deviceConfig = QJsonObject::fromVariantMap(devicesSection.toMap());
    if (deviceConfig.isEmpty()) {
        qCWarning(cylinderService) << "[CylinderService] StateStore 中没有设备配置，跳过";
        return false;
    }

    QJsonObject cylindersConfig = deviceConfig["cylinders"].toObject();
    if (cylindersConfig.isEmpty()) {
        qCWarning(cylinderService) << "[CylinderService] 配置文件中没有 cylinders 节点";
        return false;
    }
    
    QMutexLocker locker(&m_mutex);
    
    // 对1..6进行对齐：不存在则注册，存在则更新参数
    int updatedCount = 0;
    for (quint8 i = 1; i <= 6; ++i) {
        QString cylinderKey = QString("cylinder%1").arg(i);
        QJsonObject cylinderObj = cylindersConfig[cylinderKey].toObject();
        if (cylinderObj.isEmpty()) {
            if (m_cylinders.contains(i)) {
                qCWarning(cylinderService) << QString("[CylinderService] 配置中未找到油缸%1，保持已注册状态").arg(i);
            }
            continue;
        }
        
        CylinderParams newParams;
        newParams.id = QString("Cylinder_%1").arg(i);
        newParams.device_id = static_cast<quint8>(cylinderObj["device_id"].toInt(i));
        newParams.hasPositionSensor = cylinderObj["has_position_sensor"].toBool(i <= 3);
        newParams.maxPosition = static_cast<float>(cylinderObj["max_position"].toDouble(150.0));
        newParams.minPosition = static_cast<float>(cylinderObj["min_position"].toDouble(0.0));
        newParams.safetyMargin = static_cast<float>(cylinderObj["safety_margin"].toDouble(5.0));
        newParams.extendTimeout = static_cast<quint16>(cylinderObj["extend_timeout"].toInt(5000));
        newParams.retractTimeout = static_cast<quint16>(cylinderObj["retract_timeout"].toInt(5000));
        
        if (!m_cylinders.contains(i)) {
            locker.unlock();
            registerCylinder(i, newParams);
            locker.relock();
            updatedCount++;
            qCDebug(cylinderService) << QString("[CylinderService] 油缸%1已按配置注册").arg(i);
        } else {
            CylinderParams& params = m_cylinders[i].params;
            QStringList diffs;
            if (params.hasPositionSensor != newParams.hasPositionSensor) diffs << QString("hasPositionSensor: %1->%2").arg(params.hasPositionSensor).arg(newParams.hasPositionSensor);
            if (!qFuzzyCompare(params.maxPosition + 1.0f, newParams.maxPosition + 1.0f)) diffs << QString("maxPosition: %1->%2").arg(params.maxPosition).arg(newParams.maxPosition);
            if (!qFuzzyCompare(params.minPosition + 1.0f, newParams.minPosition + 1.0f)) diffs << QString("minPosition: %1->%2").arg(params.minPosition).arg(newParams.minPosition);
            if (!qFuzzyCompare(params.safetyMargin + 1.0f, newParams.safetyMargin + 1.0f)) diffs << QString("safetyMargin: %1->%2").arg(params.safetyMargin).arg(newParams.safetyMargin);
            if (params.extendTimeout != newParams.extendTimeout) diffs << QString("extendTimeout: %1->%2").arg(params.extendTimeout).arg(newParams.extendTimeout);
            if (params.retractTimeout != newParams.retractTimeout) diffs << QString("retractTimeout: %1->%2").arg(params.retractTimeout).arg(newParams.retractTimeout);
            params = newParams;
            updatedCount++;
            if (!diffs.isEmpty()) {
                qCInfo(cylinderService) << QString("[CylinderService] 油缸%1参数变更: ").arg(i) << diffs.join(", ");
            } else {
                qCDebug(cylinderService) << QString("[CylinderService] 油缸%1配置已更新（无参数差异）").arg(i);
            }
        }
    }
    
    qCInfo(cylinderService) << QString("[CylinderService] 配置重载完成，已更新%1个油缸").arg(updatedCount);
    
    if (m_logService) {
        m_logService->logSystem(LogLevel::Info, LogCategory::System,
                               QString("油缸配置已重载，更新%1个油缸").arg(updatedCount));
    }
    
    return true;
}

// ========== 内部方法 ==========

bool CylinderService::sendCylinderCommand(quint8 cylinderId, CylinderControlType controlType)
{
    if (m_serialConnectionId.isEmpty()) {
        qCWarning(cylinderService) << "[CylinderService] 串口连接未设置";
        return false;
    }
    
    if (!m_commandBus) {
        qCWarning(cylinderService) << "[CylinderService] CommandBus 未设置";
        return false;
    }
    
    // 构建控制命令
    ProtocolDataUnit dataUnit;
    switch (controlType) {
        case CylinderControlType::EXTEND:
            dataUnit = CylinderCodec::buildExtendCommand(cylinderId);
            break;
        case CylinderControlType::RETRACT:
            dataUnit = CylinderCodec::buildRetractCommand(cylinderId);
            break;
        case CylinderControlType::STOP:
            dataUnit = CylinderCodec::buildStopCommand(cylinderId);
            break;
        default:
            qCWarning(cylinderService) << "[CylinderService] 未知的控制类型";
            return false;
    }
    
    // 打包数据单元
    QByteArray payload = MessageProtocol::packDataUnits({ dataUnit });
    
    // 生成消息ID用于追踪
    QString messageId = QUuid::createUuid().toString();
    
    // 记录待确认的发送请求
    {
        QMutexLocker locker(&m_mutex);
        m_pendingSends[messageId] = cylinderId;
    }
    
    // 通过 CommandBus 发送数据
    auto cmd = std::make_shared<SendSerialDataCommand>(m_serialConnectionId, payload);
    m_commandBus->execute(cmd);
    
    qCDebug(cylinderService) << "[CylinderService] 发送油缸" << cylinderId << "控制指令，等待确认:" << messageId;
    
    return true;
}

void CylinderService::onSerialDataSent(std::shared_ptr<IEvent> event)
{
    auto sentEvent = std::dynamic_pointer_cast<SerialDataSentEvent>(event);
    if (!sentEvent || sentEvent->connectionId() != m_serialConnectionId) {
        return;
    }
    
    QString messageId = sentEvent->messageId();
    quint8 cylinderId = 0;
    
    // 检查是否是我们发送的消息
    {
        QMutexLocker locker(&m_mutex);
        if (!m_pendingSends.contains(messageId)) {
            return;
        }
        cylinderId = m_pendingSends.take(messageId);
    }
    
    if (sentEvent->success()) {
        // 发送成功
        qCDebug(cylinderService) << "[CylinderService] 油缸" << cylinderId << "控制指令发送成功";
        
        // 记录设备日志：发送成功
        if (m_logService) {
            m_logService->logDevice(QString::number(cylinderId), "cylinder", "command_sent",
                                   LogLevel::Info, "控制指令发送成功");
        }
        
    } else {
        // 发送失败
        QString error = QString("控制指令发送失败");
        qCWarning(cylinderService) << "[CylinderService] 油缸" << cylinderId << error;
        
        // 发布错误事件
        publishCylinderError(cylinderId, error);
        
        // 记录设备日志：发送失败
        if (m_logService) {
            m_logService->logDevice(QString::number(cylinderId), "cylinder", "send_failed",
                                   LogLevel::Warning, error);
        }
    }
}

void CylinderService::parseCylinderFeedback(quint8 cylinderId, const QByteArray& data)
{
    // 解析反馈数据
    auto result = CylinderCodec::parseFeedback(data);
    if (!result.has_value()) {
        qCWarning(cylinderService) << "[CylinderService] 油缸" << cylinderId << "反馈数据解析失败";
        return;
    }
    
    CylinderInfo info = result.value();
    
    QMutexLocker locker(&m_mutex);
    
    if (!m_cylinders.contains(cylinderId)) {
        qCWarning(cylinderService) << "[CylinderService] 收到未注册油缸" << cylinderId << "的反馈";
        return;
    }
    
    auto& state = m_cylinders[cylinderId];
    
    // 更新状态
    CylinderStateEnum oldState = state.currentState;
    state.currentState = static_cast<CylinderStateEnum>(info.status);
    state.lastUpdateTime = QDateTime::currentDateTime();
    
    // 更新位置（仅带传感器的油缸）
    if (state.params.hasPositionSensor) {
        float oldPosition = state.currentPosition;
        state.currentPosition = static_cast<float>(info.position);
        
        // 合并位置（达到阈值时在flush中发布）
        if (qAbs(oldPosition - state.currentPosition) >= MIN_POSITION_DELTA) {
            m_pendingPositions[cylinderId] = state.currentPosition;
        }
    }
    
    // 检查状态变化
    if (oldState != state.currentState) {
        // 如果到达目标状态，停止操作标志
        if (state.currentState == CylinderStateEnum::EXTENDED ||
            state.currentState == CylinderStateEnum::RETRACTED ||
            state.currentState == CylinderStateEnum::IDLE) {
            state.isOperating = false;
        }
        // 合并状态，等待flush统一发布
        m_pendingStates[cylinderId] = static_cast<quint8>(state.currentState);
    }
    
    // 更新油缸连接状态（基于数据接收）
    locker.unlock();
    updateCylinderStatus(cylinderId);
    
    // 更新 StateStore
    updateStateStore(cylinderId);
}

void CylinderService::publishCylinderStateChanged(quint8 cylinderId)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_cylinders.contains(cylinderId)) {
        return;
    }
    
    quint8 state = static_cast<quint8>(m_cylinders[cylinderId].currentState);
    
    locker.unlock();
    
    // 发射Qt信号
    emit cylinderStateChanged(cylinderId, state);
    
    // 发布EventBus事件
    if (m_eventBus) {
        auto event = std::make_shared<CylinderStateChangedEvent>(cylinderId, state);
        m_eventBus->publish(event);
    }
    
    qCDebug(cylinderService) << "[CylinderService] 油缸" << cylinderId << "状态变化:" << state;
}

void CylinderService::publishCylinderPositionChanged(quint8 cylinderId)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_cylinders.contains(cylinderId)) {
        return;
    }
    
    float position = m_cylinders[cylinderId].currentPosition;
    
    locker.unlock();
    
    // 发射Qt信号
    emit cylinderPositionChanged(cylinderId, position);
    
    qCDebug(cylinderService) << "[CylinderService] 油缸" << cylinderId << "位置变化:" << position << "mm";
}

void CylinderService::publishCylinderError(quint8 cylinderId, const QString& error)
{
    QMutexLocker locker(&m_mutex);
    
    if (m_cylinders.contains(cylinderId)) {
        m_cylinders[cylinderId].lastError = error;
        m_cylinders[cylinderId].consecutiveErrors++;
    }
    
    locker.unlock();
    
    // 发射Qt信号
    emit cylinderError(cylinderId, error);
    
    // 发布EventBus事件
    if (m_eventBus) {
        auto event = std::make_shared<CylinderErrorEvent>(cylinderId, error);
        m_eventBus->publish(event);
    }
    
    qCWarning(cylinderService) << "[CylinderService] 油缸" << cylinderId << "错误:" << error;
    
    if (m_logService) {
        m_logService->logSystem(LogLevel::Warning, LogCategory::Device,
                               QString("油缸%1错误: %2").arg(cylinderId).arg(error));
    }
}

void CylinderService::updateStateStore(quint8 cylinderId)
{
    if (!m_stateStore) {
        return;
    }
    
    QMutexLocker locker(&m_mutex);
    
    if (!m_cylinders.contains(cylinderId)) {
        return;
    }
    
    const auto& state = m_cylinders[cylinderId];
    
    // 构建状态数据
    QVariantMap stateData;
    stateData["cylinderId"] = cylinderId;
    stateData["state"] = static_cast<int>(state.currentState);
    stateData["position"] = state.currentPosition;
    stateData["isOperating"] = state.isOperating;
    stateData["lastError"] = state.lastError;
    stateData["lastUpdateTime"] = state.lastUpdateTime;
    
    QString stateKey = QString("cylinder_%1").arg(cylinderId);
    m_stateStore->updateDeviceState(stateKey, stateData);
}

void CylinderService::checkOperationTimeout(quint8 cylinderId)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_cylinders.contains(cylinderId)) {
        return;
    }
    
    auto& state = m_cylinders[cylinderId];
    
    // 只检查正在运行的油缸
    if (!state.isOperating) {
        return;
    }
    
    if (!state.operationStartTime.isValid()) {
        return;
    }
    
    // 计算超时时间
    quint16 timeout = 5000;  // 默认超时
    if (state.currentState == CylinderStateEnum::EXTENDING) {
        timeout = state.params.extendTimeout;
    } else if (state.currentState == CylinderStateEnum::RETRACTING) {
        timeout = state.params.retractTimeout;
    }
    
    // 检查是否超时
    qint64 elapsed = state.operationStartTime.msecsTo(QDateTime::currentDateTime());
    if (elapsed > timeout) {
        qCWarning(cylinderService) << "[CylinderService] 油缸" << cylinderId << "操作超时";
        
        // 标记为超时
        state.currentState = CylinderStateEnum::ERROR;
        state.isOperating = false;
        state.lastError = QString("操作超时 (%1ms)").arg(elapsed);
        
        locker.unlock();
        
        // 停止油缸
        stopCylinder(cylinderId);
        
        // 发布超时事件
        emit cylinderTimeout(cylinderId);
        publishCylinderError(cylinderId, QString("操作超时"));
    }
}

// ========== 私有槽函数 ==========

void CylinderService::onSerialDataReceived(const QString& connectionId, 
                                           const CommunicationMessage& message)
{
    // 若尚未设置串口连接ID，则自动记录当前连接ID（与MotorService一致的行为）
    if (m_serialConnectionId.isEmpty() && !connectionId.isEmpty()) {
        m_serialConnectionId = connectionId;
        qCDebug(cylinderService) << "[CylinderService] 自动获取串口连接ID:" << connectionId;
    }

    // 只处理本服务的连接
    if (connectionId != m_serialConnectionId) {
        return;
    }
    
    // 解析载荷中的数据单元
    auto dataUnits = MessageProtocol::parseDataUnits(message.payload);
    
    for (const auto& dataUnit : dataUnits) {
        // 检查是否是油缸反馈数据
        if (dataUnit.dataType == CylinderCodec::DATATYPE_CYLINDER_FEEDBACK) {
            parseCylinderFeedback(dataUnit.deviceId, dataUnit.data);
        }
    }
}

void CylinderService::onTimeoutCheck()
{
    QList<quint8> cylinderIds;
    
    {
        QMutexLocker locker(&m_mutex);
        cylinderIds = m_cylinders.keys();
    }
    
    // 检查每个油缸的操作超时和连接超时
    for (quint8 cylinderId : cylinderIds) {
        checkOperationTimeout(cylinderId);
        
        // 检查连接状态
        bool connected = isCylinderConnected(cylinderId);
        CylinderStatus currentStatus = getCylinderStatus(cylinderId);
        
        // 如果检测到未连接，且当前状态不是 Disconnected，则报告错误
        if (!connected && currentStatus != CylinderStatus::Disconnected) {
            QMutexLocker locker(&m_mutex);
            if (m_cylinders.contains(cylinderId)) {
                auto& state = m_cylinders[cylinderId];
                state.cylinderStatus = CylinderStatus::Disconnected;
                
                locker.unlock();
                
                // 报告未连接错误
                if (m_errorManager) {
                    m_errorManager->reportError(
                        ErrorCodes::CYLINDER_NOT_CONNECTED,
                        QString("油缸%1未连接（超过%2ms未收到数据）")
                            .arg(cylinderId)
                            .arg(CONNECTION_TIMEOUT_MS)
                    );
                }
                
                qCWarning(cylinderService) << "[CylinderService] 油缸" << cylinderId << "连接超时";
                
                if (m_logService) {
                    m_logService->logDevice(
                        QString::number(cylinderId),
                        "cylinder",
                        "connection_timeout",
                        LogLevel::Warning,
                        QString("油缸未连接（超过%1ms未收到数据）").arg(CONNECTION_TIMEOUT_MS)
                    );
                }
            }
        }
    }
}

void CylinderService::startFlushTimer()
{
    if (!m_flushTimer.isActive()) {
        m_flushTimer.start();
    }
}

void CylinderService::stopFlushTimer()
{
    if (m_flushTimer.isActive()) {
        m_flushTimer.stop();
    }
}

void CylinderService::flushPending()
{
    QMap<quint8, float> posBatch;
    QMap<quint8, quint8> stateBatch;
    {
        QMutexLocker locker(&m_mutex);
        if (!m_pendingPositions.isEmpty()) {
            posBatch = m_pendingPositions;
            m_pendingPositions.clear();
        }
        if (!m_pendingStates.isEmpty()) {
            stateBatch = m_pendingStates;
            m_pendingStates.clear();
        }
    }
    
    const QDateTime now = QDateTime::currentDateTime();
    
    // 发布状态变化（限频）
    for (auto it = stateBatch.begin(); it != stateBatch.end(); ++it) {
        quint8 id = it.key();
        QDateTime last = m_lastPublishTime.value(id);
        if (!last.isValid() || last.msecsTo(now) >= MIN_PUBLISH_INTERVAL_MS) {
            publishCylinderStateChanged(id);
            m_lastPublishTime[id] = now;
        } else {
            // 还不到时间，合回队列
            QMutexLocker locker(&m_mutex);
            m_pendingStates[id] = it.value();
        }
    }
    
    // 发布位置变化（限频）
    for (auto it = posBatch.begin(); it != posBatch.end(); ++it) {
        quint8 id = it.key();
        QDateTime last = m_lastPublishTime.value(id);
        if (!last.isValid() || last.msecsTo(now) >= MIN_PUBLISH_INTERVAL_MS) {
            emit cylinderPositionChanged(id, it.value());
            m_lastPublishTime[id] = now;
            qCDebug(cylinderService) << "[CylinderService] 位置发布 id=" << id << " pos=" << it.value();
        } else {
            QMutexLocker locker(&m_mutex);
            m_pendingPositions[id] = it.value();
        }
    }
}

// ========== 状态管理方法 ==========

void CylinderService::updateCylinderStatus(quint8 cylinderId)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_cylinders.contains(cylinderId)) {
        return;
    }
    
    auto& state = m_cylinders[cylinderId];
    CylinderStatus oldStatus = state.cylinderStatus;
    CylinderStatus newStatus = CylinderStatus::Disconnected;
    
    // 根据协议层状态映射到业务层状态
    switch (state.currentState) {
        case CylinderStateEnum::IDLE:
        case CylinderStateEnum::EXTENDED:
        case CylinderStateEnum::RETRACTED:
            newStatus = CylinderStatus::Idle;
            break;
        case CylinderStateEnum::EXTENDING:
            newStatus = CylinderStatus::Extending;
            break;
        case CylinderStateEnum::RETRACTING:
            newStatus = CylinderStatus::Retracting;
            break;
        case CylinderStateEnum::ERROR:
            newStatus = CylinderStatus::Error;
            break;
    }
    
    // 更新状态
    state.cylinderStatus = newStatus;
    
    // 如果状态从 Disconnected 变为其他状态，清除错误
    if (oldStatus == CylinderStatus::Disconnected && newStatus != CylinderStatus::Disconnected) {
        if (m_errorManager) {
            // ErrorManager 没有 clearError 方法，连接恢复时不需要手动清除
            // 错误会在下次状态更新时自动被新状态覆盖
            qCDebug(cylinderService) << "[CylinderService] 油缸" << cylinderId << "已连接";
        }
    }
    
    // 如果状态变化，记录日志
    if (oldStatus != newStatus) {
        qCDebug(cylinderService) << "[CylinderService] 油缸" << cylinderId
                                << "状态更新:" << static_cast<int>(oldStatus)
                                << "->" << static_cast<int>(newStatus);
    }
}

bool CylinderService::isCylinderConnected(quint8 cylinderId) const
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_cylinders.contains(cylinderId)) {
        return false;
    }
    
    const auto& state = m_cylinders[cylinderId];
    
    // 检查最后更新时间是否超时
    if (!state.lastUpdateTime.isValid()) {
        return false;
    }
    
    qint64 elapsed = state.lastUpdateTime.msecsTo(QDateTime::currentDateTime());
    return elapsed < CONNECTION_TIMEOUT_MS;
}

CylinderStatus CylinderService::getCylinderStatus(quint8 cylinderId) const
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_cylinders.contains(cylinderId)) {
        return CylinderStatus::Disconnected;
    }
    
    // 先检查连接状态
    const auto& state = m_cylinders[cylinderId];
    if (!state.lastUpdateTime.isValid()) {
        return CylinderStatus::Disconnected;
    }
    
    qint64 elapsed = state.lastUpdateTime.msecsTo(QDateTime::currentDateTime());
    if (elapsed >= CONNECTION_TIMEOUT_MS) {
        return CylinderStatus::Disconnected;
    }
    
    return state.cylinderStatus;
}

} // namespace RCS

