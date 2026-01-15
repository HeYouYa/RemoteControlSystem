#include "CameraTrackingController.h"
#include "../../ai/AITrackingService.h"
#include "../../ai/SoftwareAITracker.h"
#include "GimbalController.h"
#include "../../../application/log/LogManager.h"
#include "../../../application/error/ErrorManager.h"

#include <QDebug>
#include <QTimer>

namespace RCS {

static const char* TAG = "[CameraTrackingController]";

// ==================== 构造/析构 ====================

CameraTrackingController::CameraTrackingController(quint8 cameraId, QObject* parent)
    : QObject(parent)
    , m_cameraId(cameraId)
{
    qDebug() << TAG << "创建跟踪控制器，相机ID:" << cameraId;
}

CameraTrackingController::~CameraTrackingController()
{
    disconnectAISignals();
    qDebug() << TAG << "销毁跟踪控制器，相机ID:" << m_cameraId;
}

// ==================== 依赖注入 ====================

void CameraTrackingController::setAITrackingService(AITrackingService* service)
{
    // 先断开旧连接
    disconnectAISignals();
    
    m_aiTrackingService = service;
    
    // 连接新服务
    if (m_aiTrackingService) {
        connectAISignals();
        qDebug() << TAG << "AI跟踪服务已设置，相机ID:" << m_cameraId;
    }
}

void CameraTrackingController::setGimbalController(GimbalController* controller)
{
    m_gimbalController = controller;
}

// ==================== 配置 ====================

void CameraTrackingController::setConfig(const Config& config)
{
    m_config = config;
    m_videoSize = parseResolution(config.resolution);
}

QSize CameraTrackingController::parseResolution(const QString& resolution) const
{
    if (!resolution.isEmpty()) {
        QStringList parts = resolution.split('x');
        if (parts.size() == 2) {
            return QSize(parts[0].toInt(), parts[1].toInt());
        }
    }
    return QSize(1920, 1080);  // 默认尺寸
}

// ==================== 状态查询 ====================

bool CameraTrackingController::hasAITracker() const
{
    return m_aiTrackingService && m_aiTrackingService->hasTracker(m_cameraId);
}

// ==================== 跟踪控制 ====================

bool CameraTrackingController::startTracking(const QRectF& bbox, bool centerFirst)
{
    // 检查AI跟踪服务
    if (!m_aiTrackingService) {
        qWarning() << TAG << "AI跟踪服务未设置，相机ID:" << m_cameraId;
        emit trackingError("AI跟踪服务未设置");
        return false;
    }
    
    // 检查是否有跟踪器
    if (!m_aiTrackingService->hasTracker(m_cameraId)) {
        qWarning() << TAG << "AI跟踪器未注册，相机ID:" << m_cameraId;
        emit trackingError("AI跟踪器未注册");
        return false;
    }
    
    qDebug() << TAG << "启动跟踪，相机ID:" << m_cameraId 
             << "bbox:" << bbox << "videoSize:" << m_videoSize
             << "centerFirst:" << centerFirst;
    
    // ⭐ 目标自动居中功能
    QRectF finalBbox = bbox;
    if (centerFirst) {
        QRectF adjustedBbox;
        if (performCentering(bbox, adjustedBbox)) {
            finalBbox = adjustedBbox;
            qDebug() << TAG << "✅ 目标居中完成，调整后bbox:" << finalBbox;
            
            // ⭐ 居中完成后立即发出跟踪更新信号，让UI框立即移动到新位置
            TrackingTarget initialTarget;
            initialTarget.boundingBox = finalBbox;
            initialTarget.trackStatus = static_cast<quint8>(AITrackStatusCode::NormalArbitrary);
            emit trackingUpdated(initialTarget);
            qDebug() << TAG << "📍 已发出初始跟踪框位置更新信号";
        } else {
            qWarning() << TAG << "⚠️ 目标居中失败，继续使用原始bbox";
            // 不中断，继续使用原始bbox
        }
    }
    
    bool success = m_aiTrackingService->startTracking(m_cameraId, finalBbox, m_videoSize);
    
    if (success) {
        m_isTracking = true;
        m_trackingBox = finalBbox;
        emit trackingStateChanged(true);
    } else {
        emit trackingError("启动跟踪失败");
    }
    
    return success;
}

bool CameraTrackingController::startTrackingWithFrame(const QRectF& bbox, const QImage& initFrame, bool centerFirst)
{
    // 检查AI跟踪服务
    if (!m_aiTrackingService) {
        qWarning() << TAG << "AI跟踪服务未设置，相机ID:" << m_cameraId;
        emit trackingError("AI跟踪服务未设置");
        return false;
    }
    
    // 检查是否有跟踪器
    if (!m_aiTrackingService->hasTracker(m_cameraId)) {
        qWarning() << TAG << "AI跟踪器未注册，相机ID:" << m_cameraId;
        emit trackingError("AI跟踪器未注册");
        return false;
    }
    
    qDebug() << TAG << "启动跟踪（带帧），相机ID:" << m_cameraId 
             << "bbox:" << bbox << "videoSize:" << m_videoSize
             << "frameSize:" << initFrame.size()
             << "centerFirst:" << centerFirst;
    
    // 目标自动居中功能
    QRectF finalBbox = bbox;
    bool centered = false;
    if (centerFirst) {
        QRectF adjustedBbox;
        if (performCentering(bbox, adjustedBbox)) {
            finalBbox = adjustedBbox;
            centered = true;
            qDebug() << TAG << "✅ 目标居中完成，调整后bbox:" << finalBbox;
            
            // ⭐ 居中完成后立即发出跟踪更新信号，让UI框立即移动到新位置
            TrackingTarget initialTarget;
            initialTarget.boundingBox = finalBbox;
            initialTarget.trackStatus = static_cast<quint8>(AITrackStatusCode::NormalArbitrary);
            emit trackingUpdated(initialTarget);
            qDebug() << TAG << "📍 已发出初始跟踪框位置更新信号";
        } else {
            qWarning() << TAG << "⚠️ 目标居中失败，继续使用原始bbox";
            // 不中断，继续使用原始bbox
        }
    }
    
    // - 如果已居中：使用不带帧的 startTracking，让跟踪器等待下一帧
    // - 如果未居中：使用带帧的 startTrackingWithFrame
    bool success;
    if (centered) {
        // 居中后，原始帧已过时，使用流中的下一帧初始化
        qDebug() << TAG << "📷 居中后使用视频流下一帧初始化跟踪器";
        success = m_aiTrackingService->startTracking(m_cameraId, finalBbox, m_videoSize);
    } else {
        // 未居中或居中失败，使用原始帧
        success = m_aiTrackingService->startTrackingWithFrame(m_cameraId, finalBbox, m_videoSize, initFrame);
    }
    
    if (success) {
        m_isTracking = true;
        m_trackingBox = finalBbox;
        emit trackingStateChanged(true);
    } else {
        emit trackingError("启动跟踪失败");
    }
    
    return success;
}

bool CameraTrackingController::stopTracking()
{
    qDebug() << TAG << "停止跟踪，相机ID:" << m_cameraId;
    
    // 先更新本地状态
    m_isTracking = false;
    m_trackingBox = QRectF();
    
    // 如果有AI跟踪服务，通知它停止
    if (m_aiTrackingService && m_aiTrackingService->hasTracker(m_cameraId)) {
        bool success = m_aiTrackingService->stopTracking(m_cameraId);
        emit trackingStateChanged(false);
        emit trackingLost();
        return success;
    }
    
    emit trackingStateChanged(false);
    emit trackingLost();
    return true;
}

// ==================== AI跟踪器管理 ====================

bool CameraTrackingController::registerAITracker(const AITrackingConfig& config)
{
    // 检查AITrackingService是否可用
    if (!m_aiTrackingService) {
        if (config.enabled) {
            qWarning() << TAG << "AITrackingService未设置，无法注册AI跟踪器:" << m_cameraId;
        }
        return false;
    }
    
    // 检查当前是否已有跟踪器
    bool hasExistingTracker = m_aiTrackingService->hasTracker(m_cameraId);
    
    // 如果配置禁用，注销现有跟踪器
    if (!config.enabled) {
        if (hasExistingTracker) {
            qDebug() << TAG << "AI跟踪已禁用，注销跟踪器:" << m_cameraId;
            m_aiTrackingService->unregisterTracker(m_cameraId);
            
            if (m_logManager) {
                m_logManager->logDevice(QString::number(m_cameraId), "camera", "ai_tracker_unregistered",
                                       LogLevel::Info, "AI跟踪器已注销（配置禁用）");
            }
        }
        return true;
    }
    
    // 热更新：如果已有跟踪器，先注销再重新注册
    if (hasExistingTracker) {
        qDebug() << TAG << "热更新AI跟踪器配置:" << m_cameraId;
        m_aiTrackingService->unregisterTracker(m_cameraId);
    }
    
    // 更新配置
    m_config.aiConfig = config;
    m_config.aiEnabled = config.enabled;
    
    // 根据类型注册不同的跟踪器
    if (config.type == "hardware") {
        // 验证硬件跟踪器配置有效性
        if (!config.isValid()) {
            qWarning() << TAG << "硬件AI跟踪配置无效，相机:" << m_cameraId
                       << "ip=" << config.aiModuleIp << "port=" << config.aiModulePort;
            return false;
        }
        
        // 注册硬件AI跟踪器
        if (m_aiTrackingService->registerHardwareTracker(m_cameraId, config)) {
            qDebug() << TAG << "硬件AI跟踪器注册成功:" << m_cameraId
                     << "ip=" << config.aiModuleIp << "port=" << config.aiModulePort;
            
            if (m_logManager) {
                m_logManager->logDevice(QString::number(m_cameraId), "camera", "ai_tracker_registered",
                                       LogLevel::Info,
                                       QString("硬件AI跟踪器已注册（%1:%2）")
                                           .arg(config.aiModuleIp)
                                           .arg(config.aiModulePort));
            }
            
            emit aiTrackerRegistered();
            
            // 通知需要设置视频输出模式
            // AI模块必须从相机网口接收视频流，模式2 = 关闭HDMI/CVBS，仅网口输出
            emit videoOutputModeRequired(2);
            
            return true;
        } else {
            qWarning() << TAG << "硬件AI跟踪器注册失败:" << m_cameraId;
            
            if (m_logManager) {
                m_logManager->logDevice(QString::number(m_cameraId), "camera", "ai_tracker_register_failed",
                                       LogLevel::Warning, "硬件AI跟踪器注册失败");
            }
            return false;
        }
    } else if (config.type == "software") {
        // 注册软件跟踪器
        SoftwareTrackingConfig softConfig;
        softConfig.enabled = true;
        softConfig.trackerType = config.trackerType;  // 使用配置文件中的跟踪算法类型
        
        if (m_aiTrackingService->registerSoftwareTracker(m_cameraId, softConfig)) {
            qDebug() << TAG << "软件AI跟踪器注册成功:" << m_cameraId
                     << "trackerType=" << softConfig.trackerType;
            
            if (m_logManager) {
                m_logManager->logDevice(QString::number(m_cameraId), "camera", "ai_tracker_registered",
                                       LogLevel::Info,
                                       QString("软件AI跟踪器已注册（%1）")
                                           .arg(softConfig.trackerType));
            }
            
            emit aiTrackerRegistered();
            return true;
        } else {
            qWarning() << TAG << "软件AI跟踪器注册失败:" << m_cameraId;
            
            if (m_logManager) {
                m_logManager->logDevice(QString::number(m_cameraId), "camera", "ai_tracker_register_failed",
                                       LogLevel::Warning, "软件AI跟踪器注册失败");
            }
            return false;
        }
    } else {
        qWarning() << TAG << "不支持的AI跟踪类型:" << config.type << "相机:" << m_cameraId;
        return false;
    }
}

void CameraTrackingController::unregisterAITracker()
{
    // 先断开视频帧连接
    disconnectVideoFrameSignal();
    
    if (m_aiTrackingService && m_aiTrackingService->hasTracker(m_cameraId)) {
        m_aiTrackingService->unregisterTracker(m_cameraId);
        qDebug() << TAG << "AI跟踪器已注销:" << m_cameraId;
    }
}

// ==================== 视频帧信号连接 ====================

void CameraTrackingController::connectVideoFrameSignal(QObject* videoFrameSignalSource)
{
    if (!videoFrameSignalSource || !m_aiTrackingService) {
        qWarning() << TAG << "无法连接视频帧信号：参数无效";
        return;
    }
    
    // 先断开旧连接
    disconnectVideoFrameSignal();
    
    // 获取软件跟踪器
    m_cachedSoftwareTracker = m_aiTrackingService->getSoftwareTracker(m_cameraId);
    if (m_cachedSoftwareTracker) {
        // ⭐ 关键改动：使用 DirectConnection 连接到过滤器槽
        // 在帧进入队列前检查队列深度，防止无限积压导致内存耗尽
        m_videoFrameConn = connect(videoFrameSignalSource, SIGNAL(frameReady(QImage)),
                                   this, SLOT(onVideoFrameReceived(QImage)),
                                   Qt::DirectConnection);
        
        if (m_videoFrameConn) {
            m_droppedFrameCount = 0;
            m_totalFrameCount = 0;
            qDebug() << TAG << "视频帧信号已连接到过滤器，相机ID:" << m_cameraId
                     << "（带队列深度限制）";
        } else {
            qWarning() << TAG << "视频帧信号连接失败，相机ID:" << m_cameraId;
        }
        return;
    }
    
    // 硬件跟踪器目前不需要视频帧
    qDebug() << TAG << "硬件跟踪器不需要视频帧连接，相机ID:" << m_cameraId;
}

void CameraTrackingController::disconnectVideoFrameSignal()
{
    if (m_videoFrameConn) {
        disconnect(m_videoFrameConn);
        m_videoFrameConn = QMetaObject::Connection();
        
        // 输出丢帧统计
        if (m_totalFrameCount > 0) {
            float dropRate = 100.0f * m_droppedFrameCount / m_totalFrameCount;
            qDebug() << TAG << "视频帧信号连接已断开，相机ID:" << m_cameraId
                     << "总帧数:" << m_totalFrameCount
                     << "丢弃帧数:" << m_droppedFrameCount
                     << "丢帧率:" << QString::number(dropRate, 'f', 1) << "%";
        } else {
            qDebug() << TAG << "视频帧信号连接已断开，相机ID:" << m_cameraId;
        }
    }
    m_cachedSoftwareTracker = nullptr;
}

void CameraTrackingController::onVideoFrameReceived(const QImage& frame)
{
    // ⭐ 帧过滤：在帧进入队列前检查队列深度
    // 此函数在视频解码线程中执行（DirectConnection）
    
    m_totalFrameCount++;
    
    if (!m_cachedSoftwareTracker) {
        return;
    }
    
    // 检查跟踪器是否可以接收新帧
    if (!m_cachedSoftwareTracker->canAcceptFrame()) {
        // 队列已满，丢弃此帧
        m_droppedFrameCount++;
        
        // 每100帧输出一次警告（避免日志刷屏）
        if (m_droppedFrameCount % 100 == 1) {
            qWarning() << TAG << "⚠️ 跟踪器队列已满，丢弃帧，相机ID:" << m_cameraId
                       << "已丢弃:" << m_droppedFrameCount << "帧"
                       << "待处理:" << m_cachedSoftwareTracker->pendingFrameCount() << "帧";
        }
        return;
    }
    
    // 队列未满，增加计数并排队帧
    m_cachedSoftwareTracker->incrementPendingFrameCount();
    
    // 使用 QueuedConnection 将帧排队到跟踪器线程
    // invokeMethod 比直接调用 processFrame 更安全，确保在正确的线程中执行
    QMetaObject::invokeMethod(m_cachedSoftwareTracker, "processFrame",
                              Qt::QueuedConnection,
                              Q_ARG(QImage, frame));
}

// ==================== AI信号处理 ====================

void CameraTrackingController::onAITargetUpdated(quint8 cameraId, const AITrackingTargetInfo& target)
{
    if (cameraId != m_cameraId) return;
    
    // 区分软件跟踪器和硬件跟踪器的坐标处理
    // - 硬件跟踪器：AI模块坐标系与视频流分辨率一致，pos_x/pos_y是中心点，需要转换为左上角
    // - 软件跟踪器：直接使用视频坐标系，pos_x/pos_y是左上角，不需要转换
    if (m_aiTrackingService && m_aiTrackingService->isSoftwareTracker(cameraId)) {
        // 软件跟踪器：直接使用原始坐标（已经是视频坐标系的左上角+宽高）
        m_trackingBox = QRectF(target.pos_x, target.pos_y, target.pos_width, target.pos_height);
    } else {
        // 硬件跟踪器：中心点转换为左上角坐标（坐标系与视频流一致，无需缩放）
        m_trackingBox = target.toVideoRect();
    }
    
    // 转换为TrackingTarget并发出信号
    TrackingTarget trackTarget;
    trackTarget.boundingBox = m_trackingBox;
    trackTarget.trackStatus = static_cast<quint8>(target.trackStatus);
    
    emit trackingUpdated(trackTarget);
}

void CameraTrackingController::onAIStateChanged(quint8 cameraId, AITrackingState state)
{
    if (cameraId != m_cameraId) return;
    
    // 根据AI跟踪状态更新本地状态
    if (state == AITrackingState::Tracking) {
        m_isTracking = true;
    } else if (state == AITrackingState::TrackingLost || 
               state == AITrackingState::TrackingFailed ||
               state == AITrackingState::Idle) {
        m_isTracking = false;
    }
    
    emit trackingStateChanged(m_isTracking);
}

void CameraTrackingController::onAITrackingLost(quint8 cameraId)
{
    if (cameraId != m_cameraId) return;
    
    m_isTracking = false;
    m_trackingBox = QRectF();
    emit trackingLost();
}

void CameraTrackingController::onAITrackerError(quint8 cameraId, const QString& error)
{
    if (cameraId != m_cameraId) return;
    
    qWarning() << TAG << "AI跟踪器错误:" << m_cameraId << error;
    emit trackingError(error);
}

// ==================== 私有方法 ====================

void CameraTrackingController::connectAISignals()
{
    if (!m_aiTrackingService) return;
    
    m_targetConn = connect(m_aiTrackingService, &AITrackingService::trackingTargetUpdated,
                           this, &CameraTrackingController::onAITargetUpdated, 
                           Qt::QueuedConnection);
    
    m_stateConn = connect(m_aiTrackingService, &AITrackingService::trackingStateChanged,
                          this, &CameraTrackingController::onAIStateChanged, 
                          Qt::QueuedConnection);
    
    m_lostConn = connect(m_aiTrackingService, &AITrackingService::trackingLost,
                         this, &CameraTrackingController::onAITrackingLost, 
                         Qt::QueuedConnection);
    
    m_errorConn = connect(m_aiTrackingService, &AITrackingService::trackerError,
                          this, &CameraTrackingController::onAITrackerError, 
                          Qt::QueuedConnection);
}

void CameraTrackingController::disconnectAISignals()
{
    if (m_targetConn) {
        disconnect(m_targetConn);
        m_targetConn = QMetaObject::Connection();
    }
    if (m_stateConn) {
        disconnect(m_stateConn);
        m_stateConn = QMetaObject::Connection();
    }
    if (m_lostConn) {
        disconnect(m_lostConn);
        m_lostConn = QMetaObject::Connection();
    }
    if (m_errorConn) {
        disconnect(m_errorConn);
        m_errorConn = QMetaObject::Connection();
    }
}

bool CameraTrackingController::performCentering(const QRectF& bbox, QRectF& adjustedBbox)
{
    // 检查 GimbalController 是否可用
    if (!m_gimbalController) {
        qWarning() << TAG << "GimbalController未设置，跳过居中";
        adjustedBbox = bbox;
        return false;
    }
    
    qDebug() << TAG << "📍 执行目标居中，相机ID:" << m_cameraId << "bbox:" << bbox;
    
    // 调用 GimbalController 的 centerTarget 方法
    auto result = m_gimbalController->centerTarget(bbox, m_videoSize, true);
    
    if (result.success) {
        adjustedBbox = result.adjustedBbox;
        qDebug() << TAG << "✅ 目标居中成功"
                 << "原始bbox:" << bbox
                 << "调整后:" << adjustedBbox
                 << "云台移动: pitch=" << result.actualDeltaPitch << "°"
                 << "yaw=" << result.actualDeltaYaw << "°";
        return true;
    } else {
        qWarning() << TAG << "❌ 目标居中失败:" << result.errorMessage;
        adjustedBbox = bbox;
        return false;
    }
}

} // namespace RCS
