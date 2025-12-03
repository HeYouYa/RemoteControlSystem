#include "CylinderTestViewModel.h"
#include "../../services/device/CylinderService.h"
#include "../../common/types/CoreTypes.h"
#include <QDebug>
#include <QLoggingCategory>

Q_LOGGING_CATEGORY(cylinderTestViewModel, "RCS.CylinderTestViewModel")

namespace RCS {

CylinderTestViewModel::CylinderTestViewModel(QObject* parent)
    : QObject(parent)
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

void CylinderTestViewModel::setCylinderService(CylinderService* cylinderService)
{
    m_cylinderService = cylinderService;
    qCDebug(cylinderTestViewModel) << "[CylinderTestViewModel] CylinderService已注入";
}

void CylinderTestViewModel::subscribeToEvents()
{
    if (!m_cylinderService) {
        qCWarning(cylinderTestViewModel) << "[CylinderTestViewModel] CylinderService未设置";
        return;
    }
    
    // 连接油缸状态变化信号
    connect(m_cylinderService, &CylinderService::cylinderStateChanged,
            this, [this](quint8 cylinderId, quint8 state) {
                QVariantMap data;
                data["cylinderId"] = cylinderId;
                data["state"] = state;
                handleCylinderStateChanged(data);
            });
    
    // 连接油缸错误信号
    connect(m_cylinderService, &CylinderService::cylinderError,
            this, [this](quint8 cylinderId, const QString& error) {
                QVariantMap data;
                data["cylinderId"] = cylinderId;
                data["error"] = error;
                handleCylinderError(data);
            });
    
    qCDebug(cylinderTestViewModel) << "[CylinderTestViewModel] 已连接CylinderService信号";
    setStatusMessage("已连接");
}

// ========== 油缸控制 ==========

void CylinderTestViewModel::extendCylinder(int cylinderId)
{
    if (!m_cylinderService) {
        qCWarning(cylinderTestViewModel) << "[CylinderTestViewModel] CylinderService未设置";
        emit operationResult(false, "CylinderService未设置");
        return;
    }
    
    if (cylinderId < 1 || cylinderId > 6) {
        qCWarning(cylinderTestViewModel) << "[CylinderTestViewModel] 无效的油缸ID:" << cylinderId;
        emit operationResult(false, QString("无效的油缸ID: %1").arg(cylinderId));
        return;
    }
    
    qCDebug(cylinderTestViewModel) << "[CylinderTestViewModel] 伸出油缸" << cylinderId;
    
    bool success = m_cylinderService->extendCylinder(static_cast<quint8>(cylinderId));
    if (success) {
        setStatusMessage(QString("油缸%1正在伸出...").arg(cylinderId));
        emit operationResult(true, QString("油缸%1伸出命令已发送").arg(cylinderId));
    } else {
        setStatusMessage(QString("油缸%1伸出失败").arg(cylinderId));
        emit operationResult(false, QString("油缸%1伸出失败").arg(cylinderId));
    }
}

void CylinderTestViewModel::retractCylinder(int cylinderId)
{
    if (!m_cylinderService) {
        qCWarning(cylinderTestViewModel) << "[CylinderTestViewModel] CylinderService未设置";
        emit operationResult(false, "CylinderService未设置");
        return;
    }
    
    if (cylinderId < 1 || cylinderId > 6) {
        qCWarning(cylinderTestViewModel) << "[CylinderTestViewModel] 无效的油缸ID:" << cylinderId;
        emit operationResult(false, QString("无效的油缸ID: %1").arg(cylinderId));
        return;
    }
    
    qCDebug(cylinderTestViewModel) << "[CylinderTestViewModel] 缩回油缸" << cylinderId;
    
    bool success = m_cylinderService->retractCylinder(static_cast<quint8>(cylinderId));
    if (success) {
        setStatusMessage(QString("油缸%1正在缩回...").arg(cylinderId));
        emit operationResult(true, QString("油缸%1缩回命令已发送").arg(cylinderId));
    } else {
        setStatusMessage(QString("油缸%1缩回失败").arg(cylinderId));
        emit operationResult(false, QString("油缸%1缩回失败").arg(cylinderId));
    }
}

void CylinderTestViewModel::stopCylinder(int cylinderId)
{
    if (!m_cylinderService) {
        qCWarning(cylinderTestViewModel) << "[CylinderTestViewModel] CylinderService未设置";
        emit operationResult(false, "CylinderService未设置");
        return;
    }
    
    if (cylinderId < 1 || cylinderId > 6) {
        qCWarning(cylinderTestViewModel) << "[CylinderTestViewModel] 无效的油缸ID:" << cylinderId;
        emit operationResult(false, QString("无效的油缸ID: %1").arg(cylinderId));
        return;
    }
    
    qCDebug(cylinderTestViewModel) << "[CylinderTestViewModel] 停止油缸" << cylinderId;
    
    bool success = m_cylinderService->stopCylinder(static_cast<quint8>(cylinderId));
    if (success) {
        setStatusMessage(QString("油缸%1已停止").arg(cylinderId));
        emit operationResult(true, QString("油缸%1停止命令已发送").arg(cylinderId));
    } else {
        setStatusMessage(QString("油缸%1停止失败").arg(cylinderId));
        emit operationResult(false, QString("油缸%1停止失败").arg(cylinderId));
    }
}

void CylinderTestViewModel::stopAllCylinders()
{
    if (!m_cylinderService) {
        qCWarning(cylinderTestViewModel) << "[CylinderTestViewModel] CylinderService未设置";
        emit operationResult(false, "CylinderService未设置");
        return;
    }
    
    qCDebug(cylinderTestViewModel) << "[CylinderTestViewModel] 停止所有油缸";
    
    bool allSuccess = true;
    for (int i = 1; i <= 6; ++i) {
        if (!m_cylinderService->stopCylinder(static_cast<quint8>(i))) {
            allSuccess = false;
        }
    }
    
    if (allSuccess) {
        setStatusMessage("所有油缸已停止");
        emit operationResult(true, "所有油缸已停止");
    } else {
        setStatusMessage("部分油缸停止失败");
        emit operationResult(false, "部分油缸停止失败");
    }
}

// ========== 状态查询 ==========

QString CylinderTestViewModel::getCylinderStateText(int cylinderId) const
{
    if (cylinderId < 1 || cylinderId > 6) {
        return "无效ID";
    }
    
    // 检查是否已连接
    if (!m_connectedCylinders.contains(static_cast<quint8>(cylinderId))) {
        return "未连接";
    }
    
    // 从缓存中获取状态
    quint8 state = m_cylinderStateCache.value(static_cast<quint8>(cylinderId), 0);
    return stateToString(state);
}

float CylinderTestViewModel::getCylinderPosition(int cylinderId) const
{
    if (cylinderId < 1 || cylinderId > 6) {
        return 0.0f;
    }
    
    // 从缓存中获取位置
    return m_cylinderPositionCache.value(static_cast<quint8>(cylinderId), 0.0f);
}

bool CylinderTestViewModel::hasSensor(int cylinderId) const
{
    if (cylinderId < 1 || cylinderId > 6) {
        return false;
    }
    
    // 根据位置数据判断是否有传感器
    float position = getCylinderPosition(cylinderId);
    return qAbs(position) > 0.01;
}

void CylinderTestViewModel::refreshAllStates()
{
    qCDebug(cylinderTestViewModel) << "[CylinderTestViewModel] 刷新所有油缸状态";
    
    for (int i = 1; i <= 6; ++i) {
        if (m_connectedCylinders.contains(static_cast<quint8>(i))) {
            quint8 state = m_cylinderStateCache.value(static_cast<quint8>(i), 0);
            updateCylinderState(i, state);
        }
    }
}

// ========== 事件处理 ==========

void CylinderTestViewModel::handleCylinderStateChanged(const QVariantMap& data)
{
    quint8 cylinderId = data.value("cylinderId").toUInt();
    quint8 state = data.value("state").toUInt();
    
    qCDebug(cylinderTestViewModel) << "[CylinderTestViewModel] 油缸" << cylinderId
                                  << "状态变化:" << stateToString(state);
    
    // 更新状态缓存
    m_cylinderStateCache[cylinderId] = state;
    
    // 标记为已连接
    if (!m_connectedCylinders.contains(cylinderId)) {
        m_connectedCylinders.insert(cylinderId);
        m_connectedCylinderCount = m_connectedCylinders.size();
        emit connectedCylinderCountChanged();
        
        m_isConnected = true;
        emit isConnectedChanged();
    }
    
    // 更新最后反馈时间
    updateLastFeedbackTime(cylinderId);
    
    // 更新UI显示
    updateCylinderState(cylinderId, state);
    
    setStatusMessage(QString("油缸%1: %2").arg(cylinderId).arg(stateToString(state)));
}

void CylinderTestViewModel::handleCylinderError(const QVariantMap& data)
{
    quint8 cylinderId = data.value("cylinderId").toUInt();
    QString error = data.value("error").toString();
    
    qCWarning(cylinderTestViewModel) << "[CylinderTestViewModel] 油缸" << cylinderId
                                    << "错误:" << error;
    
    setStatusMessage(QString("油缸%1错误: %2").arg(cylinderId).arg(error));
    emit operationResult(false, QString("油缸%1: %2").arg(cylinderId).arg(error));
}

// ========== 私有方法 ==========

void CylinderTestViewModel::updateCylinderState(int cylinderId, quint8 state)
{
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
    
    stateMap["isConnected"] = isConnected;
    
    if (!isConnected) {
        // 未连接状态
        stateMap["stateText"] = "未连接";
        stateMap["position"] = 0.0;
        stateMap["hasSensor"] = false;
        stateMap["isOperating"] = false;
        stateMap["error"] = "";
    } else {
        // 已连接，从缓存获取状态
        float position = m_cylinderPositionCache.value(static_cast<quint8>(cylinderId), 0.0f);
        bool hasPositionData = (qAbs(position) > 0.01);
        
        // 更新状态数据
        stateMap["stateText"] = stateToString(state);
        stateMap["position"] = position;
        stateMap["hasSensor"] = hasPositionData;
        
        // 判断是否正在运行
        bool isOperating = (state == static_cast<quint8>(CylinderStateEnum::EXTENDING) ||
                           state == static_cast<quint8>(CylinderStateEnum::RETRACTING));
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
        case CylinderStateEnum::EXTENDED:
        case CylinderStateEnum::RETRACTED:
            // 简化状态：待机、已伸出、已缩回都显示为"待机"
            return "待机";
        case CylinderStateEnum::EXTENDING:
            return "正在伸出";
        case CylinderStateEnum::RETRACTING:
            return "正在缩回";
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
        stateMap["stateText"] = "待机";
        stateMap["isConnected"] = false;
        stateMap["position"] = 0.0;
        stateMap["hasSensor"] = false;  // 初始化为false，根据实际反馈数据动态判断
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
        m_cylinderStateCache.remove(cylinderId);
        m_cylinderPositionCache.remove(cylinderId);
        
        // 更新状态显示
        updateCylinderState(cylinderId, 0);
    }
    
    // 更新连接计数
    if (!timedOutCylinders.isEmpty()) {
        m_connectedCylinderCount = m_connectedCylinders.size();
        emit connectedCylinderCountChanged();
        
        if (m_connectedCylinderCount == 0) {
            m_isConnected = false;
            emit isConnectedChanged();
        }
        
        qCDebug(cylinderTestViewModel) << "[CylinderTestViewModel] 超时检测：移除"
                                      << timedOutCylinders.size() << "个油缸，剩余"
                                      << m_connectedCylinderCount << "个";
    }
}

void CylinderTestViewModel::updateLastFeedbackTime(quint8 cylinderId)
{
    m_lastFeedbackTime[cylinderId] = QDateTime::currentMSecsSinceEpoch();
}

QVariantList CylinderTestViewModel::getCylinderViewModels() const
{
    return m_cylinderStates;
}

} // namespace RCS
