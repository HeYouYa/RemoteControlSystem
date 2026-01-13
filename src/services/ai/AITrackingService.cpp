#include "AITrackingService.h"
#include "HardwareAITracker.h"
#include "SoftwareAITracker.h"
#include "../communication/CommunicationService.h"
#include "../device/CameraService.h"  // 仅用于软件跟踪器的云台状态反馈
#include "../../application/error/ErrorCode.h"
#include "../../common/types/CoreTypes.h"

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

void AITrackingService::setCameraServiceForSoftwareTracker(CameraService* service)
{
    m_cameraServiceForSoftware = service;
    qCDebug(aiTrackingService) << "CameraService 已注入（仅用于软件跟踪器云台状态反馈）";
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
    
    QMutexLocker locker(&m_mutex);
    
    // 关闭所有硬件跟踪器
    for (auto& pair : m_trackers) {
        HardwareAITracker* tracker = pair.second.get();
        if (tracker) {
            tracker->shutdown();
        }
    }
    m_trackers.clear();
    
    // 关闭所有软件跟踪器和线程
    // Requirements: 2.4 - 线程销毁逻辑
    for (auto& pair : m_softwareTrackers) {
        quint8 cameraId = pair.first;
        SoftwareAITracker* tracker = pair.second.get();
        if (tracker) {
            tracker->shutdown();
        }
        // 销毁对应的线程
        destroyTrackerThread(cameraId);
    }
    m_softwareTrackers.clear();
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

// ========== 软件跟踪器注册 ==========
// Requirements: 5.1 - 在AITrackingService中添加registerSoftwareTracker()方法

bool AITrackingService::registerSoftwareTracker(quint8 cameraId, const SoftwareTrackingConfig& config)
{
    qCDebug(aiTrackingService) << "注册软件AI跟踪器，相机ID:" << cameraId;
    
    // 验证配置
    if (!config.isValid()) {
        qCWarning(aiTrackingService) << "无效的软件跟踪配置";
        logWarning("无效的软件跟踪配置", QString("cameraId=%1").arg(cameraId));
        return false;
    }
    
    QMutexLocker locker(&m_mutex);
    
    // 检查是否已存在软件跟踪器
    auto existingIt = m_softwareTrackers.find(cameraId);
    if (existingIt != m_softwareTrackers.end()) {
        qCWarning(aiTrackingService) << "相机" << cameraId << "已存在软件跟踪器，先注销";
        SoftwareAITracker* oldTracker = existingIt->second.get();
        if (oldTracker) {
            oldTracker->shutdown();
        }
        destroyTrackerThread(cameraId);
        m_softwareTrackers.erase(existingIt);
    }
    
    // 创建跟踪器线程
    // Requirements: 2.4 - 在AITrackingService中添加m_trackerThread成员
    QThread* trackerThread = createTrackerThread(cameraId);
    if (!trackerThread) {
        qCWarning(aiTrackingService) << "创建跟踪器线程失败";
        logError("创建跟踪器线程失败", QString("cameraId=%1").arg(cameraId));
        return false;
    }
    
    // 创建新的软件跟踪器（不设置parent，因为要移到其他线程）
    auto tracker = std::make_unique<SoftwareAITracker>(nullptr);
    
    // 配置跟踪器类型
    if (config.trackerType.toLower() == "kcf") {
        tracker->setTrackerType(SoftwareAITracker::TrackerType::KCF);
    } else {
        tracker->setTrackerType(SoftwareAITracker::TrackerType::CSRT);
    }
    
    // 配置控制参数
    tracker->setDeadZonePixels(config.deadZonePixels);
    tracker->setSlewRateLimit(config.slewRateDegPerFrame);
    tracker->setSmoothingFactor(config.smoothingAlpha);
    tracker->setProportionalGain(config.kpYaw, config.kpPitch);
    tracker->setAngleLimits(config.minYaw, config.maxYaw, config.minPitch, config.maxPitch);
    tracker->setSoftMargin(config.softMarginDeg);
    tracker->setAckTimeoutMs(config.ackTimeoutMs);
    tracker->setAckFailFallbackCount(config.ackFailFallbackCount);
    tracker->setCameraId(cameraId);
    
    // 注入相机服务（用于获取云台姿态反馈）
    if (m_cameraServiceForSoftware) {
        tracker->setCameraService(m_cameraServiceForSoftware);
    }
    
    // 初始化跟踪器
    if (!tracker->initialize()) {
        qCWarning(aiTrackingService) << "软件跟踪器初始化失败";
        logError("软件跟踪器初始化失败", QString("cameraId=%1").arg(cameraId));
        destroyTrackerThread(cameraId);
        return false;
    }
    
    // 连接信号（使用Qt::QueuedConnection进行跨线程通信）
    // Requirements: 5.3, 5.4 - 转发trackingTargetUpdated和trackingLost信号
    connectSoftwareTrackerSignals(tracker.get());
    
    // 将跟踪器移到独立线程
    // Requirements: 2.4 - 将SoftwareAITracker移到独立线程 (moveToThread)
    tracker->moveToThread(trackerThread);
    
    // 存储跟踪器
    // Requirements: 5.1 - 将跟踪器存储在tracker map中
    m_softwareTrackers[cameraId] = std::move(tracker);
    
    logInfo("软件AI跟踪器注册成功", QString("cameraId=%1, trackerType=%2")
            .arg(cameraId).arg(config.trackerType));
    
    return true;
}

void AITrackingService::unregisterTracker(quint8 cameraId)
{
    qCDebug(aiTrackingService) << "注销跟踪器，相机ID:" << cameraId;
    
    QMutexLocker locker(&m_mutex);
    
    // 先检查硬件跟踪器
    auto it = m_trackers.find(cameraId);
    if (it != m_trackers.end()) {
        HardwareAITracker* tracker = it->second.get();
        if (tracker) {
            tracker->shutdown();
        }
        m_trackers.erase(it);
        logInfo("硬件跟踪器已注销", QString("cameraId=%1").arg(cameraId));
        return;
    }
    
    // 再检查软件跟踪器
    auto softIt = m_softwareTrackers.find(cameraId);
    if (softIt != m_softwareTrackers.end()) {
        SoftwareAITracker* tracker = softIt->second.get();
        if (tracker) {
            tracker->shutdown();
        }
        destroyTrackerThread(cameraId);
        m_softwareTrackers.erase(softIt);
        logInfo("软件跟踪器已注销", QString("cameraId=%1").arg(cameraId));
        return;
    }
    
    qCWarning(aiTrackingService) << "相机" << cameraId << "不存在跟踪器";
}

bool AITrackingService::hasTracker(quint8 cameraId) const
{
    QMutexLocker locker(&m_mutex);
    return m_trackers.find(cameraId) != m_trackers.end() ||
           m_softwareTrackers.find(cameraId) != m_softwareTrackers.end();
}

bool AITrackingService::isSoftwareTracker(quint8 cameraId) const
{
    QMutexLocker locker(&m_mutex);
    return m_softwareTrackers.find(cameraId) != m_softwareTrackers.end();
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
    
    QMutexLocker locker(&m_mutex);
    
    // 将startTracking调用路由到SoftwareAITracker
    // 先检查软件跟踪器
    auto softIt = m_softwareTrackers.find(cameraId);
    if (softIt != m_softwareTrackers.end()) {
        SoftwareAITracker* tracker = softIt->second.get();
        if (!tracker) {
            qCWarning(aiTrackingService) << "软件跟踪器指针为空";
            return false;
        }
        
        // 设置视频尺寸
        tracker->setVideoSize(videoSize);
        
        // 启动跟踪（软件跟踪器直接使用视频坐标）
        bool result = tracker->startTracking(bbox);
        if (!result) {
            qCWarning(aiTrackingService) << "启动软件跟踪失败";
            logError("启动软件跟踪失败", QString("cameraId=%1").arg(cameraId));
            emit trackerError(cameraId, "启动软件跟踪失败");
        } else {
            logInfo("启动软件跟踪成功", QString("cameraId=%1, bbox=(%2,%3,%4,%5)")
                    .arg(cameraId)
                    .arg(bbox.x()).arg(bbox.y()).arg(bbox.width()).arg(bbox.height()));
        }
        return result;
    }
    
    // 获取硬件跟踪器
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
    
    // ⭐ 目标自动居中功能
    // 发射居中请求信号，由 CameraService 处理
    // 注意：居中逻辑现在由调用方（CameraTrackingController）在调用前处理
    // 这里直接使用传入的 bbox 进行跟踪
    qCInfo(aiTrackingService) << "📍 启动硬件跟踪（居中由 CameraTrackingController 处理）";
    
    // 坐标转换：视频坐标 -> AI模块坐标
    QRectF aiBbox = CoordinateConverter::videoToAI(bbox, videoSize);
    qCDebug(aiTrackingService) << "坐标转换: 视频" << bbox << "-> AI" << aiBbox;
    
    // 启动跟踪
    qCInfo(aiTrackingService) << "📍 发送跟踪指令到AI模块...";
    bool result = tracker->startTracking(aiBbox);
    if (!result) {
        qCWarning(aiTrackingService) << "启动跟踪失败";
        logError("启动跟踪失败", QString("cameraId=%1").arg(cameraId));
        emit trackerError(cameraId, "启动AI跟踪失败");
        return false;
    }
    
    // 启动跟踪成功后，启用跟踪坐标流
    qCInfo(aiTrackingService) << "📍 启用跟踪坐标流...";
    bool streamResult = tracker->enableTrackingStream(true);
    if (!streamResult) {
        qCWarning(aiTrackingService) << "⚠️ 启用跟踪坐标流失败！";
    } else {
        qCInfo(aiTrackingService) << "✅ 跟踪坐标流已启用";
    }
    
    logInfo("启动跟踪成功", QString("cameraId=%1, aiBbox=(%2,%3,%4,%5)")
            .arg(cameraId)
            .arg(aiBbox.x()).arg(aiBbox.y()).arg(aiBbox.width()).arg(aiBbox.height()));
    
    return result;
}

bool AITrackingService::startTrackingWithFrame(quint8 cameraId, const QRectF& bbox, 
                                                const QSize& videoSize, const QImage& initFrame)
{
    qCDebug(aiTrackingService) << "启动跟踪（带初始帧），相机ID:" << cameraId 
                               << "bbox:" << bbox << "videoSize:" << videoSize
                               << "frameSize:" << initFrame.size();
    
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
    
    QMutexLocker locker(&m_mutex);
    
    // 只有软件跟踪器支持带帧初始化
    auto softIt = m_softwareTrackers.find(cameraId);
    if (softIt != m_softwareTrackers.end()) {
        SoftwareAITracker* tracker = softIt->second.get();
        if (!tracker) {
            qCWarning(aiTrackingService) << "软件跟踪器指针为空";
            return false;
        }
        
        // 设置视频尺寸
        tracker->setVideoSize(videoSize);
        
        // 使用带帧的启动方法
        bool result = tracker->startTrackingWithFrame(bbox, initFrame);
        if (!result) {
            qCWarning(aiTrackingService) << "启动软件跟踪失败（带初始帧）";
            logError("启动软件跟踪失败", QString("cameraId=%1").arg(cameraId));
            emit trackerError(cameraId, "启动软件跟踪失败");
        } else {
            logInfo("启动软件跟踪成功（带初始帧）", QString("cameraId=%1, bbox=(%2,%3,%4,%5)")
                    .arg(cameraId)
                    .arg(bbox.x()).arg(bbox.y()).arg(bbox.width()).arg(bbox.height()));
        }
        return result;
    }
    
    // 硬件跟踪器不需要初始帧，回退到普通方法
    locker.unlock();
    return startTracking(cameraId, bbox, videoSize);
}

bool AITrackingService::stopTracking(quint8 cameraId)
{
    qCDebug(aiTrackingService) << "停止跟踪，相机ID:" << cameraId;
    
    QMutexLocker locker(&m_mutex);
    
    // 先检查软件跟踪器
    auto softIt = m_softwareTrackers.find(cameraId);
    if (softIt != m_softwareTrackers.end()) {
        SoftwareAITracker* tracker = softIt->second.get();
        if (!tracker) {
            return false;
        }
        
        bool result = tracker->stopTracking();
        if (result) {
            // Requirements: 4.2 - 将相机控制模式切换回Manual
            // 通过信号通知 CameraService 停止云台
            emit gimbalStopRequested(cameraId);
            
            logInfo("停止软件跟踪成功", QString("cameraId=%1").arg(cameraId));
        } else {
            logWarning("停止软件跟踪失败", QString("cameraId=%1").arg(cameraId));
        }
        return result;
    }
    
    // 检查硬件跟踪器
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
    
    // Requirements: 4.2 - 将相机控制模式切换回Manual
    // 通过信号通知 CameraService 停止云台
    if (result) {
        emit gimbalStopRequested(cameraId);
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
    
    // 先检查软件跟踪器
    auto softIt = m_softwareTrackers.find(cameraId);
    if (softIt != m_softwareTrackers.end()) {
        SoftwareAITracker* tracker = softIt->second.get();
        if (tracker) {
            return tracker->getState();
        }
    }
    
    // 检查硬件跟踪器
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
    
    // 先检查软件跟踪器
    auto softIt = m_softwareTrackers.find(cameraId);
    if (softIt != m_softwareTrackers.end()) {
        SoftwareAITracker* tracker = softIt->second.get();
        if (tracker) {
            // 从软件跟踪器获取当前目标信息
            QRectF bbox = tracker->currentTrackingBox();
            AITrackingTargetInfo target;
            target.pos_x = static_cast<quint16>(bbox.center().x());
            target.pos_y = static_cast<quint16>(bbox.center().y());
            target.pos_width = static_cast<quint16>(bbox.width());
            target.pos_height = static_cast<quint16>(bbox.height());
            target.targetType = AITargetType::Arbitrary;
            target.trackStatus = tracker->isTracking() ? 
                AITrackStatusCode::NormalArbitrary : AITrackStatusCode::Lost;
            return target;
        }
    }
    
    // 检查硬件跟踪器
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
    // 使用Qt::QueuedConnection进行跨线程信号连接
    connect(tracker, &HardwareAITracker::trackingTargetUpdated,
            this, &AITrackingService::onTrackerTargetUpdated,
            Qt::QueuedConnection);
    connect(tracker, &HardwareAITracker::trackingStateChanged,
            this, &AITrackingService::onTrackerStateChanged,
            Qt::QueuedConnection);
    connect(tracker, &HardwareAITracker::trackingLost,
            this, &AITrackingService::onTrackerLost,
            Qt::QueuedConnection);
    connect(tracker, &HardwareAITracker::errorOccurred,
            this, &AITrackingService::onTrackerError,
            Qt::QueuedConnection);
}

// ========== 软件跟踪器信号连接 ==========
// Requirements: 5.3, 5.4 - 转发trackingTargetUpdated和trackingLost信号

void AITrackingService::connectSoftwareTrackerSignals(SoftwareAITracker* tracker)
{
    if (!tracker) {
        return;
    }
    
    // 使用Qt::QueuedConnection进行跨线程信号连接
    // Requirements: 2.4 - 使用Qt::QueuedConnection连接跨线程信号
    connect(tracker, &SoftwareAITracker::trackingTargetUpdated,
            this, &AITrackingService::onSoftwareTrackerTargetUpdated,
            Qt::QueuedConnection);
    connect(tracker, &SoftwareAITracker::trackingStateChanged,
            this, &AITrackingService::onSoftwareTrackerStateChanged,
            Qt::QueuedConnection);
    connect(tracker, &SoftwareAITracker::trackingLost,
            this, &AITrackingService::onSoftwareTrackerLost,
            Qt::QueuedConnection);
    connect(tracker, &SoftwareAITracker::errorOccurred,
            this, &AITrackingService::onSoftwareTrackerError,
            Qt::QueuedConnection);
    
    // 软件跟踪器的云台控制请求通过 AITrackingService 中继为信号
    // 速度控制通过 onRequestSetGimbalSpeed 转发
    connect(tracker, &SoftwareAITracker::requestSetGimbalSpeed,
            this, &AITrackingService::onRequestSetGimbalSpeed,
            Qt::QueuedConnection);
    
    // 角度控制（AnglePreferred 模式）通过 onRequestSetGimbalAttitude 转发
    connect(tracker, &SoftwareAITracker::requestSetGimbalAttitude,
            this, &AITrackingService::onRequestSetGimbalAttitude,
            Qt::QueuedConnection);
}

// ========== 软件跟踪器信号处理槽 ==========

void AITrackingService::onSoftwareTrackerTargetUpdated(const RCS::AITrackingTargetInfo& target)
{
    SoftwareAITracker* tracker = qobject_cast<SoftwareAITracker*>(sender());
    if (!tracker) {
        return;
    }
    
    quint8 cameraId = findCameraIdBySoftwareTracker(tracker);
    if (cameraId == 255) {
        qCWarning(aiTrackingService) << "未找到软件跟踪器对应的相机ID";
        return;
    }
    
    qCDebug(aiTrackingService) << "软件跟踪目标更新，相机ID:" << cameraId
                               << "位置:(" << target.pos_x << "," << target.pos_y << ")"
                               << "尺寸:(" << target.pos_width << "x" << target.pos_height << ")";
    
    // Requirements: 5.3 - 转发trackingTargetUpdated信号
    emit trackingTargetUpdated(cameraId, target);
}

void AITrackingService::onSoftwareTrackerStateChanged(RCS::AITrackingState state)
{
    SoftwareAITracker* tracker = qobject_cast<SoftwareAITracker*>(sender());
    if (!tracker) {
        return;
    }
    
    quint8 cameraId = findCameraIdBySoftwareTracker(tracker);
    if (cameraId == 255) {
        qCWarning(aiTrackingService) << "未找到软件跟踪器对应的相机ID";
        return;
    }
    
    qCDebug(aiTrackingService) << "软件跟踪状态变化，相机ID:" << cameraId 
                               << "状态:" << static_cast<int>(state);
    
    emit trackingStateChanged(cameraId, state);
}

void AITrackingService::onSoftwareTrackerLost()
{
    SoftwareAITracker* tracker = qobject_cast<SoftwareAITracker*>(sender());
    if (!tracker) {
        return;
    }
    
    quint8 cameraId = findCameraIdBySoftwareTracker(tracker);
    if (cameraId == 255) {
        qCWarning(aiTrackingService) << "未找到软件跟踪器对应的相机ID";
        return;
    }
    
    qCDebug(aiTrackingService) << "软件跟踪丢失，相机ID:" << cameraId;
    logWarning("软件跟踪目标丢失", QString("cameraId=%1").arg(cameraId));
    
    // Requirements: 5.4 - 转发trackingLost信号
    emit trackingLost(cameraId);
}

void AITrackingService::onSoftwareTrackerError(const QString& error)
{
    SoftwareAITracker* tracker = qobject_cast<SoftwareAITracker*>(sender());
    if (!tracker) {
        return;
    }
    
    quint8 cameraId = findCameraIdBySoftwareTracker(tracker);
    if (cameraId == 255) {
        qCWarning(aiTrackingService) << "未找到软件跟踪器对应的相机ID";
        return;
    }
    
    qCWarning(aiTrackingService) << "软件跟踪器错误，相机ID:" << cameraId << "错误:" << error;
    logError("软件跟踪器错误", QString("cameraId=%1, error=%2").arg(cameraId).arg(error));
    
    emit trackerError(cameraId, error);
}

void AITrackingService::onRequestSetGimbalSpeed(quint8 cameraId, float panSpeed, float tiltSpeed)
{
    qCDebug(aiTrackingService) << "[onRequestSetGimbalSpeed] 云台速度控制请求:"
                               << "cameraId=" << cameraId
                               << "panSpeed=" << panSpeed
                               << "tiltSpeed=" << tiltSpeed;
    
    // 通过信号发送云台控制请求（由 CameraService 连接处理）
    if (panSpeed == 0.0f && tiltSpeed == 0.0f) {
        emit gimbalStopRequested(cameraId);
    } else {
        emit gimbalSpeedControlRequested(cameraId, panSpeed, tiltSpeed);
    }
}

void AITrackingService::onRequestSetGimbalAttitude(quint8 cameraId, float pitch, float yaw)
{
    qCDebug(aiTrackingService) << "[onRequestSetGimbalAttitude] 云台角度控制请求:"
                               << "cameraId=" << cameraId
                               << "pitch=" << pitch
                               << "yaw=" << yaw;
    
    // 通过信号发送云台角度控制请求（由 CameraService 连接处理）
    emit gimbalAttitudeControlRequested(cameraId, pitch, yaw);
}

quint8 AITrackingService::findCameraIdBySoftwareTracker(SoftwareAITracker* tracker) const
{
    QMutexLocker locker(&m_mutex);
    for (const auto& pair : m_softwareTrackers) {
        if (pair.second.get() == tracker) {
            return pair.first;
        }
    }
    return 255; // 未找到
}

// ========== 线程管理 ==========
// Requirements: 2.4 - 实现线程创建/销毁逻辑

QThread* AITrackingService::createTrackerThread(quint8 cameraId)
{
    // 检查是否已存在线程
    auto it = m_trackerThreads.find(cameraId);
    if (it != m_trackerThreads.end() && it->second) {
        qCDebug(aiTrackingService) << "跟踪器线程已存在，相机ID:" << cameraId;
        return it->second;
    }
    
    // 创建新线程
    QThread* thread = new QThread(this);
    thread->setObjectName(QString("TrackerThread_%1").arg(cameraId));
    
    // 启动线程
    thread->start();
    
    // 存储线程
    m_trackerThreads[cameraId] = thread;
    
    qCInfo(aiTrackingService) << "创建跟踪器线程成功，相机ID:" << cameraId;
    
    return thread;
}

void AITrackingService::destroyTrackerThread(quint8 cameraId)
{
    auto it = m_trackerThreads.find(cameraId);
    if (it == m_trackerThreads.end() || !it->second) {
        return;
    }
    
    QThread* thread = it->second;
    
    // 请求线程退出
    thread->quit();
    
    // 等待线程结束（最多等待3秒）
    if (!thread->wait(3000)) {
        qCWarning(aiTrackingService) << "跟踪器线程未能正常退出，强制终止，相机ID:" << cameraId;
        thread->terminate();
        thread->wait();
    }
    
    // 删除线程
    delete thread;
    m_trackerThreads.erase(it);
    
    qCInfo(aiTrackingService) << "销毁跟踪器线程成功，相机ID:" << cameraId;
}

// ========== 视频帧处理 ==========
// Requirements: 2.4 - 转发视频帧给软件跟踪器

void AITrackingService::onVideoFrameReady(quint8 cameraId, const QImage& frame)
{
    QMutexLocker locker(&m_mutex);
    
    auto it = m_softwareTrackers.find(cameraId);
    if (it == m_softwareTrackers.end()) {
        return;
    }
    
    SoftwareAITracker* tracker = it->second.get();
    if (!tracker || !tracker->isTracking()) {
        return;
    }
    
    // 通过信号槽机制将帧传递给跟踪器线程
    // 由于跟踪器在独立线程，这里使用QMetaObject::invokeMethod
    QMetaObject::invokeMethod(tracker, "processFrame",
                              Qt::QueuedConnection,
                              Q_ARG(QImage, frame));
}

// ========== 居中操作回调 ==========

void AITrackingService::onCenterTargetCompleted(quint8 cameraId, bool success, 
                                                const QRectF& adjustedBbox,
                                                float actualDeltaPitch, float actualDeltaYaw,
                                                const QString& errorMessage)
{
    qCInfo(aiTrackingService) << "[onCenterTargetCompleted] 居中操作完成:"
                              << "cameraId=" << cameraId
                              << "success=" << success
                              << "adjustedBbox=" << adjustedBbox
                              << "deltaPitch=" << actualDeltaPitch
                              << "deltaYaw=" << actualDeltaYaw;
    
    if (!success) {
        qCWarning(aiTrackingService) << "居中操作失败:" << errorMessage;
    }
    
    // 注意：当前设计中居中操作由 CameraTrackingController 同步处理
    // 此回调主要用于未来的异步居中流程
}

} // namespace RCS
