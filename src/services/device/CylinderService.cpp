#include "CylinderService.h"
#include "../../domain/devices/cylinder/codecs/CylinderCodec.h"
#include "../../infrastructure/serialport/MessageProtocol.h"
#include "../../services/communication/CommunicationService.h"
#include "../../application/error/ErrorCode.h"
#include "../../application/config/ConfigurationManager.h"
#include <QDebug>
#include <QUuid>
#include <QLoggingCategory>
#include <QJsonObject>

Q_LOGGING_CATEGORY(cylinderService, "RCS.CylinderService")

namespace RCS {

// 连接超时时间（毫秒）
static const int CONNECTION_TIMEOUT_MS = 3000;

CylinderService::CylinderService(QObject* parent)
    : BaseService("CylinderService", parent)
    , m_communicationService(nullptr)
{
    qCDebug(cylinderService) << "[CylinderService] 创建油缸服务";
}

CylinderService::~CylinderService()
{
    qCDebug(cylinderService) << "[CylinderService] 销毁油缸服务";
}

// ========== BaseService 生命周期实现 ==========

bool CylinderService::doInitialize()
{
    logInfo("初始化油缸服务");
    
    if (!m_communicationService) {
        logError("CommunicationService 未注入，无法初始化");
        return false;
    }
    
    // 启动批量刷新定时器（设备侧节流/合并）
    m_flushTimer.setInterval(FLUSH_INTERVAL_MS);
    m_flushTimer.setTimerType(Qt::PreciseTimer);
    connect(&m_flushTimer, &QTimer::timeout, this, &CylinderService::flushPending);

    // 启动连接状态检测定时器
    m_connectionCheckTimer.setInterval(CONNECTION_CHECK_INTERVAL_MS);
    m_connectionCheckTimer.setTimerType(Qt::TimerType::PreciseTimer);
    connect(&m_connectionCheckTimer, &QTimer::timeout, this, &CylinderService::checkCylinderConnections);
    
    // 注册油缸数据回调
    m_cylinderDataCallbackId = m_communicationService->registerCylinderDataCallback(
        [this](const QString& connectionId, const QList<ProtocolDataUnit>& units) {
            onCylinderDataReceived(connectionId, units);
        }
    );
    
    logDebug(QString("油缸数据回调已注册: %1").arg(m_cylinderDataCallbackId));
    
    // 订阅配置重载事件
    subscribeToConfigEvents();
    
    // 初始化时加载配置
    reloadCylinderConfigs();
    
    logInfo("油缸服务初始化完成");
    return true;
}

bool CylinderService::doStart()
{
    logInfo("启动油缸服务");
    
    // 如果数据回调已被取消（登出后重新登录的情况），需要重新注册
    if (m_cylinderDataCallbackId.isEmpty() && m_communicationService) {
        m_cylinderDataCallbackId = m_communicationService->registerCylinderDataCallback(
            [this](const QString& connectionId, const QList<ProtocolDataUnit>& units) {
                onCylinderDataReceived(connectionId, units);
            }
        );
        logInfo(QString("油缸数据回调已重新注册: %1").arg(m_cylinderDataCallbackId));
    }
    
    // 启动批量刷新定时器
    startFlushTimer();

    // 启动连接状态检测定时器
    startConnectionCheckTimer();
    
    // 清空串口连接ID，等待电机服务提供
    m_serialConnectionId.clear();
    
    // 检查串口连接状态
    logInfo("油缸服务启动，等待电机服务提供串口连接ID");
    
    logInfo("油缸服务已启动，可以开始控制油缸");
    
    // 注意：BaseService::start() 会在 doStart() 返回 true 后设置 m_isRunning = true
    return true;
}

void CylinderService::doStop()
{
    logInfo("停止油缸服务");
    
    // 取消油缸数据回调，防止服务停止后仍收到数据
    if (m_communicationService && !m_cylinderDataCallbackId.isEmpty()) {
        m_communicationService->unregisterDeviceDataCallback(m_cylinderDataCallbackId);
        m_cylinderDataCallbackId.clear();
        logDebug("油缸数据回调已取消");
    }
    
    // 停止批量刷新定时器
    stopFlushTimer();

    // 停止连接状态检测定时器
    stopConnectionCheckTimer();
    
    // 停止所有油缸
    QMutexLocker locker(&m_mutex);
    for (auto it = m_cylinders.begin(); it != m_cylinders.end(); ++it) {
        locker.unlock();
        stopCylinder(it.key());
        locker.relock();
    }
    
    logInfo("油缸服务已停止");
    
    // 注意：BaseService::stop() 会在 doStop() 后设置 m_isRunning = false
}

void CylinderService::doShutdown()
{
    logInfo("关闭油缸服务");
    
    // 取消油缸数据回调
    if (m_communicationService && !m_cylinderDataCallbackId.isEmpty()) {
        m_communicationService->unregisterDeviceDataCallback(m_cylinderDataCallbackId);
    }
    
    // 清空油缸数据
    QMutexLocker locker(&m_mutex);
    m_cylinders.clear();
    m_pendingPositions.clear();
    m_pendingStates.clear();
    
    logInfo("油缸服务已关闭");
}

// ========== 依赖注入 ==========

void CylinderService::setCommunicationService(CommunicationService* communicationService)
{
    m_communicationService = communicationService;
    logDebug("CommunicationService 已注入");
}

void CylinderService::setSerialConnectionId(const QString& connectionId)
{
    if (connectionId.isEmpty()) {
        qCWarning(cylinderService) << "[CylinderService] 尝试设置空的串口连接ID";
        return;
    }
    
    if (m_serialConnectionId != connectionId) {
        QString oldId = m_serialConnectionId;
        m_serialConnectionId = connectionId;
        qCInfo(cylinderService) << "[CylinderService] 串口连接ID已设置:" << connectionId 
                                << "(之前:" << (oldId.isEmpty() ? "空" : oldId) << ")";
    }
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
    // 不设置 lastUpdateTime，保持为无效时间，表示未收到下位机数据
    // state.lastUpdateTime = QDateTime::currentDateTime();  // 删除这行
    
    m_cylinders[cylinderId] = state;
    
    logInfo(QString("注册油缸: ID=%1, 名称=%2 %3")
        .arg(cylinderId)
        .arg(params.id)
        .arg(params.hasPositionSensor ? "(有传感器)" : "(无传感器)"));
    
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
    // 权限检查：服务必须处于运行状态（已登录）
    if (!isRunning()) {
        logWarning(QString("油缸服务未启动，无法伸出油缸%1").arg(cylinderId));
        return false;
    }
    
    // 检查油缸是否注册并更新状态（使用局部作用域锁）
    {
        QMutexLocker locker(&m_mutex);
        
        if (!m_cylinders.contains(cylinderId)) {
            qCWarning(cylinderService) << "[CylinderService] 油缸" << cylinderId << "未注册";
            return false;
        }
        
        auto& state = m_cylinders[cylinderId];
        
        // 【新增护城河拦截】如果当前正在缩回，则软件层直接拦截伸出指令，防止并发过载
        if (state.currentState == CylinderStateEnum::RETRACTING) {
            qCWarning(cylinderService) << "[CylinderService] 互斥拦截：油缸" << cylinderId << "正在缩回，拒绝并发的伸出指令！";
            return false;
        }
        
        qCDebug(cylinderService) << "[CylinderService] 伸出油缸" << cylinderId;
        
        // 更新运动状态（连接状态由传感器数据反馈决定）
        state.currentState = CylinderStateEnum::EXTENDING;
        state.operationStartTime = QDateTime::currentDateTime();
        state.isOperating = true;
    }  // 锁在这里自动释放
    
    // 发送控制命令（在锁外调用）
    bool success = sendCylinderCommand(cylinderId, CylinderControlType::EXTEND);
    
    if (success) {
        publishCylinderStateChanged(cylinderId);
        
        logDebug(QString("油缸%1开始伸出").arg(cylinderId));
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
    // 权限检查：服务必须处于运行状态（已登录）
    if (!isRunning()) {
        logWarning(QString("油缸服务未启动，无法缩回油缸%1").arg(cylinderId));
        return false;
    }
    
    // 检查油缸是否注册并更新状态（使用局部作用域锁）
    {
        QMutexLocker locker(&m_mutex);
        
        if (!m_cylinders.contains(cylinderId)) {
            qCWarning(cylinderService) << "[CylinderService] 油缸" << cylinderId << "未注册";
            return false;
        }
        
        auto& state = m_cylinders[cylinderId];
        
        // 【新增护城河拦截】如果当前正在伸出，则软件层直接拦截缩回指令，防止并发过载
        if (state.currentState == CylinderStateEnum::EXTENDING) {
            qCWarning(cylinderService) << "[CylinderService] 互斥拦截：油缸" << cylinderId << "正在伸出，拒绝并发的缩回指令！";
            return false;
        }
        
        qCDebug(cylinderService) << "[CylinderService] 缩回油缸" << cylinderId;
        
        // 更新运动状态（连接状态由传感器数据反馈决定）
        state.currentState = CylinderStateEnum::RETRACTING;
        state.operationStartTime = QDateTime::currentDateTime();
        state.isOperating = true;
    }  // 锁在这里自动释放
    
    // 发送控制命令（在锁外调用）
    bool success = sendCylinderCommand(cylinderId, CylinderControlType::RETRACT);
    
    if (success) {
        publishCylinderStateChanged(cylinderId);
        
        logDebug(QString("油缸%1开始缩回").arg(cylinderId));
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
    // 权限检查：服务必须处于运行状态（已登录）
    if (!isRunning()) {
        logWarning(QString("油缸服务未启动，无法停止油缸%1").arg(cylinderId));
        return false;
    }
    
    // 检查油缸是否注册并更新状态（使用局部作用域锁，避免死锁）
    {
        QMutexLocker locker(&m_mutex);
        
        if (!m_cylinders.contains(cylinderId)) {
            qCWarning(cylinderService) << "[CylinderService] 油缸" << cylinderId << "未注册";
            return false;
        }
        
        auto& state = m_cylinders[cylinderId];
        
        qCDebug(cylinderService) << "[CylinderService] 停止油缸" << cylinderId;
        
        // 更新运动状态（连接状态由传感器数据反馈决定）
        state.currentState = CylinderStateEnum::IDLE;
        state.isOperating = false;
        state.operationStartTime = QDateTime();
    }  // 锁在这里自动释放
    
    // 发送停止命令（在锁外调用，避免死锁）
    bool success = sendCylinderCommand(cylinderId, CylinderControlType::STOP);
    
    if (success) {
        publishCylinderStateChanged(cylinderId);
        
        logDebug(QString("油缸%1已停止").arg(cylinderId));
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

bool CylinderService::hasProximitySensor(quint8 cylinderId) const
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_cylinders.contains(cylinderId)) {
        return false;
    }
    
    return m_cylinders[cylinderId].params.hasProximitySensor;
}

bool CylinderService::hasDistanceSensor(quint8 cylinderId) const
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_cylinders.contains(cylinderId)) {
        return false;
    }
    
    return m_cylinders[cylinderId].params.hasDistanceSensor;
}

// ========== 传感器数据查询 ==========

CylinderSensorData CylinderService::getSensorData() const
{
    QMutexLocker locker(&m_mutex);
    return m_sensorData;
}

bool CylinderService::getProximitySensorState(quint8 cylinderId) const
{
    QMutexLocker locker(&m_mutex);
    
    switch (cylinderId) {
        case 2:
            return m_sensorData.cylinder2ProximityTriggered;
        case 3:
            return m_sensorData.cylinder3ProximityTriggered;
        default:
            qCWarning(cylinderService) << "[CylinderService] 油缸" << cylinderId << "没有接近开关";
            return false;
    }
}

quint8 CylinderService::getDistanceSensorValue(quint8 cylinderId) const
{
    QMutexLocker locker(&m_mutex);
    
    switch (cylinderId) {
        case 5:
            return m_sensorData.cylinder5Distance;
        case 6:
            return m_sensorData.cylinder6Distance;
        default:
            qCWarning(cylinderService) << "[CylinderService] 油缸" << cylinderId << "没有距离传感器";
            return 0;
    }
}

quint8 CylinderService::getPositionSensorAdc(quint8 cylinderId) const
{
    QMutexLocker locker(&m_mutex);
    
    switch (cylinderId) {
        case 4:
            return m_sensorData.cylinder4Position;
        case 5:
            return m_sensorData.cylinder5Position;
        case 6:
            return m_sensorData.cylinder6Position;
        default:
            qCWarning(cylinderService) << "[CylinderService] 油缸" << cylinderId << "没有位移传感器";
            return 0;
    }
}

// ========== 配置管理 ==========

bool CylinderService::reloadCylinderConfigs()
{
    logDebug("重新加载油缸配置");
    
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
    
    // 获取 cylinders 配置节点
    QJsonObject cylindersConfig = deviceConfig["cylinders"].toObject();
    if (cylindersConfig.isEmpty()) {
        logWarning("配置文件中没有 cylinders 节点");
        return false;
    }
    
    QMutexLocker locker(&m_mutex);
    
    // 对1..6进行对齐：不存在则注册，存在则更新参数
    int updatedCount = 0;
    for (quint8 i = 1; i <= 6; ++i) {
        QString cylinderKey = QString("cylinder_%1").arg(i);
        QJsonObject cylinderObj = cylindersConfig[cylinderKey].toObject();
        if (cylinderObj.isEmpty()) {
            // 配置中缺少该油缸：保留现状，仅告警
            if (m_cylinders.contains(i)) {
                logWarning(QString("配置中未找到油缸%1，保持已注册状态").arg(i));
            }
            continue;
        }
        
        // 组装参数（用于注册或更新）
        CylinderParams newParams;
        newParams.id = QString("Cylinder_%1").arg(i);
        newParams.device_id = static_cast<quint8>(cylinderObj["device_id"].toInt(i));
        newParams.hasPositionSensor = cylinderObj["has_position_sensor"].toBool(false);
        newParams.hasProximitySensor = cylinderObj["has_proximity_sensor"].toBool(false);
        newParams.hasDistanceSensor = cylinderObj["has_distance_sensor"].toBool(false);
        newParams.extendTimeout = static_cast<quint16>(cylinderObj["extend_timeout"].toInt(5000));
        newParams.retractTimeout = static_cast<quint16>(cylinderObj["retract_timeout"].toInt(5000));
        newParams.maxPosition = static_cast<float>(cylinderObj["max_position"].toDouble(100.0));
        newParams.minPosition = static_cast<float>(cylinderObj["min_position"].toDouble(0.0));
        
        if (!m_cylinders.contains(i)) {
            // 未注册 → 注册
            locker.unlock();
            registerCylinder(i, newParams);
            locker.relock();
            updatedCount++;
            logDebug(QString("油缸%1已按配置注册").arg(i));
        } else {
            // 已注册 → 更新参数（最小化热更：仅参数更新，无需重连）
            CylinderParams& params = m_cylinders[i].params;
            QStringList diffs;
            if (params.hasPositionSensor != newParams.hasPositionSensor)
                diffs << QString("has_sensor: %1->%2").arg(params.hasPositionSensor).arg(newParams.hasPositionSensor);
            if (params.extendTimeout != newParams.extendTimeout)
                diffs << QString("extend_timeout: %1->%2").arg(params.extendTimeout).arg(newParams.extendTimeout);
            if (params.retractTimeout != newParams.retractTimeout)
                diffs << QString("retract_timeout: %1->%2").arg(params.retractTimeout).arg(newParams.retractTimeout);
            if (qAbs(params.maxPosition - newParams.maxPosition) > 0.01f)
                diffs << QString("max_position: %1->%2").arg(params.maxPosition).arg(newParams.maxPosition);
            if (qAbs(params.minPosition - newParams.minPosition) > 0.01f)
                diffs << QString("min_position: %1->%2").arg(params.minPosition).arg(newParams.minPosition);
            
            params = newParams;
            updatedCount++;
            if (!diffs.isEmpty()) {
                logInfo(QString("油缸%1参数变更: %2").arg(i).arg(diffs.join(", ")));
            } else {
                logDebug(QString("油缸%1配置已更新（无参数差异）").arg(i));
            }
        }
    }
    
    logInfo(QString("配置重载完成，已更新 %1 个油缸").arg(updatedCount));
    
    return true;
}

// ========== 配置事件订阅 ==========

void CylinderService::subscribeToConfigEvents()
{
    if (!eventBus()) {
        logWarning("EventBus 未注入，无法订阅配置事件");
        return;
    }
    
    // 订阅油缸配置重载事件（类型化事件）
    eventBus()->subscribe("config.reloaded.cylinder", [this](std::shared_ptr<IEvent> event) {
        logDebug("收到 config.reloaded.cylinder 事件，重新加载油缸配置");
        reloadCylinderConfigs();
    });
    
    // 同时订阅通用配置重载事件（向后兼容）
    eventBus()->subscribe("CONFIG_RELOADED", [this](std::shared_ptr<IEvent> event) {
        logDebug("收到 CONFIG_RELOADED 事件，重新加载油缸配置");
        reloadCylinderConfigs();
    });
    
    logDebug("已订阅配置重载事件: config.reloaded.cylinder, CONFIG_RELOADED");
}

// ========== 内部方法 ==========

bool CylinderService::sendCylinderCommand(quint8 cylinderId, CylinderControlType controlType)
{
    if (m_serialConnectionId.isEmpty()) {
        qCWarning(cylinderService) << "[CylinderService] 串口连接未设置";
        return false;
    }
    
    if (!m_communicationService) {
        qCWarning(cylinderService) << "[CylinderService] CommunicationService 未注入";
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
    
    // 构建消息
    CommunicationMessage message;
    message.payload = payload;
    message.timestamp = QDateTime::currentDateTime();
    
    // 直接通过 CommunicationService 发送数据
    bool success = m_communicationService->sendMessage(m_serialConnectionId, message);
    
    if (success) {
        qCDebug(cylinderService) << "[CylinderService] 发送油缸" << cylinderId << "控制指令成功";
    } else {
        qCWarning(cylinderService) << "[CylinderService] 发送油缸" << cylinderId << "控制指令失败";
    }
    
    return success;
}

void CylinderService::parseCylinderFeedback(quint8 cylinderId, const QByteArray& data)
{
    // 解析反馈数据
    auto result = CylinderCodec::parseFeedback(data);
    if (!result.has_value()) {
        // qCWarning(cylinderService) << "[CylinderService] 油缸" << cylinderId << "反馈数据解析失败";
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
}

void CylinderService::publishCylinderStateChanged(quint8 cylinderId)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_cylinders.contains(cylinderId)) {
        return;
    }
    
    quint8 state = static_cast<quint8>(m_cylinders[cylinderId].currentState);
    
    locker.unlock();
    
    // 只发射Qt信号（ViewModel通过信号槽连接）
    emit cylinderStateChanged(cylinderId, state);
    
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
    
    // 只发射Qt信号（ViewModel通过信号槽连接）
    emit cylinderError(cylinderId, error);
    
    logWarning(QString("油缸%1错误: %2").arg(cylinderId).arg(error));
}

// ========== 私有方法 ==========

void CylinderService::onCylinderDataReceived(const QString& connectionId,
                                             const QList<ProtocolDataUnit>& units)
{
    // 自动记录串口连接ID（用于发送数据）
    if (m_serialConnectionId.isEmpty() && !connectionId.isEmpty()) {
        m_serialConnectionId = connectionId;
        qCDebug(cylinderService) << "[CylinderService] 自动获取串口连接ID:" << connectionId;
    }
    
    // 直接处理已分类的油缸数据单元
    for (const auto& dataUnit : units) {
        // 检查是否是传感器数据（根据数据类型或数据长度判断）
        if (dataUnit.dataType == CylinderCodec::DATATYPE_SENSOR_FEEDBACK ||
            dataUnit.data.size() == CylinderCodec::SENSOR_DATA_SIZE) {
            // 传感器数据
            parseSensorFeedback(dataUnit.data);
        } else {
            // 普通油缸反馈数据
            parseCylinderFeedback(dataUnit.deviceId, dataUnit.data);
        }
    }
}

void CylinderService::onSensorDataReceived(const QString& connectionId,
                                           const QList<ProtocolDataUnit>& units)
{
    Q_UNUSED(connectionId)
    
    for (const auto& dataUnit : units) {
        parseSensorFeedback(dataUnit.data);
    }
}

void CylinderService::parseSensorFeedback(const QByteArray& data)
{
    // 使用CylinderCodec解析传感器数据
    auto result = CylinderCodec::parseSensorData(data);
    if (!result.has_value()) {
        qCWarning(cylinderService) << "[CylinderService] 传感器数据解析失败，数据长度:" << data.size();
        return;
    }
    
    CylinderSensorData newData = result.value();
    
    // 更新传感器数据
    {
        QMutexLocker locker(&m_mutex);
        
        // 检查数据是否有变化
        bool changed = (m_sensorData.cylinder2ProximityTriggered != newData.cylinder2ProximityTriggered ||
                       m_sensorData.cylinder3ProximityTriggered != newData.cylinder3ProximityTriggered ||
                       m_sensorData.cylinder5Distance != newData.cylinder5Distance ||
                       m_sensorData.cylinder6Distance != newData.cylinder6Distance ||
                       m_sensorData.cylinder4Position != newData.cylinder4Position ||
                       m_sensorData.cylinder5Position != newData.cylinder5Position ||
                       m_sensorData.cylinder6Position != newData.cylinder6Position);
        
        m_sensorData = newData;
        
        // ⭐ 收到传感器数据说明油缸板已连接，更新所有油缸的 lastUpdateTime
        QDateTime now = QDateTime::currentDateTime();
        for (auto it = m_cylinders.begin(); it != m_cylinders.end(); ++it) {
            it.value().lastUpdateTime = now;
        }
        
        // 更新油缸4、5、6的位置（如果配置了位移传感器）
        if (m_cylinders.contains(4) && m_cylinders[4].params.hasPositionSensor) {
            m_cylinders[4].currentPosition = static_cast<float>(newData.cylinder4Position);
        }
        if (m_cylinders.contains(5) && m_cylinders[5].params.hasPositionSensor) {
            m_cylinders[5].currentPosition = static_cast<float>(newData.cylinder5Position);
        }
        if (m_cylinders.contains(6) && m_cylinders[6].params.hasPositionSensor) {
            m_cylinders[6].currentPosition = static_cast<float>(newData.cylinder6Position);
        }
    }
    
    // ⭐ 收到传感器数据说明油缸板已连接，发送所有油缸的状态变化信号
    // 这样 DeviceStatusViewModel 就能知道油缸已连接
    for (int cylinderId = 1; cylinderId <= 6; ++cylinderId) {
        quint8 state = static_cast<quint8>(CylinderStateEnum::IDLE);
        {
            QMutexLocker locker(&m_mutex);
            if (m_cylinders.contains(cylinderId)) {
                state = static_cast<quint8>(m_cylinders[cylinderId].currentState);
            }
        }
        emit cylinderStateChanged(static_cast<quint8>(cylinderId), state);
    }
    
    // 发射传感器数据变化信号
    emit sensorDataChanged(newData);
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
        // ErrorManager 没有 clearError 方法，连接恢复时不需要手动清除
        // 错误会在下次状态更新时自动被新状态覆盖
        qCDebug(cylinderService) << "[CylinderService] 油缸" << cylinderId << "已连接";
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

void CylinderService::startConnectionCheckTimer()
{
    if (!m_connectionCheckTimer.isActive()) {
        m_connectionCheckTimer.start();
        qCDebug(cylinderService) << "[CylinderService] 连接状态检测定时器已启动";
    }
}

void CylinderService::stopConnectionCheckTimer()
{
    if (m_connectionCheckTimer.isActive()) {
        m_connectionCheckTimer.stop();
        qCDebug(cylinderService) << "[CylinderService] 连接状态检测定时器已停止";
    }
}

void CylinderService::checkCylinderConnections()
{
    const QDateTime now = QDateTime::currentDateTime();

    QMutexLocker locker(&m_mutex);
    for (auto it = m_cylinders.begin(); it != m_cylinders.end(); ++it) {
        quint8 cylinderId = it.key();
        auto& state = it.value();

        // 检查是否从未收到过数据（lastUpdateTime 无效）
        if (!state.lastUpdateTime.isValid()) {
            continue;
        }

        // 检查是否超时
        qint64 elapsed = state.lastUpdateTime.msecsTo(now);
        if (elapsed >= CONNECTION_TIMEOUT_MS) {
            // 状态变为断开
            if (state.cylinderStatus != CylinderStatus::Disconnected) {
                state.cylinderStatus = CylinderStatus::Disconnected;
                state.currentState = CylinderStateEnum::IDLE;
                state.isOperating = false;

                locker.unlock();
                qCWarning(cylinderService) << "[CylinderService] 油缸" << cylinderId
                                           << "连接超时（" << elapsed << "ms），已断开";
                emit cylinderTimeout(cylinderId);
                emit cylinderStateChanged(cylinderId, static_cast<quint8>(CylinderStateEnum::IDLE));
                locker.relock();
            }
        }
    }
}

} // namespace RCS

