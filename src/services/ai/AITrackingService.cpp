#include "AITrackingService.h"
#include "HardwareAITracker.h"
#include "../communication/CommunicationService.h"
#include "../../application/error/ErrorCode.h"

Q_LOGGING_CATEGORY(aiTrackingService, "RCS.AITrackingService")

namespace RCS {

AITrackingService::AITrackingService(QObject* parent)
    : BaseService("AITrackingService", parent)
{
    qCDebug(aiTrackingService) << "AITrackingService 构造";
}

AITrackingService::~AITrackingService()
{
    qCDebug(aiTrackingService) << "AITrackingService 析构";
}

// ========== 依赖注入 ==========

void AITrackingService::setCommunicationService(CommunicationService* service)
{
    m_communicationService = service;
    qCDebug(aiTrackingService) << "CommunicationService 已注入";
}

// ========== BaseService生命周期方法 ==========

bool AITrackingService::doInitialize()
{
    qCDebug(aiTrackingService) << "初始化 AITrackingService";
    
    // 检查依赖项
    if (!m_communicationService) {
        qCWarning(aiTrackingService) << "CommunicationService 未注入，部分功能可能不可用";
    }
    
    return true;
}

bool AITrackingService::doStart()
{
    qCDebug(aiTrackingService) << "启动 AITrackingService";
    
    // 初始化所有已注册的跟踪器
    QMutexLocker locker(&m_mutex);
    for (auto& pair : m_trackers) {
        HardwareAITracker* tracker = pair.second.get();
        if (tracker && !tracker->isInitialized()) {
            qCWarning(aiTrackingService) << "跟踪器" << pair.first << "未初始化";
        }
    }
    
    return true;
}

void AITrackingService::doStop()
{
    qCDebug(aiTrackingService) << "停止 AITrackingService";
    
    // 停止所有跟踪
    QMutexLocker locker(&m_mutex);
    for (auto& pair : m_trackers) {
        HardwareAITracker* tracker = pair.second.get();
        if (tracker && tracker->getState() == AITrackingState::Tracking) {
            tracker->stopTracking();
        }
    }
}

void AITrackingService::doShutdown()
{
    qCDebug(aiTrackingService) << "关闭 AITrackingService";
    
    // 关闭所有跟踪器
    QMutexLocker locker(&m_mutex);
    for (auto& pair : m_trackers) {
        HardwareAITracker* tracker = pair.second.get();
        if (tracker) {
            tracker->shutdown();
        }
    }
    m_trackers.clear();
}

// ========== 跟踪器管理 ==========

bool AITrackingService::registerHardwareTracker(quint8 cameraId, const AITrackingConfig& config)
{
    qCDebug(aiTrackingService) << "注册硬件AI跟踪器，相机ID:" << cameraId;
    
    // 验证配置
    if (!config.isValid()) {
        qCWarning(aiTrackingService) << "无效的AI跟踪配置";
        logWarning("无效的AI跟踪配置", QString("cameraId=%1").arg(cameraId));
        return false;
    }
    
    // 检查是否已存在
    QMutexLocker locker(&m_mutex);
    auto existingIt = m_trackers.find(cameraId);
    if (existingIt != m_trackers.end()) {
        qCWarning(aiTrackingService) << "相机" << cameraId << "已存在跟踪器，先注销";
        // 先关闭旧的跟踪器
        HardwareAITracker* oldTracker = existingIt->second.get();
        if (oldTracker) {
            oldTracker->shutdown();
        }
        m_trackers.erase(existingIt);
    }
    
    // 创建新的跟踪器
    auto tracker = std::make_unique<HardwareAITracker>(this);
    
    // 注入通信服务
    if (m_communicationService) {
        tracker->setCommunicationService(m_communicationService);
    }
    
    // 初始化跟踪器
    if (!tracker->initialize(config.aiModuleIp, config.aiModulePort)) {
        qCWarning(aiTrackingService) << "跟踪器初始化失败";
        logError("跟踪器初始化失败", QString("cameraId=%1, ip=%2, port=%3")
                 .arg(cameraId).arg(config.aiModuleIp).arg(config.aiModulePort));
        return false;
    }
    
    // 连接信号
    connectTrackerSignals(tracker.get());
    
    // 存储跟踪器
    m_trackers[cameraId] = std::move(tracker);
    
    logInfo("硬件AI跟踪器注册成功", QString("cameraId=%1, ip=%2, port=%3")
            .arg(cameraId).arg(config.aiModuleIp).arg(config.aiModulePort));
    
    return true;
}

void AITrackingService::unregisterTracker(quint8 cameraId)
{
    qCDebug(aiTrackingService) << "注销跟踪器，相机ID:" << cameraId;
    
    QMutexLocker locker(&m_mutex);
    auto it = m_trackers.find(cameraId);
    if (it == m_trackers.end()) {
        qCWarning(aiTrackingService) << "相机" << cameraId << "不存在跟踪器";
        return;
    }
    
    HardwareAITracker* tracker = it->second.get();
    if (tracker) {
        tracker->shutdown();
    }
    m_trackers.erase(it);
    
    logInfo("跟踪器已注销", QString("cameraId=%1").arg(cameraId));
}

bool AITrackingService::hasTracker(quint8 cameraId) const
{
    QMutexLocker locker(&m_mutex);
    return m_trackers.find(cameraId) != m_trackers.end();
}

// ========== 跟踪控制 ==========

bool AITrackingService::startTracking(quint8 cameraId, const QRectF& bbox, const QSize& videoSize)
{
    qCDebug(aiTrackingService) << "启动跟踪，相机ID:" << cameraId 
                               << "bbox:" << bbox << "videoSize:" << videoSize;
    
    // 验证边界框
    if (!validateBbox(bbox, videoSize)) {
        qCWarning(aiTrackingService) << "无效的边界框";
        logWarning("无效的边界框", QString("cameraId=%1, bbox=(%2,%3,%4,%5), videoSize=(%6,%7)")
                   .arg(cameraId)
                   .arg(bbox.x()).arg(bbox.y()).arg(bbox.width()).arg(bbox.height())
                   .arg(videoSize.width()).arg(videoSize.height()));
        emit trackerError(cameraId, "无效的边界框：尺寸过小或超出边界");
        return false;
    }
    
    // 获取跟踪器
    QMutexLocker locker(&m_mutex);
    auto it = m_trackers.find(cameraId);
    if (it == m_trackers.end()) {
        qCWarning(aiTrackingService) << "相机" << cameraId << "不存在跟踪器";
        logWarning("跟踪器不存在", QString("cameraId=%1").arg(cameraId));
        emit trackerError(cameraId, "AI跟踪器不存在");
        return false;
    }
    
    HardwareAITracker* tracker = it->second.get();
    if (!tracker) {
        qCWarning(aiTrackingService) << "跟踪器指针为空";
        return false;
    }
    
    // 检查跟踪器状态
    if (!tracker->isInitialized()) {
        qCWarning(aiTrackingService) << "跟踪器未初始化";
        emit trackerError(cameraId, "AI跟踪器未初始化");
        return false;
    }
    
    // 坐标转换：视频坐标 -> AI模块坐标
    QRectF aiBbox = CoordinateConverter::videoToAI(bbox, videoSize);
    qCDebug(aiTrackingService) << "坐标转换: 视频" << bbox << "-> AI" << aiBbox;
    
    // 启用跟踪坐标流
    if (!tracker->enableTrackingStream(true)) {
        qCWarning(aiTrackingService) << "启用跟踪坐标流失败";
    }
    
    // 启动跟踪
    bool result = tracker->startTracking(aiBbox);
    if (!result) {
        qCWarning(aiTrackingService) << "启动跟踪失败";
        logError("启动跟踪失败", QString("cameraId=%1").arg(cameraId));
        emit trackerError(cameraId, "启动AI跟踪失败");
    } else {
        logInfo("启动跟踪成功", QString("cameraId=%1, aiBbox=(%2,%3,%4,%5)")
                .arg(cameraId)
                .arg(aiBbox.x()).arg(aiBbox.y()).arg(aiBbox.width()).arg(aiBbox.height()));
    }
    
    return result;
}

bool AITrackingService::stopTracking(quint8 cameraId)
{
    qCDebug(aiTrackingService) << "停止跟踪，相机ID:" << cameraId;
    
    QMutexLocker locker(&m_mutex);
    auto it = m_trackers.find(cameraId);
    if (it == m_trackers.end()) {
        qCWarning(aiTrackingService) << "相机" << cameraId << "不存在跟踪器";
        return false;
    }
    
    HardwareAITracker* tracker = it->second.get();
    if (!tracker) {
        return false;
    }
    
    // 停止跟踪
    bool result = tracker->stopTracking();
    
    // 禁用跟踪坐标流
    tracker->enableTrackingStream(false);
    
    if (result) {
        logInfo("停止跟踪成功", QString("cameraId=%1").arg(cameraId));
    } else {
        logWarning("停止跟踪失败", QString("cameraId=%1").arg(cameraId));
    }
    
    return result;
}

// ========== 状态查询 ==========

AITrackingState AITrackingService::getTrackingState(quint8 cameraId) const
{
    QMutexLocker locker(&m_mutex);
    auto it = m_trackers.find(cameraId);
    if (it == m_trackers.end()) {
        return AITrackingState::Idle;
    }
    
    HardwareAITracker* tracker = it->second.get();
    if (!tracker) {
        return AITrackingState::Idle;
    }
    
    return tracker->getState();
}

AITrackingTargetInfo AITrackingService::getCurrentTarget(quint8 cameraId) const
{
    QMutexLocker locker(&m_mutex);
    auto it = m_trackers.find(cameraId);
    if (it == m_trackers.end()) {
        return AITrackingTargetInfo();
    }
    
    HardwareAITracker* tracker = it->second.get();
    if (!tracker) {
        return AITrackingTargetInfo();
    }
    
    return tracker->getCurrentTarget();
}

// ========== 私有槽函数 ==========

void AITrackingService::onTrackerTargetUpdated(const RCS::AITrackingTargetInfo& target)
{
    HardwareAITracker* tracker = qobject_cast<HardwareAITracker*>(sender());
    if (!tracker) {
        return;
    }
    
    quint8 cameraId = findCameraIdByTracker(tracker);
    if (cameraId == 255) {
        qCWarning(aiTrackingService) << "未找到跟踪器对应的相机ID";
        return;
    }
    
    qCDebug(aiTrackingService) << "跟踪目标更新，相机ID:" << cameraId
                               << "位置:(" << target.pos_x << "," << target.pos_y << ")"
                               << "尺寸:(" << target.pos_width << "x" << target.pos_height << ")";
    
    emit trackingTargetUpdated(cameraId, target);
}

void AITrackingService::onTrackerStateChanged(RCS::AITrackingState state)
{
    HardwareAITracker* tracker = qobject_cast<HardwareAITracker*>(sender());
    if (!tracker) {
        return;
    }
    
    quint8 cameraId = findCameraIdByTracker(tracker);
    if (cameraId == 255) {
        qCWarning(aiTrackingService) << "未找到跟踪器对应的相机ID";
        return;
    }
    
    qCDebug(aiTrackingService) << "跟踪状态变化，相机ID:" << cameraId 
                               << "状态:" << static_cast<int>(state);
    
    emit trackingStateChanged(cameraId, state);
}

void AITrackingService::onTrackerLost()
{
    HardwareAITracker* tracker = qobject_cast<HardwareAITracker*>(sender());
    if (!tracker) {
        return;
    }
    
    quint8 cameraId = findCameraIdByTracker(tracker);
    if (cameraId == 255) {
        qCWarning(aiTrackingService) << "未找到跟踪器对应的相机ID";
        return;
    }
    
    qCDebug(aiTrackingService) << "跟踪丢失，相机ID:" << cameraId;
    logWarning("跟踪目标丢失", QString("cameraId=%1").arg(cameraId));
    
    emit trackingLost(cameraId);
}

void AITrackingService::onTrackerError(const QString& error)
{
    HardwareAITracker* tracker = qobject_cast<HardwareAITracker*>(sender());
    if (!tracker) {
        return;
    }
    
    quint8 cameraId = findCameraIdByTracker(tracker);
    if (cameraId == 255) {
        qCWarning(aiTrackingService) << "未找到跟踪器对应的相机ID";
        return;
    }
    
    qCWarning(aiTrackingService) << "跟踪器错误，相机ID:" << cameraId << "错误:" << error;
    logError("跟踪器错误", QString("cameraId=%1, error=%2").arg(cameraId).arg(error));
    
    emit trackerError(cameraId, error);
}

// ========== 辅助方法 ==========

bool AITrackingService::validateBbox(const QRectF& bbox, const QSize& videoSize) const
{
    // 检查视频尺寸有效性
    if (videoSize.width() <= 0 || videoSize.height() <= 0) {
        qCDebug(aiTrackingService) << "无效的视频尺寸";
        return false;
    }
    
    // 检查边界框尺寸是否过小
    if (bbox.width() < MIN_BBOX_SIZE || bbox.height() < MIN_BBOX_SIZE) {
        qCDebug(aiTrackingService) << "边界框尺寸过小:" << bbox.width() << "x" << bbox.height()
                                   << "最小要求:" << MIN_BBOX_SIZE;
        return false;
    }
    
    // 检查边界框是否超出视频边界
    if (bbox.left() < 0 || bbox.top() < 0 ||
        bbox.right() > videoSize.width() || bbox.bottom() > videoSize.height()) {
        qCDebug(aiTrackingService) << "边界框超出视频边界";
        return false;
    }
    
    return true;
}

quint8 AITrackingService::findCameraIdByTracker(HardwareAITracker* tracker) const
{
    QMutexLocker locker(&m_mutex);
    for (const auto& pair : m_trackers) {
        if (pair.second.get() == tracker) {
            return pair.first;
        }
    }
    return 255; // 未找到
}

void AITrackingService::connectTrackerSignals(HardwareAITracker* tracker)
{
    if (!tracker) {
        return;
    }
    
    connect(tracker, &HardwareAITracker::trackingTargetUpdated,
            this, &AITrackingService::onTrackerTargetUpdated);
    connect(tracker, &HardwareAITracker::trackingStateChanged,
            this, &AITrackingService::onTrackerStateChanged);
    connect(tracker, &HardwareAITracker::trackingLost,
            this, &AITrackingService::onTrackerLost);
    connect(tracker, &HardwareAITracker::errorOccurred,
            this, &AITrackingService::onTrackerError);
}

} // namespace RCS
