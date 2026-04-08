#include "SoftwareAITracker.h"
#include "../device/CameraService.h"
#include "../device/camera/GimbalLimits.h"

#include <QDebug>
#include <QtMath>
#include <QDateTime>
#include <QFile>
#include <QTextStream>
#include <QCoreApplication>
#include <QDir>

// OpenCV includes
#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>
#include <opencv2/video/tracking.hpp>
#include <opencv2/tracking.hpp>

Q_LOGGING_CATEGORY(softwareAITracker, "rcs.services.ai.software")

// ========== 实验开关：设为 false = 对照组(纯P)，true = 实验组(非线性PID) ==========
// =============================================================================

namespace RCS {
SoftwareAITracker::SoftwareAITracker(QObject* parent)
    : QObject(parent)
    , m_dataLogger(new TrackingDataLogger(this))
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
        // 从ACK更新当前yaw/pitch
        connect(m_cameraService, &CameraService::gimbalAttitudeUpdated,
                this, [this](quint8 cameraId, float pitch, float yaw, float roll) {
            // Only process feedback for our camera
            if (cameraId == m_cameraId) {
                onAttitudeFeedback(pitch, yaw, roll);
            }
        }, Qt::QueuedConnection);
        
        // 连接带角速度的姿态反馈信号（用于速度标定）
        connect(m_cameraService, &CameraService::gimbalAttitudeWithVelocityUpdated,
                this, [this](quint8 cameraId, float pitch, float yaw, float roll,
                            float pitchVel, float yawVel, float rollVel) {
            // Only process feedback for our camera
            if (cameraId == m_cameraId) {
                onAttitudeFeedbackWithVelocity(pitch, yaw, roll, pitchVel, yawVel, rollVel);
            }
        }, Qt::QueuedConnection);
        
