#include "CylinderTestViewModel.h"
#include "../common/interfaces/ICommand.h"
#include "../common/interfaces/IEvent.h"
#include "../services/device/CylinderService.h"
#include "../commands/DeviceCommands.h"
#include "../common/types/CoreTypes.h"
#include <QDebug>
#include <QLoggingCategory>

Q_LOGGING_CATEGORY(cylinderTestViewModel, "RCS.CylinderTestViewModel")

namespace RCS {

CylinderTestViewModel::CylinderTestViewModel(QObject* parent)
    : QObject(parent)
    , m_commandBus(nullptr)
    , m_eventBus(nullptr)
    , m_cylinderService(nullptr)
    , m_isConnected(false)
    , m_connectedCylinderCount(0)
    , m_connectionCheckTimer(nullptr)
{
    qCDebug(cylinderTestViewModel) << "[CylinderTestViewModel] 创建";
    
    // 初始化6个油缸的状态
    initializeCylinderStates();
    
    // 初始化超时检测定时器
    m_connectionCheckTimer = new QTimer(this);
    m_connectionCheckTimer->setInterval(1000);  // 每秒检查一次
    connect(m_connectionCheckTimer, &QTimer::timeout, this, &CylinderTestViewModel::checkConnectionTimeout);
    m_connectionCheckTimer->start();
    
    qCDebug(cylinderTestViewModel) << "[CylinderTestViewModel] 超时检测定时器已启动";
    
    setStatusMessage("等待初始化...");
}

CylinderTestViewModel::~CylinderTestViewModel()
{
    qCDebug(cylinderTestViewModel) << "[CylinderTestViewModel] 销毁";
    
    if (m_connectionCheckTimer) {
        m_connectionCheckTimer->stop();
    }
}

// ========== 依赖注入 ==========

void CylinderTestViewModel::setCommandBus(ICommandBus* commandBus)
{
    m_commandBus = commandBus;
    qCDebug(cylinderTestViewModel) << "[CylinderTestViewModel] CommandBus已注入";
}

void CylinderTestViewModel::setEventBus(IEventBus* eventBus)
{
    m_eventBus = eventBus;
    qCDebug(cylinderTestViewModel) << "[CylinderTestViewModel] EventBus已注入";
}

void CylinderTestViewModel::setCylinderService(CylinderService* cylinderService)
{
    m_cylinderService = cylinderService;
    
    if (m_cylinderService) {
        // 连接信号
        connect(m_cylinderService, &CylinderService::cylinderStateChanged,
                this, &CylinderTestViewModel::onCylinderStateChanged);
        connect(m_cylinderService, &CylinderService::cylinderPositionChanged,
                this, &CylinderTestViewModel::onCylinderPositionChanged);
        connect(m_cylinderService, &CylinderService::cylinderError,
                this, &CylinderTestViewModel::onCylinderError);
        
        qCDebug(cylinderTestViewModel) << "[CylinderTestViewModel] CylinderService已注入并连接信号";
        
        // 刷新所有油缸状态
        refreshAllStates();
        
        m_isConnected = true;
        emit isConnectedChanged();
        setStatusMessage("已连接");
    }
}

// ========== 油缸控制 ==========

void CylinderTestViewModel::extendCylinder(int cylinderId)
{
    if (!m_commandBus) {
        qCWarning(cylinderTestViewModel) << "[CylinderTestViewModel] CommandBus未设置";
        emit operationResult(false, "CommandBus未设置");
        return;
    }
    
    if (cylinderId < 1 || cylinderId > 6) {
        qCWarning(cylinderTestViewModel) << "[CylinderTestViewModel] 无效的油缸ID:" << cylinderId;
        emit operationResult(false, QString("无效的油缸ID: %1").arg(cylinderId));
        return;
    }
    
    qCDebug(cylinderTestViewModel) << "[CylinderTestViewModel] 伸出油缸" << cylinderId;
    
    auto command = std::make_shared<ExtendCylinderCommand>(static_cast<quint8>(cylinderId));
    m_commandBus->execute(command);
    
    setStatusMessage(QString("油缸%1正在伸出...").arg(cylinderId));
}

void CylinderTestViewModel::retractCylinder(int cylinderId)
{
    if (!m_commandBus) {
        qCWarning(cylinderTestViewModel) << "[CylinderTestViewModel] CommandBus未设置";
        emit operationResult(false, "CommandBus未设置");
        return;
    }
    
    if (cylinderId < 1 || cylinderId > 6) {
        qCWarning(cylinderTestViewModel) << "[CylinderTestViewModel] 无效的油缸ID:" << cylinderId;
        emit operationResult(false, QString("无效的油缸ID: %1").arg(cylinderId));
        return;
    }
    
    qCDebug(cylinderTestViewModel) << "[CylinderTestViewModel] 缩回油缸" << cylinderId;
    
    auto command = std::make_shared<RetractCylinderCommand>(static_cast<quint8>(cylinderId));
    m_commandBus->execute(command);
    
    setStatusMessage(QString("油缸%1正在缩回...").arg(cylinderId));
}

void CylinderTestViewModel::stopCylinder(int cylinderId)
{
    if (!m_commandBus) {
        qCWarning(cylinderTestViewModel) << "[CylinderTestViewModel] CommandBus未设置";
        emit operationResult(false, "CommandBus未设置");
        return;
    }
    
    if (cylinderId < 1 || cylinderId > 6) {
        qCWarning(cylinderTestViewModel) << "[CylinderTestViewModel] 无效的油缸ID:" << cylinderId;
        emit operationResult(false, QString("无效的油缸ID: %1").arg(cylinderId));
        return;
    }
    
    qCDebug(cylinderTestViewModel) << "[CylinderTestViewModel] 停止油缸" << cylinderId;
    
    auto command = std::make_shared<CylinderStopCommand>(static_cast<quint8>(cylinderId));
    m_commandBus->execute(command);
    
    setStatusMessage(QString("油缸%1已停止").arg(cylinderId));
}

void CylinderTestViewModel::stopAllCylinders()
{
    if (!m_commandBus) {
        qCWarning(cylinderTestViewModel) << "[CylinderTestViewModel] CommandBus未设置";
        emit operationResult(false, "CommandBus未设置");
        return;
    }
    
    qCDebug(cylinderTestViewModel) << "[CylinderTestViewModel] 停止所有油缸";
    
    for (int i = 1; i <= 6; ++i) {
        auto command = std::make_shared<CylinderStopCommand>(static_cast<quint8>(i));
        m_commandBus->execute(command);
    }
    
    setStatusMessage("所有油缸已停止");
    emit operationResult(true, "所有油缸已停止");
}

// ========== 状态查询 ==========

QString CylinderTestViewModel::getCylinderStateText(int cylinderId) const
{
    if (!m_cylinderService) {
        return "未连接";
    }
    
    if (cylinderId < 1 || cylinderId > 6) {
        return "无效ID";
    }
    
    // 检查是否已连接
    if (!m_connectedCylinders.contains(static_cast<quint8>(cylinderId))) {
        return "未连接";
    }
    
    auto state = m_cylinderService->getCylinderState(static_cast<quint8>(cylinderId));
    return stateToString(static_cast<quint8>(state));
}

float CylinderTestViewModel::getCylinderPosition(int cylinderId) const
{
    if (!m_cylinderService) {
        return 0.0f;
    }
    
    if (cylinderId < 1 || cylinderId > 6) {
        return 0.0f;
    }
    
    return m_cylinderService->getCylinderPosition(static_cast<quint8>(cylinderId));
}

bool CylinderTestViewModel::hasSensor(int cylinderId) const
{
    if (!m_cylinderService) {
        return false;
    }
    
    if (cylinderId < 1 || cylinderId > 6) {
        return false;
    }
    
    return m_cylinderService->hasSensor(static_cast<quint8>(cylinderId));
}

void CylinderTestViewModel::refreshAllStates()
{
    if (!m_cylinderService) {
        return;
    }
    
    qCDebug(cylinderTestViewModel) << "[CylinderTestViewModel] 刷新所有油缸状态";
    
    for (int i = 1; i <= 6; ++i) {
        updateCylinderState(i);
    }
}

// ========== 事件监听 ==========

void CylinderTestViewModel::onCylinderStateChanged(quint8 cylinderId, quint8 state)
{
    qCDebug(cylinderTestViewModel) << "[CylinderTestViewModel] 油缸" << cylinderId
                                  << "状态变化:" << stateToString(state);
    
    // 更新连接统计
    // 只有收到真实反馈数据才认为已连接
    bool wasConnected = m_connectedCylinders.contains(cylinderId);
    
    // ✅ 修复：更严格的连接判断
    // 只有以下情况才认为已连接：
    // 1. 状态不是IDLE（说明设备有响应）
    // 2. 或者是IDLE但有位置数据（说明收到了真实反馈）
    bool hasValidData = false;
    
    if (state != static_cast<quint8>(CylinderStateEnum::IDLE) &&
        state != static_cast<quint8>(CylinderStateEnum::ERROR)) {
        // 非IDLE且非ERROR状态，说明设备有响应
        hasValidData = true;
    } else if (state == static_cast<quint8>(CylinderStateEnum::IDLE) && m_cylinderService) {
        // IDLE状态需要额外验证：检查位置数据
        float position = m_cylinderService->getCylinderPosition(cylinderId);
        // 只有位置不为0才认为是真实反馈（排除默认值）
        hasValidData = (qAbs(position) > 0.01);
    }
    
    bool isConnected = hasValidData;
    
    if (isConnected) {
        // 更新最后反馈时间
        updateLastFeedbackTime(cylinderId);
        
        if (!wasConnected) {
            m_connectedCylinders.insert(cylinderId);
            m_connectedCylinderCount = m_connectedCylinders.size();
            emit connectedCylinderCountChanged();
            qCDebug(cylinderTestViewModel) << "[CylinderTestViewModel] 油缸" << cylinderId
                                          << "已连接, 总数:" << m_connectedCylinderCount;
        }
    } else if (!isConnected && wasConnected) {
        m_connectedCylinders.remove(cylinderId);
        m_lastFeedbackTime.remove(cylinderId);
        m_connectedCylinderCount = m_connectedCylinders.size();
        emit connectedCylinderCountChanged();
        qCDebug(cylinderTestViewModel) << "[CylinderTestViewModel] 油缸" << cylinderId
                                      << "已断开, 总数:" << m_connectedCylinderCount;
    }
    
    updateCylinderState(cylinderId);
    
    setStatusMessage(QString("油缸%1: %2").arg(cylinderId).arg(stateToString(state)));
}

void CylinderTestViewModel::onCylinderPositionChanged(quint8 cylinderId, float position)
{
    qCDebug(cylinderTestViewModel) << "[CylinderTestViewModel] 油缸" << cylinderId 
                                  << "位置变化:" << position << "mm";
    
    updateCylinderState(cylinderId);
}

void CylinderTestViewModel::onCylinderError(quint8 cylinderId, const QString& error)
{
    qCWarning(cylinderTestViewModel) << "[CylinderTestViewModel] 油缸" << cylinderId 
                                    << "错误:" << error;
    
    updateCylinderState(cylinderId);
    
    setStatusMessage(QString("油缸%1错误: %2").arg(cylinderId).arg(error));
    emit operationResult(false, QString("油缸%1: %2").arg(cylinderId).arg(error));
}

// ========== 私有方法 ==========

void CylinderTestViewModel::updateCylinderState(int cylinderId)
{
    if (!m_cylinderService) {
        return;
    }
    
    if (cylinderId < 1 || cylinderId > 6) {
        return;
    }
    
    int index = cylinderId - 1;
    
    if (index >= m_cylinderStates.size()) {
        return;
    }
    
    QVariantMap stateMap = m_cylinderStates[index].toMap();
    
    // 检查是否已连接
    bool isConnected = m_connectedCylinders.contains(static_cast<quint8>(cylinderId));
    
    if (!isConnected) {
        // 未连接状态
        stateMap["state"] = "DISCONNECTED";
        stateMap["stateText"] = "未连接";
        stateMap["position"] = 0.0;
        stateMap["hasSensor"] = false;
        stateMap["isOperating"] = false;
        stateMap["error"] = "";
    } else {
        // 已连接，获取当前状态
        auto state = m_cylinderService->getCylinderState(static_cast<quint8>(cylinderId));
        float position = m_cylinderService->getCylinderPosition(static_cast<quint8>(cylinderId));
        bool hasSensor = m_cylinderService->hasSensor(static_cast<quint8>(cylinderId));
        
        // 更新状态数据
        stateMap["state"] = stateToString(static_cast<quint8>(state));
        stateMap["stateText"] = stateToString(static_cast<quint8>(state));
        stateMap["position"] = position;
        stateMap["hasSensor"] = hasSensor;
        
        // 判断是否正在运行
        bool isOperating = (state == CylinderStateEnum::EXTENDING ||
                           state == CylinderStateEnum::RETRACTING);
        stateMap["isOperating"] = isOperating;
    }
    
    // 更新列表
    m_cylinderStates[index] = stateMap;
    
    emit cylinderStatesChanged();
}

void CylinderTestViewModel::setStatusMessage(const QString& message)
{
    if (m_statusMessage != message) {
        m_statusMessage = message;
        emit statusMessageChanged();
    }
}

QString CylinderTestViewModel::stateToString(quint8 state) const
{
    // 首先检查油缸ID是否在连接列表中
    // 注意：这个方法可能被多个油缸调用，需要从updateCylinderState传入cylinderId
    // 暂时保持原有逻辑，在updateCylinderState中处理未连接状态
    
    switch (static_cast<CylinderStateEnum>(state)) {
        case CylinderStateEnum::IDLE:
            return "待机";
        case CylinderStateEnum::EXTENDING:
            return "正在伸出";
        case CylinderStateEnum::RETRACTING:
            return "正在缩回";
        case CylinderStateEnum::EXTENDED:
            return "已伸出到位";
        case CylinderStateEnum::RETRACTED:
            return "已缩回到位";
        case CylinderStateEnum::ERROR:
            return "错误";
        default:
            return "未知";
    }
}

void CylinderTestViewModel::initializeCylinderStates()
{
    m_cylinderStates.clear();
    
    for (int i = 1; i <= 6; ++i) {
        QVariantMap stateMap;
        stateMap["cylinderId"] = i;
        stateMap["state"] = "IDLE";
        stateMap["stateText"] = "待机";
        stateMap["position"] = 0.0;
        stateMap["hasSensor"] = (i <= 3);  // 前3个有传感器
        stateMap["isOperating"] = false;
        stateMap["error"] = "";
        
        m_cylinderStates.append(stateMap);
    }
    
    emit cylinderStatesChanged();
}

void CylinderTestViewModel::checkConnectionTimeout()
{
    qint64 currentTime = QDateTime::currentMSecsSinceEpoch();
    QList<quint8> timedOutCylinders;
    
    // 检查所有已连接油缸的超时情况
    for (quint8 cylinderId : m_connectedCylinders) {
        if (m_lastFeedbackTime.contains(cylinderId)) {
            qint64 lastTime = m_lastFeedbackTime[cylinderId];
            qint64 elapsed = currentTime - lastTime;
            
            if (elapsed > CONNECTION_TIMEOUT_MS) {
                timedOutCylinders.append(cylinderId);
                qCDebug(cylinderTestViewModel) << "[CylinderTestViewModel] 油缸" << cylinderId
                                              << "超时，已" << elapsed << "ms无反馈";
            }
        }
    }
    
    // 移除超时的油缸
    for (quint8 cylinderId : timedOutCylinders) {
        m_connectedCylinders.remove(cylinderId);
        m_lastFeedbackTime.remove(cylinderId);
        
        // 更新状态显示
        updateCylinderState(cylinderId);
    }
    
    // 更新连接计数
    if (!timedOutCylinders.isEmpty()) {
        m_connectedCylinderCount = m_connectedCylinders.size();
        emit connectedCylinderCountChanged();
        qCDebug(cylinderTestViewModel) << "[CylinderTestViewModel] 超时检测：移除"
                                      << timedOutCylinders.size() << "个油缸，剩余"
                                      << m_connectedCylinderCount << "个";
    }
}

void CylinderTestViewModel::updateLastFeedbackTime(quint8 cylinderId)
{
    m_lastFeedbackTime[cylinderId] = QDateTime::currentMSecsSinceEpoch();
}

} // namespace RCS
