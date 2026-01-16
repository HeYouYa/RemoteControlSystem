/**
 * @file CameraService.cpp
 * @brief 相机服务实现
 */

#include "CameraService.h"
#include "../communication/CommunicationService.h"
#include "../ai/AITrackingService.h"
#include "camera/GimbalController.h"
#include "camera/GimbalLimits.h"
#include "camera/CameraResponseParser.h"
#include "camera/VideoStreamController.h"
#include "camera/CameraCommandController.h"
#include "camera/CameraTrackingController.h"
#include "camera/CameraConnectionController.h"
#include "../../application/log/LogManager.h"
#include "../../application/config/ConfigurationManager.h"
#include "../../application/error/ErrorManager.h"
#include "../../application/error/ErrorCode.h"
#include "../../events/ConfigEvents.h"
#include "../../domain/devices/camera/codecs/CameraCodec.h"
#include <QDebug>
#include <QLoggingCategory>
#include <QTimer>
#include <QDir>
#include <QJsonObject>
#include <QJsonArray>

Q_LOGGING_CATEGORY(cameraService, "RCS.CameraService")

namespace RCS {

// ============================================================================
// CameraContext 实现
// ============================================================================

CameraService::CameraContext::CameraContext() = default;
CameraService::CameraContext::~CameraContext() = default;
CameraService::CameraContext::CameraContext(CameraContext&&) = default;
CameraService::CameraContext& CameraService::CameraContext::operator=(CameraContext&&) = default;

// ============================================================================
// 构造与析构
// ============================================================================

CameraService::CameraService(QObject* parent)
    : BaseService("CameraService", parent)
{
    qCDebug(cameraService) << "创建相机服务";
}

CameraService::~CameraService()
{
    qCDebug(cameraService) << "销毁相机服务";
}

// ============================================================================
// 依赖注入
// ============================================================================

void CameraService::setCommunicationService(CommunicationService* service)
{
    m_communicationService = service;
    qCDebug(cameraService) << "CommunicationService已注入";
}

void CameraService::setAITrackingService(AITrackingService* service)
{
    // 断开旧连接
    if (m_aiTrackingService) {
        disconnect(m_aiTrackingService, nullptr, this, nullptr);
    }
    
    m_aiTrackingService = service;
    
    // 连接 AITrackingService 的云台控制信号
    if (m_aiTrackingService) {
        // 云台速度控制请求
        connect(m_aiTrackingService, &AITrackingService::gimbalSpeedControlRequested,
                this, [this](quint8 cameraId, float panSpeed, float tiltSpeed) {
                    GimbalControl control;
                    control.cameraId = cameraId;
                    control.panSpeed = panSpeed;
                    control.tiltSpeed = tiltSpeed;
                    control.zoomSpeed = 0.0f;
                    control.stop = false;
                    controlGimbal(cameraId, control);
                }, Qt::QueuedConnection);
        
        // 云台停止请求
        connect(m_aiTrackingService, &AITrackingService::gimbalStopRequested,
                this, [this](quint8 cameraId) {
                    stopGimbal(cameraId);
                }, Qt::QueuedConnection);
        
        // 目标居中请求（如果需要异步居中）
        connect(m_aiTrackingService, &AITrackingService::centerTargetRequested,
                this, [this](quint8 cameraId, const QRectF& bbox, const QSize& videoSize) {
                    Q_UNUSED(videoSize);
                    auto result = centerTarget(cameraId, bbox, true);
                    // 通知 AITrackingService 居中完成
                    if (m_aiTrackingService) {
                        m_aiTrackingService->onCenterTargetCompleted(
                            cameraId, result.success, result.adjustedBbox,
                            result.actualDeltaPitch, result.actualDeltaYaw,
                            result.errorMessage);
                    }
                }, Qt::QueuedConnection);
        
        // 云台角度控制请求（软件跟踪器 AnglePreferred 模式）
        connect(m_aiTrackingService, &AITrackingService::gimbalAttitudeControlRequested,
                this, [this](quint8 cameraId, float pitch, float yaw) {
                    setGimbalAttitude(cameraId, pitch, yaw);
                }, Qt::QueuedConnection);
        
        qCInfo(cameraService) << "已连接 AITrackingService 云台控制信号";
    }
    
    QMutexLocker locker(&m_mutex);
    for (auto& [id, ctx] : m_cameras) {
        if (ctx.trackingController) {
            ctx.trackingController->setAITrackingService(service);
        }
    }
    
    qCDebug(cameraService) << "AITrackingService" << (service ? "已注入" : "已清除");
}

// ============================================================================
// BaseService 生命周期
// ============================================================================

bool CameraService::doInitialize()
{
    qCInfo(cameraService) << "初始化相机服务";
    
    if (!eventBus()) {
        logWarning("EventBus未注入");
        return false;
    }
    
    if (!m_communicationService) {
        logWarning("CommunicationService未注入");
        return false;
    }
    
    // 注册UDP数据回调
    m_cameraDataCallbackId = m_communicationService->registerCameraDataCallback(
        [this](const QString& connId, const QByteArray& data) {
            onUdpDataReceived(connId, data);
        }
    );
    
    if (m_cameraDataCallbackId.isEmpty()) {
        logWarning("注册相机数据回调失败");
        return false;
    }
    
    // 订阅配置重载事件
    eventBus()->subscribe("CONFIG_RELOADED", [this](std::shared_ptr<IEvent>) {
        if (configManager()) {
            reloadCameraConfigs();
        }
    });
    
    logInfo("相机服务初始化完成");
    return true;
}

bool CameraService::doStart()
{
    logInfo("启动相机服务");
    
    if (configManager()) {
        reloadCameraConfigs();
    }
    
    return true;
}

void CameraService::doStop()
{
    QMutexLocker locker(&m_mutex);
    logInfo(QString("停止相机服务，当前管理%1个相机").arg(m_cameras.size()));
    
    for (auto& [id, ctx] : m_cameras) {
        stopVideoStreamInternal(id);
    }
}

void CameraService::doShutdown()
{
    if (m_communicationService && !m_cameraDataCallbackId.isEmpty()) {
        m_communicationService->unregisterDeviceDataCallback(m_cameraDataCallbackId);
        m_cameraDataCallbackId.clear();
    }
    
    QMutexLocker locker(&m_mutex);
    logInfo(QString("关闭相机服务，当前管理%1个相机").arg(m_cameras.size()));
    
    for (auto& [id, ctx] : m_cameras) {
        if (ctx.connectionController) {
            ctx.connectionController->stopHeartbeat();
        }
        if (ctx.videoController) {
            ctx.videoController->stopStream(true);
        }
    }
    
    m_cameras.clear();
    qCDebug(cameraService) << "所有相机已清理";
}

// ============================================================================
// 相机注册管理
// ============================================================================

bool CameraService::registerCamera(quint8 cameraId, const CameraParams& params)
{
    QMutexLocker locker(&m_mutex);
    
    if (m_cameras.count(cameraId)) {
        qCWarning(cameraService) << "相机已注册:" << cameraId;
        return false;
    }
    
    CameraContext ctx;
    ctx.params = params;
    ctx.state.id = params.id;
    ctx.state.camera_id = cameraId;
    ctx.state.name = params.name;
    ctx.state.controlMode = CameraControlMode::Manual;
    ctx.state.lastUpdate = QDateTime::currentDateTime();
    ctx.udpConnectionId = QString("UDP_%1").arg(params.id.toUpper());
    
    // 初始化控制器
    initializeGimbalController(cameraId, ctx, params);
    initializeVideoController(cameraId, ctx, params);
    initializeCommandController(cameraId, ctx);
    initializeTrackingController(cameraId, ctx);
    initializeConnectionController(cameraId, ctx);
    
    m_cameras.insert({cameraId, std::move(ctx)});
    
    qCInfo(cameraService) << "注册相机:" << cameraId << params.name;
    logInfo(QString("注册相机: ID=%1, 名称=%2").arg(cameraId).arg(params.name));
    
    // 启动心跳
    if (m_cameras[cameraId].connectionController) {
        m_cameras[cameraId].connectionController->startHeartbeat();
    }
    
    emit cameraStateChanged(cameraId, m_cameras[cameraId].state);
    return true;
}

void CameraService::unregisterCamera(quint8 cameraId)
{
    QMutexLocker locker(&m_mutex);
    
    auto it = m_cameras.find(cameraId);
    if (it == m_cameras.end()) {
        qCWarning(cameraService) << "相机未注册:" << cameraId;
        return;
    }
    
    auto& ctx = it->second;
    
    if (ctx.connectionController) {
        ctx.connectionController->stopHeartbeat();
    }
    if (ctx.videoController) {
        ctx.videoController->stopStream(true);
    }
    
    logInfo(QString("注销相机: ID=%1").arg(cameraId));
    m_cameras.erase(it);
}

CameraInfo CameraService::getCameraState(quint8 cameraId) const
{
    QMutexLocker locker(&m_mutex);
    auto it = m_cameras.find(cameraId);
    return (it != m_cameras.end()) ? it->second.state : CameraInfo();
}

CameraParams CameraService::getCameraParams(quint8 cameraId) const
{
    QMutexLocker locker(&m_mutex);
    auto it = m_cameras.find(cameraId);
    return (it != m_cameras.end()) ? it->second.params : CameraParams();
}

QList<quint8> CameraService::getAllCameraIds() const
{
    QMutexLocker locker(&m_mutex);
    QList<quint8> ids;
    for (const auto& [id, ctx] : m_cameras) {
        ids.append(id);
    }
    return ids;
}

void CameraService::reloadCameraConfigs()
{
    if (!configManager()) {
        logWarning("ConfigurationManager未设置");
        return;
    }
    
    QJsonObject deviceConfig = configManager()->getDeviceConfig();
    if (deviceConfig.isEmpty()) {
        qCWarning(cameraService) << "设备配置为空";
        return;
    }
    
    QJsonArray cameras = deviceConfig.value("cameras").toArray();
    qCDebug(cameraService) << "找到" << cameras.size() << "个相机配置";
    
    for (const QJsonValue& cameraVal : cameras) {
        QJsonObject obj = cameraVal.toObject();
        
        CameraParams params;
        params.id = obj.value("id").toString();
        params.camera_id = static_cast<quint8>(obj.value("camera_id").toInt());
        params.name = obj.value("name").toString();
        params.ip = obj.value("ip").toString();
        params.port = static_cast<quint16>(obj.value("port").toInt(37260));
        params.rtsp_url = obj.value("rtsp_url").toString();
        params.resolution = obj.value("resolution").toString("1920x1080");
        params.frameRate = static_cast<quint8>(obj.value("frameRate").toInt(25));
        params.codec = obj.value("codec").toString("h264");
        params.flip_vertical = obj.value("flip_vertical").toBool(false);
        params.retry_interval_ms = static_cast<quint16>(obj.value("retry_interval_ms").toInt(300));
        params.recording_path = obj.value("recording_path").toString("/tmp/recordings");
        params.motionMode = obj.value("motion_mode").toInt(0);
        params.attitudeStreamFreq = obj.value("attitude_stream_freq").toInt(4);  // 默认10Hz
        
        // AI跟踪配置
        AITrackingConfig aiConfig;
        if (obj.contains("ai_tracking")) {
            QJsonObject aiObj = obj.value("ai_tracking").toObject();
            aiConfig.enabled = aiObj.value("enabled").toBool(false);
            aiConfig.type = aiObj.value("type").toString("hardware");
            aiConfig.trackerType = aiObj.value("tracker_type").toString("kcf");  // 读取跟踪算法类型
            aiConfig.aiModuleIp = aiObj.value("ip").toString();
            aiConfig.aiModulePort = static_cast<quint16>(aiObj.value("port").toInt(37260));
        }
        
        quint8 camId = params.camera_id;
        
        if (!m_cameras.count(camId)) {
            // 新相机注册
            if (registerCamera(camId, params)) {
                registerAITrackerForCamera(camId, aiConfig);
            }
        } else {
            // 更新已有相机配置
            auto& ctx = m_cameras[camId];
            const CameraParams& old = ctx.params;
            
            bool needVideoRestart = (old.rtsp_url != params.rtsp_url || 
                                     old.codec != params.codec ||
                                     old.resolution != params.resolution ||
                                     old.frameRate != params.frameRate);
            
            ctx.params = params;
            
            if (needVideoRestart && ctx.videoController) {
                bool wasRunning = (ctx.state.streamState == VideoStreamState::Streaming ||
                                   ctx.state.streamState == VideoStreamState::Paused);
                
                VideoStreamController::Config videoConfig;
                videoConfig.rtspUrl = params.rtsp_url;
                videoConfig.resolution = params.resolution;
                videoConfig.frameRate = params.frameRate;
                videoConfig.flipVertical = params.flip_vertical;
                videoConfig.hwAccel = true;
                videoConfig.recordingPath = params.recording_path;
                ctx.videoController->setConfig(videoConfig);
                
                ctx.videoController->stopStream(true);
                if (wasRunning) {
                    ctx.videoController->startStream();
                }
            }
            
            registerAITrackerForCamera(camId, aiConfig);
            emit cameraStateChanged(camId, ctx.state);
        }
    }
    
    qCDebug(cameraService) << "相机配置重载完成";
}

// ============================================================================
// 控制器初始化
// ============================================================================

void CameraService::initializeGimbalController(quint8 cameraId, CameraContext& ctx, const CameraParams& /*params*/)
{
    // TODO: 从params中读取云台限位和FOV配置，目前使用A8Mini默认值
    GimbalLimits limits = GimbalLimits::forA8Mini();
    CameraFOV fov = GimbalLimits::forA8MiniFOV();
    
    ctx.gimbalController = std::make_unique<GimbalController>(
        m_communicationService, ctx.udpConnectionId, limits, fov
    );
    
    // 姿态更新信号 - 使用QueuedConnection避免重入死锁
    // （processUdpResponse中已持有锁时调用updateAttitude会触发此信号）
    connect(ctx.gimbalController.get(), &GimbalController::attitudeUpdated,
            this, [this, cameraId](float pitch, float yaw) {
        QMutexLocker locker(&m_mutex);
        if (m_cameras.count(cameraId)) {
            m_cameras[cameraId].state.currentTilt = pitch;
            m_cameras[cameraId].state.currentPan = yaw;
            emit gimbalAttitudeUpdated(cameraId, pitch, yaw, 0.0f);
        }
    }, Qt::QueuedConnection);
    
    qCDebug(cameraService) << "云台控制器已初始化:" << cameraId;
}

void CameraService::initializeVideoController(quint8 cameraId, CameraContext& ctx, const CameraParams& params)
{
    VideoStreamController::Config config;
    config.rtspUrl = params.rtsp_url;
    config.resolution = params.resolution;
    config.frameRate = params.frameRate;
    config.flipVertical = params.flip_vertical;
    config.hwAccel = true;
    config.recordingPath = params.recording_path;
    
    ctx.videoController = std::make_unique<VideoStreamController>(cameraId);
    ctx.videoController->setConfig(config);
    ctx.videoController->setLogManager(logManager());
    ctx.videoController->setErrorManager(errorManager());
    
    // 帧就绪信号 - 使用QueuedConnection避免死锁
    connect(ctx.videoController.get(), &VideoStreamController::frameReady,
            this, [this, cameraId](const QImage& frame) {
        QMutexLocker locker(&m_mutex);
        if (m_cameras.count(cameraId) && m_cameras[cameraId].connectionController) {
            m_cameras[cameraId].connectionController->onVideoFrameReceived();
        }
        emit videoFrameReady(cameraId, frame);
    }, Qt::QueuedConnection);
    
    // 流状态变化信号 - 使用QueuedConnection避免死锁
    connect(ctx.videoController.get(), &VideoStreamController::streamStateChanged,
            this, [this, cameraId](VideoStreamState state) {
        QMutexLocker locker(&m_mutex);
        if (m_cameras.count(cameraId)) {
            auto& camCtx = m_cameras[cameraId];
            camCtx.state.streamState = state;
            
            VideoState newVideoState;
            switch (state) {
                case VideoStreamState::Idle:
                case VideoStreamState::Stopping:
                case VideoStreamState::Paused:
                case VideoStreamState::Error:
                    newVideoState = VideoState::Stopped;
                    break;
                case VideoStreamState::Starting:
                case VideoStreamState::Streaming:
                    newVideoState = (camCtx.state.recordingState == RecordingState::Recording) 
                                        ? VideoState::Recording : VideoState::Playing;
                    break;
            }
            // 更新 videoState
            camCtx.state.videoState = newVideoState;
            
            qDebug() << "[CameraService] 视频状态变化: cameraId=" << cameraId 
                     << "streamState=" << static_cast<int>(state)
                     << "videoState=" << static_cast<int>(newVideoState);
            
            emit cameraStateChanged(cameraId, camCtx.state);
        }
    }, Qt::QueuedConnection);
    
    // 录制状态变化信号 - 使用QueuedConnection避免死锁
    connect(ctx.videoController.get(), &VideoStreamController::recordingStateChanged,
            this, [this, cameraId](RecordingState state, const QString& filePath) {
        QMutexLocker locker(&m_mutex);
        if (m_cameras.count(cameraId)) {
            auto& camCtx = m_cameras[cameraId];
            camCtx.state.recordingState = state;
            camCtx.state.recordingFilePath = filePath;
            
            // 根据录制状态更新 videoState
            if (state == RecordingState::Recording) {
                camCtx.state.videoState = VideoState::Recording;
            } else if (camCtx.state.streamState == VideoStreamState::Streaming) {
                // 停止录制但还在播放
                camCtx.state.videoState = VideoState::Playing;
            }
            
            emit recordingStateChanged(cameraId, state, filePath);
            emit cameraStateChanged(cameraId, camCtx.state);
        }
    }, Qt::QueuedConnection);
    
    // 错误信号
    connect(ctx.videoController.get(), &VideoStreamController::errorOccurred,
            this, [this, cameraId](const QString& error) {
        qCWarning(cameraService) << "视频流错误:" << cameraId << error;
        emit cameraError(cameraId, error);
    });
    
    qCDebug(cameraService) << "视频流控制器已初始化:" << cameraId;
}

void CameraService::initializeCommandController(quint8 cameraId, CameraContext& ctx)
{
    ctx.commandController = std::make_unique<CameraCommandController>(
        m_communicationService, ctx.udpConnectionId
    );
    ctx.commandController->setLogManager(logManager());
    
    connect(ctx.commandController.get(), &CameraCommandController::commandFailed,
            this, [this, cameraId](quint8, const QString& error) {
        emit cameraError(cameraId, error);
    });
    
    qCDebug(cameraService) << "命令控制器已初始化:" << cameraId;
}

void CameraService::initializeTrackingController(quint8 cameraId, CameraContext& ctx)
{
    ctx.trackingController = std::make_unique<CameraTrackingController>(cameraId);
    ctx.trackingController->setLogManager(logManager());
    ctx.trackingController->setErrorManager(errorManager());
    
    if (m_aiTrackingService) {
        ctx.trackingController->setAITrackingService(m_aiTrackingService);
    }
    if (ctx.gimbalController) {
        ctx.trackingController->setGimbalController(ctx.gimbalController.get());
    }
    
    CameraTrackingController::Config trackConfig;
    trackConfig.resolution = ctx.params.resolution;
    ctx.trackingController->setConfig(trackConfig);
    
    // 跟踪状态变化 - 使用QueuedConnection避免死锁
    connect(ctx.trackingController.get(), &CameraTrackingController::trackingStateChanged,
            this, [this, cameraId](bool isTracking) {
        QMutexLocker locker(&m_mutex);
        if (m_cameras.count(cameraId)) {
            auto& ctxRef = m_cameras[cameraId];
            ctxRef.state.isTracking = isTracking;
            ctxRef.state.controlMode = isTracking ? CameraControlMode::AutoTrack : CameraControlMode::Manual;
            emit cameraStateChanged(cameraId, ctxRef.state);
        }
    }, Qt::QueuedConnection);
    
    // 跟踪目标更新 - 使用QueuedConnection避免死锁
    connect(ctx.trackingController.get(), &CameraTrackingController::trackingUpdated,
            this, [this, cameraId](const TrackingTarget& target) {
        QMutexLocker locker(&m_mutex);
        if (m_cameras.count(cameraId)) {
            m_cameras[cameraId].state.trackingBox = target.boundingBox;
            emit trackingUpdated(cameraId, target);
        }
    }, Qt::QueuedConnection);
    
    // 跟踪丢失 - 使用QueuedConnection避免死锁
    connect(ctx.trackingController.get(), &CameraTrackingController::trackingLost,
            this, [this, cameraId]() {
        QMutexLocker locker(&m_mutex);
        if (m_cameras.count(cameraId)) {
            m_cameras[cameraId].state.trackingBox = QRectF();
            emit trackingLost(cameraId);
        }
    }, Qt::QueuedConnection);
    
    // 跟踪错误
    connect(ctx.trackingController.get(), &CameraTrackingController::trackingError,
            this, [this, cameraId](const QString& error) {
        emit cameraError(cameraId, error);
    });
    
    // 视频输出模式请求
    connect(ctx.trackingController.get(), &CameraTrackingController::videoOutputModeRequired,
            this, [this, cameraId](int mode) {
        QTimer::singleShot(100, this, [this, cameraId, mode]() {
            setVideoOutputMode(cameraId, mode);
        });
    });
    
    // AI跟踪器注册成功后，连接视频帧信号到跟踪器
    // 【性能优化】直接连接，避免通过 AITrackingService 中转
    connect(ctx.trackingController.get(), &CameraTrackingController::aiTrackerRegistered,
            this, [this, cameraId]() {
        QMutexLocker locker(&m_mutex);
        if (m_cameras.count(cameraId)) {
            auto& ctxRef = m_cameras[cameraId];
            if (ctxRef.trackingController && ctxRef.videoController) {
                // 将 VideoStreamController 的 frameReady 信号直接连接到跟踪器
                ctxRef.trackingController->connectVideoFrameSignal(ctxRef.videoController.get());
                qCInfo(cameraService) << "视频帧信号已连接到跟踪器，相机ID:" << cameraId;
            }
        }
    }, Qt::QueuedConnection);
    
    qCDebug(cameraService) << "跟踪控制器已初始化:" << cameraId;
}

void CameraService::initializeConnectionController(quint8 cameraId, CameraContext& ctx)
{
    ctx.connectionController = std::make_unique<CameraConnectionController>(cameraId);
    ctx.connectionController->setLogManager(logManager());
    ctx.connectionController->setCommandController(ctx.commandController.get());
    
    // 设置姿态流频率（从配置读取）
    ctx.connectionController->setAttitudeStreamFreq(ctx.params.attitudeStreamFreq);
    qCInfo(cameraService) << "相机" << cameraId << "姿态流频率设置为:" << ctx.params.attitudeStreamFreq;
    
    // 心跳请求 - 仅在姿态流未启用时使用0x0D查询
    connect(ctx.connectionController.get(), &CameraConnectionController::heartbeatRequired,
            this, [this, cameraId]() {
        QMutexLocker locker(&m_mutex);
        if (m_cameras.count(cameraId)) {
            auto& camCtx = m_cameras[cameraId];
            // 如果姿态流已启用，CameraConnectionController会自己发送0x25
            // 这里只处理姿态流未启用的情况（传统0x0D心跳）
            if (camCtx.connectionController && !camCtx.connectionController->isAttitudeStreamEnabled()) {
                if (camCtx.commandController) {
                    camCtx.commandController->requestGimbalAttitude();
                }
            }
        }
    }, Qt::QueuedConnection);
    
    // 连接状态变化 - 使用QueuedConnection避免死锁
    connect(ctx.connectionController.get(), &CameraConnectionController::connectionStateChanged,
            this, [this, cameraId](CameraConnectionState newState) {
        QMutexLocker locker(&m_mutex);
        if (m_cameras.count(cameraId)) {
            auto& ctxRef = m_cameras[cameraId];
            if (ctxRef.state.connectionState != newState) {
                ctxRef.state.connectionState = newState;
                ctxRef.state.lastUpdate = QDateTime::currentDateTime();
                emit cameraStateChanged(cameraId, ctxRef.state);
            }
        }
    }, Qt::QueuedConnection);
    
    // 相机上线 - 使用QueuedConnection避免死锁
    connect(ctx.connectionController.get(), &CameraConnectionController::cameraOnline,
            this, [this, cameraId]() {
        qCInfo(cameraService) << "相机上线:" << cameraId;
        QTimer::singleShot(100, this, [this, cameraId]() {
            requestDeviceInfo(cameraId);
        });
    }, Qt::QueuedConnection);
    
    // 相机离线 - 使用QueuedConnection避免死锁
    connect(ctx.connectionController.get(), &CameraConnectionController::cameraOffline,
            this, [this, cameraId]() {
        qCWarning(cameraService) << "相机离线:" << cameraId;
    }, Qt::QueuedConnection);
    
    // 视频帧超时 - 使用QueuedConnection避免死锁
    connect(ctx.connectionController.get(), &CameraConnectionController::videoFrameTimeout,
            this, [this, cameraId]() {
        QMutexLocker locker(&m_mutex);
        if (m_cameras.count(cameraId)) {
            m_cameras[cameraId].state.videoState = VideoState::Stopped;
            emit cameraStateChanged(cameraId, m_cameras[cameraId].state);
        }
    }, Qt::QueuedConnection);
    
    // 视频流重连请求 - 自动停止并重启视频流
    connect(ctx.connectionController.get(), &CameraConnectionController::videoStreamReconnectRequired,
            this, [this, cameraId]() {
        qCInfo(cameraService) << "收到视频流重连请求，相机:" << cameraId;
        reconnectVideoStream(cameraId);
    }, Qt::QueuedConnection);
    
    qCDebug(cameraService) << "连接控制器已初始化:" << cameraId;
}

// ============================================================================
// 视频流控制
// ============================================================================

bool CameraService::startVideoStream(quint8 cameraId)
{
    QMutexLocker locker(&m_mutex);
    
    auto it = m_cameras.find(cameraId);
    if (it == m_cameras.end()) {
        reportError(ErrorCodes::DEVICE_NOT_FOUND, QString("相机%1未注册").arg(cameraId));
        return false;
    }
    
    auto& ctx = it->second;
    
    if (ctx.state.streamState == VideoStreamState::Streaming) {
        return true;
    }
    
    if (ctx.state.connectionState != CameraConnectionState::Online) {
        reportError(ErrorCodes::CAMERA_NOT_CONNECTED, QString("相机%1未连接").arg(cameraId));
        return false;
    }
    
    if (!ctx.videoController || !ctx.videoController->startStream()) {
        return false;
    }
    
    ctx.state.streamState = VideoStreamState::Starting;
    emit cameraStateChanged(cameraId, ctx.state);
    return true;
}

bool CameraService::stopVideoStream(quint8 cameraId)
{
    QMutexLocker locker(&m_mutex);
    return stopVideoStreamInternal(cameraId);
}

bool CameraService::stopVideoStreamInternal(quint8 cameraId)
{
    auto it = m_cameras.find(cameraId);
    if (it == m_cameras.end()) {
        return false;
    }
    
    if (it->second.videoController) {
        it->second.videoController->stopStream();
    }
    return true;
}

void CameraService::reconnectVideoStream(quint8 cameraId)
{
    QMutexLocker locker(&m_mutex);
    
    auto it = m_cameras.find(cameraId);
    if (it == m_cameras.end()) {
        qCWarning(cameraService) << "重连视频流失败：相机不存在:" << cameraId;
        return;
    }
    
    auto& ctx = it->second;
    
    // 检查相机是否在线
    if (ctx.state.connectionState != CameraConnectionState::Online) {
        qCWarning(cameraService) << "重连视频流失败：相机离线:" << cameraId;
        return;
    }
    
    qCInfo(cameraService) << "开始重连视频流:" << cameraId;
    
    // 1. 停止当前视频流
    if (ctx.videoController) {
        ctx.videoController->stopStream(false);  // 不停止录制（如果有）
    }
    
    // 2. 重置连接控制器的视频帧时间戳
    if (ctx.connectionController) {
        ctx.connectionController->resetVideoFrameTime();
    }
    
    // 3. 更新状态
    ctx.state.streamState = VideoStreamState::Idle;
    ctx.state.videoState = VideoState::Stopped;
    emit cameraStateChanged(cameraId, ctx.state);
    
    // 4. 延迟重启视频流（给解码器清理时间）
    QTimer::singleShot(1000, this, [this, cameraId]() {
        QMutexLocker locker(&m_mutex);
        
        auto it = m_cameras.find(cameraId);
        if (it == m_cameras.end()) {
            return;
        }
        
        auto& ctx = it->second;
        
        // 再次检查相机状态
        if (ctx.state.connectionState != CameraConnectionState::Online) {
            qCWarning(cameraService) << "重连视频流取消：相机已离线:" << cameraId;
            return;
        }
        
        // 重启视频流
        if (ctx.videoController) {
            qCInfo(cameraService) << "尝试重启视频流:" << cameraId;
            if (ctx.videoController->startStream()) {
                ctx.state.streamState = VideoStreamState::Starting;
                emit cameraStateChanged(cameraId, ctx.state);
                
                if (logManager()) {
                    logManager()->logDevice(QString::number(cameraId), "camera", "video_reconnect",
                                           LogLevel::Info, "视频流重连已启动");
                }
            } else {
                qCWarning(cameraService) << "视频流重启失败:" << cameraId;
                
                if (errorManager()) {
                    errorManager()->reportError(
                        ErrorCodes::CAMERA_STREAM_NOT_STARTED,
                        QString("相机%1视频流重连失败").arg(cameraId),
                        "CameraService::reconnectVideoStream",
                        __FILE__, __LINE__, Q_FUNC_INFO
                    );
                }
            }
        }
    });
}

bool CameraService::pauseVideoStream(quint8 cameraId)
{
    QMutexLocker locker(&m_mutex);
    
    auto it = m_cameras.find(cameraId);
    if (it == m_cameras.end() || it->second.state.streamState != VideoStreamState::Streaming) {
        return false;
    }
    
    it->second.state.streamState = VideoStreamState::Paused;
    emit cameraStateChanged(cameraId, it->second.state);
    return true;
}

bool CameraService::resumeVideoStream(quint8 cameraId)
{
    QMutexLocker locker(&m_mutex);
    
    auto it = m_cameras.find(cameraId);
    if (it == m_cameras.end() || it->second.state.streamState != VideoStreamState::Paused) {
        return false;
    }
    
    it->second.state.streamState = VideoStreamState::Streaming;
    emit cameraStateChanged(cameraId, it->second.state);
    return true;
}

// ============================================================================
// 云台控制 (PTZ)
// ============================================================================

bool CameraService::setControlMode(quint8 cameraId, CameraControlMode mode)
{
    QMutexLocker locker(&m_mutex);
    
    auto it = m_cameras.find(cameraId);
    if (it == m_cameras.end()) {
        return false;
    }
    
    if (it->second.state.connectionState != CameraConnectionState::Online) {
        reportError(ErrorCodes::CAMERA_NOT_CONNECTED, QString("相机%1未连接").arg(cameraId));
        return false;
    }
    
    it->second.state.controlMode = mode;
    emit cameraStateChanged(cameraId, it->second.state);
    return true;
}

bool CameraService::controlGimbal(quint8 cameraId, const GimbalControl& control)
{
    QMutexLocker locker(&m_mutex);
    
    auto it = m_cameras.find(cameraId);
    if (it == m_cameras.end()) {
        return false;
    }
    
    auto& ctx = it->second;
    
    if (ctx.state.connectionState != CameraConnectionState::Online) {
        reportError(ErrorCodes::CAMERA_PTZ_CONTROL_FAILED, QString("相机%1未连接").arg(cameraId));
        return false;
    }

    
    bool success = control.stop 
        ? ctx.gimbalController->stop()
        : ctx.gimbalController->moveWithSpeed(control.panSpeed, control.tiltSpeed);
    
    // 注意：不再主动查询姿态，依赖 0x25 姿态流的持续推送
    
    return success;
}

bool CameraService::stopGimbal(quint8 cameraId)
{
    GimbalControl control;
    control.cameraId = cameraId;
    control.stop = true;
    return controlGimbal(cameraId, control);
}

bool CameraService::resetGimbalPosition(quint8 cameraId)
{
    QMutexLocker locker(&m_mutex);
    
    auto it = m_cameras.find(cameraId);
    if (it == m_cameras.end() || it->second.state.connectionState != CameraConnectionState::Online) {
        return false;
    }
    
    return it->second.gimbalController->moveTo(0.0f, 0.0f);
}

bool CameraService::setGimbalAttitude(quint8 cameraId, float pitch, float yaw)
{
    QMutexLocker locker(&m_mutex);
    
    auto it = m_cameras.find(cameraId);
    if (it == m_cameras.end() || it->second.state.connectionState != CameraConnectionState::Online) {
        return false;
    }
    
    return it->second.gimbalController->moveTo(pitch, yaw);
}

void CameraService::requestGimbalAttitude(quint8 cameraId)
{
    QMutexLocker locker(&m_mutex);
    
    auto it = m_cameras.find(cameraId);
    if (it != m_cameras.end() && it->second.state.connectionState == CameraConnectionState::Online) {
        it->second.gimbalController->requestAttitude();
    }
}

CameraService::CenterTargetResult CameraService::centerTarget(quint8 cameraId, const QRectF& bbox, bool waitForCompletion)
{
    CenterTargetResult result{false, bbox, 0.0f, 0.0f, ""};
    
    QMutexLocker locker(&m_mutex);
    
    auto it = m_cameras.find(cameraId);
    if (it == m_cameras.end()) {
        result.errorMessage = "相机不存在";
        return result;
    }
    
    if (it->second.state.connectionState != CameraConnectionState::Online) {
        result.errorMessage = "相机未连接";
        return result;
    }
    
    auto gimbalResult = it->second.gimbalController->centerTarget(bbox, QSize(1920, 1080), waitForCompletion);
    
    result.success = gimbalResult.success;
    result.adjustedBbox = gimbalResult.adjustedBbox;
    result.actualDeltaPitch = gimbalResult.actualDeltaPitch;
    result.actualDeltaYaw = gimbalResult.actualDeltaYaw;
    result.errorMessage = gimbalResult.errorMessage;
    
    return result;
}

// ============================================================================
// 变焦控制
// ============================================================================

bool CameraService::setManualZoom(quint8 cameraId, int direction)
{
    QMutexLocker locker(&m_mutex);
    
    auto it = m_cameras.find(cameraId);
    if (it == m_cameras.end()) {
        return false;
    }
    
    if (it->second.state.connectionState != CameraConnectionState::Online) {
        if (direction != 0) {
            reportError(ErrorCodes::CAMERA_PTZ_CONTROL_FAILED, QString("相机%1未连接").arg(cameraId));
        }
        return false;
    }
    
    bool success = it->second.gimbalController->zoom(direction);
    
    if (success) {
        QTimer::singleShot(150, this, [this, cameraId]() {
            requestCurrentZoom(cameraId);
        });
    }
    
    return success;
}

void CameraService::requestCurrentZoom(quint8 cameraId)
{
    QMutexLocker locker(&m_mutex);
    
    auto it = m_cameras.find(cameraId);
    if (it != m_cameras.end() && 
        it->second.state.connectionState == CameraConnectionState::Online &&
        it->second.commandController) {
        it->second.commandController->requestCurrentZoom();
    }
}

// ============================================================================
// 目标跟踪
// ============================================================================

bool CameraService::startTracking(quint8 cameraId, const QRectF& bbox)
{
    return startTrackingWithFrame(cameraId, bbox, QImage());
}

bool CameraService::startTrackingWithFrame(quint8 cameraId, const QRectF& bbox, const QImage& initFrame)
{
    QMutexLocker locker(&m_mutex);
    
    CameraContext* ctx = nullptr;
    auto checkResult = checkStreamingReady(cameraId, ctx);
    
    if (checkResult == CheckResult::CameraNotFound) {
        return false;
    }
    if (checkResult == CheckResult::NotConnected) {
        reportError(ErrorCodes::CAMERA_NOT_CONNECTED, QString("相机%1未连接").arg(cameraId));
        return false;
    }
    if (checkResult == CheckResult::StreamNotRunning) {
        reportError(ErrorCodes::DEVICE_OPERATION_FAILED, QString("相机%1视频流未运行").arg(cameraId));
        return false;
    }
    
    if (ctx->trackingController && ctx->trackingController->hasAITracker()) {
        locker.unlock();
        // ⭐ 启用目标居中功能：在跟踪前先将目标移动到画面中心
        const bool centerFirst = false;
        return initFrame.isNull() 
            ? ctx->trackingController->startTracking(bbox, centerFirst)
            : ctx->trackingController->startTrackingWithFrame(bbox, initFrame, centerFirst);
    }
    
    // 后备模式：无AI跟踪器时直接设置状态（仅标记，不实际跟踪）
    qCWarning(cameraService) << "相机" << cameraId << "无AI跟踪器，使用后备模式";
    ctx->state.controlMode = CameraControlMode::AutoTrack;
    ctx->state.isTracking = true;
    ctx->state.trackingBox = bbox;
    emit cameraStateChanged(cameraId, ctx->state);
    
    return true;
}

bool CameraService::stopTracking(quint8 cameraId)
{
    QMutexLocker locker(&m_mutex);
    
    auto it = m_cameras.find(cameraId);
    if (it == m_cameras.end()) {
        return false;
    }
    
    auto& ctx = it->second;
    
    // 先恢复手动模式
    ctx.state.controlMode = CameraControlMode::Manual;
    ctx.state.isTracking = false;
    ctx.state.trackingBox = QRectF();
    
    if (ctx.trackingController && ctx.trackingController->hasAITracker()) {
        locker.unlock();
        return ctx.trackingController->stopTracking();
    }
    
    emit cameraStateChanged(cameraId, ctx.state);
    emit trackingLost(cameraId);
    return true;
}

// ============================================================================
// 内部辅助方法
// ============================================================================

CameraService::CheckResult CameraService::checkStreamingReady(quint8 cameraId, CameraContext*& outCtx)
{
    auto it = m_cameras.find(cameraId);
    if (it == m_cameras.end()) {
        outCtx = nullptr;
        return CheckResult::CameraNotFound;
    }
    
    outCtx = &it->second;
    
    if (outCtx->state.connectionState != CameraConnectionState::Online) {
        return CheckResult::NotConnected;
    }
    
    if (outCtx->state.streamState != VideoStreamState::Streaming) {
        return CheckResult::StreamNotRunning;
    }
    
    return CheckResult::Ok;
}

// ============================================================================
// 视频录制
// ============================================================================

QString CameraService::generateRecordingFilename(quint8 cameraId)
{
    QString timestamp = QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss");
    return QString("camera%1_%2.mp4").arg(cameraId).arg(timestamp);
}

bool CameraService::startRecording(quint8 cameraId, const QString& outputPath)
{
    QMutexLocker locker(&m_mutex);
    
    CameraContext* ctx = nullptr;
    auto checkResult = checkStreamingReady(cameraId, ctx);
    
    if (checkResult == CheckResult::CameraNotFound || !ctx->videoController) {
        return false;
    }
    if (checkResult == CheckResult::NotConnected) {
        reportError(ErrorCodes::CAMERA_NOT_CONNECTED, QString("相机%1未连接").arg(cameraId));
        return false;
    }
    if (checkResult == CheckResult::StreamNotRunning) {
        reportError(ErrorCodes::CAMERA_RECORDING_FAILED, QString("相机%1视频流未运行").arg(cameraId));
        return false;
    }
    
    QString filePath = outputPath.isEmpty() 
        ? ctx->params.recording_path + "/" + generateRecordingFilename(cameraId) 
        : outputPath;
    
    QDir dir = QFileInfo(filePath).dir();
    if (!dir.exists()) {
        dir.mkpath(".");
    }
    
    return ctx->videoController->startRecording(filePath);
}

bool CameraService::stopRecording(quint8 cameraId)
{
    QMutexLocker locker(&m_mutex);
    
    auto it = m_cameras.find(cameraId);
    if (it == m_cameras.end() || !it->second.videoController) {
        return false;
    }
    
    return it->second.videoController->stopRecording();
}

bool CameraService::pauseRecording(quint8 cameraId)
{
    QMutexLocker locker(&m_mutex);
    
    auto it = m_cameras.find(cameraId);
    if (it == m_cameras.end() || !it->second.videoController) {
        return false;
    }
    
    return it->second.videoController->pauseRecording();
}

bool CameraService::resumeRecording(quint8 cameraId)
{
    QMutexLocker locker(&m_mutex);
    
    auto it = m_cameras.find(cameraId);
    if (it == m_cameras.end() || !it->second.videoController) {
        return false;
    }
    
    return it->second.videoController->resumeRecording();
}

// ============================================================================
// 设备管理
// ============================================================================

void CameraService::requestDeviceInfo(quint8 cameraId)
{
    QMutexLocker locker(&m_mutex);
    
    auto it = m_cameras.find(cameraId);
    if (it != m_cameras.end() && 
        it->second.state.connectionState == CameraConnectionState::Online &&
        it->second.commandController) {
        it->second.commandController->requestAllDeviceInfo();
    }
}

bool CameraService::rebootCamera(quint8 cameraId)
{
    QMutexLocker locker(&m_mutex);
    
    auto it = m_cameras.find(cameraId);
    if (it == m_cameras.end() || 
        it->second.state.connectionState != CameraConnectionState::Online ||
        !it->second.commandController) {
        return false;
    }
    
    return it->second.commandController->rebootCamera();
}

bool CameraService::rebootGimbal(quint8 cameraId)
{
    QMutexLocker locker(&m_mutex);
    
    auto it = m_cameras.find(cameraId);
    if (it == m_cameras.end() || 
        it->second.state.connectionState != CameraConnectionState::Online ||
        !it->second.commandController) {
        return false;
    }
    
    return it->second.commandController->rebootGimbal();
}

// ============================================================================
// UDP数据处理
// ============================================================================

void CameraService::onUdpDataReceived(const QString& connectionId, const QByteArray& data)
{
    if (connectionId.startsWith("UDP_AI_")) {
        return;  // AI模块数据由HardwareAITracker处理
    }
    
    QMutexLocker locker(&m_mutex);
    
    quint8 targetCameraId = 0;
    for (auto& [id, ctx] : m_cameras) {
        if (ctx.udpConnectionId == connectionId) {
            targetCameraId = id;
            if (ctx.connectionController) {
                ctx.connectionController->onUdpResponseReceived();
            }
            break;
        }
    }
    
    locker.unlock();
    
    if (targetCameraId == 0) {
        return;
    }
    
    QVector<ParsedPacket> packets = CameraResponseParser::parsePacketStream(data);
    for (const auto& packet : packets) {
        if (packet.valid) {
            processUdpResponse(targetCameraId, packet.cmdId, packet.payload);
        }
    }
}

void CameraService::processUdpResponse(quint8 cameraId, quint8 cmdId, const QByteArray& payload)
{
    QMutexLocker locker(&m_mutex);
    
    CameraResponseData data = CameraResponseParser::parse(cmdId, payload);
    if (!data.valid) {
        return;
    }
    
    auto it = m_cameras.find(cameraId);
    if (it == m_cameras.end()) {
        return;
    }
    
    auto& ctx = it->second;
    bool stateChanged = false;
    
    switch (cmdId) {
        case CameraCodec::CMD_GET_FIRMWARE_VERSION:
            ctx.state.cameraFirmwareVer = data.cameraFirmwareVer;
            ctx.state.gimbalFirmwareVer = data.gimbalFirmwareVer;
            stateChanged = true;
            break;
            
        case CameraCodec::CMD_GET_HARDWARE_ID:
            ctx.state.hardwareId = data.hardwareId;
            stateChanged = true;
            break;
            
        case CameraCodec::CMD_GET_SYSTEM_INFO:
            ctx.state.motionMode = data.motionMode;
            ctx.state.mountingDirection = data.mountingDirection;
            stateChanged = true;
            break;
            
        case CameraCodec::CMD_GET_ENCODING_PARAMS:
            ctx.state.currentFps = data.videoFrameRate;
            stateChanged = true;
            break;
            
        case CameraCodec::CMD_GET_ZOOM_MAX:
            ctx.state.zoomMax = data.zoomMax;
            stateChanged = true;
            break;
            
        case CameraCodec::CMD_GET_ZOOM:
            ctx.state.currentZoom = data.currentZoom;
            stateChanged = true;
            break;
            
        case CameraCodec::CMD_GET_GIMBAL_ATTITUDE:
        case CameraCodec::CMD_SET_GIMBAL_ATTITUDE:
            if (data.hasAttitude) {
                ctx.state.currentPan = data.yaw;
                ctx.state.currentTilt = data.pitch;
                // 先解锁再调用可能发射信号的方法，避免死锁
                GimbalController* gimbal = ctx.gimbalController.get();
                bool hasVelocity = data.hasVelocity;
                float pitchVel = data.pitchVelocity;
                float yawVel = data.yawVelocity;
                float rollVel = data.rollVelocity;
                
                locker.unlock();
                gimbal->updateAttitude(data.pitch, data.yaw);
                emit cameraStateChanged(cameraId, ctx.state);
                emit gimbalAttitudeUpdated(cameraId, data.pitch, data.yaw, data.roll);
                
                // ⭐ 如果有角速度数据，发射带角速度的信号
                if (hasVelocity) {
                    emit gimbalAttitudeWithVelocityUpdated(cameraId, 
                                                           data.pitch, data.yaw, data.roll,
                                                           pitchVel, yawVel, rollVel);
                }
                return;
            }
            break;
    }
    
    if (stateChanged) {
        emit cameraStateChanged(cameraId, ctx.state);
    }
}

// ============================================================================
// 内部辅助方法
// ============================================================================

void CameraService::registerAITrackerForCamera(quint8 cameraId, const AITrackingConfig& config)
{
    QMutexLocker locker(&m_mutex);
    
    auto it = m_cameras.find(cameraId);
    if (it == m_cameras.end() || !it->second.trackingController) {
        return;
    }
    
    it->second.trackingController->registerAITracker(config);
}

bool CameraService::setGimbalMotionMode(quint8 cameraId, int mode)
{
    QMutexLocker locker(&m_mutex);
    
    auto it = m_cameras.find(cameraId);
    if (it == m_cameras.end() || 
        it->second.state.connectionState != CameraConnectionState::Online ||
        !it->second.commandController) {
        return false;
    }
    
    bool success = it->second.commandController->setMotionMode(mode);
    if (success) {
        it->second.state.motionMode = mode;
        emit cameraStateChanged(cameraId, it->second.state);
    }
    return success;
}

bool CameraService::setEncodingParams(quint8 cameraId, const QString& codec, 
                                       const QString& resolution, int frameRate)
{
    QMutexLocker locker(&m_mutex);
    
    auto it = m_cameras.find(cameraId);
    if (it == m_cameras.end() || 
        it->second.state.connectionState != CameraConnectionState::Online ||
        !it->second.commandController) {
        return false;
    }
    
    return it->second.commandController->setEncodingParams(codec, resolution, frameRate);
}

bool CameraService::setVideoOutputMode(quint8 cameraId, int outputMode)
{
    QMutexLocker locker(&m_mutex);
    
    auto it = m_cameras.find(cameraId);
    if (it == m_cameras.end() || 
        it->second.state.connectionState != CameraConnectionState::Online ||
        !it->second.commandController) {
        return false;
    }
    
    return it->second.commandController->setVideoOutputMode(outputMode);
}

} // namespace RCS