        qCDebug(softwareAITracker) << "Connected to CameraService gimbalAttitudeUpdated signal (with velocity)";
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

// ========== 实验控制接口 ==========

void SoftwareAITracker::setExperimentMode(bool useFullFrame)
{
    QMutexLocker locker(&m_mutex);
    
    if (useFullFrame) {
        // 全图模式：无ROI裁剪，无降采样
        m_useRoiTracking = false;
        m_useRoiDownscale = false;
        qCInfo(softwareAITracker) << "实验模式切换: 全图原始处理 (1920x1080)";
    } else {
        // ROI+降采样模式
        m_useRoiTracking = true;
        m_useRoiDownscale = true;
        qCInfo(softwareAITracker) << "实验模式切换: ROI+归一降采样 (256x256)";
    }
}

void SoftwareAITracker::setRoiDownscaleEnabled(bool enabled)
{
    QMutexLocker locker(&m_mutex);
    if (m_useRoiDownscale != enabled) {
        m_useRoiDownscale = enabled;
        m_downscaleRatio = 1.0f;  // 重置降采样比例
        qCInfo(softwareAITracker) << "ROI降采样已" << (enabled ? "启用" : "禁用")
                                  << "(实验模式)";
    }
}

// ========== 视场居中混合闭环控制实验 ==========

void SoftwareAITracker::setHybridControlEnabled(bool enabled)
{
    QMutexLocker locker(&m_mutex);

    if (m_enableHybridControl != enabled) {
        m_enableHybridControl = enabled;
        if (enabled) {
            qCInfo(softwareAITracker) << "混合闭环控制: 启用（死区+预减速+PID）";
        } else {
            qCInfo(softwareAITracker) << "混合闭环控制: 禁用（纯比例控制）";
        }
    }
}

// ========== 生命周期 ==========

bool SoftwareAITracker::initialize()
{
    QMutexLocker locker(&m_mutex);
    
    qCInfo(softwareAITracker) << "Initializing SoftwareAITracker";
    
    // Reset state
    m_state = AITrackingState::Idle;
    m_lostFrameCount = 0;
    
    // 初始化帧率限制计时器
    m_lastFrameTimer.invalidate();
    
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
    // 边界框宽度和高度必须 >= 20像素
    return bbox.width() >= MIN_BBOX_WIDTH && bbox.height() >= MIN_BBOX_HEIGHT;
}

QRectF SoftwareAITracker::clipBboxToFrame(const QRectF& bbox, const QSize& frameSize)
{
    //  裁剪边界框到视频帧范围内
    if (frameSize.width() <= 0 || frameSize.height() <= 0) {
        return QRectF();
    }
    
    QRectF frameRect(0, 0, frameSize.width(), frameSize.height());
    QRectF clipped = bbox.intersected(frameRect);
    
    return clipped;
}

// ========== 队列深度控制 ==========

bool SoftwareAITracker::canAcceptFrame() const
{
    // 使用原子操作，无需加锁
    return m_pendingFrameCount.load(std::memory_order_relaxed) < MAX_PENDING_FRAMES;
}

void SoftwareAITracker::incrementPendingFrameCount()
{
    m_pendingFrameCount.fetch_add(1, std::memory_order_relaxed);
}

int SoftwareAITracker::pendingFrameCount() const
{
    return m_pendingFrameCount.load(std::memory_order_relaxed);
}

// ========== 跟踪控制 ==========

bool SoftwareAITracker::startTracking(const QRectF& bbox)
{
    QMutexLocker locker(&m_mutex);
    
    qCInfo(softwareAITracker) << "Starting tracking with bbox:" << bbox;
    
    // 新请求到达时停止当前跟踪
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
    
    // Validate bbox size
    if (!validateBbox(bbox)) {
        qCWarning(softwareAITracker) << "Invalid bbox size:" << bbox.size()
                                     << "- minimum required:" << MIN_BBOX_WIDTH << "x" << MIN_BBOX_HEIGHT;
        emit errorOccurred(tr("Selected region too small (minimum %1x%2 pixels)")
                          .arg(MIN_BBOX_WIDTH).arg(MIN_BBOX_HEIGHT));
        return false;
    }
    
    // Clip bbox to frame boundaries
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
    
    // 使用新边界框开始新跟踪
    // Store the bbox for tracker initialization on first frame
    m_currentBbox = clippedBbox;
    m_lostFrameCount = 0;
    
    // 从CameraService获取当前云台姿态作为初始值
    // 后续会通过 gimbalAttitudeUpdated 信号持续更新
    if (m_cameraService) {
        CameraInfo cameraState = m_cameraService->getCameraState(m_cameraId);
        m_yawCur = cameraState.currentPan;
        m_pitchCur = cameraState.currentTilt;
        qCInfo(softwareAITracker) << "初始云台姿态: cameraId=" << m_cameraId
                                  << "yaw=" << m_yawCur << "pitch=" << m_pitchCur;
    } else {
        qCWarning(softwareAITracker) << "CameraService not available, using default attitude (0,0)";
        m_yawCur = 0.0f;
        m_pitchCur = 0.0f;
    }
    
    // Reset gimbal control state
//    m_yawPrev = m_yawCur;
//    m_pitchPrev = m_pitchCur;

    // 自动启用论文数据记录
    if (m_dataLogger) {
        // 使用项目根目录下的experiment/camera_tracking/data文件夹
        QString projectRoot = QCoreApplication::applicationDirPath();
        // 从bin目录回到项目根目录（build/debug/bin -> 项目根目录）
        QDir projectDir(projectRoot);
        projectDir.cdUp(); // bin -> debug
        projectDir.cdUp(); // debug -> build
        projectDir.cdUp(); // build -> 项目根目录
        
        QString experimentDir = projectDir.absolutePath() + "/experiment/camera_tracking";
        QDir().mkpath(experimentDir + "/data");  // 确保目录存在
        
        QString defaultPath = experimentDir + "/data/tracking_data_" + 
                              QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss") + ".csv";
        m_dataLogger->setDataLoggingEnabled(true, defaultPath);
        qCInfo(softwareAITracker) << "论文数据记录已自动启用，文件:" << defaultPath;
    }
    
    // 延迟初始化跟踪器到processFrame中
    // 在processFrame的第一帧时进行tracker初始化，以避免主线程阻塞
    // 如果有缓存的初始帧(m_initFrame)，processFrame会使用它来初始化；
    // 否则，processFrame会使用第一个实时帧进行初始化
    
    qCInfo(softwareAITracker) << "Tracking started with clipped bbox:" << clippedBbox << "Init frame cached:" << !m_initFrame.isNull();
    
    return true;
}

bool SoftwareAITracker::startTrackingWithFrame(const QRectF& bbox, const QImage& frame)
{
    QMutexLocker locker(&m_mutex);
    
    qCInfo(softwareAITracker) << "Starting tracking with bbox and frame:" << bbox << "frame size:" << frame.size();
    
    // 保存初始帧用于跟踪器初始化
    m_initFrame = frame;
    
    // 释放锁后调用 startTracking（它会重新获取锁）
    locker.unlock();
    
    return startTracking(bbox);
}

bool SoftwareAITracker::stopTracking()
{
    QMutexLocker locker(&m_mutex);

    qCInfo(softwareAITracker) << "Stopping tracking";

    // 释放OpenCV跟踪器资源
    resetTracker();

    // 重置状态为Idle
    setState(AITrackingState::Idle);
    m_currentBbox = QRectF();

    // 清除缓存的初始帧
    m_initFrame = QImage();

    // Reset tracking-related counters
    m_lostFrameCount = 0;

    // 重置速度控制状态
    m_lastPanSpeed = 0.0f;
    m_lastTiltSpeed = 0.0f;

    // 重置ROI状态
    m_roiOffsetX = 0;
    m_roiOffsetY = 0;
    m_lastRoi = QRect();
    m_downscaleRatio = 1.0f;
    m_dynamicRoiExpandRatio = ROI_EXPAND_RATIO_BASE;  // 重置动态扩展系数
    
    // 重置PID控制状态
    m_lastErrYaw = 0.0f;
    m_lastErrPitch = 0.0f;
    m_lastControlTime = 0;
    m_integralYaw = 0.0f;
    m_integralPitch = 0.0f;
    
    // 重置预测和平滑状态
    m_lastTargetX = 0.0f;
    m_lastTargetY = 0.0f;
    m_targetVelX = 0.0f;
    m_targetVelY = 0.0f;
    m_smoothedPanSpeed = 0.0f;
    m_smoothedTiltSpeed = 0.0f;
    
    // 重置目标位置滤波器
    m_smoothedTargetX = 0.0f;
    m_smoothedTargetY = 0.0f;
    m_targetSmootherInitialized = false;

    // 自动保存论文数据
    bool shouldSaveLog = m_dataLogger && m_dataLogger->getLoggedDataCount() > 0;
    
    // 解锁后发送停止命令（速度控制模式下需要明确停止）
    locker.unlock();
    emit requestSetGimbalSpeed(m_cameraId, 0.0f, 0.0f);
    
    // 保存数据（在锁外执行，避免阻塞）
    if (shouldSaveLog) {
        saveTrackingDataToCSV();
    }
    
    locker.relock();

    // 发出模式恢复信号（由AITrackingService处理切换回Manual模式）
    emit trackingStateChanged(AITrackingState::Idle);

    qCInfo(softwareAITracker) << "Tracking stopped, resources released";

    return true;
}

void SoftwareAITracker::cacheInitFrame(const QImage& frame)
{
    QMutexLocker locker(&m_mutex);
    m_initFrame = frame.copy();  // 深拷贝，避免原始帧被修改
    qCDebug(softwareAITracker) << "Cached init frame, size:" << m_initFrame.size();
}

bool SoftwareAITracker::initializeTrackerWithFrame(const QImage& frame)
{
    // 注意：此方法应在持有锁的情况下调用
    
    if (frame.isNull()) {
        qCWarning(softwareAITracker) << "Cannot initialize tracker with null frame";
        return false;
    }
    
    if (m_currentBbox.isEmpty()) {
        qCWarning(softwareAITracker) << "Cannot initialize tracker without bbox";
        return false;
    }
    
    // Convert QImage to cv::Mat
    cv::Mat cvFrame = qImageToMat(frame);
    if (cvFrame.empty()) {
        qCWarning(softwareAITracker) << "Failed to convert init frame to cv::Mat";
        return false;
    }
    
    // Create OpenCV tracker based on type
    cv::Ptr<cv::Tracker> newTracker;
    if (m_trackerType == TrackerType::KCF) {
        newTracker = cv::TrackerKCF::create();
    } else {
        newTracker = cv::TrackerCSRT::create();
    }
    
    // Convert QRectF to cv::Rect
    cv::Rect2d initRect(
        m_currentBbox.x(),
        m_currentBbox.y(),
        m_currentBbox.width(),
        m_currentBbox.height()
    );
    
    // Initialize tracker with the cached frame and bbox
    try {
        newTracker->init(cvFrame, initRect);
        // Store raw pointer (we manage lifetime manually)
        m_tracker = new cv::Ptr<cv::Tracker>(newTracker);
        setState(AITrackingState::Tracking);
        qCInfo(softwareAITracker) << "Tracker initialized successfully with cached frame";
        
        // 清除缓存的初始帧（已使用）
        m_initFrame = QImage();
        
        return true;
    } catch (const cv::Exception& e) {
        qCWarning(softwareAITracker) << "Failed to initialize tracker with cached frame:" << e.what();
        emit errorOccurred(tr("Failed to initialize tracker"));
        setState(AITrackingState::TrackingFailed);
        return false;
    }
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
    // 队列深度控制：帧已从队列取出，减少计数
    // 无论后续是否处理，都要减少计数（因为帧已经离开队列）
    int prevCount = m_pendingFrameCount.fetch_sub(1, std::memory_order_relaxed);
    if (prevCount <= 0) {
        // 计数异常，重置为0（防止负数）
        m_pendingFrameCount.store(0, std::memory_order_relaxed);
    }
    
    // 性能测量
    QElapsedTimer totalTimer;
    totalTimer.start();

    // 1. 快速检查状态（短暂持锁）
    AITrackingState currentState;
    qint64 lockTime1;
    {
        QMutexLocker locker(&m_mutex);

        currentState = m_state;
        if (currentState == AITrackingState::Idle) {
            return;
        }

        // 帧率限制：避免处理过多帧
        if (m_lastFrameTimer.isValid() && m_lastFrameTimer.elapsed() < MIN_FRAME_INTERVAL_MS) {
            return;  // 跳过此帧
        }
        m_lastFrameTimer.restart();
        lockTime1 = totalTimer.elapsed();
    }

    // 2. 验证帧有效性（无锁）
    if (frame.isNull()) {
        qCWarning(softwareAITracker) << "Received null frame";
        return;
    }

    // 3. 在锁外进行图像转换（耗时操作）
    QElapsedTimer perfTimer;
    perfTimer.start();

    cv::Mat cvFrame = qImageToMat(frame);
    if (cvFrame.empty()) {
        qCWarning(softwareAITracker) << "Failed to convert frame to cv::Mat";
        return;
    }

    qint64 convertTime = perfTimer.elapsed();

    // 4. 持锁进行跟踪器操作
    QMutexLocker locker(&m_mutex);
    
    // 重新检查状态（可能在转换期间被停止）
    if (m_state == AITrackingState::Idle) {
        return;
    }
    
    // Initialize tracker on first frame after startTracking
    if (m_state == AITrackingState::Recognizing && !m_tracker) {
        cv::Mat initMat;
        QString initSource;
        
        // 如果有缓存的初始帧，使用它
        if (!m_initFrame.isNull()) {
            initMat = qImageToMat(m_initFrame);
            initSource = "cached init frame";
        } else {
            initMat = cvFrame;
            initSource = "live frame";
        }
        
        if (initMat.empty()) {
            qCWarning(softwareAITracker) << "Failed to get valid init mat from" << initSource;
            setState(AITrackingState::TrackingFailed);
            return;
        }
        
        qCInfo(softwareAITracker) << "Initializing tracker with" << initSource;
        
        // Create OpenCV tracker based on type
        cv::Ptr<cv::Tracker> newTracker;
        if (m_trackerType == TrackerType::KCF) {
            newTracker = cv::TrackerKCF::create();
            qCInfo(softwareAITracker) << "使用KCF跟踪器（速度优先）";
        } else {
            newTracker = cv::TrackerCSRT::create();
            qCWarning(softwareAITracker) << "使用CSRT跟踪器（精度优先，可能导致性能问题）";
        }
        
        // ========== ROI初始化 ==========
        // 首帧初始化：计算以目标为中心的ROI区域
        cv::Mat trackMat;
        cv::Rect2d initRect;
        
        if (m_useRoiTracking) {
            // 计算ROI区域（初始化时使用基础扩展系数）
            m_dynamicRoiExpandRatio = ROI_EXPAND_RATIO_BASE;  // 重置动态扩展系数
            int roiW = qBound(ROI_MIN_SIZE, 
                              static_cast<int>(m_currentBbox.width() * (1 + ROI_EXPAND_RATIO_BASE * 2)), 
                              ROI_MAX_SIZE);
            int roiH = qBound(ROI_MIN_SIZE, 
                              static_cast<int>(m_currentBbox.height() * (1 + ROI_EXPAND_RATIO_BASE * 2)), 
                              ROI_MAX_SIZE);
            
            // ROI中心 = 目标中心
            int roiCenterX = static_cast<int>(m_currentBbox.x() + m_currentBbox.width() / 2);
            int roiCenterY = static_cast<int>(m_currentBbox.y() + m_currentBbox.height() / 2);
            
            // 计算ROI左上角，确保不超出图像边界
            m_roiOffsetX = qBound(0, roiCenterX - roiW / 2, initMat.cols - roiW);
            m_roiOffsetY = qBound(0, roiCenterY - roiH / 2, initMat.rows - roiH);
            
            // 调整ROI尺寸以适应边界
            roiW = qMin(roiW, initMat.cols - m_roiOffsetX);
            roiH = qMin(roiH, initMat.rows - m_roiOffsetY);
            
            m_lastRoi = QRect(m_roiOffsetX, m_roiOffsetY, roiW, roiH);
            
            // 裁剪ROI区域
            cv::Rect roiRect(m_roiOffsetX, m_roiOffsetY, roiW, roiH);
            cv::Mat roiMat = initMat(roiRect).clone();  // 必须clone，避免引用原图
            
            // ========== ROI降采样 ==========
            if (m_useRoiDownscale && roiW > TRACKER_INTERNAL_SIZE) {
                // 计算降采样比例
                m_downscaleRatio = static_cast<float>(TRACKER_INTERNAL_SIZE) / qMax(roiW, roiH);
                int newW = static_cast<int>(roiW * m_downscaleRatio);
                int newH = static_cast<int>(roiH * m_downscaleRatio);
                
                cv::resize(roiMat, trackMat, cv::Size(newW, newH), 0, 0, cv::INTER_LINEAR);
                
                // 将bbox坐标转换到降采样坐标系
                initRect = cv::Rect2d(
                    (m_currentBbox.x() - m_roiOffsetX) * m_downscaleRatio,
                    (m_currentBbox.y() - m_roiOffsetY) * m_downscaleRatio,
                    m_currentBbox.width() * m_downscaleRatio,
                    m_currentBbox.height() * m_downscaleRatio
                );
                
                qCInfo(softwareAITracker) << "ROI跟踪初始化(带降采样): ROI=" << m_lastRoi 
                                          << "降采样后=" << newW << "x" << newH
                                          << "比例=" << m_downscaleRatio
                                          << "全图bbox:" << m_currentBbox
                                          << "降采样bbox: (" << initRect.x << "," << initRect.y 
                                          << "," << initRect.width << "," << initRect.height << ")";
            } else {
                trackMat = roiMat;
                m_downscaleRatio = 1.0f;
                
                // 将bbox坐标转换到ROI坐标系（无降采样）
                initRect = cv::Rect2d(
                    m_currentBbox.x() - m_roiOffsetX,
                    m_currentBbox.y() - m_roiOffsetY,
                    m_currentBbox.width(),
                    m_currentBbox.height()
                );
                
                qCInfo(softwareAITracker) << "ROI跟踪初始化(无降采样): ROI=" << m_lastRoi 
                                          << "全图bbox:" << m_currentBbox
                                          << "ROI内bbox: (" << initRect.x << "," << initRect.y 
                                          << "," << initRect.width << "," << initRect.height << ")";
            }
        } else {
            trackMat = initMat;
            initRect = cv::Rect2d(
                m_currentBbox.x(),
                m_currentBbox.y(),
                m_currentBbox.width(),
                m_currentBbox.height()
            );
            m_roiOffsetX = 0;
            m_roiOffsetY = 0;
        }
        
        // Initialize tracker with ROI frame and bbox
        try {
            newTracker->init(trackMat, initRect);
            m_tracker = new cv::Ptr<cv::Tracker>(newTracker);
            setState(AITrackingState::Tracking);
            m_initFrame = QImage();  // 清除缓存
            qCInfo(softwareAITracker) << "Tracker initialized successfully with" << initSource
                                      << "bbox:" << m_currentBbox
                                      << "ROI enabled:" << m_useRoiTracking;
        } catch (const cv::Exception& e) {
            qCWarning(softwareAITracker) << "Failed to initialize tracker:" << e.what();
            emit errorOccurred(tr("Failed to initialize tracker"));
            setState(AITrackingState::TrackingFailed);
            return;
        }
    }
    
    if (!m_tracker || m_state != AITrackingState::Tracking) {
        return;
    }
    
    // ========== ROI区域跟踪 ==========
    cv::Rect updatedRect;
    cv::Ptr<cv::Tracker>* trackerPtr = static_cast<cv::Ptr<cv::Tracker>*>(m_tracker);
    bool success = false;
    
    // 准备跟踪用的图像
    cv::Mat trackMat;
    qint64 roiTime = 0;
    
    perfTimer.restart();
    
    if (m_useRoiTracking && !m_lastRoi.isEmpty()) {
        // ========== ROI计算：基于当前目标位置 ==========
        // ROI中心 = 当前目标中心
        int roiCenterX = static_cast<int>(m_currentBbox.x() + m_currentBbox.width() / 2);
        int roiCenterY = static_cast<int>(m_currentBbox.y() + m_currentBbox.height() / 2);
        
        // ROI尺寸：目标尺寸 × 动态扩展系数，但限制在合理范围内
        // 使用 m_dynamicRoiExpandRatio 实现动态扩展（丢帧时增大搜索区域）
        int roiW = qBound(ROI_MIN_SIZE, 
                          static_cast<int>(m_currentBbox.width() * (1 + m_dynamicRoiExpandRatio * 2)), 
                          ROI_MAX_SIZE);
        int roiH = qBound(ROI_MIN_SIZE, 
                          static_cast<int>(m_currentBbox.height() * (1 + m_dynamicRoiExpandRatio * 2)), 
                          ROI_MAX_SIZE);
        
        // 计算ROI左上角，确保不超出图像边界
        int newRoiX = qBound(0, roiCenterX - roiW / 2, cvFrame.cols - roiW);
        int newRoiY = qBound(0, roiCenterY - roiH / 2, cvFrame.rows - roiH);
        
        // 调整ROI尺寸以适应边界
        roiW = qMin(roiW, cvFrame.cols - newRoiX);
        roiH = qMin(roiH, cvFrame.rows - newRoiY);
        
        // 裁剪ROI区域
        cv::Rect roiRect(newRoiX, newRoiY, roiW, roiH);
        cv::Mat roiMat = cvFrame(roiRect);  // 浅拷贝即可，不修改原图
        
        // 更新ROI偏移量（用于坐标转换）
        m_roiOffsetX = newRoiX;
        m_roiOffsetY = newRoiY;
        m_lastRoi = QRect(newRoiX, newRoiY, roiW, roiH);
        
        // ========== ROI降采样 ==========
        if (m_useRoiDownscale && m_downscaleRatio < 1.0f) {
            int newW = static_cast<int>(roiW * m_downscaleRatio);
            int newH = static_cast<int>(roiH * m_downscaleRatio);
            cv::resize(roiMat, trackMat, cv::Size(newW, newH), 0, 0, cv::INTER_LINEAR);
        } else {
            trackMat = roiMat;
        }
        
        roiTime = perfTimer.elapsed();
        perfTimer.restart();
        
        // 将当前bbox转换到降采样坐标系
        cv::Rect2d bboxInTrack(
            (m_currentBbox.x() - m_roiOffsetX) * m_downscaleRatio,
            (m_currentBbox.y() - m_roiOffsetY) * m_downscaleRatio,
            m_currentBbox.width() * m_downscaleRatio,
            m_currentBbox.height() * m_downscaleRatio
        );
        
        // 验证bbox在跟踪图像内
        int trackW = trackMat.cols;
        int trackH = trackMat.rows;
        if (bboxInTrack.x < 0 || bboxInTrack.y < 0 || 
            bboxInTrack.x + bboxInTrack.width > trackW ||
            bboxInTrack.y + bboxInTrack.height > trackH) {
            // bbox超出边界，需要重新初始化
            qCWarning(softwareAITracker) << "Bbox outside tracking area, reinitializing tracker";
            
            // 重建跟踪器
            cv::Ptr<cv::Tracker> newTracker;
            if (m_trackerType == TrackerType::KCF) {
                newTracker = cv::TrackerKCF::create();
            } else {
                newTracker = cv::TrackerCSRT::create();
            }
            
            // 调整bbox到有效范围内
            bboxInTrack.x = qBound(0.0, bboxInTrack.x, static_cast<double>(trackW - bboxInTrack.width));
            bboxInTrack.y = qBound(0.0, bboxInTrack.y, static_cast<double>(trackH - bboxInTrack.height));
            
            try {
                newTracker->init(trackMat, bboxInTrack);
                delete trackerPtr;
                m_tracker = new cv::Ptr<cv::Tracker>(newTracker);
                trackerPtr = static_cast<cv::Ptr<cv::Tracker>*>(m_tracker);
            } catch (const cv::Exception& e) {
                qCWarning(softwareAITracker) << "Failed to reinitialize tracker:" << e.what();
                success = false;
            }
        }
        
        // 在降采样图像上运行跟踪
        try {
            success = (*trackerPtr)->update(trackMat, updatedRect);
            
            if (success) {
                // 坐标转换：降采样坐标 → ROI坐标 → 全图坐标
                updatedRect.x = updatedRect.x / m_downscaleRatio + m_roiOffsetX;
                updatedRect.y = updatedRect.y / m_downscaleRatio + m_roiOffsetY;
                updatedRect.width = updatedRect.width / m_downscaleRatio;
                updatedRect.height = updatedRect.height / m_downscaleRatio;
            }
        } catch (const cv::Exception& e) {
            qCWarning(softwareAITracker) << "Tracker update exception:" << e.what();
            success = false;
        }
    } else {
        // 不使用ROI，直接在全图上跟踪
        try {
            success = (*trackerPtr)->update(cvFrame, updatedRect);
        } catch (const cv::Exception& e) {
            qCWarning(softwareAITracker) << "Tracker update exception:" << e.what();
            success = false;
        }
    }
    
    qint64 trackerTime = perfTimer.elapsed();
    
    if (success) {
        // Update current bbox
        m_currentBbox = QRectF(static_cast<double>(updatedRect.x), 
                               static_cast<double>(updatedRect.y), 
                               static_cast<double>(updatedRect.width), 
                               static_cast<double>(updatedRect.height));
        m_lostFrameCount = 0;
        
        // 跟踪成功时逐渐恢复正常ROI扩展系数（平滑过渡）
        if (m_dynamicRoiExpandRatio > ROI_EXPAND_RATIO_BASE) {
            m_dynamicRoiExpandRatio = qMax(ROI_EXPAND_RATIO_BASE, 
                                           m_dynamicRoiExpandRatio - 0.1f);
        }
        
        // 准备目标信息（在锁内）
        AITrackingTargetInfo target;
        target.pos_x = static_cast<quint16>(m_currentBbox.x());
        target.pos_y = static_cast<quint16>(m_currentBbox.y());
        target.pos_width = static_cast<quint16>(m_currentBbox.width());
        target.pos_height = static_cast<quint16>(m_currentBbox.height());
        target.targetType = AITargetType::Arbitrary;
        target.trackStatus = AITrackStatusCode::NormalArbitrary;
        
        // 计算云台命令所需的数据（在锁内）
        QRectF targetBox = m_currentBbox;
        
        // 释放锁后发射信号和计算云台命令（避免在锁内发射信号）
        locker.unlock();

        // 性能日志（每30帧输出一次）
        static int frameCount = 0;
        static qint64 sumTotal = 0, sumConvert = 0, sumTracker = 0, sumLock = 0, sumRoi = 0;

        qint64 totalTime = totalTimer.elapsed();
        sumTotal += totalTime;
        sumConvert += convertTime;
        sumTracker += trackerTime;
        sumLock += lockTime1;
        sumRoi += roiTime;
        
        // 记录处理时间（用于数据记录）
        m_lastFrameProcessingTime = static_cast<float>(totalTime);

        if (++frameCount % 30 == 0) {
            int actualW = static_cast<int>(m_lastRoi.width() * m_downscaleRatio);
            int actualH = static_cast<int>(m_lastRoi.height() * m_downscaleRatio);
            qCInfo(softwareAITracker) << "[PERF] 30帧平均耗时:"
                                      << "总计=" << (sumTotal/30.0) << "ms"
                                      << "锁检查=" << (sumLock/30.0) << "ms"
                                      << "图像转换=" << (sumConvert/30.0) << "ms"
                                      << "ROI+缩放=" << (sumRoi/30.0) << "ms"
                                      << "跟踪器=" << (sumTracker/30.0) << "ms"
                                      << "实际处理=" << actualW << "x" << actualH
                                      << "缩放比=" << QString::number(m_downscaleRatio, 'f', 2)
                                      << "跟踪器类型=" << (m_trackerType == TrackerType::KCF ? "KCF" : "CSRT");
            sumTotal = sumConvert = sumTracker = sumLock = sumRoi = 0;
        }

        emit trackingTargetUpdated(target);
        calculateAndSendGimbalCommand(targetBox);
        
    } else {
        // Tracking failed for this frame
        m_lostFrameCount++;
        
        // 快速动态扩展ROI：首次丢帧就大幅扩展，加速搜索
        float expandIncrease = 1.0f + m_lostFrameCount * 0.5f;
        m_dynamicRoiExpandRatio = qMin(ROI_EXPAND_RATIO_BASE + expandIncrease, ROI_EXPAND_RATIO_MAX);
        
        if (m_lostFrameCount <= 5 || m_lostFrameCount % 10 == 0) {
            qCInfo(softwareAITracker) << "跟踪丢帧:" << m_lostFrameCount 
                                      << "动态扩展ROI系数:" << m_dynamicRoiExpandRatio;
        }
        
        // 丢帧时逐渐减速云台
        m_smoothedPanSpeed *= 0.85f;
        m_smoothedTiltSpeed *= 0.85f;
        
        if (qAbs(m_smoothedPanSpeed) > 0.5f || qAbs(m_smoothedTiltSpeed) > 0.5f) {
            locker.unlock();
            emit requestSetGimbalSpeed(m_cameraId, m_smoothedPanSpeed, m_smoothedTiltSpeed);
            locker.relock();
        }
        
        if (m_lostFrameCount >= MAX_LOST_FRAMES) {
            qCWarning(softwareAITracker) << "Tracking lost after" << MAX_LOST_FRAMES << "frames";
            setState(AITrackingState::TrackingLost);
            
            // 跟踪丢失后立即停止云台
            m_smoothedPanSpeed = 0.0f;
            m_smoothedTiltSpeed = 0.0f;
            m_lastPanSpeed = 0.0f;
            m_lastTiltSpeed = 0.0f;
            
            locker.unlock();
            emit requestSetGimbalSpeed(m_cameraId, 0.0f, 0.0f);
            emit trackingLost();
        }
    }
}

// ========== 姿态反馈 ==========

void SoftwareAITracker::onAttitudeFeedback(float pitch, float yaw, float roll)
{
    QMutexLocker locker(&m_mutex);
    
    // 更新当前姿态（来自0x25姿态流）
    m_pitchCur = pitch;
    m_yawCur = yaw;
    m_rollCur = roll;
}

void SoftwareAITracker::onAttitudeFeedbackWithVelocity(float pitch, float yaw, float roll,
                                                        float pitchVel, float yawVel, float rollVel)
{
    QMutexLocker locker(&m_mutex);
    
    // 更新当前姿态
    m_pitchCur = pitch;
    m_yawCur = yaw;
    m_rollCur = roll;
    
    // 更新角速度反馈
    m_pitchVelCur = pitchVel;
    m_yawVelCur = yawVel;
    m_rollVelCur = rollVel;
    m_hasVelocityFeedback = true;
    
    // 速度标定日志：比较发送的速度命令与实际角速度
    static int logCounter = 0;
    if (m_state == AITrackingState::Tracking && ++logCounter % 30 == 0) {
        // 每30帧打印一次标定信息
        float expectedYawVel = m_lastPanSpeed * SPEED_TO_DEG_PER_SEC;
        float expectedPitchVel = m_lastTiltSpeed * SPEED_TO_DEG_PER_SEC;
        
        qCDebug(softwareAITracker) << "[CALIBRATION] 速度标定:"
                                    << "发送Pan=" << m_lastPanSpeed
                                    << "期望Yaw°/s=" << expectedYawVel
                                    << "实际Yaw°/s=" << yawVel
                                    << "| 发送Tilt=" << m_lastTiltSpeed
                                    << "期望Pitch°/s=" << expectedPitchVel
                                    << "实际Pitch°/s=" << pitchVel;
    }
}

// ========== 私有方法 ==========

void SoftwareAITracker::setState(AITrackingState newState)
{
    if (m_state != newState) {
        m_state = newState;
        emit trackingStateChanged(newState);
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
    // 1. 检查格式，如果不是RGB888则转换（应在视频源处预处理）
    const QImage* sourceImage = &image;
    QImage converted;

    if (image.format() != QImage::Format_RGB888) {
        // 格式转换耗时，建议在CameraCodec中统一提供RGB888格式
        converted = image.convertToFormat(QImage::Format_RGB888);
        sourceImage = &converted;
    }

    // 2. 使用浅拷贝创建Mat（直接引用QImage数据）
    cv::Mat mat(sourceImage->height(), sourceImage->width(), CV_8UC3,
                const_cast<uchar*>(sourceImage->bits()),
                static_cast<size_t>(sourceImage->bytesPerLine()));

    // 3. OpenCV跟踪器需要BGR格式，执行颜色空间转换
    // cvtColor会创建新Mat，无需额外clone
    cv::Mat result;
    cv::cvtColor(mat, result, cv::COLOR_RGB2BGR);

    return result;
}

// ========== 云台控制（速度模式） ==========

/**
 * @brief 角度误差转速度值（平方根映射，优化小误差响应）
 * 
 * 映射策略：
 * - 死区 (|err| < 0.5°): 速度=0，目标在中心附近，保持稳定
 * - 非线性区 (0.5° < |err| < 15°): 使用平方根映射，小误差时速度衰减更快
 * - 饱和区 (|err| > 15°): 全速追踪
 * 
 * 平方根映射的优势：
 * - 大误差时速度高（快速追踪）
 * - 接近中心时速度快速下降（减少超调）
 * - 比线性映射更平滑的减速过程
 * 
 * @param errorDeg 角度误差（度），正=目标在右/上，负=目标在左/下
 * @return 速度值 (-70 ~ 70)
 */
/**
 * @brief P控制部分：误差→基础速度（支持自定义死区）
 * 
 * @param errorDeg 角度误差（度）
 * @param deadZone 死区大小（度）
 * @return 速度值
 */
float SoftwareAITracker::errorToSpeed(float errorDeg, float deadZone) const
{
    float absErr = qAbs(errorDeg);
    float speed = 0.0f;
    
    // 使用类常量，便于统一调整
    const float saturation = SPEED_SATURATION_DEG;  // 饱和点（20°）
    const float maxSpeed = SPEED_MAX;               // 最大速度（50）
    
    if (absErr <= deadZone) {
        // 死区：目标已在中心附近，不动（防抖动）
        speed = 0.0f;
    } 
    else if (absErr >= saturation) {
        // 饱和区：全速追踪
        speed = maxSpeed;
    } 
    else {
        // 非线性区：使用平方根映射
        float range = saturation - deadZone;
        float normalizedErr = (absErr - deadZone) / range;  // 0~1
        speed = qSqrt(normalizedErr) * maxSpeed;  // 平方根映射
    }
    
    // 保持方向（符号）
    return (errorDeg > 0) ? speed : -speed;
}

// 兼容旧接口（使用默认死区）
float SoftwareAITracker::errorToSpeed(float errorDeg) const
{
    return errorToSpeed(errorDeg, DEAD_ZONE_YAW);
}

/**
 * @brief 方案4：带预减速的误差转速度（接近死区时提前减速）
 * 
 * 核心思想：在死区外围设置一个"预减速区"，当目标进入此区域时，
 * 提前开始减速，避免因惯性导致的超调和振荡。
 * 
 * 映射策略：
 * - 死区 (|err| < deadZone): 速度=0，目标已在中心
 * - 预减速区 (deadZone < |err| < deadZone + preDecelZone): 
 *   速度从 PRE_DECEL_MIN_FACTOR 线性增加到 PRE_DECEL_MAX_FACTOR
 *   这样在接近死区边缘时速度很小，减少超调
 * - 正常区 (|err| >= deadZone + preDecelZone): 正常平方根映射
 * 
 * @param errorDeg 角度误差（度）
 * @param deadZone 死区大小（度）
 * @param preDecelZone 预减速区宽度（度）
 * @return 速度值 (-SPEED_MAX ~ SPEED_MAX)
 */
float SoftwareAITracker::errorToSpeedWithPreDecel(float errorDeg, float deadZone, float preDecelZone) const
{
    float absErr = qAbs(errorDeg);
    float speed = 0.0f;
    
    const float saturation = SPEED_SATURATION_DEG;
    const float maxSpeed = SPEED_MAX;
    
    // 预减速区边界
    float preDecelStart = deadZone;                    // 预减速区起点（死区边缘）
    float preDecelEnd = deadZone + preDecelZone;       // 预减速区终点（正常区起点）
    
    if (absErr <= deadZone) {
        // 死区：目标已在中心附近，不动
        speed = 0.0f;
    }
    else if (absErr < preDecelEnd) {
        // 预减速区：提前减速，避免超调
        // 在此区域内，速度从 MIN_FACTOR 线性增加到 MAX_FACTOR
        float t = (absErr - preDecelStart) / preDecelZone;  // 0~1，0=死区边缘，1=正常区边缘
        float factor = PRE_DECEL_MIN_FACTOR + t * (PRE_DECEL_MAX_FACTOR - PRE_DECEL_MIN_FACTOR);
        
        // 计算正常区边缘的速度（作为参考）
        float normalizedErr = preDecelZone / (saturation - deadZone);
        float normalSpeed = qSqrt(normalizedErr) * maxSpeed;
        
        // 预减速区速度 = 参考速度 × 衰减系数
        speed = normalSpeed * factor;
    }
    else if (absErr >= saturation) {
        // 饱和区：全速追踪
        speed = maxSpeed;
    }
    else {
        // 正常区：平方根映射
        float range = saturation - deadZone;
        float normalizedErr = (absErr - deadZone) / range;
        speed = qSqrt(normalizedErr) * maxSpeed;
    }
    
    // 保持方向（符号）
    return (errorDeg > 0) ? speed : -speed;
}

/**
 * @brief 速度控制：计算并发送云台速度命令
 * 
 * 核心思想：
 * - 根据目标偏离中心的角度计算速度
 * - 误差大→速度大（快速追踪），误差小→速度小（精细调整）
 * - 目标在中心时速度为0，云台自动停止
 * - 不需要"等待到位"，可持续高频发送命令
 */
void SoftwareAITracker::calculateAndSendSpeedCommand(const QRectF& targetBox)
{
    if (m_videoSize.isEmpty()) {
        return;
    }

    // 1. 计算目标中心位置
    QPointF targetCenter = targetBox.center();
    QPointF frameCenter(m_videoSize.width() / 2.0, m_videoSize.height() / 2.0);
    
    // 目标位置低通滤波：减少跟踪器噪声导致的云台抖动
    if (!m_targetSmootherInitialized) {
        // 首次初始化
        m_smoothedTargetX = targetCenter.x();
        m_smoothedTargetY = targetCenter.y();
        m_targetSmootherInitialized = true;
    } else {
        // 低通滤波：smoothed = alpha * raw + (1 - alpha) * smoothed_prev
        m_smoothedTargetX = TARGET_SMOOTH_ALPHA * targetCenter.x() + (1.0f - TARGET_SMOOTH_ALPHA) * m_smoothedTargetX;
        m_smoothedTargetY = TARGET_SMOOTH_ALPHA * targetCenter.y() + (1.0f - TARGET_SMOOTH_ALPHA) * m_smoothedTargetY;
    }
    
    // 使用平滑后的目标位置
    float smoothedX = m_smoothedTargetX;
    float smoothedY = m_smoothedTargetY;
    
    // 一阶速度预测：预测目标未来位置
    float predictedX = smoothedX;
    float predictedY = smoothedY;
    
    qint64 currentTime = QDateTime::currentMSecsSinceEpoch();
    if (m_enablePrediction && m_lastControlTime > 0) {
        float dt = (currentTime - m_lastControlTime) / 1000.0f;
        if (dt > 0.001f && dt < 0.2f) {
            // 计算目标速度（像素/秒）- 使用平滑后的位置
            m_targetVelX = (smoothedX - m_lastTargetX) / dt;
            m_targetVelY = (smoothedY - m_lastTargetY) / dt;
            
            // 预测未来位置（用于云台控制）
            predictedX = smoothedX + m_targetVelX * PREDICT_TIME;
            predictedY = smoothedY + m_targetVelY * PREDICT_TIME;
        }
    }
    
    // 更新历史目标位置（使用平滑后的位置）
    m_lastTargetX = smoothedX;
    m_lastTargetY = smoothedY;
    
    // 使用预测位置计算误差
    float offsetX = predictedX - frameCenter.x();  // 正=目标在右
    float offsetY = predictedY - frameCenter.y();  // 正=目标在下

    // 2. 像素偏移 → 角度误差
    // 使用 GimbalLimits 中的 FOV 参数
    CameraFOV fov = GimbalLimits::forA8MiniFOV();
    float hfov = fov.horizontal_deg;  // 81°
    float vfov = fov.vertical_deg;    // 39°

    // 归一化到 [-1, 1]，然后乘以半视场角得到角度误差
    float errYaw = (offsetX / frameCenter.x()) * (hfov / 2.0f);
    // Y轴反向：画面Y向下为正，但云台pitch向上为正
    float errPitch = -(offsetY / frameCenter.y()) * (vfov / 2.0f);

    // 3. PID控制：P项（比例） + I项（积分） + D项（微分）

    float panSpeedP = 0.0f;
    float tiltSpeedP = 0.0f;

    if (m_enableHybridControl) {
        // 方案4：P项使用带预减速的误差转速度函数
        // 接近死区时提前减速，避免超调振荡
        panSpeedP = errorToSpeedWithPreDecel(errYaw, DEAD_ZONE_YAW, PRE_DECEL_ZONE_YAW);
        tiltSpeedP = errorToSpeedWithPreDecel(errPitch, DEAD_ZONE_PITCH, PRE_DECEL_ZONE_PITCH);
    } else {
        // 对照组：纯比例(P)控制，无死区，无预减速
        // 直接使用平方根映射
        panSpeedP = errorToSpeed(errYaw);
        tiltSpeedP = errorToSpeed(errPitch);
    }

    // I项和D项：基于误差变化
    float panSpeedI = 0.0f;
    float tiltSpeedI = 0.0f;
    float panSpeedD = 0.0f;
    float tiltSpeedD = 0.0f;

    // 只有启用混合闭环控制时才使用I和D项
    if (m_enableHybridControl && m_lastControlTime > 0) {
        float dt = (currentTime - m_lastControlTime) / 1000.0f;  // 秒
        if (dt > 0.001f && dt < 0.5f) {  // 有效范围：1ms ~ 500ms
            // D项：误差变化率（减少超调）
            // 【优化】增大D项限幅：从±10增大到±20，允许更大的微分阻尼
            float dErrYaw = (errYaw - m_lastErrYaw) / dt;
            float dErrPitch = (errPitch - m_lastErrPitch) / dt;
            panSpeedD = qBound(-20.0f, KD_YAW * dErrYaw, 20.0f);
            tiltSpeedD = qBound(-20.0f, KD_PITCH * dErrPitch, 20.0f);
            
            // I项：误差积分（消除稳态误差）
            // 【优化】更温和的积分清零策略：接近死区时才清零，避免过早清零导致稳态误差

            // Yaw轴积分项处理
            const float PRE_DEAD_ZONE_YAW = DEAD_ZONE_YAW * 1.5f;  // 【优化】从3倍改为1.5倍死区
            if (qAbs(errYaw) > PRE_DEAD_ZONE_YAW + 1.0f) {
                // 远离死区：正常累积积分项
                m_integralYaw += errYaw * dt;
                m_integralYaw = qBound(-INTEGRAL_MAX, m_integralYaw, INTEGRAL_MAX);
            } else if (qAbs(errYaw) > DEAD_ZONE_YAW) {
                // 接近死区（预减速区）：温和衰减积分项，避免超调
                m_integralYaw *= 0.6f;  // 【优化】从0.2改为0.6，更温和的衰减
                if (qAbs(m_integralYaw) < 0.02f) {
                    m_integralYaw = 0.0f;
                }
            } else {
                // 死区内：立即清零
                m_integralYaw = 0.0f;
            }

            // Pitch轴积分项处理
            const float PRE_DEAD_ZONE_PITCH = DEAD_ZONE_PITCH * 1.5f;  // 【优化】从3倍改为1.5倍死区
            if (qAbs(errPitch) > PRE_DEAD_ZONE_PITCH + 1.0f) {
                // 远离死区：正常累积积分项
                m_integralPitch += errPitch * dt;
                m_integralPitch = qBound(-INTEGRAL_MAX, m_integralPitch, INTEGRAL_MAX);
            } else if (qAbs(errPitch) > DEAD_ZONE_PITCH) {
                // 接近死区（预减速区）：温和衰减积分项，避免超调
                m_integralPitch *= 0.6f;  // 【优化】从0.2改为0.6，更温和的衰减
                if (qAbs(m_integralPitch) < 0.02f) {
                    m_integralPitch = 0.0f;
                }
            } else {
                // 死区内：立即清零
                m_integralPitch = 0.0f;
            }
            
            panSpeedI = KI_YAW * m_integralYaw;
            tiltSpeedI = KI_PITCH * m_integralPitch;
        }
    }
    
    // 更新历史误差
    m_lastErrYaw = errYaw;
    m_lastErrPitch = errPitch;
    m_lastControlTime = currentTime;
    
    // 合成PID输出
    float rawPanSpeed = qBound(-SPEED_MAX, panSpeedP + panSpeedI + panSpeedD, SPEED_MAX);
    float rawTiltSpeed = qBound(-SPEED_MAX, tiltSpeedP + tiltSpeedI + tiltSpeedD, SPEED_MAX);

    // 误差在死区内时，直接停止云台（仅在启用混合闭环控制时）
    bool inDeadZone = false;
    if (m_enableHybridControl) {
        inDeadZone = (qAbs(errYaw) < DEAD_ZONE_YAW && qAbs(errPitch) < DEAD_ZONE_PITCH);
        if (inDeadZone) {
            rawPanSpeed = 0.0f;
            rawTiltSpeed = 0.0f;
            // 同时清零积分项，避免累积
            m_integralYaw = 0.0f;
            m_integralPitch = 0.0f;
            // 立即清零平滑状态，避免滞后导致的超调
            m_smoothedPanSpeed = 0.0f;
            m_smoothedTiltSpeed = 0.0f;
        }
    }
    
    // 速度平滑：低通滤波减少抖动（仅在启用混合闭环控制时应用）
    // 公式：smoothed = alpha * raw + (1 - alpha) * smoothed_prev
    if (!inDeadZone && m_enableHybridControl) {
        m_smoothedPanSpeed = SPEED_SMOOTH_ALPHA * rawPanSpeed + (1.0f - SPEED_SMOOTH_ALPHA) * m_smoothedPanSpeed;
        m_smoothedTiltSpeed = SPEED_SMOOTH_ALPHA * rawTiltSpeed + (1.0f - SPEED_SMOOTH_ALPHA) * m_smoothedTiltSpeed;
    } else if (!m_enableHybridControl) {
        // 对照组：不使用速度平滑
        m_smoothedPanSpeed = rawPanSpeed;
        m_smoothedTiltSpeed = rawTiltSpeed;
    }
    
    float panSpeed = m_smoothedPanSpeed;
    float tiltSpeed = m_smoothedTiltSpeed;
    
    // 速度输出死区：小速度直接归零，避免云台持续微调
    if (qAbs(panSpeed) < SPEED_OUTPUT_DEAD_ZONE) {
        panSpeed = 0.0f;
    }
    if (qAbs(tiltSpeed) < SPEED_OUTPUT_DEAD_ZONE) {
        tiltSpeed = 0.0f;
    }
    
    // 限位保护检测（移到数据记录之前，以便正确记录is_at_limit字段）
    GimbalLimits limits = GimbalLimits::forA8Mini();
    float effectiveMinYaw = limits.yaw_min_raw + m_softMargin;
    float effectiveMaxYaw = limits.yaw_max_raw - m_softMargin;
    float effectiveMinPitch = limits.pitch_min_raw + m_softMargin;
    float effectiveMaxPitch = limits.pitch_max_raw - m_softMargin;
    
    bool yawAtLimit = (m_yawCur <= effectiveMinYaw && panSpeed < 0) ||
                      (m_yawCur >= effectiveMaxYaw && panSpeed > 0);
    bool pitchAtLimit = (m_pitchCur <= effectiveMinPitch && tiltSpeed < 0) ||
                        (m_pitchCur >= effectiveMaxPitch && tiltSpeed > 0);
    
    if (yawAtLimit || pitchAtLimit) {
        emit gimbalLimitReached(yawAtLimit, pitchAtLimit);
    }
    
    // 论文数据记录（移到这里：确保每一帧都被记录，不再受速度去重检查影响）
    if (m_dataLogger) {
        float errorMagnitude = qSqrt(errYaw*errYaw + errPitch*errPitch);
        
        TrackingDataLogger::TrackingLogEntry entry;
        entry.timestamp_ms = 0;
        
        entry.error_yaw_deg = errYaw;
        entry.error_pitch_deg = errPitch;
        entry.error_total_deg = errorMagnitude;
        entry.speed_pan = panSpeed;
        entry.speed_tilt = tiltSpeed;
        entry.target_center_x = targetCenter.x();
        entry.target_center_y = targetCenter.y();
        entry.gimbal_yaw = m_yawCur;
        entry.gimbal_pitch = m_pitchCur;
        entry.actual_yaw_vel = m_yawVelCur;
        entry.actual_pitch_vel = m_pitchVelCur;
        
        // PID各项输出
        entry.pid_p_yaw = panSpeedP;
        entry.pid_i_yaw = panSpeedI;
        entry.pid_d_yaw = panSpeedD;
        entry.pid_p_pitch = tiltSpeedP;
        entry.pid_i_pitch = tiltSpeedI;
        entry.pid_d_pitch = tiltSpeedD;
        entry.speed_pan_raw = rawPanSpeed;
        entry.speed_tilt_raw = rawTiltSpeed;
        
        // 目标尺寸和位置
        entry.target_width = targetBox.width();
        entry.target_height = targetBox.height();
        entry.target_smoothed_x = smoothedX;
        entry.target_smoothed_y = smoothedY;
        entry.target_predicted_x = predictedX;
        entry.target_predicted_y = predictedY;
        entry.target_velocity_x = m_targetVelX;
        entry.target_velocity_y = m_targetVelY;
        
        // 跟踪状态
        entry.tracking_state = static_cast<quint8>(m_state);
        entry.lost_frame_count = m_lostFrameCount;
        entry.is_in_deadzone = inDeadZone;
        entry.is_at_limit = (yawAtLimit || pitchAtLimit);
        
        // ROI和性能
        if (m_useRoiTracking) {
            entry.roi_x = m_lastRoi.x();
            entry.roi_y = m_lastRoi.y();
            entry.roi_width = m_lastRoi.width();
            entry.roi_height = m_lastRoi.height();
        } else {
            entry.roi_x = 0;
            entry.roi_y = 0;
            entry.roi_width = m_videoSize.width();
            entry.roi_height = m_videoSize.height();
        }
        entry.roi_expand_ratio = m_dynamicRoiExpandRatio;
        entry.downscale_ratio = m_downscaleRatio;
        entry.tracker_type = (m_trackerType == TrackerType::KCF) ? 1 : 0;
        entry.frame_processing_time_ms = m_lastFrameProcessingTime;
        
        // 实验模式标记
        entry.experiment_mode = m_useRoiTracking ? 0 : 1;
        entry.hybrid_control_enabled = m_enableHybridControl ? 1 : 0;
        
        // 视频流信息
        entry.video_width = m_videoSize.width();
        entry.video_height = m_videoSize.height();
        entry.frame_center_x = frameCenter.x();
        entry.frame_center_y = frameCenter.y();
        
        m_dataLogger->logTrackingData(entry);
    }

    // 4. 速度去重：避免发送相同的速度命令
    // 只有速度变化超过阈值才发送（减少通信负载）
    const float SPEED_CHANGE_THRESHOLD = 1.5f;  // 减小阈值，确保停止命令能发送
    float deltaPan = qAbs(panSpeed - m_lastPanSpeed);
    float deltaTilt = qAbs(tiltSpeed - m_lastTiltSpeed);
    
    // 如果当前是停止命令（速度为0），且上次不是停止，必须发送
    bool needStop = (panSpeed == 0.0f && tiltSpeed == 0.0f) && 
                    (m_lastPanSpeed != 0.0f || m_lastTiltSpeed != 0.0f);
    
    if (!needStop && deltaPan < SPEED_CHANGE_THRESHOLD && deltaTilt < SPEED_CHANGE_THRESHOLD) {
        // 速度变化太小且不是停止命令，跳过发送但数据已记录
        return;
    }

    // 5. 发送速度命令
    emit requestSetGimbalSpeed(m_cameraId, panSpeed, tiltSpeed);

    // 6. 更新历史值
    m_lastPanSpeed = panSpeed;
    m_lastTiltSpeed = tiltSpeed;
}

// 保留旧的角度控制函数作为备用（暂时不用）
void SoftwareAITracker::calculateAndSendGimbalCommand(const QRectF& targetBox)
{
    // 现在使用速度控制，直接调用新函数
    calculateAndSendSpeedCommand(targetBox);
}


void SoftwareAITracker::applyAngleLimits(float& yaw, float& pitch, LimitStatus& status)
{
    // 使用 GimbalLimits 中的限位参数
    GimbalLimits limits = GimbalLimits::forA8Mini();

    float effectiveMinYaw = limits.yaw_min_raw + m_softMargin;
    float effectiveMaxYaw = limits.yaw_max_raw - m_softMargin;
    float effectiveMinPitch = limits.pitch_min_raw + m_softMargin;
    float effectiveMaxPitch = limits.pitch_max_raw - m_softMargin;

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

// ========== 论文数据记录功能 ==========

void SoftwareAITracker::setDataLoggingEnabled(bool enable, const QString& filePath)
{
    if (m_dataLogger) {
        m_dataLogger->setDataLoggingEnabled(enable, filePath);
    }
}

bool SoftwareAITracker::saveTrackingDataToCSV()
{
    if (m_dataLogger) {
        return m_dataLogger->saveDataToCSV();
    }
    return false;
}

int SoftwareAITracker::getLoggedDataCount() const
{
    if (m_dataLogger) {
        return m_dataLogger->getLoggedDataCount();
    }
    return 0;
}

} // namespace RCS
