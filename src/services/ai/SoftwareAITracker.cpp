#include "SoftwareAITracker.h"
#include "../device/CameraService.h"

#include <QDebug>
#include <QtMath>

// OpenCV includes
#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>
#include <opencv2/video/tracking.hpp>
#include <opencv2/tracking.hpp>

Q_LOGGING_CATEGORY(softwareAITracker, "rcs.services.ai.software")

namespace RCS {

SoftwareAITracker::SoftwareAITracker(QObject* parent)
    : QObject(parent)
{
    qCDebug(softwareAITracker) << "SoftwareAITracker created";
}

SoftwareAITracker::~SoftwareAITracker()
{
    shutdown();
    qCDebug(softwareAITracker) << "SoftwareAITracker destroyed";
}

// ========== 依赖注入 ==========

void SoftwareAITracker::setCameraService(CameraService* service)
{
    QMutexLocker locker(&m_mutex);
    
    // Disconnect from old service if any
    if (m_cameraService) {
        disconnect(m_cameraService, nullptr, this, nullptr);
    }
    
    m_cameraService = service;
    
    // Connect to new service signals
    if (m_cameraService) {
        // Connect gimbal attitude feedback signal for ACK handling
        // Requirements: 3.2 - 从ACK更新当前yaw/pitch
        connect(m_cameraService, &CameraService::gimbalAttitudeUpdated,
                this, [this](quint8 cameraId, float pitch, float yaw, float roll) {
            // Only process feedback for our camera
            if (cameraId == m_cameraId) {
                onAttitudeFeedback(pitch, yaw, roll);
            }
        }, Qt::QueuedConnection);
        
        qCDebug(softwareAITracker) << "Connected to CameraService gimbalAttitudeUpdated signal";
    }
}

// ========== 跟踪配置 ==========

void SoftwareAITracker::setTrackerType(TrackerType type)
{
    QMutexLocker locker(&m_mutex);
    m_trackerType = type;
    qCDebug(softwareAITracker) << "Tracker type set to:" 
                               << (type == TrackerType::CSRT ? "CSRT" : "KCF");
}

void SoftwareAITracker::setVideoSize(const QSize& size)
{
    QMutexLocker locker(&m_mutex);
    m_videoSize = size;
    qCDebug(softwareAITracker) << "Video size set to:" << size;
}

void SoftwareAITracker::setCameraId(quint8 cameraId)
{
    QMutexLocker locker(&m_mutex);
    m_cameraId = cameraId;
}

void SoftwareAITracker::setCurrentZoom(float zoom)
{
    QMutexLocker locker(&m_mutex);
    m_currentZoom = qBound(1.0f, zoom, 30.0f);
}

// ========== 云台控制配置 ==========

void SoftwareAITracker::setControlMode(GimbalControlMode mode)
{
    QMutexLocker locker(&m_mutex);
    if (m_controlMode != mode) {
        m_controlMode = mode;
        emit controlModeChanged(mode);
    }
}

void SoftwareAITracker::setAngleLimits(float minYaw, float maxYaw, float minPitch, float maxPitch)
{
    QMutexLocker locker(&m_mutex);
    m_minYaw = minYaw;
    m_maxYaw = maxYaw;
    m_minPitch = minPitch;
    m_maxPitch = maxPitch;
    qCDebug(softwareAITracker) << "Angle limits set - Yaw:" << minYaw << "to" << maxYaw
                               << "Pitch:" << minPitch << "to" << maxPitch;
}

void SoftwareAITracker::setFovTable(const QVector<FovCalibrationPoint>& table)
{
    QMutexLocker locker(&m_mutex);
    if (!table.isEmpty()) {
        m_fovTable = table;
    }
}

void SoftwareAITracker::setDeadZonePixels(int pixels)
{
    QMutexLocker locker(&m_mutex);
    m_deadZonePx = qMax(0, pixels);
}

void SoftwareAITracker::setSlewRateLimit(float degPerFrame)
{
    QMutexLocker locker(&m_mutex);
    m_slewRate = qMax(0.1f, degPerFrame);
}

void SoftwareAITracker::setSmoothingFactor(float alpha)
{
    QMutexLocker locker(&m_mutex);
    m_smoothAlpha = qBound(0.0f, alpha, 1.0f);
}

void SoftwareAITracker::setProportionalGain(float kpYaw, float kpPitch)
{
    QMutexLocker locker(&m_mutex);
    m_kpYaw = qMax(0.0f, kpYaw);
    m_kpPitch = qMax(0.0f, kpPitch);
}

void SoftwareAITracker::setAckTimeoutMs(int ms)
{
    QMutexLocker locker(&m_mutex);
    m_ackTimeoutMs = qMax(10, ms);
}

void SoftwareAITracker::setAckFailFallbackCount(int count)
{
    QMutexLocker locker(&m_mutex);
    m_ackFailFallbackCount = qMax(1, count);
}

void SoftwareAITracker::setSoftMargin(float margin)
{
    QMutexLocker locker(&m_mutex);
    m_softMargin = qMax(0.0f, margin);
}

// ========== 生命周期 ==========

bool SoftwareAITracker::initialize()
{
    QMutexLocker locker(&m_mutex);
    
    qCInfo(softwareAITracker) << "Initializing SoftwareAITracker";
    
    // Reset state
    m_state = AITrackingState::Idle;
    m_lostFrameCount = 0;
    m_lostAckCount = 0;
    
    return true;
}

void SoftwareAITracker::shutdown()
{
    QMutexLocker locker(&m_mutex);
    
    qCInfo(softwareAITracker) << "Shutting down SoftwareAITracker";
    
    resetTracker();
    m_state = AITrackingState::Idle;
}

// ========== 边界框验证和裁剪（静态方法） ==========

bool SoftwareAITracker::validateBbox(const QRectF& bbox)
{
    // Requirements: 1.3 - 边界框宽度和高度必须 >= 20像素
    return bbox.width() >= MIN_BBOX_WIDTH && bbox.height() >= MIN_BBOX_HEIGHT;
}

QRectF SoftwareAITracker::clipBboxToFrame(const QRectF& bbox, const QSize& frameSize)
{
    // Requirements: 1.4 - 裁剪边界框到视频帧范围内
    if (frameSize.width() <= 0 || frameSize.height() <= 0) {
        return QRectF();
    }
    
    QRectF frameRect(0, 0, frameSize.width(), frameSize.height());
    QRectF clipped = bbox.intersected(frameRect);
    
    return clipped;
}

// ========== 跟踪控制 ==========

bool SoftwareAITracker::startTracking(const QRectF& bbox)
{
    QMutexLocker locker(&m_mutex);
    
    qCInfo(softwareAITracker) << "Starting tracking with bbox:" << bbox;
    
    // Requirements: 4.4 - 新请求到达时停止当前跟踪
    // If already tracking, stop current tracking first
    if (m_state == AITrackingState::Tracking || m_state == AITrackingState::Recognizing) {
        qCInfo(softwareAITracker) << "Re-tracking: stopping current tracking to start new tracking";
        
        // Reset the tracker (releases OpenCV resources)
        resetTracker();
        
        // Stop gimbal movement before starting new tracking
        emit requestSetGimbalSpeed(m_cameraId, 0.0f, 0.0f);
    }
    
    // Validate video size
    if (m_videoSize.isEmpty()) {
        qCWarning(softwareAITracker) << "Video size not set";
        emit errorOccurred(tr("Video size not set"));
        return false;
    }
    
    // Requirements: 1.3 - Validate bbox size
    if (!validateBbox(bbox)) {
        qCWarning(softwareAITracker) << "Invalid bbox size:" << bbox.size()
                                     << "- minimum required:" << MIN_BBOX_WIDTH << "x" << MIN_BBOX_HEIGHT;
        emit errorOccurred(tr("Selected region too small (minimum %1x%2 pixels)")
                          .arg(MIN_BBOX_WIDTH).arg(MIN_BBOX_HEIGHT));
        return false;
    }
    
    // Requirements: 1.4 - Clip bbox to frame boundaries
    QRectF clippedBbox = clipBboxToFrame(bbox, m_videoSize);
    
    // Verify clipped bbox has positive area
    if (clippedBbox.isEmpty()) {
        qCWarning(softwareAITracker) << "Clipped bbox has no area";
        emit errorOccurred(tr("Selected region is outside video frame"));
        return false;
    }
    
    // Re-validate after clipping
    if (!validateBbox(clippedBbox)) {
        qCWarning(softwareAITracker) << "Clipped bbox too small:" << clippedBbox.size();
        emit errorOccurred(tr("Selected region too small after clipping"));
        return false;
    }
    
    // Reset previous tracker if any (in case state was not Tracking/Recognizing)
    resetTracker();
    
    // Set state to recognizing
    setState(AITrackingState::Recognizing);
    
    // Requirements: 4.4 - 使用新边界框开始新跟踪
    // Store the bbox for tracker initialization on first frame
    m_currentBbox = clippedBbox;
    m_lostFrameCount = 0;
    m_lostAckCount = 0;
    
    // Reset control mode to default for new tracking session
    m_controlMode = GimbalControlMode::AnglePreferred;
    
    // Reset gimbal control state
    m_yawPrev = m_yawCur;
    m_pitchPrev = m_pitchCur;
    
    qCInfo(softwareAITracker) << "Tracking started with clipped bbox:" << clippedBbox;
    
    return true;
}

bool SoftwareAITracker::stopTracking()
{
    QMutexLocker locker(&m_mutex);
    
    qCInfo(softwareAITracker) << "Stopping tracking";
    
    // Requirements: 4.1 - 释放OpenCV跟踪器资源
    resetTracker();
    
    // Requirements: 4.1 - 重置状态为Idle
    setState(AITrackingState::Idle);
    m_currentBbox = QRectF();
    
    // Reset tracking-related counters
    m_lostFrameCount = 0;
    m_lostAckCount = 0;
    
    // Reset control mode to default
    m_controlMode = GimbalControlMode::AnglePreferred;
    
    // Requirements: 4.1, 4.3 - 停止云台移动
    // Send zero speed command to stop any ongoing gimbal movement
    emit requestSetGimbalSpeed(m_cameraId, 0.0f, 0.0f);
    
    // Requirements: 4.2 - 发出模式恢复信号（由AITrackingService处理切换回Manual模式）
    emit trackingStateChanged(AITrackingState::Idle);
    
    qCInfo(softwareAITracker) << "Tracking stopped, resources released, gimbal movement stopped";
    
    return true;
}

// ========== 状态查询 ==========

AITrackingState SoftwareAITracker::getState() const
{
    QMutexLocker locker(&m_mutex);
    return m_state;
}

bool SoftwareAITracker::isTracking() const
{
    QMutexLocker locker(&m_mutex);
    return m_state == AITrackingState::Tracking || m_state == AITrackingState::Recognizing;
}

GimbalControlMode SoftwareAITracker::currentControlMode() const
{
    QMutexLocker locker(&m_mutex);
    return m_controlMode;
}

float SoftwareAITracker::currentYaw() const
{
    QMutexLocker locker(&m_mutex);
    return m_yawCur;
}

float SoftwareAITracker::currentPitch() const
{
    QMutexLocker locker(&m_mutex);
    return m_pitchCur;
}

QRectF SoftwareAITracker::currentTrackingBox() const
{
    QMutexLocker locker(&m_mutex);
    return m_currentBbox;
}

// ========== 帧处理 ==========

void SoftwareAITracker::processFrame(const QImage& frame)
{
    QMutexLocker locker(&m_mutex);
    
    if (m_state == AITrackingState::Idle) {
        return;
    }
    
    if (frame.isNull()) {
        qCWarning(softwareAITracker) << "Received null frame";
        return;
    }
    
    // Convert QImage to cv::Mat
    cv::Mat cvFrame = qImageToMat(frame);
    if (cvFrame.empty()) {
        qCWarning(softwareAITracker) << "Failed to convert frame to cv::Mat";
        return;
    }
    
    cv::Tracker* tracker = static_cast<cv::Tracker*>(m_tracker);
    
    // Initialize tracker on first frame after startTracking
    if (m_state == AITrackingState::Recognizing && !tracker) {
        // Create OpenCV tracker based on type
        cv::Ptr<cv::Tracker> newTracker;
        if (m_trackerType == TrackerType::CSRT) {
            newTracker = cv::TrackerCSRT::create();
        } else {
            newTracker = cv::TrackerKCF::create();
        }
        
        // Convert QRectF to cv::Rect
        cv::Rect2d initRect(
            m_currentBbox.x(),
            m_currentBbox.y(),
            m_currentBbox.width(),
            m_currentBbox.height()
        );
        
        // Initialize tracker with first frame and bbox
        try {
            newTracker->init(cvFrame, initRect);
            // Store raw pointer (we manage lifetime manually)
            m_tracker = new cv::Ptr<cv::Tracker>(newTracker);
            setState(AITrackingState::Tracking);
            qCInfo(softwareAITracker) << "Tracker initialized successfully";
        } catch (const cv::Exception& e) {
            qCWarning(softwareAITracker) << "Failed to initialize tracker:" << e.what();
            emit errorOccurred(tr("Failed to initialize tracker"));
            setState(AITrackingState::TrackingFailed);
            return;
        }
        
        tracker = static_cast<cv::Tracker*>(m_tracker);
    }
    
    if (!tracker || m_state != AITrackingState::Tracking) {
        return;
    }
    
    // Update tracker
    cv::Rect updatedRect;  // OpenCV 4.x uses cv::Rect (int) for tracker update
    cv::Ptr<cv::Tracker>* trackerPtr = static_cast<cv::Ptr<cv::Tracker>*>(m_tracker);
    bool success = false;
    
    try {
        success = (*trackerPtr)->update(cvFrame, updatedRect);
    } catch (const cv::Exception& e) {
        qCWarning(softwareAITracker) << "Tracker update exception:" << e.what();
        success = false;
    }
    
    if (success) {
        // Update current bbox
        m_currentBbox = QRectF(static_cast<double>(updatedRect.x), 
                               static_cast<double>(updatedRect.y), 
                               static_cast<double>(updatedRect.width), 
                               static_cast<double>(updatedRect.height));
        m_lostFrameCount = 0;
        
        // Create target info
        AITrackingTargetInfo target;
        target.pos_x = static_cast<quint16>(m_currentBbox.center().x());
        target.pos_y = static_cast<quint16>(m_currentBbox.center().y());
        target.pos_width = static_cast<quint16>(m_currentBbox.width());
        target.pos_height = static_cast<quint16>(m_currentBbox.height());
        target.targetType = AITargetType::Arbitrary;
        target.trackStatus = AITrackStatusCode::NormalArbitrary;
        
        // Emit target update (will be received in main thread via QueuedConnection)
        emit trackingTargetUpdated(target);
        
        // Calculate and send gimbal command
        calculateAndSendGimbalCommand(m_currentBbox);
        
    } else {
        // Tracking failed for this frame
        m_lostFrameCount++;
        qCDebug(softwareAITracker) << "Tracking lost frame count:" << m_lostFrameCount;
        
        // Requirements: 2.3 - 10 consecutive lost frames triggers TrackingLost
        if (m_lostFrameCount >= MAX_LOST_FRAMES) {
            qCWarning(softwareAITracker) << "Tracking lost after" << MAX_LOST_FRAMES << "frames";
            setState(AITrackingState::TrackingLost);
            emit trackingLost();
        }
    }
}

// ========== 姿态反馈 ==========

void SoftwareAITracker::onAttitudeFeedback(float pitch, float yaw, float roll)
{
    QMutexLocker locker(&m_mutex);
    
    // Update current attitude from ACK
    m_pitchCur = pitch;
    m_yawCur = yaw;
    m_rollCur = roll;
    
    // Reset ACK timeout counter on successful feedback
    // Requirements: 3.6 - ACK恢复时切换回角度控制
    m_lostAckCount = 0;
    m_lastAckTimer.restart();
    
    qCDebug(softwareAITracker) << "Attitude feedback received: pitch=" << pitch 
                               << "yaw=" << yaw << "roll=" << roll;
    
    // If we were in velocity fallback mode, switch back to angle mode
    if (m_controlMode == GimbalControlMode::VelocityFallback) {
        qCInfo(softwareAITracker) << "ACK received, switching back to angle control mode";
        switchToAngleMode();
    }
}

void SoftwareAITracker::onAckTimeout()
{
    QMutexLocker locker(&m_mutex);
    
    // Only count timeouts when in angle control mode and actively tracking
    if (m_state != AITrackingState::Tracking) {
        return;
    }
    
    m_lostAckCount++;
    qCDebug(softwareAITracker) << "ACK timeout, count:" << m_lostAckCount 
                               << "/" << m_ackFailFallbackCount;
    
    // Requirements: 3.6 - 5次失败后切换到速度控制 (0x07)
    if (m_lostAckCount >= m_ackFailFallbackCount && 
        m_controlMode == GimbalControlMode::AnglePreferred) {
        qCWarning(softwareAITracker) << "ACK timeout threshold reached (" 
                                     << m_ackFailFallbackCount << "), switching to velocity fallback";
        switchToVelocityMode();
    }
}

// ========== 私有方法 ==========

void SoftwareAITracker::setState(AITrackingState newState)
{
    if (m_state != newState) {
        m_state = newState;
        emit trackingStateChanged(newState);
        qCDebug(softwareAITracker) << "State changed to:" << static_cast<int>(newState);
    }
}

void SoftwareAITracker::resetTracker()
{
    if (m_tracker) {
        cv::Ptr<cv::Tracker>* trackerPtr = static_cast<cv::Ptr<cv::Tracker>*>(m_tracker);
        delete trackerPtr;
        m_tracker = nullptr;
    }
    m_lostFrameCount = 0;
}

cv::Mat SoftwareAITracker::qImageToMat(const QImage& image)
{
    QImage converted;
    
    switch (image.format()) {
        case QImage::Format_RGB32:
        case QImage::Format_ARGB32:
        case QImage::Format_ARGB32_Premultiplied:
            converted = image.convertToFormat(QImage::Format_RGB888);
            break;
        case QImage::Format_RGB888:
            converted = image;
            break;
        default:
            converted = image.convertToFormat(QImage::Format_RGB888);
            break;
    }
    
    // Create cv::Mat from QImage data (deep copy to ensure data validity)
    cv::Mat mat(converted.height(), converted.width(), CV_8UC3,
                const_cast<uchar*>(converted.bits()),
                static_cast<size_t>(converted.bytesPerLine()));
    
    cv::Mat result;
    cv::cvtColor(mat, result, cv::COLOR_RGB2BGR);
    
    return result.clone();
}

// ========== 云台控制 ==========

void SoftwareAITracker::calculateAndSendGimbalCommand(const QRectF& targetBox)
{
    if (m_videoSize.isEmpty()) {
        return;
    }
    
    // Calculate target center
    QPointF targetCenter = targetBox.center();
    QPointF frameCenter(m_videoSize.width() / 2.0, m_videoSize.height() / 2.0);
    
    // Requirements: 3.3 - Check dead zone
    if (isInDeadZone(targetCenter)) {
        qCDebug(softwareAITracker) << "Target in dead zone, no gimbal adjustment";
        return;
    }
    
    // Calculate pixel offset
    float offsetX = targetCenter.x() - frameCenter.x();
    float offsetY = targetCenter.y() - frameCenter.y();
    
    // Normalize to [-1, 1]
    float ex = offsetX / frameCenter.x();
    float ey = offsetY / frameCenter.y();
    
    // Get FOV for current zoom
    float hfov = interpolateFov(m_currentZoom, true);
    float vfov = interpolateFov(m_currentZoom, false);
    
    // Calculate angle error
    float errYaw = ex * hfov / 2.0f;
    float errPitch = ey * vfov / 2.0f;
    
    // Proportional control - calculate target angle
    float yawSet = m_yawCur + m_kpYaw * errYaw;
    float pitchSet = m_pitchCur + m_kpPitch * errPitch;
    
    // Requirements: 3.5 - Apply slew rate limiting
    yawSet = qBound(m_yawPrev - m_slewRate, yawSet, m_yawPrev + m_slewRate);
    pitchSet = qBound(m_pitchPrev - m_slewRate, pitchSet, m_pitchPrev + m_slewRate);
    
    // Apply exponential smoothing
    yawSet = m_smoothAlpha * yawSet + (1.0f - m_smoothAlpha) * m_yawPrev;
    pitchSet = m_smoothAlpha * pitchSet + (1.0f - m_smoothAlpha) * m_pitchPrev;
    
    // Requirements: 3.4 - Apply angle limits with soft margin
    LimitStatus limitStatus;
    applyAngleLimits(yawSet, pitchSet, limitStatus);
    
    if (limitStatus.isLimited()) {
        emit gimbalLimitReached(limitStatus.yawAtMin || limitStatus.yawAtMax,
                               limitStatus.pitchAtMin || limitStatus.pitchAtMax);
    }
    
    // Update previous values
    m_yawPrev = yawSet;
    m_pitchPrev = pitchSet;
    
    // Send command based on control mode
    if (m_controlMode == GimbalControlMode::AnglePreferred) {
        emit requestSetGimbalAttitude(m_cameraId, pitchSet, yawSet);
    } else {
        // Velocity mode - convert angle error to speed
        float panSpeed = qBound(-100.0f, errYaw * 10.0f, 100.0f);
        float tiltSpeed = qBound(-100.0f, errPitch * 10.0f, 100.0f);
        emit requestSetGimbalSpeed(m_cameraId, panSpeed, tiltSpeed);
    }
}

float SoftwareAITracker::interpolateFov(float zoom, bool horizontal) const
{
    if (m_fovTable.isEmpty()) {
        return horizontal ? 81.0f : 52.0f;  // Default A8mini values
    }
    
    // Find surrounding calibration points
    const FovCalibrationPoint* lower = nullptr;
    const FovCalibrationPoint* upper = nullptr;
    
    for (const auto& point : m_fovTable) {
        if (point.zoom <= zoom) {
            if (!lower || point.zoom > lower->zoom) {
                lower = &point;
            }
        }
        if (point.zoom >= zoom) {
            if (!upper || point.zoom < upper->zoom) {
                upper = &point;
            }
        }
    }
    
    // Handle edge cases
    if (!lower && !upper) {
        return horizontal ? 81.0f : 52.0f;
    }
    if (!lower) {
        return horizontal ? upper->hfov : upper->vfov;
    }
    if (!upper) {
        return horizontal ? lower->hfov : lower->vfov;
    }
    if (qFuzzyCompare(lower->zoom, upper->zoom)) {
        return horizontal ? lower->hfov : lower->vfov;
    }
    
    // Linear interpolation
    float t = (zoom - lower->zoom) / (upper->zoom - lower->zoom);
    float lowerFov = horizontal ? lower->hfov : lower->vfov;
    float upperFov = horizontal ? upper->hfov : upper->vfov;
    
    return lowerFov + t * (upperFov - lowerFov);
}

bool SoftwareAITracker::isInDeadZone(const QPointF& targetCenter) const
{
    QPointF frameCenter(m_videoSize.width() / 2.0, m_videoSize.height() / 2.0);
    
    float dx = qAbs(targetCenter.x() - frameCenter.x());
    float dy = qAbs(targetCenter.y() - frameCenter.y());
    
    return dx <= m_deadZonePx && dy <= m_deadZonePx;
}

void SoftwareAITracker::applyAngleLimits(float& yaw, float& pitch, LimitStatus& status)
{
    float effectiveMinYaw = m_minYaw + m_softMargin;
    float effectiveMaxYaw = m_maxYaw - m_softMargin;
    float effectiveMinPitch = m_minPitch + m_softMargin;
    float effectiveMaxPitch = m_maxPitch - m_softMargin;
    
    // Check and clamp yaw
    if (yaw < effectiveMinYaw) {
        yaw = effectiveMinYaw;
        status.yawAtMin = true;
    } else if (yaw > effectiveMaxYaw) {
        yaw = effectiveMaxYaw;
        status.yawAtMax = true;
    }
    
    // Check and clamp pitch
    if (pitch < effectiveMinPitch) {
        pitch = effectiveMinPitch;
        status.pitchAtMin = true;
    } else if (pitch > effectiveMaxPitch) {
        pitch = effectiveMaxPitch;
        status.pitchAtMax = true;
    }
}

void SoftwareAITracker::switchToVelocityMode()
{
    qCWarning(softwareAITracker) << "Switching to velocity fallback mode due to ACK timeouts";
    m_controlMode = GimbalControlMode::VelocityFallback;
    emit controlModeChanged(m_controlMode);
}

void SoftwareAITracker::switchToAngleMode()
{
    qCInfo(softwareAITracker) << "Switching back to angle control mode";
    m_controlMode = GimbalControlMode::AnglePreferred;
    m_lostAckCount = 0;
    emit controlModeChanged(m_controlMode);
}

// ========== FOV和角度计算（公开方法，用于测试） ==========

float SoftwareAITracker::getFovForZoom(float zoom, bool horizontal) const
{
    QMutexLocker locker(&m_mutex);
    return interpolateFov(zoom, horizontal);
}

void SoftwareAITracker::calculateAngleError(float pixelOffsetX, float pixelOffsetY,
                                           int frameWidth, int frameHeight, float zoom,
                                           float& outYawError, float& outPitchError) const
{
    QMutexLocker locker(&m_mutex);
    
    // Validate inputs
    if (frameWidth <= 0 || frameHeight <= 0) {
        outYawError = 0.0f;
        outPitchError = 0.0f;
        return;
    }
    
    // Calculate half frame dimensions (center reference)
    float halfWidth = frameWidth / 2.0f;
    float halfHeight = frameHeight / 2.0f;
    
    // Normalize pixel offset to [-1, 1] range
    // Requirements: 3.1 - 计算归一化偏移ex, ey在[-1, 1]范围内
    float ex = pixelOffsetX / halfWidth;
    float ey = pixelOffsetY / halfHeight;
    
    // Clamp to valid range
    ex = qBound(-1.0f, ex, 1.0f);
    ey = qBound(-1.0f, ey, 1.0f);
    
    // Get FOV for current zoom level
    // Requirements: 6.5 - 使用插值FOV值进行像素到角度映射
    float hfov = interpolateFov(zoom, true);
    float vfov = interpolateFov(zoom, false);
    
    // Calculate angle error
    // The normalized offset maps to half the FOV (since ex=1 means edge of frame)
    outYawError = ex * hfov / 2.0f;
    outPitchError = ey * vfov / 2.0f;
}

} // namespace RCS
