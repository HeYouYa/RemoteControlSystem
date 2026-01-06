#include "CameraService.h"
#include "../communication/CommunicationService.h"
#include "../ai/AITrackingService.h"
#include "../../application/log/LogManager.h"
#include "../../application/config/ConfigurationManager.h"
#include "../../application/error/ErrorManager.h"
#include "../../application/error/ErrorCode.h"
#include "../../events/ConfigEvents.h"
#include "../../domain/devices/camera/codecs/CameraCodec.h"
#include "workers/VideoDecoderWorker.h"
#include "workers/VideoEncoderTask.h"
#include <QDebug>
#include <QLoggingCategory>
#include <QTimer>
#include <QThread>
#include <QThreadPool>
#include <QDir>
#include <QJsonObject>
#include <QJsonArray>

// 状态判断相关常量
namespace {
    constexpr int CAMERA_HEARTBEAT_ONLINE_MS = 10000;   // 在线时心跳间隔：10秒（节省资源）
    constexpr int CAMERA_HEARTBEAT_OFFLINE_MS = 3000;   // 离线时心跳间隔：3秒（快速发现上线）
    constexpr int CAMERA_TIMEOUT_MS = 15000;            // 相机连接超时：15秒
    constexpr int VIDEO_FRAME_TIMEOUT_MS = 5000;        // 视频帧超时：5秒
    constexpr int MAX_HEARTBEAT_FAILURES = 2;           // 最大心跳失败次数
}

Q_LOGGING_CATEGORY(cameraService, "RCS.CameraService")

namespace RCS {

CameraService::CameraService(QObject* parent)
    : BaseService("CameraService", parent)
    , m_sequenceNumber(0)
    , m_communicationService(nullptr)
{
    qDebug() << "[CameraService] 创建相机服务";
}

void CameraService::setCommunicationService(CommunicationService* communicationService)
{
    m_communicationService = communicationService;
    qDebug() << "[CameraService] CommunicationService已注入";
}

void CameraService::setAITrackingService(AITrackingService* aiService)
{
    m_aiTrackingService = aiService;
    
    if (m_aiTrackingService) {
        // 连接AI跟踪服务信号
        connect(m_aiTrackingService, &AITrackingService::trackingTargetUpdated,
                this, [this](quint8 cameraId, const AITrackingTargetInfo& target) {
            QMutexLocker locker(&m_mutex);
            if (m_cameras.contains(cameraId)) {
                auto& ctx = m_cameras[cameraId];
                // 将AI坐标转换为视频坐标并更新跟踪框
                QSize videoSize(1920, 1080);  // 默认视频尺寸
                ctx.state.trackingBox = target.toVideoRect(videoSize.width(), videoSize.height());
                
                // 转换为TrackingTarget并发出信号
                TrackingTarget trackTarget;
                trackTarget.boundingBox = ctx.state.trackingBox;
                // 设置跟踪状态
                // AI状态码: 0=AI跟踪中, 1=短暂遮挡, 2=目标丢失, 3=已取消, 4=任意跟踪中
                trackTarget.trackStatus = static_cast<quint8>(target.trackStatus);
                
                emit trackingUpdated(cameraId, trackTarget);
            }
        }, Qt::QueuedConnection);
        
        connect(m_aiTrackingService, &AITrackingService::trackingStateChanged,
                this, [this](quint8 cameraId, AITrackingState state) {
            QMutexLocker locker(&m_mutex);
            if (m_cameras.contains(cameraId)) {
                auto& ctx = m_cameras[cameraId];
                // 根据AI跟踪状态更新相机状态
                if (state == AITrackingState::Tracking) {
                    ctx.state.isTracking = true;
                    ctx.state.controlMode = CameraControlMode::AutoTrack;
                } else if (state == AITrackingState::TrackingLost || 
                           state == AITrackingState::TrackingFailed ||
                           state == AITrackingState::Idle) {
                    ctx.state.isTracking = false;
                }
                emit cameraStateChanged(cameraId, ctx.state);
            }
        }, Qt::QueuedConnection);
        
        connect(m_aiTrackingService, &AITrackingService::trackingLost,
                this, [this](quint8 cameraId) {
            QMutexLocker locker(&m_mutex);
            if (m_cameras.contains(cameraId)) {
                auto& ctx = m_cameras[cameraId];
                ctx.state.isTracking = false;
                ctx.state.trackingBox = QRectF();
                emit trackingLost(cameraId);
            }
        }, Qt::QueuedConnection);
        
        connect(m_aiTrackingService, &AITrackingService::trackerError,
                this, [this](quint8 cameraId, const QString& error) {
            qWarning() << "[CameraService] AI跟踪器错误:" << cameraId << error;
            emit cameraError(cameraId, error);
        }, Qt::QueuedConnection);
        
        qDebug() << "[CameraService] AITrackingService已注入并连接信号";
    } else {
        qDebug() << "[CameraService] AITrackingService已清除";
    }
}

CameraService::~CameraService()
{
    // BaseService 析构函数会自动调用 shutdown()
    qDebug() << "[CameraService] 销毁相机服务";
}

// 实现 BaseService 的虚函数
bool CameraService::doInitialize()
{
    qDebug() << "[CameraService] 初始化相机服务";
    
    if (!eventBus()) {
        logWarning("EventBus未注入，无法初始化");
        return false;
    }
    
    if (!m_communicationService) {
        logWarning("CommunicationService未注入，无法初始化");
        return false;
    }
    
    // 注册相机数据回调（接收UDP数据）
    m_cameraDataCallbackId = m_communicationService->registerCameraDataCallback(
        [this](const QString& connectionId, const QByteArray& data) {
            onUdpDataReceived(connectionId, data);
        }
    );
    
    if (m_cameraDataCallbackId.isEmpty()) {
        logWarning("注册相机数据回调失败");
        return false;
    }
    
    qDebug() << "[CameraService] 相机数据回调已注册:" << m_cameraDataCallbackId;
    
    // 订阅配置重载事件
    eventBus()->subscribe("CONFIG_RELOADED", [this](std::shared_ptr<IEvent> event) {
        Q_UNUSED(event);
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
    
    // 从配置加载相机
    if (configManager()) {
        reloadCameraConfigs();
    }
    
    return true;
}

void CameraService::doStop()
{
    QMutexLocker locker(&m_mutex);
    logInfo(QString("停止相机服务，当前管理%1个相机").arg(m_cameras.size()));
    
    // 停止所有相机的视频流（使用内部版本，避免重复加锁）
    auto cameraIds = m_cameras.keys();
    for (quint8 cameraId : cameraIds) {
        stopVideoStreamInternal(cameraId);
    }
}

void CameraService::doShutdown()
{
    // 取消注册相机数据回调
    if (m_communicationService && !m_cameraDataCallbackId.isEmpty()) {
        m_communicationService->unregisterDeviceDataCallback(m_cameraDataCallbackId);
        m_cameraDataCallbackId.clear();
        qDebug() << "[CameraService] 相机数据回调已取消注册";
    }
    
    QMutexLocker locker(&m_mutex);
    logInfo(QString("关闭相机服务，当前管理%1个相机").arg(m_cameras.size()));
    
    // 注销所有相机（直接清理，不调用 unregisterCamera 避免重复操作）
    auto cameraIds = m_cameras.keys();
    for (quint8 cameraId : cameraIds) {
        auto& ctx = m_cameras[cameraId];
        
        qDebug() << "[CameraService] 清理相机:" << cameraId;
        
        // 1. 停止心跳定时器
        if (ctx.probeTimer) {
            ctx.probeTimer->stop();
            ctx.probeTimer->deleteLater();  // shutdown时使用deleteLater更安全
            ctx.probeTimer = nullptr;
        }
        
        // 2. 停止视频流和解码器（使用内部版本，避免重复加锁）
        if (ctx.state.streamState != VideoStreamState::Idle) {
            stopVideoStreamInternal(cameraId);
        }
        
        // 3. 停止录制
        if (ctx.state.recordingState != RecordingState::Idle) {
            stopRecording(cameraId);
        }
        
        // 4. 停止解码器（如果还在运行）
        if (ctx.decoderWorker || ctx.decoderThread) {
            stopVideoDecoder(cameraId);
        }
        
        qDebug() << "[CameraService] 相机清理完成:" << cameraId;
    }
    
    m_cameras.clear();
    qDebug() << "[CameraService] 所有相机已清理";
}

// ==================== 相机注册/注销 ====================

bool CameraService::registerCamera(quint8 cameraId, const CameraParams& params)
{
    QMutexLocker locker(&m_mutex);
    
    if (m_cameras.contains(cameraId)) {
        qWarning() << "[CameraService] 相机已注册:" << cameraId;
        return false;
    }
    
    CameraContext ctx;
    ctx.params = params;
    ctx.state.id = params.id;
    ctx.state.camera_id = cameraId;
    ctx.state.name = params.name;
    ctx.state.controlMode = CameraControlMode::Manual;
    ctx.state.lastUpdate = QDateTime::currentDateTime();
    
    // 直接设置 UDP 连接ID（连接已在 CommunicationService 中创建）
    // 格式必须与 CommunicationService 中的命名规则一致：UDP_CAM01
    ctx.udpConnectionId = QString("UDP_%1").arg(params.id.toUpper());
    
    m_cameras.insert(cameraId, ctx);
    
    qDebug() << "[CameraService] 注册相机:" << cameraId << params.id << params.name
             << "UDP连接ID:" << ctx.udpConnectionId;
    
    // 记录设备日志
    logInfo(QString("注册相机: ID=%1, 名称=%2, RTSP=%3, UDP连接ID=%4")
            .arg(cameraId).arg(params.name).arg(params.rtsp_url).arg(ctx.udpConnectionId));
    
    // 启动心跳监测
    startCameraHeartbeat(cameraId);
    
    emit cameraStateChanged(cameraId, ctx.state);
    
    return true;
}

void CameraService::unregisterCamera(quint8 cameraId)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_cameras.contains(cameraId)) {
        qWarning() << "[CameraService] 相机未注册:" << cameraId;
        return;
    }
    
    auto& ctx = m_cameras[cameraId];
    
    // 停止心跳监测
    stopCameraHeartbeat(cameraId);
    
    // 停止视频流
    if (ctx.state.streamState != VideoStreamState::Idle) {
        stopVideoStream(cameraId);
    }
    
    // 停止录制
    if (ctx.state.recordingState != RecordingState::Idle) {
        stopRecording(cameraId);
    }
    
    // 停止解码器
    stopVideoDecoder(cameraId);
    
    // 记录日志
    logInfo(QString("注销相机: ID=%1").arg(cameraId));
    
    m_cameras.remove(cameraId);
    qDebug() << "[CameraService] 注销相机:" << cameraId;
}

CameraInfo CameraService::getCameraState(quint8 cameraId) const
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_cameras.contains(cameraId)) {
        return CameraInfo();
    }
    
    return m_cameras[cameraId].state;
}

CameraParams CameraService::getCameraParams(quint8 cameraId) const
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_cameras.contains(cameraId)) {
        return CameraParams();
    }
    
    return m_cameras[cameraId].params;
}

QList<quint8> CameraService::getAllCameraIds() const
{
    QMutexLocker locker(&m_mutex);
    return m_cameras.keys();
}

void CameraService::reloadCameraConfigs()
{
    if (!configManager()) {
        logWarning("ConfigurationManager未设置");
        return;
    }
    
    logDebug("重载相机配置");
    
    // 从配置文件获取设备配置
    QJsonObject deviceConfig = configManager()->getDeviceConfig();
    
    if (deviceConfig.isEmpty()) {
        qWarning() << "[CameraService] 设备配置为空";
        return;
    }
    
    // 解析相机配置
    QJsonArray cameras = deviceConfig.value("cameras").toArray();
    
    qDebug() << "[CameraService] 找到" << cameras.size() << "个相机配置";
    
    for (const QJsonValue& cameraVal : cameras) {
        QJsonObject cameraObj = cameraVal.toObject();
        
        CameraParams params;
        params.id = cameraObj.value("id").toString();
        params.camera_id = static_cast<quint8>(cameraObj.value("camera_id").toInt());
        params.name = cameraObj.value("name").toString();
        params.ip = cameraObj.value("ip").toString();
        params.port = static_cast<quint16>(cameraObj.value("port").toInt(37260));
        params.rtsp_url = cameraObj.value("rtsp_url").toString();
        params.resolution = cameraObj.value("resolution").toString("1920x1080");
        params.frameRate = static_cast<quint8>(cameraObj.value("frameRate").toInt(25));
        params.codec = cameraObj.value("codec").toString("h264");
        params.flip_vertical = cameraObj.value("flip_vertical").toBool(false);
        params.retry_interval_ms = static_cast<quint16>(cameraObj.value("retry_interval_ms").toInt(300));
        params.recording_path = cameraObj.value("recording_path").toString("/tmp/recordings");
        
        // 解析运动模式 (Requirements: 1.2)
        params.motionMode = cameraObj.value("motion_mode").toInt(0);
        
        // 解析AI跟踪配置 (Requirements: 3.1, 3.2, 3.3)
        AITrackingConfig aiTrackingConfig;
        if (cameraObj.contains("ai_tracking")) {
            QJsonObject aiTrackingObj = cameraObj.value("ai_tracking").toObject();
            aiTrackingConfig.enabled = aiTrackingObj.value("enabled").toBool(false);
            aiTrackingConfig.type = aiTrackingObj.value("type").toString("hardware");
            aiTrackingConfig.aiModuleIp = aiTrackingObj.value("ip").toString();
            aiTrackingConfig.aiModulePort = static_cast<quint16>(aiTrackingObj.value("port").toInt(37260));
            
            qDebug() << "[CameraService] 相机" << params.camera_id << "AI跟踪配置:"
                     << "enabled=" << aiTrackingConfig.enabled
                     << "type=" << aiTrackingConfig.type
                     << "ip=" << aiTrackingConfig.aiModuleIp
                     << "port=" << aiTrackingConfig.aiModulePort;
        }
        
        // 注册或最小化热更
        quint8 camId = params.camera_id;
        if (!m_cameras.contains(camId)) {
            if (!registerCamera(camId, params)) {
                qWarning() << "[CameraService] 注册相机失败:" << params.id;
            } else {
                // 新注册相机：注册AI跟踪器 (Requirements: 3.1, 3.2)
                registerAITrackerForCamera(camId, aiTrackingConfig);
            }
        } else {
            // 已注册：计算差异并按映射采取动作
            auto& ctx = m_cameras[camId];
            const CameraParams old = ctx.params;
            QStringList diffs;
            bool needDecoderRestart = false;
            bool needUdpReconnect = false;

            if (old.rtsp_url != params.rtsp_url) { diffs << QString("rtsp_url: %1 -> %2").arg(old.rtsp_url, params.rtsp_url); needDecoderRestart = true; }
            if (old.codec != params.codec) { diffs << QString("codec: %1 -> %2").arg(old.codec, params.codec); needDecoderRestart = true; }
            if (old.resolution != params.resolution) { diffs << QString("resolution: %1 -> %2").arg(old.resolution, params.resolution); needDecoderRestart = true; }
            if (old.frameRate != params.frameRate) { diffs << QString("frameRate: %1 -> %2").arg(old.frameRate).arg(params.frameRate); needDecoderRestart = true; }
            if (old.ip != params.ip || old.port != params.port) { diffs << QString("udp: %1:%2 -> %3:%4").arg(old.ip).arg(old.port).arg(params.ip).arg(params.port); needUdpReconnect = true; }
            if (old.retry_interval_ms != params.retry_interval_ms) { diffs << QString("retry_interval: %1 -> %2").arg(old.retry_interval_ms).arg(params.retry_interval_ms); needUdpReconnect = true; }

            if (old.recording_path != params.recording_path) { diffs << QString("recording_path: %1 -> %2").arg(old.recording_path, params.recording_path); }

            // 检测 motionMode 变化 (Requirements: 1.2)
            bool needMotionModeUpdate = false;
            if (old.motionMode != params.motionMode) {
                diffs << QString("motionMode: %1 -> %2").arg(old.motionMode).arg(params.motionMode);
                needMotionModeUpdate = true;
            }

            // 检测编码参数变化 (Requirements: 1.3)
            bool needEncodingParamsUpdate = false;
            if (old.codec != params.codec || old.resolution != params.resolution || old.frameRate != params.frameRate) {
                needEncodingParamsUpdate = true;
            }

            // 应用参数
            ctx.params = params;

            // 执行动作（先控制面，后解码）
            if (needUdpReconnect) {
                qCInfo(cameraService) << QString("[CameraService] 相机%1 UDP控制参数变更，更新连接ID").arg(camId);
                // UDP 连接由 CommunicationService 管理，这里只更新 connectionId
                // 格式必须与 CommunicationService 中的命名规则一致：UDP_CAM01
                ctx.udpConnectionId = QString("UDP_%1").arg(params.id.toUpper());
            }

            if (needDecoderRestart) {
                qCInfo(cameraService) << QString("[CameraService] 相机%1 视频参数变更，重启解码器").arg(camId);
                // 如果当前在Streaming或Paused，重启解码器
                const auto prevState = ctx.state.streamState;
                bool wasRunning = (prevState == VideoStreamState::Streaming || prevState == VideoStreamState::Paused);
                stopVideoDecoder(camId);
                if (wasRunning) {
                    if (!startVideoDecoder(camId)) {
                        logError(QString("相机%1解码器重启失败").arg(camId), "视频参数变更后解码器重启失败");
                        // 回滚：尽力回滚旧参数（仅记录，详尽回滚可后续实现）
                    }
                }
            }

            // 发送运动模式命令到设备 (Requirements: 1.2)
            if (needMotionModeUpdate && ctx.connectionState == CameraConnectionState::Online) {
                qCInfo(cameraService) << QString("[CameraService] 相机%1 运动模式变更，发送命令到设备").arg(camId);
                setGimbalMotionMode(camId, params.motionMode);
            }

            // 发送编码参数命令到设备 (Requirements: 1.3)
            if (needEncodingParamsUpdate && ctx.connectionState == CameraConnectionState::Online) {
                qCInfo(cameraService) << QString("[CameraService] 相机%1 编码参数变更，发送命令到设备").arg(camId);
                setEncodingParams(camId, params.codec, params.resolution, params.frameRate);
            }

            if (!diffs.isEmpty()) {
                qCInfo(cameraService) << QString("[CameraService] 相机%1参数变更: ").arg(camId) << diffs.join(", ");
            }
            
            // 热更新AI跟踪配置 (Requirements: 3.4)
            registerAITrackerForCamera(camId, aiTrackingConfig);

            // 更新状态
            emit cameraStateChanged(camId, ctx.state);
        }
    }
    
    qDebug() << "[CameraService] 相机配置重载完成";
}

// ==================== 视频解码器管理 ====================

bool CameraService::startVideoDecoder(quint8 cameraId)
{
    if (!m_cameras.contains(cameraId)) {
        return false;
    }
    
    auto& ctx = m_cameras[cameraId];
    
    // 如果已经在运行，先停止
    if (ctx.decoderWorker) {
        stopVideoDecoder(cameraId);
    }
    
    qDebug() << "[CameraService] 启动视频解码器:" << cameraId << ctx.params.rtsp_url;
    
    // 创建Worker线程
    ctx.decoderThread = new QThread(this);
    ctx.decoderThread->setObjectName(QString("CameraDecoder_%1").arg(cameraId));
    
    // 创建Worker
    ctx.decoderWorker = new VideoDecoderWorker();
    ctx.decoderWorker->moveToThread(ctx.decoderThread);
    
    // 配置Worker
    ctx.decoderWorker->setRtspUrl(ctx.params.rtsp_url);
    ctx.decoderWorker->setHardwareAcceleration(true);  // 启用VAAPI硬件加速
    ctx.decoderWorker->setFlipVertical(ctx.params.flip_vertical);  // 设置是否翻转
    
    // 接信号时显式指定Qt::QueuedConnection确保跨线程安全
    // （注意：必须在moveToThread之后，start之前连接）
    VideoDecoderWorker* worker = ctx.decoderWorker;  // 捕获指针
    
    connect(worker, &VideoDecoderWorker::connected,
            this, [this, cameraId]() {
        qDebug() << "[CameraService] ✅ 收到connected信号，相机:" << cameraId;
        QMutexLocker locker(&m_mutex);
        if (m_cameras.contains(cameraId)) {
            auto& ctx = m_cameras[cameraId];
            ctx.state.streamState = VideoStreamState::Streaming;
            // 同步更新 videoState 以便 ViewModel 正确显示
            if (ctx.state.recordingState == RecordingState::Recording) {
                ctx.state.videoState = VideoState::Recording;
            } else {
                ctx.state.videoState = VideoState::Playing;
            }
            qDebug() << "[CameraService] ✅ 设置streamState为Streaming，videoState为Playing，相机:" << cameraId;
            // 发出状态变化信号通知ViewModel
            emit cameraStateChanged(cameraId, ctx.state);
            qDebug() << "[CameraService] ✅ 发出cameraStateChanged信号";
            
            if (logManager()) {
                logManager()->logDevice(QString::number(cameraId), "camera", "video_stream_connected",
                                       LogLevel::Info, "视频流已连接");
            }
        } else {
            qWarning() << "[CameraService] ❌ connected信号处理：相机不存在:" << cameraId;
        }
    }, Qt::QueuedConnection);
    
    connect(ctx.decoderWorker, &VideoDecoderWorker::disconnected,
            this, [this, cameraId]() {
        QMutexLocker locker(&m_mutex);
        if (m_cameras.contains(cameraId)) {
            auto& ctx = m_cameras[cameraId];
            ctx.state.streamState = VideoStreamState::Idle;
            ctx.state.videoState = VideoState::Stopped;
            // 发出状态变化信号通知ViewModel
            emit cameraStateChanged(cameraId, ctx.state);
        }
    }, Qt::QueuedConnection);
    
    connect(ctx.decoderWorker, &VideoDecoderWorker::error,
            this, [this, cameraId](const QString& errorMsg) {
        qWarning() << "[CameraService] 解码器错误:" << cameraId << errorMsg;
        emit cameraError(cameraId, errorMsg);
        
        if (logManager()) {
            logManager()->logDevice(QString::number(cameraId), "camera", "decoder_error",
                                   LogLevel::Critical, errorMsg);
        }
    }, Qt::QueuedConnection);
    
    connect(ctx.decoderWorker, &VideoDecoderWorker::statusChanged,
            this, [this, cameraId](const QString& status) {
        qDebug() << "[CameraService] 解码器状态:" << cameraId << status;
    }, Qt::QueuedConnection);
    
    // ✅ 关键修复：帧就绪信号也需要Qt::QueuedConnection
    connect(ctx.decoderWorker, &VideoDecoderWorker::frameReady,
            this, [this, cameraId](const QImage& frame) {
        QMutexLocker locker(&m_mutex);
        if (m_cameras.contains(cameraId)) {
            // 更新最后视频帧时间（新增）
            m_cameras[cameraId].lastVideoFrameTime = QDateTime::currentDateTime();
            // 发送帧就绪信号
            emit videoFrameReady(cameraId, frame);
            
            // TODO: 如果正在录制，添加到编码队列
            // if (m_cameras[cameraId].state.recordingState == RecordingState::Recording) {
            //     // 需要实现录制编码器
            // }
        }
    }, Qt::QueuedConnection);
    
    // ✅ 线程启动时启动Worker（这个不需要QueuedConnection，因为在同一线程）
    connect(ctx.decoderThread, &QThread::started,
            ctx.decoderWorker, &VideoDecoderWorker::start);
    
    // ✅ 线程结束时清理Worker（这个不需要QueuedConnection，因为在同一线程）
    connect(ctx.decoderThread, &QThread::finished,
            ctx.decoderWorker, &QObject::deleteLater);
    
    // 启动线程
    ctx.decoderThread->start();
    
    qDebug() << "[CameraService] 视频解码器线程已启动:" << cameraId;
    
    return true;
}

void CameraService::stopVideoDecoder(quint8 cameraId)
{
    if (!m_cameras.contains(cameraId)) {
        return;
    }
    
    auto& ctx = m_cameras[cameraId];
    
    qDebug() << "[CameraService] 停止视频解码器:" << cameraId;
    
    if (ctx.decoderWorker) {
        // 直接调用stop()设置停止标志，这是线程安全的（atomic变量）
        // 不使用invokeMethod，因为可能导致死锁
        ctx.decoderWorker->stop();
        
        // 等待线程结束
        if (ctx.decoderThread && ctx.decoderThread->isRunning()) {
            qDebug() << "[CameraService] 等待解码器线程退出:" << cameraId;
            ctx.decoderThread->quit();
            
            // 等待2秒，因为中断回调已经设置，应该很快退出
            if (!ctx.decoderThread->wait(2000)) {
                qWarning() << "[CameraService] 解码器线程2秒内未退出，强制终止:" << cameraId;
                ctx.decoderThread->terminate();
                ctx.decoderThread->wait(1000);
            } else {
                qDebug() << "[CameraService] 解码器线程正常退出:" << cameraId;
            }
        }
        
        // 立即删除线程对象
        if (ctx.decoderThread) {
            delete ctx.decoderThread;
            ctx.decoderThread = nullptr;
        }
        
        ctx.decoderWorker = nullptr;  // Worker会被线程自动删除
    }
    
    ctx.state.streamState = VideoStreamState::Idle;
    ctx.state.currentFps = 0;
    
    qDebug() << "[CameraService] 视频解码器已停止:" << cameraId;
}

// ==================== 视频流控制 ====================

bool CameraService::startVideoStream(quint8 cameraId)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_cameras.contains(cameraId)) {
        if (errorManager()) {
            reportError(ErrorCodes::DEVICE_NOT_FOUND,
                       QString("相机%1未注册").arg(cameraId));
        }
        qWarning() << "[CameraService] 相机未注册:" << cameraId;
        return false;
    }
    
    auto& ctx = m_cameras[cameraId];
    
    if (ctx.state.streamState == VideoStreamState::Streaming) {
        qDebug() << "[CameraService] 视频流已在运行:" << cameraId;
        return true;
    }
    
    // 检查连接状态
    if (ctx.connectionState != CameraConnectionState::Online) {
        if (errorManager()) {
            reportError(ErrorCodes::CAMERA_NOT_CONNECTED,
                       QString("相机%1未连接，无法启动视频流").arg(cameraId));
        }
        
        logWarning(QString("相机%1未连接(状态:%2)，无法启动视频流")
                  .arg(cameraId).arg(static_cast<int>(ctx.connectionState)));
        
        return false;
    }
    
    qDebug() << "[CameraService] 启动视频流:" << cameraId;
    
    // 立即设置状态为启动中
    ctx.state.streamState = VideoStreamState::Starting;
    
    // 启动解码器
    if (!startVideoDecoder(cameraId)) {
        qWarning() << "[CameraService] 启动解码器失败:" << cameraId;
        ctx.state.streamState = VideoStreamState::Idle;
        return false;
    }
    
    // 记录日志
    logInfo(QString("相机%1启动视频流: %2").arg(cameraId).arg(ctx.params.rtsp_url));
    
    emit cameraStateChanged(cameraId, ctx.state);
    
    return true;
}

bool CameraService::stopVideoStream(quint8 cameraId)
{
    QMutexLocker locker(&m_mutex);
    return stopVideoStreamInternal(cameraId);
}

// 内部版本，不加锁，供已持有锁的方法调用
bool CameraService::stopVideoStreamInternal(quint8 cameraId)
{
    if (!m_cameras.contains(cameraId)) {
        return false;
    }
    
    auto& ctx = m_cameras[cameraId];
    
    qDebug() << "[CameraService] 停止视频流:" << cameraId;
    
    // 停止解码器
    stopVideoDecoder(cameraId);
    
    // 立即设置状态为Idle/Stopped
    ctx.state.streamState = VideoStreamState::Idle;
    ctx.state.videoState = VideoState::Stopped;
    
    // 记录日志
    logInfo(QString("相机%1停止视频流").arg(cameraId));
    
    emit cameraStateChanged(cameraId, ctx.state);
    
    return true;
}

bool CameraService::pauseVideoStream(quint8 cameraId)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_cameras.contains(cameraId)) {
        return false;
    }
    
    auto& ctx = m_cameras[cameraId];
    
    // 检查视频流状态
    if (ctx.state.streamState != VideoStreamState::Streaming) {
        if (errorManager()) {
            reportError(ErrorCodes::CAMERA_STREAM_NOT_STARTED,
                       QString("相机%1视频流未运行，无法暂停").arg(cameraId));
        }
        
        logWarning(QString("相机%1视频流未运行，无法暂停").arg(cameraId));
        
        return false;
    }
    
    ctx.state.streamState = VideoStreamState::Paused;
    
    qDebug() << "[CameraService] 暂停视频流:" << cameraId;

    emit cameraStateChanged(cameraId, ctx.state);
    
    return true;
}

bool CameraService::resumeVideoStream(quint8 cameraId)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_cameras.contains(cameraId)) {
        return false;
    }
    
    auto& ctx = m_cameras[cameraId];
    
    // 检查视频流状态
    if (ctx.state.streamState != VideoStreamState::Paused) {
        if (errorManager()) {
            errorManager()->reportError(
                ErrorCodes::CAMERA_STREAM_NOT_STARTED,
                QString("相机%1视频流未暂停，无法恢复").arg(cameraId),
                "CameraService::resumeVideoStream",
                __FILE__, __LINE__, Q_FUNC_INFO
            );
        }
        
        if (logManager()) {
            logManager()->logDevice(QString::number(cameraId), "camera", "stream_resume_failed",
                                   LogLevel::Warning, "视频流未暂停，无法恢复");
        }
        
        return false;
    }
    
    ctx.state.streamState = VideoStreamState::Streaming;
    
    qDebug() << "[CameraService] 恢复视频流:" << cameraId;
    emit cameraStateChanged(cameraId, ctx.state);
    
    return true;
}

// ==================== PTZ控制 ====================

bool CameraService::setControlMode(quint8 cameraId, CameraControlMode mode)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_cameras.contains(cameraId)) {
        return false;
    }
    
    auto& ctx = m_cameras[cameraId];
    
    // 检查连接状态
    if (ctx.connectionState != CameraConnectionState::Online) {
        if (errorManager()) {
            errorManager()->reportError(
                ErrorCodes::CAMERA_NOT_CONNECTED,
                QString("相机%1未连接，无法设置控制模式").arg(cameraId),
                "CameraService::setControlMode",
                __FILE__, __LINE__, Q_FUNC_INFO
            );
        }
        return false;
    }
    
    ctx.state.controlMode = mode;
    
    qDebug() << "[CameraService] 设置控制模式:" << cameraId 
             << (mode == CameraControlMode::Manual ? "手动" : "自动跟踪");
    emit cameraStateChanged(cameraId, ctx.state);
    
    return true;
}

bool CameraService::controlGimbal(quint8 cameraId, const GimbalControl& control)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_cameras.contains(cameraId)) {
        return false;
    }
    
    auto& ctx = m_cameras[cameraId];
    
    // 检查连接状态
    if (ctx.connectionState != CameraConnectionState::Online) {
        if (errorManager()) {
            errorManager()->reportError(
                ErrorCodes::CAMERA_PTZ_CONTROL_FAILED,
                QString("相机%1未连接，无法控制云台").arg(cameraId),
                "CameraService::controlGimbal",
                __FILE__, __LINE__, Q_FUNC_INFO
            );
        }
        return false;
    }
    
    // 检查控制模式
    // 注意：停止命令(stop=true)在任何模式下都允许执行，以确保能正常停止AI跟踪等场景
    if (ctx.state.controlMode != CameraControlMode::Manual && !control.stop) {
        if (errorManager()) {
            errorManager()->reportError(
                ErrorCodes::CAMERA_PTZ_CONTROL_FAILED,
                QString("相机%1非手动模式，无法控制云台").arg(cameraId),
                "CameraService::controlGimbal",
                __FILE__, __LINE__, Q_FUNC_INFO
            );
        }
        qWarning() << "[CameraService] 非手动模式，无法控制云台:" << cameraId 
                   << "当前模式:" << (ctx.state.controlMode == CameraControlMode::Manual ? "Manual" : 
                                  ctx.state.controlMode == CameraControlMode::AutoTrack ? "AutoTrack" : "Unknown")
                   << "stop标志:" << control.stop;
        return false;
    }
    
    // 构建PTZ控制包
    QByteArray packet = buildPtzControlPacket(cameraId, control);
    
    // 发送UDP命令
    bool success = sendPtzCommand(cameraId, packet);
    
    if (success) {
        qDebug() << "[CameraService] 云台控制:" << cameraId 
                 << "Pan:" << control.panSpeed 
                 << "Tilt:" << control.tiltSpeed;
        
        // 延迟请求姿态更新（云台转动命令不返回姿态数据）
        QTimer::singleShot(100, this, [this, cameraId]() {
            requestGimbalAttitude(cameraId);
        });
    }
    
    return success;
}

bool CameraService::stopGimbal(quint8 cameraId)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_cameras.contains(cameraId)) {
        return false;
    }
    
    auto& ctx = m_cameras[cameraId];
    
    // 停止操作时，如果未连接则静默返回（不报错）
    // 因为既然没连接就没有操作在进行，停止是无意义的
    if (ctx.connectionState != CameraConnectionState::Online) {
        return false;
    }
    
    locker.unlock();  // 释放锁，因为controlGimbal会再次加锁
    
    GimbalControl stopControl;
    stopControl.cameraId = cameraId;
    stopControl.stop = true;
    
    return controlGimbal(cameraId, stopControl);
}

bool CameraService::resetGimbalPosition(quint8 cameraId)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_cameras.contains(cameraId)) {
        return false;
    }
    
    auto& ctx = m_cameras[cameraId];
    
    // ✅ 检查连接状态
    if (ctx.connectionState != CameraConnectionState::Online) {
        if (errorManager()) {
            errorManager()->reportError(
                ErrorCodes::CAMERA_PTZ_CONTROL_FAILED,
                QString("相机%1未连接，无法复位云台").arg(cameraId),
                "CameraService::resetGimbalPosition",
                __FILE__, __LINE__, Q_FUNC_INFO
            );
        }
        return false;
    }
    
    qDebug() << "[CameraService] 重置云台位置:" << cameraId;
    
    // 发送云台姿态设置命令（回到初始位置：pan=0, tilt=0）
    QByteArray payload;
    // 云台姿态设置：Pan角度(2B) + Tilt角度(2B)，小端序
    qint16 panAngle = 0;    // 水平角度：0度
    qint16 tiltAngle = 0;   // 垂直角度：0度
    
    payload.append(static_cast<char>(panAngle & 0xFF));
    payload.append(static_cast<char>((panAngle >> 8) & 0xFF));
    payload.append(static_cast<char>(tiltAngle & 0xFF));
    payload.append(static_cast<char>((tiltAngle >> 8) & 0xFF));
    
    QByteArray packet = CameraCodec::buildCommand(
        CameraCodec::CMD_SET_GIMBAL_ATTITUDE,
        payload,
        m_sequenceNumber++
    );
    
    bool success = sendPtzCommand(cameraId, packet);
    
    if (success) {
        qDebug() << "[CameraService] 云台复位命令已发送:" << cameraId;
        
        if (logManager()) {
            logManager()->logDevice(QString::number(cameraId), "camera", "gimbal_reset",
                                   LogLevel::Info, "云台位置已复位");
        }
    }
    
    return success;
}

// ==================== PTZ协议（占位） ====================

bool CameraService::sendPtzCommand(quint8 cameraId, const QByteArray& command)
{
    if (!m_cameras.contains(cameraId)) {
        qCWarning(cameraService) << "[CameraService] ❌ 发送PTZ命令失败：相机不存在，ID:" << cameraId;
        return false;
    }
    
    auto& ctx = m_cameras[cameraId];
    
    if (ctx.udpConnectionId.isEmpty()) {
        qCCritical(cameraService) << "[CameraService] ❌ UDP连接ID为空，相机:" << cameraId;
        return false;
    }
    
    if (!m_communicationService) {
        qCCritical(cameraService) << "[CameraService] ❌ CommunicationService未设置";
        return false;
    }
    
    qCInfo(cameraService) << "[CameraService] 🔵 发送UDP数据，连接ID:" << ctx.udpConnectionId
                          << "数据长度:" << command.size();
    
    // 构造 CommunicationMessage
    CommunicationMessage message;
    message.messageId = QString("ptz_%1_%2").arg(cameraId).arg(QDateTime::currentMSecsSinceEpoch());
    message.type = MessageType::Command;
    message.priority = MessagePriority::Normal;
    message.payload = command;
    message.timestamp = QDateTime::currentDateTime();
    
    // 使用 CommunicationService 发送 UDP 数据
    bool success = m_communicationService->sendMessage(ctx.udpConnectionId, message);
    
    if (success) {
        qCInfo(cameraService) << "[CameraService] ✅ UDP数据发送成功";
    } else {
        qCWarning(cameraService) << "[CameraService] ❌ UDP数据发送失败";
    }
    
    return success;
}

QByteArray CameraService::buildPtzControlPacket(quint8 cameraId, const GimbalControl& control)
{
    Q_UNUSED(cameraId);  // cameraId已在路由层使用，协议层不需要
    
    QByteArray packet;
    
    // 如果是停止命令，发送全0速度
    if (control.stop) {
        QByteArray payload = CameraCodec::buildGimbalTurnPayload(0, 0);
        packet = CameraCodec::buildCommand(CameraCodec::CMD_SET_GIMBAL_TURN, 
                                          payload, 
                                          m_sequenceNumber++);
        
        qDebug() << "[CameraService] 构建PTZ停止命令:" << packet.toHex();
        return packet;
    }
    
    // 云台转动控制
    if (control.panSpeed != 0.0f || control.tiltSpeed != 0.0f) {
        // 将float速度转换为qint16 (-100 到 100)
        qint16 panSpeed = static_cast<qint16>(qBound(-100.0f, control.panSpeed, 100.0f));
        qint16 tiltSpeed = static_cast<qint16>(qBound(-100.0f, control.tiltSpeed, 100.0f));
        
        QByteArray payload = CameraCodec::buildGimbalTurnPayload(panSpeed, tiltSpeed);
        packet = CameraCodec::buildCommand(CameraCodec::CMD_SET_GIMBAL_TURN, 
                                          payload, 
                                          m_sequenceNumber++);
        
        qDebug() << "[CameraService] 构建PTZ转动命令: Pan=" << panSpeed 
                 << "Tilt=" << tiltSpeed << "Hex:" << packet.toHex();
    }
    
    // 变焦控制
    if (control.zoomSpeed != 0.0f) {
        qint16 zoomSpeed = static_cast<qint16>(qBound(-100.0f, control.zoomSpeed, 100.0f));
        
        QByteArray payload = CameraCodec::buildZoomPayload(zoomSpeed);
        packet = CameraCodec::buildCommand(CameraCodec::CMD_SET_MANUAL_ZOOM, 
                                          payload, 
                                          m_sequenceNumber++);
        
        qDebug() << "[CameraService] 构建变焦命令: Zoom=" << zoomSpeed 
                 << "Hex:" << packet.toHex();
    }
    
    return packet;
}

// ==================== 录制控制 ====================

QString CameraService::generateRecordingFilename(quint8 cameraId)
{
    QString timestamp = QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss");
    return QString("camera%1_%2.mp4").arg(cameraId).arg(timestamp);
}

bool CameraService::startRecording(quint8 cameraId, const QString& outputPath)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_cameras.contains(cameraId)) {
        return false;
    }
    
    auto& ctx = m_cameras[cameraId];
    
    // ✅ 检查连接状态
    if (ctx.connectionState != CameraConnectionState::Online) {
        if (errorManager()) {
            errorManager()->reportError(
                ErrorCodes::CAMERA_NOT_CONNECTED,
                QString("相机%1未连接，无法开始录制").arg(cameraId),
                "CameraService::startRecording",
                __FILE__, __LINE__, Q_FUNC_INFO
            );
        }
        return false;
    }
    
    if (ctx.state.recordingState != RecordingState::Idle) {
        qWarning() << "[CameraService] 已在录制中:" << cameraId;
        return false;
    }
    
    // ✅ 检查视频流是否正在运行
    if (ctx.state.streamState != VideoStreamState::Streaming) {
        if (errorManager()) {
            errorManager()->reportError(
                ErrorCodes::CAMERA_RECORDING_FAILED,
                QString("相机%1视频流未运行，无法录制").arg(cameraId),
                "CameraService::startRecording",
                __FILE__, __LINE__, Q_FUNC_INFO
            );
        }
        qWarning() << "[CameraService] 视频流未运行，无法录制:" << cameraId;
        return false;
    }
    
    // 生成录制文件路径
    QString filePath = outputPath.isEmpty() ? 
        ctx.params.recording_path + "/" + generateRecordingFilename(cameraId) : outputPath;
    
    // 确保录制目录存在
    QFileInfo fileInfo(filePath);
    QDir dir = fileInfo.dir();
    if (!dir.exists()) {
        if (!dir.mkpath(".")) {
            qCritical() << "[CameraService] 无法创建录制目录:" << dir.path();
            return false;
        }
    }
    
    qDebug() << "[CameraService] 开始录制:" << cameraId << filePath;
    
    // 创建录制上下文
    ctx.recordingContext = new RecordingContext();
    
    // 获取视频尺寸（优先从解码器获取，否则使用参数默认值）
    int width = 1920;   // 默认值
    int height = 1080;
    int fps = ctx.params.frameRate;
    
    // 尝试从解码器Worker获取实际分辨率
    if (ctx.decoderWorker) {
        // 注意：这需要解码器已经开始接收帧
        // 如果解码器还未获取到帧信息，使用默认值
        // TODO: 可以在VideoDecoderWorker中添加getWidth/getHeight方法
        qDebug() << "[CameraService] 使用默认分辨率:" << width << "x" << height;
    }
    
    // 解析参数中的分辨率（如果有）
    if (!ctx.params.resolution.isEmpty()) {
        QStringList parts = ctx.params.resolution.split('x', Qt::SkipEmptyParts);
        if (parts.size() == 2) {
            bool ok1, ok2;
            int w = parts[0].toInt(&ok1);
            int h = parts[1].toInt(&ok2);
            if (ok1 && ok2) {
                width = w;
                height = h;
                qDebug() << "[CameraService] 从参数获取分辨率:" << width << "x" << height;
            }
        }
    }
    
    // 初始化录制上下文
    if (!ctx.recordingContext->initialize(filePath, width, height, fps)) {
        delete ctx.recordingContext;
        ctx.recordingContext = nullptr;
        
        qCritical() << "[CameraService] 录制上下文初始化失败:" << cameraId;
        
        // 报告错误
        if (errorManager()) {
            errorManager()->reportError(
                ErrorCodes::CAMERA_RECORDING_FAILED,
                QString("相机%1录制初始化失败").arg(cameraId),
                "CameraService::startRecording",
                __FILE__, __LINE__, Q_FUNC_INFO
            );
        }
        
        return false;  // ✅ 失败时不更新状态，直接返回
    }
    
    // ✅ 只在初始化成功后才更新状态
    ctx.currentRecordingFile = filePath;
    ctx.recordingStartTime = QDateTime::currentDateTime();
    ctx.state.recordingState = RecordingState::Recording;
    ctx.state.recordingFilePath = filePath;
    
    emit recordingStateChanged(cameraId, RecordingState::Recording, filePath);
    
    // 记录日志
    if (logManager()) {
        logManager()->logDevice(QString::number(cameraId), "camera", "recording_started",
                               LogLevel::Info, 
                               QString("开始录制: %1").arg(filePath));
    }
    
    qDebug() << "[CameraService] 录制已启动:" << cameraId;
    
    return true;
}

bool CameraService::stopRecording(quint8 cameraId)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_cameras.contains(cameraId)) {
        return false;
    }
    
    auto& ctx = m_cameras[cameraId];
    
    if (ctx.state.recordingState == RecordingState::Idle) {
        return true;
    }
    
    qDebug() << "[CameraService] 停止录制:" << cameraId;
    
    // 等待线程池中的编码任务完成
    QThreadPool::globalInstance()->waitForDone();
    
    // 完成录制（写入文件尾）
    if (ctx.recordingContext) {
        ctx.recordingContext->finalize();
        ctx.recordingContext->cleanup();
        delete ctx.recordingContext;
        ctx.recordingContext = nullptr;
    }
    
    QString recordedFile = ctx.currentRecordingFile;
    qint64 duration = ctx.recordingStartTime.secsTo(QDateTime::currentDateTime());
    
    ctx.state.recordingState = RecordingState::Idle;
    ctx.state.recordingFilePath.clear();
    ctx.state.recordingDuration = 0;
    ctx.currentRecordingFile.clear();
    
    emit recordingStateChanged(cameraId, RecordingState::Idle, QString());
    
    // 记录日志
    if (logManager()) {
        logManager()->logDevice(QString::number(cameraId), "camera", "recording_stopped",
                               LogLevel::Info, 
                               QString("停止录制: %1, 时长: %2秒")
                                   .arg(recordedFile).arg(duration));
    }
    
    qDebug() << "[CameraService] 录制已停止:" << cameraId 
             << "文件:" << recordedFile
             << "时长:" << duration << "秒";
    
    return true;
}

bool CameraService::pauseRecording(quint8 cameraId)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_cameras.contains(cameraId)) {
        return false;
    }
    
    auto& ctx = m_cameras[cameraId];
    
    // ✅ 检查录制状态
    if (ctx.state.recordingState != RecordingState::Recording) {
        if (errorManager()) {
            errorManager()->reportError(
                ErrorCodes::CAMERA_RECORDING_FAILED,
                QString("相机%1未在录制，无法暂停").arg(cameraId),
                "CameraService::pauseRecording",
                __FILE__, __LINE__, Q_FUNC_INFO
            );
        }
        return false;
    }
    
    ctx.state.recordingState = RecordingState::Paused;

    qDebug() << "[CameraService] 暂停录制:" << cameraId;
    emit recordingStateChanged(cameraId, RecordingState::Paused, ctx.currentRecordingFile);
    
    return true;
}

bool CameraService::resumeRecording(quint8 cameraId)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_cameras.contains(cameraId)) {
        return false;
    }
    
    auto& ctx = m_cameras[cameraId];
    
    // ✅ 检查录制状态
    if (ctx.state.recordingState != RecordingState::Paused) {
        if (errorManager()) {
            errorManager()->reportError(
                ErrorCodes::CAMERA_RECORDING_FAILED,
                QString("相机%1录制未暂停，无法恢复").arg(cameraId),
                "CameraService::resumeRecording",
                __FILE__, __LINE__, Q_FUNC_INFO
            );
        }
        return false;
    }
    
    ctx.state.recordingState = RecordingState::Recording;
        
    qDebug() << "[CameraService] 恢复录制:" << cameraId;
    emit recordingStateChanged(cameraId, RecordingState::Recording, ctx.currentRecordingFile);
    
    return true;
}

// ==================== 自动跟踪 ====================

bool CameraService::startTracking(quint8 cameraId, const QRectF& bbox)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_cameras.contains(cameraId)) {
        return false;
    }
    
    auto& ctx = m_cameras[cameraId];
    
    // ✅ 检查连接状态
    if (ctx.connectionState != CameraConnectionState::Online) {
        if (errorManager()) {
            errorManager()->reportError(
                ErrorCodes::CAMERA_NOT_CONNECTED,
                QString("相机%1未连接，无法开始跟踪").arg(cameraId),
                "CameraService::startTracking",
                __FILE__, __LINE__, Q_FUNC_INFO
            );
        }
        return false;
    }
    
    // ✅ 检查视频流状态
    if (ctx.state.streamState != VideoStreamState::Streaming) {
        if (errorManager()) {
            errorManager()->reportError(
                ErrorCodes::DEVICE_OPERATION_FAILED,
                QString("相机%1视频流未运行，无法开始跟踪").arg(cameraId),
                "CameraService::startTracking",
                __FILE__, __LINE__, Q_FUNC_INFO
            );
        }
        return false;
    }
    
    // 如果有AI跟踪服务且存在对应跟踪器，委托给AITrackingService处理
    if (m_aiTrackingService && m_aiTrackingService->hasTracker(cameraId)) {
        // 获取视频尺寸（从分辨率配置解析）
        QSize videoSize(1920, 1080);  // 默认尺寸
        QString resolution = ctx.params.resolution;
        if (!resolution.isEmpty()) {
            QStringList parts = resolution.split('x');
            if (parts.size() == 2) {
                videoSize = QSize(parts[0].toInt(), parts[1].toInt());
            }
        }
        
        qDebug() << "[CameraService] 委托AI跟踪服务启动跟踪:" << cameraId 
                 << "bbox:" << bbox << "videoSize:" << videoSize;
        
        // 释放锁后调用AITrackingService（避免死锁）
        locker.unlock();
        
        bool success = m_aiTrackingService->startTracking(cameraId, bbox, videoSize);
        
        if (success) {
            // 重新获取锁更新状态
            locker.relock();
            if (m_cameras.contains(cameraId)) {
                auto& ctxRef = m_cameras[cameraId];
                ctxRef.state.controlMode = CameraControlMode::AutoTrack;
                ctxRef.state.isTracking = true;
                ctxRef.state.trackingBox = bbox;
                emit cameraStateChanged(cameraId, ctxRef.state);
            }
        }
        
        return success;
    }
    
    // 否则使用占位实现
    ctx.state.controlMode = CameraControlMode::AutoTrack;
    ctx.state.isTracking = true;
    ctx.state.trackingBox = bbox;
    
    qDebug() << "[CameraService] 开始目标跟踪（占位实现）:" << cameraId << bbox;
    
    emit cameraStateChanged(cameraId, ctx.state);
    
    return true;
}

bool CameraService::startTrackingWithFrame(quint8 cameraId, const QRectF& bbox, const QImage& initFrame)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_cameras.contains(cameraId)) {
        return false;
    }
    
    auto& ctx = m_cameras[cameraId];
    
    // ✅ 检查连接状态
    if (ctx.connectionState != CameraConnectionState::Online) {
        if (errorManager()) {
            errorManager()->reportError(
                ErrorCodes::CAMERA_NOT_CONNECTED,
                QString("相机%1未连接，无法开始跟踪").arg(cameraId),
                "CameraService::startTrackingWithFrame",
                __FILE__, __LINE__, Q_FUNC_INFO
            );
        }
        return false;
    }
    
    // ✅ 检查视频流状态
    if (ctx.state.streamState != VideoStreamState::Streaming) {
        if (errorManager()) {
            errorManager()->reportError(
                ErrorCodes::DEVICE_OPERATION_FAILED,
                QString("相机%1视频流未运行，无法开始跟踪").arg(cameraId),
                "CameraService::startTrackingWithFrame",
                __FILE__, __LINE__, Q_FUNC_INFO
            );
        }
        return false;
    }
    
    // 如果有AI跟踪服务且存在对应跟踪器，委托给AITrackingService处理
    if (m_aiTrackingService && m_aiTrackingService->hasTracker(cameraId)) {
        // 获取视频尺寸（从分辨率配置解析）
        QSize videoSize(1920, 1080);  // 默认尺寸
        QString resolution = ctx.params.resolution;
        if (!resolution.isEmpty()) {
            QStringList parts = resolution.split('x');
            if (parts.size() == 2) {
                videoSize = QSize(parts[0].toInt(), parts[1].toInt());
            }
        }
        
        qDebug() << "[CameraService] 委托AI跟踪服务启动跟踪（带帧）:" << cameraId 
                 << "bbox:" << bbox << "videoSize:" << videoSize 
                 << "frameSize:" << initFrame.size();
        
        // 释放锁后调用AITrackingService（避免死锁）
        locker.unlock();
        
        bool success = m_aiTrackingService->startTrackingWithFrame(cameraId, bbox, videoSize, initFrame);
        
        if (success) {
            // 重新获取锁更新状态
            locker.relock();
            if (m_cameras.contains(cameraId)) {
                auto& ctxRef = m_cameras[cameraId];
                ctxRef.state.controlMode = CameraControlMode::AutoTrack;
                ctxRef.state.isTracking = true;
                ctxRef.state.trackingBox = bbox;
                emit cameraStateChanged(cameraId, ctxRef.state);
            }
        }
        
        return success;
    }
    
    // 否则使用占位实现
    ctx.state.controlMode = CameraControlMode::AutoTrack;
    ctx.state.isTracking = true;
    ctx.state.trackingBox = bbox;
    
    qDebug() << "[CameraService] 开始目标跟踪（带帧，占位实现）:" << cameraId << bbox;
    
    emit cameraStateChanged(cameraId, ctx.state);
    
    return true;
}

bool CameraService::stopTracking(quint8 cameraId)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_cameras.contains(cameraId)) {
        return false;
    }
    
    auto& ctx = m_cameras[cameraId];
    
    // 如果有AI跟踪服务且存在对应跟踪器，委托给AITrackingService处理
    if (m_aiTrackingService && m_aiTrackingService->hasTracker(cameraId)) {
        qDebug() << "[CameraService] 委托AI跟踪服务停止跟踪:" << cameraId;
        
        // 【修复】先恢复手动控制模式，再停止跟踪
        // 这样可以避免在停止跟踪过程中用户点击云台控制按钮导致的"非手动模式"错误
        ctx.state.controlMode = CameraControlMode::Manual;
        ctx.state.isTracking = false;
        ctx.state.trackingBox = QRectF();
        
        qDebug() << "[CameraService] 已提前设置为手动模式:" << cameraId;
        
        // 释放锁后调用AITrackingService（避免死锁）
        locker.unlock();
        
        bool success = m_aiTrackingService->stopTracking(cameraId);
        
        // 重新获取锁，发送状态变化信号
        locker.relock();
        if (m_cameras.contains(cameraId)) {
            auto& ctxRef = m_cameras[cameraId];
            
            qDebug() << "[CameraService] 停止跟踪完成，发送状态变化信号:" << cameraId;
            
            emit cameraStateChanged(cameraId, ctxRef.state);
            emit trackingLost(cameraId);
        }
        
        return success;
    }
    
    // 占位实现：恢复手动控制模式
    ctx.state.controlMode = CameraControlMode::Manual;
    ctx.state.isTracking = false;
    ctx.state.trackingBox = QRectF();
    
    qDebug() << "[CameraService] 停止目标跟踪（占位实现）:" << cameraId;
    
    emit cameraStateChanged(cameraId, ctx.state);
    emit trackingLost(cameraId);
    
    return true;
}

// ==================== 事件处理 ====================

void CameraService::onVideoFrameDecoded(const QImage& frame)
{
    // 遍历所有相机，找到正在录制的相机
    QMutexLocker locker(&m_mutex);
    
    for (auto it = m_cameras.begin(); it != m_cameras.end(); ++it) {
        auto& ctx = it.value();
        
        // 检查是否正在录制
        if (ctx.state.recordingState == RecordingState::Recording && 
            ctx.recordingContext && 
            ctx.recordingContext->isInitialized()) {
            
            // 检查线程池队列是否满（背压控制）
            if (QThreadPool::globalInstance()->activeThreadCount() >= 
                QThreadPool::globalInstance()->maxThreadCount()) {
                // 队列满，丢弃帧
                qWarning() << "[CameraService] 编码队列满，丢弃帧，相机:" << it.key();
                continue;
            }
            
            // 创建编码任务
            qint64 pts = ctx.recordingContext->frameCount();
            auto task = new VideoEncoderTask(
                frame,
                pts,
                ctx.recordingContext->codecContext(),
                ctx.recordingContext->formatContext(),
                ctx.recordingContext->mutex()
            );
            
            // 提交到线程池
            QThreadPool::globalInstance()->start(task);
            
            // 增加帧计数
            ctx.recordingContext->incrementFrameCount();
            
            // 更新录制时长
            ctx.state.recordingDuration = 
                ctx.recordingStartTime.secsTo(QDateTime::currentDateTime());
        }
    }
}

void CameraService::onDecoderError(const QString& errorMessage)
{
    qWarning() << "[CameraService] 解码器错误:" << errorMessage;
    
    QMutexLocker locker(&m_mutex);
    
    // 查找对应的相机
    for (auto it = m_cameras.begin(); it != m_cameras.end(); ++it) {
        auto& ctx = it.value();
        
        // 如果解码器worker匹配，处理错误
        if (ctx.decoderWorker && sender() == ctx.decoderWorker) {
            quint8 cameraId = it.key();
            
            qCritical() << "[CameraService] 相机" << cameraId << "解码错误:" << errorMessage;
            
            // 更新状态
            ctx.state.errorMessage = errorMessage;
            
            // 发布错误信号
            emit cameraError(cameraId, errorMessage);
            
            // 记录日志
            if (logManager()) {
                logManager()->logDevice(QString::number(cameraId), "camera", "decoder_error",
                                       LogLevel::Critical, errorMessage);
            }
            
            break;
        }
    }
}

void CameraService::onUdpDataReceived(const QString& connectionId, const QByteArray& data)
{
    // 过滤AI模块的UDP数据，避免被错误解析
    if (connectionId.startsWith("UDP_AI_")) {
        // AI模块数据由HardwareAITracker处理，这里直接返回
        return;
    }
    
    // 查找对应的相机并更新最后响应时间
    QMutexLocker locker(&m_mutex);
    quint8 targetCameraId = 0;
    for (auto it = m_cameras.begin(); it != m_cameras.end(); ++it) {
        if (it.value().udpConnectionId == connectionId) {
            targetCameraId = it.key();
            it.value().lastUdpResponseTime = QDateTime::currentDateTime();
            it.value().probeFailureCount = 0;  // 重置失败计数
            
            // 更新连接状态
            updateConnectionState(targetCameraId);
            break;
        }
    }
    locker.unlock();
    
    if (targetCameraId == 0) {
        return;
    }
    
    // 支持粘包解析：循环解析数据中的所有响应包
    int offset = 0;
    while (offset < data.size()) {
        // 查找下一个STX (0x55 0x66)
        int stxPos = -1;
        for (int i = offset; i < data.size() - 1; ++i) {
            if (static_cast<quint8>(data[i]) == 0x55 && 
                static_cast<quint8>(data[i + 1]) == 0x66) {
                stxPos = i;
                break;
            }
        }
        
        if (stxPos < 0) {
            break;
        }
        
        // 从STX位置开始解析
        QByteArray remaining = data.mid(stxPos);
        
        // 检查是否有足够的数据来读取长度字段
        if (remaining.size() < 10) {
            break;
        }
        
        // 读取LEN字段 (位置3-4, 小端序)
        quint16 payloadLen = static_cast<quint8>(remaining[3]) | 
                            (static_cast<quint8>(remaining[4]) << 8);
        
        // 计算完整包长度: 头部(8) + payload + CRC(2)
        int packetLen = 8 + payloadLen + 2;
        
        if (remaining.size() < packetLen) {
            break;
        }
        
        // 提取单个数据包
        QByteArray packet = remaining.left(packetLen);
        
        // 解析这个数据包
        quint8 cmdId;
        QByteArray payload;
        
        if (CameraCodec::parsePacket(packet, cmdId, payload)) {
            processUdpResponse(targetCameraId, cmdId, payload);
        }
        
        // 移动到下一个包
        offset = stxPos + packetLen;
    }
}

void CameraService::processUdpResponse(quint8 cameraId, quint8 cmdId, const QByteArray& payload)
{
    QMutexLocker locker(&m_mutex);
    
    // 根据命令ID处理响应
    switch (cmdId) {
        case CameraCodec::CMD_GET_FIRMWARE_VERSION:
            // 固件版本响应
            if (payload.size() >= 8) {
                QString cameraFirmwareVer = QString("v%1.%2.%3")
                    .arg(static_cast<quint8>(payload[2]))
                    .arg(static_cast<quint8>(payload[1]))
                    .arg(static_cast<quint8>(payload[0]));
                
                QString gimbalFirmwareVer = QString("v%1.%2.%3")
                    .arg(static_cast<quint8>(payload[6]))
                    .arg(static_cast<quint8>(payload[5]))
                    .arg(static_cast<quint8>(payload[4]));
                
                if (m_cameras.contains(cameraId)) {
                    m_cameras[cameraId].state.cameraFirmwareVer = cameraFirmwareVer;
                    m_cameras[cameraId].state.gimbalFirmwareVer = gimbalFirmwareVer;
                    emit cameraStateChanged(cameraId, m_cameras[cameraId].state);
                }
            }
            break;
            
        case CameraCodec::CMD_GET_HARDWARE_ID:
            // 硬件ID响应
            if (payload.size() >= 10) {
                QString hardwareId = QString::fromLatin1(payload.constData(), 10);
                QString productCode = hardwareId.left(2);
                QString deviceType;
                
                if (productCode == "6B") deviceType = "ZR10 ";
                else if (productCode == "73") deviceType = "A8 mini ";
                else if (productCode == "75") deviceType = "A2 mini ";
                else if (productCode == "78") deviceType = "ZR30 ";
                else if (productCode == "7A") deviceType = "四光 ";
                else deviceType = "";
                
                QString fullHardwareId = deviceType + hardwareId;
                
                if (m_cameras.contains(cameraId)) {
                    m_cameras[cameraId].state.hardwareId = fullHardwareId;
                    emit cameraStateChanged(cameraId, m_cameras[cameraId].state);
                }
            }
            break;
            
        case CameraCodec::CMD_GET_SYSTEM_INFO:
            // 系统信息响应
            if (payload.size() >= 6) {
                int motionMode = static_cast<quint8>(payload[4]);
                quint8 mountingDir = static_cast<quint8>(payload[5]);
                QString mountingDirection;
                switch (mountingDir) {
                    case 0x01: mountingDirection = "正常"; break;
                    case 0x02: mountingDirection = "倒立"; break;
                    default: mountingDirection = "未知"; break;
                }
                
                if (m_cameras.contains(cameraId)) {
                    m_cameras[cameraId].state.motionMode = motionMode;
                    m_cameras[cameraId].state.mountingDirection = mountingDirection;
                    emit cameraStateChanged(cameraId, m_cameras[cameraId].state);
                }
            }
            break;
            
        case CameraCodec::CMD_GET_ENCODING_PARAMS:
            // 编码参数响应
            if (payload.size() >= 9) {
                quint8 videoFrameRate = static_cast<quint8>(payload[8]);
                
                if (m_cameras.contains(cameraId)) {
                    m_cameras[cameraId].state.currentFps = videoFrameRate;
                    emit cameraStateChanged(cameraId, m_cameras[cameraId].state);
                }
            }
            break;
            
        case CameraCodec::CMD_GET_ZOOM_MAX:
            // 最大变倍响应
            if (payload.size() >= 2) {
                quint8 zoomMaxInt = static_cast<quint8>(payload[0]);
                quint8 zoomMaxFloat = static_cast<quint8>(payload[1]);
                float zoomMax = zoomMaxInt + zoomMaxFloat / 10.0f;
                
                if (m_cameras.contains(cameraId)) {
                    m_cameras[cameraId].state.zoomMax = zoomMax;
                    emit cameraStateChanged(cameraId, m_cameras[cameraId].state);
                }
            }
            break;
            
        case CameraCodec::CMD_GET_ZOOM:
            // 当前变倍响应
            if (payload.size() >= 2) {
                quint8 zoomCurInt = static_cast<quint8>(payload[0]);
                quint8 zoomCurFloat = static_cast<quint8>(payload[1]);
                if (zoomCurFloat > 9) {
                    zoomCurFloat = zoomCurFloat % 10;
                }
                float currentZoom = zoomCurInt + zoomCurFloat / 10.0f;
                
                if (m_cameras.contains(cameraId)) {
                    m_cameras[cameraId].state.currentZoom = currentZoom;
                    emit cameraStateChanged(cameraId, m_cameras[cameraId].state);
                }
            }
            break;
            
        case CameraCodec::CMD_GET_GIMBAL_ATTITUDE:
        case CameraCodec::CMD_SET_GIMBAL_ATTITUDE:
            // 云台姿态响应
            if (payload.size() >= 6) {
                float pitchDeg, yawDeg, rollDeg;
                if (CameraCodec::parseGimbalAttitudeAck(payload, pitchDeg, yawDeg, rollDeg)) {
                    if (m_cameras.contains(cameraId)) {
                        m_cameras[cameraId].state.currentPan = yawDeg;
                        m_cameras[cameraId].state.currentTilt = pitchDeg;
                        emit cameraStateChanged(cameraId, m_cameras[cameraId].state);
                    }
                    
                    locker.unlock();
                    emit gimbalAttitudeUpdated(cameraId, pitchDeg, yawDeg, rollDeg);
                    return;
                }
            } else if (payload.size() >= 4) {
                // 兼容旧格式
                qint16 pan = static_cast<quint8>(payload[0]) |
                            (static_cast<quint8>(payload[1]) << 8);
                qint16 tilt = static_cast<quint8>(payload[2]) |
                             (static_cast<quint8>(payload[3]) << 8);
                
                float realPan = static_cast<float>(pan) / 10.0f;
                float realTilt = static_cast<float>(tilt) / 10.0f;
                
                if (m_cameras.contains(cameraId)) {
                    m_cameras[cameraId].state.currentPan = realPan;
                    m_cameras[cameraId].state.currentTilt = realTilt;
                    emit cameraStateChanged(cameraId, m_cameras[cameraId].state);
                }
                
                locker.unlock();
                emit gimbalAttitudeUpdated(cameraId, realTilt, realPan, 0.0f);
                return;
            }
            break;
            
        default:
            break;
    }
}

// ==================== 状态判断相关方法实现 ====================

void CameraService::startCameraHeartbeat(quint8 cameraId)
{
    if (!m_cameras.contains(cameraId)) {
        return;
    }
    
    auto& ctx = m_cameras[cameraId];
    
    // 如果已有定时器，先停止
    if (ctx.probeTimer) {
        stopCameraHeartbeat(cameraId);
    }
    
    // 创建心跳定时器（初始状态为离线，使用较短间隔快速探测）
    ctx.probeTimer = new QTimer(this);
    ctx.probeTimer->setInterval(CAMERA_HEARTBEAT_OFFLINE_MS);
    
    // 连接定时器信号
    connect(ctx.probeTimer, &QTimer::timeout, this, [this, cameraId]() {
        sendHeartbeatPacket(cameraId);
        checkVideoFrameTimeout(cameraId);
    });
    
    // 启动定时器
    ctx.probeTimer->start();
    
    // 立即发送第一次心跳
    sendHeartbeatPacket(cameraId);
    
    qCDebug(cameraService) << "[CameraService] 相机心跳已启动，相机:" << cameraId
                           << "间隔:" << CAMERA_HEARTBEAT_OFFLINE_MS << "ms（离线模式）";
}

void CameraService::stopCameraHeartbeat(quint8 cameraId)
{
    if (!m_cameras.contains(cameraId)) {
        return;
    }
    
    auto& ctx = m_cameras[cameraId];
    
    if (ctx.probeTimer) {
        ctx.probeTimer->stop();
        delete ctx.probeTimer;  // 立即删除，不使用deleteLater
        ctx.probeTimer = nullptr;
        
        qCDebug(cameraService) << "[CameraService] 相机心跳已停止，相机:" << cameraId;
    }
}

void CameraService::sendHeartbeatPacket(quint8 cameraId)
{
    if (!m_cameras.contains(cameraId)) {
        qCWarning(cameraService) << "[CameraService] ❌ 发送心跳失败：相机不存在，ID:" << cameraId;
        return;
    }
    
    auto& ctx = m_cameras[cameraId];
    
    // 心跳包只发送一条轻量命令（云台姿态查询）用于检测连通性
    // 设备信息请求在相机上线时由 requestDeviceInfo() 单独处理
    QByteArray heartbeatCmd = CameraCodec::buildCommand(
        CameraCodec::CMD_GET_GIMBAL_ATTITUDE,
        QByteArray(),
        m_sequenceNumber++
    );
    
    bool sent = sendPtzCommand(cameraId, heartbeatCmd);
    
    if (!sent) {
        ctx.probeFailureCount++;
        qCDebug(cameraService) << "[CameraService] 心跳发送失败，相机:" << cameraId
                               << "失败次数:" << ctx.probeFailureCount;
    } else {
        qCDebug(cameraService) << "[CameraService] 心跳已发送，相机:" << cameraId;
    }
    
    // 统一由updateConnectionState判断状态
    updateConnectionState(cameraId);
}

void CameraService::updateConnectionState(quint8 cameraId)
{
    if (!m_cameras.contains(cameraId)) {
        return;
    }
    
    auto& ctx = m_cameras[cameraId];
    CameraConnectionState oldState = ctx.connectionState;
    
    // 检查UDP响应超时
    if (!ctx.lastUdpResponseTime.isNull()) {
        qint64 msSinceLastResponse = ctx.lastUdpResponseTime.msecsTo(QDateTime::currentDateTime());
        
        if (msSinceLastResponse > CAMERA_TIMEOUT_MS) {
            // 相机连接超时，标记为离线
            if (ctx.connectionState != CameraConnectionState::Offline) {
                ctx.connectionState = CameraConnectionState::Offline;
                ctx.probeFailureCount = 0;
                
                qCWarning(cameraService) << "[CameraService] 相机连接超时，相机离线:" << cameraId
                                         << "最后响应:" << msSinceLastResponse << "ms前";
                
                if (logManager()) {
                    logManager()->logDevice(QString::number(cameraId), "camera", "connection_timeout",
                                           LogLevel::Warning,
                                           QString("相机连接超时，相机离线（%1ms无响应）").arg(msSinceLastResponse));
                }
                
                // 切换到离线心跳间隔（更频繁，快速发现重新上线）
                if (ctx.probeTimer) {
                    ctx.probeTimer->setInterval(CAMERA_HEARTBEAT_OFFLINE_MS);
                    qCDebug(cameraService) << "[CameraService] 切换到离线心跳间隔:" << CAMERA_HEARTBEAT_OFFLINE_MS << "ms";
                }
            }
        } else {
            // 相机响应正常，标记为在线
            if (ctx.connectionState != CameraConnectionState::Online) {
                CameraConnectionState previousState = ctx.connectionState;
                ctx.connectionState = CameraConnectionState::Online;
                ctx.probeFailureCount = 0;
                
                qCInfo(cameraService) << "[CameraService] 相机响应正常，相机在线:" << cameraId;
                
                if (logManager()) {
                    logManager()->logDevice(QString::number(cameraId), "camera", "connection_online",
                                           LogLevel::Info, "相机连接正常，相机在线");
                }
                
                // 切换到在线心跳间隔（更长，节省资源）
                if (ctx.probeTimer) {
                    ctx.probeTimer->setInterval(CAMERA_HEARTBEAT_ONLINE_MS);
                    qCDebug(cameraService) << "[CameraService] 切换到在线心跳间隔:" << CAMERA_HEARTBEAT_ONLINE_MS << "ms";
                }
                
                // 相机刚上线时，请求设备信息 (Requirements: 3.1, 3.2, 3.3, 3.4, 3.5)
                if (previousState != CameraConnectionState::Online) {
                    qCInfo(cameraService) << "[CameraService] 相机刚上线，请求设备信息:" << cameraId;
                    // 使用QTimer::singleShot延迟调用，避免在锁内调用
                    QTimer::singleShot(100, this, [this, cameraId]() {
                        requestDeviceInfo(cameraId);
                    });
                }
            }
        }
    } else {
        // 如果从未收到过响应，检查心跳失败次数
        if (ctx.probeFailureCount >= MAX_HEARTBEAT_FAILURES) {
            // 连续心跳失败，标记为离线
            if (ctx.connectionState != CameraConnectionState::Offline) {
                ctx.connectionState = CameraConnectionState::Offline;
                
                qCWarning(cameraService) << "[CameraService] 连续心跳失败，相机离线:" << cameraId
                                         << "失败次数:" << ctx.probeFailureCount;
                
                if (logManager()) {
                    logManager()->logDevice(QString::number(cameraId), "camera", "heartbeat_failed",
                                           LogLevel::Warning,
                                           QString("连续心跳失败%1次，相机离线").arg(ctx.probeFailureCount));
                }
            }
        } else if (ctx.probeFailureCount > 0) {
            // 正在检测中
            if (ctx.connectionState != CameraConnectionState::Probing) {
                ctx.connectionState = CameraConnectionState::Probing;
                
                qCDebug(cameraService) << "[CameraService] 相机检测中:" << cameraId
                                       << "失败次数:" << ctx.probeFailureCount;
            }
        } else {
            // probeFailureCount == 0 且从未收到响应：初始状态
            // 保持Offline状态
            if (ctx.connectionState != CameraConnectionState::Offline) {
                ctx.connectionState = CameraConnectionState::Offline;
                
                qCDebug(cameraService) << "[CameraService] 相机初始状态（离线）:" << cameraId;
            }
        }
    }
    
    // ✅ 关键修复：同步更新 CameraInfo.connectionState
    ctx.state.connectionState = ctx.connectionState;
    ctx.state.lastUpdate = QDateTime::currentDateTime();
    
    // 如果状态发生变化，发布事件
    if (oldState != ctx.connectionState) {
        qCInfo(cameraService) << "[CameraService] 相机连接状态变化:" << cameraId
                              << "从" << static_cast<int>(oldState)
                              << "到" << static_cast<int>(ctx.connectionState);
        emit cameraStateChanged(cameraId, ctx.state);
    }
}

void CameraService::checkVideoFrameTimeout(quint8 cameraId)
{
    if (!m_cameras.contains(cameraId)) {
        return;
    }
    
    auto& ctx = m_cameras[cameraId];
    
    // 如果视频流不在运行状态，不检查超时
    if (ctx.state.streamState != VideoStreamState::Streaming) {
        return;
    }
    
    // 检查视频帧超时
    if (!ctx.lastVideoFrameTime.isNull()) {
        qint64 msSinceLastFrame = ctx.lastVideoFrameTime.msecsTo(QDateTime::currentDateTime());
        
        if (msSinceLastFrame > VIDEO_FRAME_TIMEOUT_MS) {
            qCWarning(cameraService) << "[CameraService] 视频帧超时，相机:" << cameraId
                                     << "最后帧:" << msSinceLastFrame << "ms前";
            
            // 更新视频状态为停止（超时视为停止）
            ctx.videoState = VideoState::Stopped;
            
            if (logManager()) {
                logManager()->logDevice(QString::number(cameraId), "camera", "video_frame_timeout",
                                       LogLevel::Warning,
                                       QString("视频帧超时（%1ms无帧）").arg(msSinceLastFrame));
            }
        }
    }
}

// ==================== AI跟踪器注册 ====================

void CameraService::registerAITrackerForCamera(quint8 cameraId, const AITrackingConfig& config)
{
    // 检查AITrackingService是否可用
    if (!m_aiTrackingService) {
        if (config.enabled) {
            qCWarning(cameraService) << "[CameraService] AITrackingService未注入，无法注册AI跟踪器:"
                                     << cameraId;
        }
        return;
    }
    
    // 检查当前是否已有跟踪器
    bool hasExistingTracker = m_aiTrackingService->hasTracker(cameraId);
    
    // 如果配置禁用，注销现有跟踪器
    if (!config.enabled) {
        if (hasExistingTracker) {
            qCInfo(cameraService) << "[CameraService] AI跟踪已禁用，注销跟踪器:" << cameraId;
            m_aiTrackingService->unregisterTracker(cameraId);
            
            if (logManager()) {
                logManager()->logDevice(QString::number(cameraId), "camera", "ai_tracker_unregistered",
                                       LogLevel::Info, "AI跟踪器已注销（配置禁用）");
            }
        }
        return;
    }
    
    // 检查配置类型是否为hardware
    if (config.type != "hardware") {
        qCWarning(cameraService) << "[CameraService] 不支持的AI跟踪类型:" << config.type
                                 << "相机:" << cameraId;
        return;
    }
    
    // 验证配置有效性
    if (!config.isValid()) {
        qCWarning(cameraService) << "[CameraService] AI跟踪配置无效，相机:" << cameraId
                                 << "ip=" << config.aiModuleIp
                                 << "port=" << config.aiModulePort;
        return;
    }
    
    // 热更新：如果已有跟踪器，先注销再重新注册
    if (hasExistingTracker) {
        qCInfo(cameraService) << "[CameraService] 热更新AI跟踪器配置:" << cameraId;
        m_aiTrackingService->unregisterTracker(cameraId);
    }
    
    // 注册硬件AI跟踪器
    if (m_aiTrackingService->registerHardwareTracker(cameraId, config)) {
        qCInfo(cameraService) << "[CameraService] AI跟踪器注册成功:" << cameraId
                              << "ip=" << config.aiModuleIp
                              << "port=" << config.aiModulePort;
        
        if (logManager()) {
            logManager()->logDevice(QString::number(cameraId), "camera", "ai_tracker_registered",
                                   LogLevel::Info,
                                   QString("AI跟踪器已注册（%1:%2）")
                                       .arg(config.aiModuleIp)
                                       .arg(config.aiModulePort));
        }
        
        // ⚠️ 重要：配置相机视频输出模式为"仅网口输出"
        // AI 模块必须从相机网口接收视频流，否则无法生成坐标数据
        qCInfo(cameraService) << "[CameraService] 为AI跟踪配置相机视频输出模式（仅网口输出）";
        
        // 延迟100ms后设置，等待相机完全在线
        QTimer::singleShot(100, this, [this, cameraId]() {
            if (setVideoOutputMode(cameraId, 2)) {  // 模式2 = 关闭HDMI/CVBS，仅网口输出
                qCInfo(cameraService) << "[CameraService] ✅ 相机视频输出模式已配置为AI跟踪模式";
                qCInfo(cameraService) << "[CameraService] ⚠️ 如果之前不是此模式，需要重启相机才能生效！";
                qCInfo(cameraService) << "[CameraService] 💡 提示：可以调用 rebootCamera(" << cameraId << ") 重启";
            } else {
                qCWarning(cameraService) << "[CameraService] ❌ 设置视频输出模式失败，AI跟踪可能无法正常工作";
            }
        });
        
    } else {
        qCWarning(cameraService) << "[CameraService] AI跟踪器注册失败:" << cameraId;
        
        if (logManager()) {
            logManager()->logDevice(QString::number(cameraId), "camera", "ai_tracker_register_failed",
                                   LogLevel::Warning, "AI跟踪器注册失败");
        }
    }
}

// ==================== 设备参数设置私有方法 ====================

bool CameraService::setGimbalMotionMode(quint8 cameraId, int mode)
{
    // 验证 mode 在 0-2 范围内
    if (mode < 0 || mode > 2) {
        qCWarning(cameraService) << "[CameraService] 无效的运动模式:" << mode
                                 << "相机:" << cameraId;
        return false;
    }
    
    QMutexLocker locker(&m_mutex);
    
    if (!m_cameras.contains(cameraId)) {
        qCWarning(cameraService) << "[CameraService] 设置运动模式失败：相机不存在，ID:" << cameraId;
        return false;
    }
    
    auto& ctx = m_cameras[cameraId];
    
    // 检查连接状态
    if (ctx.connectionState != CameraConnectionState::Online) {
        qCWarning(cameraService) << "[CameraService] 相机未连接，无法设置运动模式:" << cameraId;
        return false;
    }
    
    qCInfo(cameraService) << "[CameraService] 设置云台运动模式:" << cameraId
                          << "mode=" << mode;
    
    // 使用 CameraCodec::buildSystemParamsPayload 构建载荷
    QByteArray payload = CameraCodec::buildSystemParamsPayload(mode);
    
    // 使用 CameraCodec::buildCommand(CMD_SET_SYSTEM_PARAMS, payload, seq) 构建命令
    QByteArray command = CameraCodec::buildCommand(
        CameraCodec::CMD_SET_SYSTEM_PARAMS,
        payload,
        m_sequenceNumber++
    );
    
    // 调用 sendPtzCommand 发送命令
    bool success = sendPtzCommand(cameraId, command);
    
    if (success) {
        // 更新 CameraInfo.motionMode 并发出 cameraStateChanged 信号
        ctx.state.motionMode = mode;
        emit cameraStateChanged(cameraId, ctx.state);
        
        qCInfo(cameraService) << "[CameraService] 运动模式设置成功:" << cameraId
                              << "mode=" << mode;
        
        if (logManager()) {
            QString modeStr;
            switch (mode) {
                case 0: modeStr = "锁定"; break;
                case 1: modeStr = "跟随"; break;
                case 2: modeStr = "FPV"; break;
                default: modeStr = "未知"; break;
            }
            logManager()->logDevice(QString::number(cameraId), "camera", "motion_mode_set",
                                   LogLevel::Info,
                                   QString("运动模式已设置为: %1").arg(modeStr));
        }
    } else {
        qCWarning(cameraService) << "[CameraService] 运动模式设置失败:" << cameraId;
    }
    
    return success;
}

bool CameraService::setEncodingParams(quint8 cameraId, const QString& codec, 
                                       const QString& resolution, int frameRate)
{
    // 验证 codec 为 "h264" 或 "h265"
    QString codecLower = codec.toLower();
    if (codecLower != "h264" && codecLower != "h265" && codecLower != "hevc") {
        qCWarning(cameraService) << "[CameraService] 无效的编码类型:" << codec
                                 << "相机:" << cameraId;
        return false;
    }
    
    // 验证 resolution 为 "1920x1080" 或 "1280x720"
    if (resolution != "1920x1080" && resolution != "1280x720" && 
        resolution != "1080p" && resolution != "720p") {
        qCWarning(cameraService) << "[CameraService] 无效的分辨率:" << resolution
                                 << "相机:" << cameraId;
        return false;
    }
    
    // 限制 frameRate 在 1-30 范围内
    int clampedFrameRate = qBound(1, frameRate, 30);
    if (clampedFrameRate != frameRate) {
        qCInfo(cameraService) << "[CameraService] 帧率已调整:" << frameRate
                              << "->" << clampedFrameRate << "相机:" << cameraId;
    }
    
    QMutexLocker locker(&m_mutex);
    
    if (!m_cameras.contains(cameraId)) {
        qCWarning(cameraService) << "[CameraService] 设置编码参数失败：相机不存在，ID:" << cameraId;
        return false;
    }
    
    auto& ctx = m_cameras[cameraId];
    
    // 检查连接状态
    if (ctx.connectionState != CameraConnectionState::Online) {
        qCWarning(cameraService) << "[CameraService] 相机未连接，无法设置编码参数:" << cameraId;
        return false;
    }
    
    qCInfo(cameraService) << "[CameraService] 设置编码参数:" << cameraId
                          << "codec=" << codec
                          << "resolution=" << resolution
                          << "frameRate=" << clampedFrameRate;
    
    // 使用 CameraCodec::buildEncodingParamsPayload 构建载荷
    QByteArray payload = CameraCodec::buildEncodingParamsPayload(codec, resolution, clampedFrameRate);
    
    // 使用 CameraCodec::buildCommand(CMD_SET_ENCODING_PARAMS, payload, seq) 构建命令
    QByteArray command = CameraCodec::buildCommand(
        CameraCodec::CMD_SET_ENCODING_PARAMS,
        payload,
        m_sequenceNumber++
    );
    
    // 调用 sendPtzCommand 发送命令
    bool success = sendPtzCommand(cameraId, command);
    
    if (success) {
        qCInfo(cameraService) << "[CameraService] 编码参数设置成功:" << cameraId;
        
        if (logManager()) {
            logManager()->logDevice(QString::number(cameraId), "camera", "encoding_params_set",
                                   LogLevel::Info,
                                   QString("编码参数已设置: %1/%2/%3fps")
                                       .arg(codec, resolution).arg(clampedFrameRate));
        }
    } else {
        qCWarning(cameraService) << "[CameraService] 编码参数设置失败:" << cameraId;
    }
    
    return success;
}

bool CameraService::setVideoOutputMode(quint8 cameraId, int outputMode)
{
    // 验证 outputMode 在 0-2 范围内
    if (outputMode < 0 || outputMode > 2) {
        qCWarning(cameraService) << "[CameraService] 无效的视频输出模式:" << outputMode
                                 << "相机:" << cameraId;
        return false;
    }
    
    QMutexLocker locker(&m_mutex);
    
    if (!m_cameras.contains(cameraId)) {
        qCWarning(cameraService) << "[CameraService] 设置视频输出模式失败：相机不存在，ID:" << cameraId;
        return false;
    }
    
    auto& ctx = m_cameras[cameraId];
    
    // 检查连接状态
    if (ctx.connectionState != CameraConnectionState::Online) {
        qCWarning(cameraService) << "[CameraService] 相机未连接，无法设置视频输出模式:" << cameraId;
        return false;
    }
    
    QString modeStr;
    switch (outputMode) {
        case 0: modeStr = "HDMI输出"; break;
        case 1: modeStr = "CVBS输出"; break;
        case 2: modeStr = "关闭HDMI/CVBS(仅网口输出)"; break;
        default: modeStr = "未知"; break;
    }
    
    qCInfo(cameraService) << "[CameraService] 设置视频输出模式:" << cameraId
                          << "mode=" << outputMode << "(" << modeStr << ")";
    
    // 使用 CameraCodec::buildVideoOutputModePayload 构建载荷
    QByteArray payload = CameraCodec::buildVideoOutputModePayload(outputMode);
    
    // 使用 CameraCodec::buildCommand(CMD_SET_SYSTEM_PARAMS, payload, seq) 构建命令
    QByteArray command = CameraCodec::buildCommand(
        CameraCodec::CMD_SET_SYSTEM_PARAMS,
        payload,
        m_sequenceNumber++
    );
    
    // 调用 sendPtzCommand 发送命令
    bool success = sendPtzCommand(cameraId, command);
    
    if (success) {
        qCInfo(cameraService) << "[CameraService] 视频输出模式设置成功:" << cameraId
                              << "⚠️ 需要重启相机才能生效！";
        
        if (logManager()) {
            logManager()->logDevice(QString::number(cameraId), "camera", "video_output_mode_set",
                                   LogLevel::Info,
                                   QString("视频输出模式已设置为: %1（需要重启相机生效）").arg(modeStr));
        }
        
        // 如果是为AI跟踪设置的，给出额外提示
        if (outputMode == 2) {
            qCInfo(cameraService) << "[CameraService] ✅ 已配置为AI跟踪模式"
                                  << "（视频通过网口输出给AI模块）";
        }
    } else {
        qCWarning(cameraService) << "[CameraService] 视频输出模式设置失败:" << cameraId;
    }
    
    return success;
}

// ==================== 变焦和重启公开方法 ====================

bool CameraService::setManualZoom(quint8 cameraId, int direction)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_cameras.contains(cameraId)) {
        qCWarning(cameraService) << "[CameraService] 设置变焦失败：相机不存在，ID:" << cameraId;
        return false;
    }
    
    auto& ctx = m_cameras[cameraId];
    
    // 检查连接状态
    if (ctx.connectionState != CameraConnectionState::Online) {
        // direction=0 是停止操作，未连接时静默返回（没操作在进行）
        // direction!=0 是放大/缩小操作，需要报错提示用户
        if (direction != 0 && errorManager()) {
            errorManager()->reportError(
                ErrorCodes::CAMERA_PTZ_CONTROL_FAILED,
                QString("相机%1未连接，无法控制变焦").arg(cameraId),
                "CameraService::setManualZoom",
                __FILE__, __LINE__, Q_FUNC_INFO
            );
        }
        return false;
    }
    
    // direction: 1=放大, -1=缩小, 0=停止
    // A8Mini协议使用 1/-1/0 作为变焦方向
    qint8 zoomDir = 0;
    if (direction > 0) {
        zoomDir = 1;   // 放大
    } else if (direction < 0) {
        zoomDir = -1;  // 缩小
    }
    // direction == 0 时 zoomDir 保持为 0（停止）
    
    qCInfo(cameraService) << "[CameraService] 设置手动变焦:" << cameraId
                          << "direction=" << direction
                          << "zoomDir=" << zoomDir;
    
    // 直接构建载荷（1字节方向值）
    QByteArray payload;
    payload.append(static_cast<char>(zoomDir));
    
    // 使用 CameraCodec::buildCommand(CMD_SET_MANUAL_ZOOM, payload, seq) 构建命令
    QByteArray command = CameraCodec::buildCommand(
        CameraCodec::CMD_SET_MANUAL_ZOOM,
        payload,
        m_sequenceNumber++
    );
    
    // 调用 sendPtzCommand 发送命令
    bool success = sendPtzCommand(cameraId, command);
    
    if (success) {
        qCInfo(cameraService) << "[CameraService] 变焦命令发送成功:" << cameraId;
        
        // 延迟请求当前变焦值更新
        QTimer::singleShot(150, this, [this, cameraId]() {
            requestCurrentZoom(cameraId);
        });
    } else {
        qCWarning(cameraService) << "[CameraService] 变焦命令发送失败:" << cameraId;
    }
    
    return success;
}

bool CameraService::rebootCamera(quint8 cameraId)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_cameras.contains(cameraId)) {
        qCWarning(cameraService) << "[CameraService] 重启相机失败：相机不存在，ID:" << cameraId;
        return false;
    }
    
    auto& ctx = m_cameras[cameraId];
    
    // 检查连接状态
    if (ctx.connectionState != CameraConnectionState::Online) {
        qCWarning(cameraService) << "[CameraService] 相机未连接，无法重启相机:" << cameraId;
        return false;
    }
    
    qCInfo(cameraService) << "[CameraService] 重启相机:" << cameraId;
    
    // 使用 CameraCodec::buildRebootPayload(true, false) 构建载荷（仅重启相机）
    QByteArray payload = CameraCodec::buildRebootPayload(true, false);
    
    // 使用 CameraCodec::buildCommand(CMD_SET_REBOOT, payload, seq) 构建命令
    QByteArray command = CameraCodec::buildCommand(
        CameraCodec::CMD_SET_REBOOT,
        payload,
        m_sequenceNumber++
    );
    
    // 调用 sendPtzCommand 发送命令
    bool success = sendPtzCommand(cameraId, command);
    
    if (success) {
        qCInfo(cameraService) << "[CameraService] 相机重启命令发送成功:" << cameraId;
        
        if (logManager()) {
            logManager()->logDevice(QString::number(cameraId), "camera", "camera_reboot",
                                   LogLevel::Info, "相机重启命令已发送");
        }
    } else {
        qCWarning(cameraService) << "[CameraService] 相机重启命令发送失败:" << cameraId;
    }
    
    return success;
}

bool CameraService::rebootGimbal(quint8 cameraId)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_cameras.contains(cameraId)) {
        qCWarning(cameraService) << "[CameraService] 重启云台失败：相机不存在，ID:" << cameraId;
        return false;
    }
    
    auto& ctx = m_cameras[cameraId];
    
    // 检查连接状态
    if (ctx.connectionState != CameraConnectionState::Online) {
        qCWarning(cameraService) << "[CameraService] 相机未连接，无法重启云台:" << cameraId;
        return false;
    }
    
    qCInfo(cameraService) << "[CameraService] 重启云台:" << cameraId;
    
    // 使用 CameraCodec::buildRebootPayload(false, true) 构建载荷（仅重启云台）
    QByteArray payload = CameraCodec::buildRebootPayload(false, true);
    
    // 使用 CameraCodec::buildCommand(CMD_SET_REBOOT, payload, seq) 构建命令
    QByteArray command = CameraCodec::buildCommand(
        CameraCodec::CMD_SET_REBOOT,
        payload,
        m_sequenceNumber++
    );
    
    // 调用 sendPtzCommand 发送命令
    bool success = sendPtzCommand(cameraId, command);
    
    if (success) {
        qCInfo(cameraService) << "[CameraService] 云台重启命令发送成功:" << cameraId;
        
        if (logManager()) {
            logManager()->logDevice(QString::number(cameraId), "camera", "gimbal_reboot",
                                   LogLevel::Info, "云台重启命令已发送");
        }
    } else {
        qCWarning(cameraService) << "[CameraService] 云台重启命令发送失败:" << cameraId;
    }
    
    return success;
}

bool CameraService::setGimbalAttitude(quint8 cameraId, float pitch, float yaw)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_cameras.contains(cameraId)) {
        qCWarning(cameraService) << "[CameraService] 设置云台姿态失败：相机不存在，ID:" << cameraId;
        return false;
    }
    
    auto& ctx = m_cameras[cameraId];
    
    // 检查连接状态
    if (ctx.connectionState != CameraConnectionState::Online) {
        qCWarning(cameraService) << "[CameraService] 相机未连接，无法设置云台姿态:" << cameraId;
        return false;
    }
    
    qCDebug(cameraService) << "[CameraService] 设置云台姿态:" << cameraId
                           << "pitch=" << pitch << "yaw=" << yaw;
    
    // 使用 CameraCodec::buildSetGimbalAttitudePayload 构建载荷
    QByteArray payload = CameraCodec::buildSetGimbalAttitudePayload(pitch, yaw, 0.0f);
    
    // 使用 CameraCodec::buildCommand(CMD_SET_GIMBAL_ATTITUDE, payload, seq) 构建命令
    QByteArray command = CameraCodec::buildCommand(
        CameraCodec::CMD_SET_GIMBAL_ATTITUDE,
        payload,
        m_sequenceNumber++
    );
    
    // 调用 sendPtzCommand 发送命令
    bool success = sendPtzCommand(cameraId, command);
    
    if (!success) {
        qCWarning(cameraService) << "[CameraService] 云台姿态命令发送失败:" << cameraId;
    }
    
    return success;
}

// ==================== 设备信息请求 ====================

void CameraService::requestDeviceInfo(quint8 cameraId)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_cameras.contains(cameraId)) {
        qCWarning(cameraService) << "[CameraService] 请求设备信息失败：相机不存在，ID:" << cameraId;
        return;
    }
    
    auto& ctx = m_cameras[cameraId];
    
    // 检查连接状态
    if (ctx.connectionState != CameraConnectionState::Online) {
        qCWarning(cameraService) << "[CameraService] 请求设备信息失败：相机未连接，ID:" << cameraId
                                 << "状态:" << static_cast<int>(ctx.connectionState);
        return;
    }
    
    qCInfo(cameraService) << "[CameraService] 请求相机设备信息:" << cameraId;
    
    // 批量请求所有设备信息
    // 1. 请求固件版本
    QByteArray firmwareCmd = CameraCodec::buildCommand(
        CameraCodec::CMD_GET_FIRMWARE_VERSION,
        QByteArray(),
        m_sequenceNumber++
    );
    sendPtzCommand(cameraId, firmwareCmd);
    
    // 2. 请求硬件ID
    QByteArray hardwareIdCmd = CameraCodec::buildCommand(
        CameraCodec::CMD_GET_HARDWARE_ID,
        QByteArray(),
        m_sequenceNumber++
    );
    sendPtzCommand(cameraId, hardwareIdCmd);
    
    // 3. 请求系统信息（包含安装方向、运动模式等）
    QByteArray systemInfoCmd = CameraCodec::buildCommand(
        CameraCodec::CMD_GET_SYSTEM_INFO,
        QByteArray(),
        m_sequenceNumber++
    );
    sendPtzCommand(cameraId, systemInfoCmd);
    
    // 4. 请求最大变倍
    QByteArray zoomMaxCmd = CameraCodec::buildCommand(
        CameraCodec::CMD_GET_ZOOM_MAX,
        QByteArray(),
        m_sequenceNumber++
    );
    sendPtzCommand(cameraId, zoomMaxCmd);
    
    // 5. 请求当前变倍
    QByteArray zoomCmd = CameraCodec::buildCommand(
        CameraCodec::CMD_GET_ZOOM,
        QByteArray(),
        m_sequenceNumber++
    );
    sendPtzCommand(cameraId, zoomCmd);
    
    // 6. 请求云台姿态（偏航角、俯仰角）- 确保初始状态不为0
    QByteArray attitudeCmd = CameraCodec::buildCommand(
        CameraCodec::CMD_GET_GIMBAL_ATTITUDE,
        QByteArray(),
        m_sequenceNumber++
    );
    sendPtzCommand(cameraId, attitudeCmd);
    
    qCInfo(cameraService) << "[CameraService] 设备信息请求已发送（含云台姿态）:" << cameraId;
}

void CameraService::requestGimbalAttitude(quint8 cameraId)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_cameras.contains(cameraId)) {
        return;
    }
    
    auto& ctx = m_cameras[cameraId];
    
    // 检查连接状态
    if (ctx.connectionState != CameraConnectionState::Online) {
        return;
    }
    
    // 发送云台姿态查询命令 (0x0D)
    QByteArray command = CameraCodec::buildCommand(
        CameraCodec::CMD_GET_GIMBAL_ATTITUDE,
        QByteArray(),
        m_sequenceNumber++
    );
    
    sendPtzCommand(cameraId, command);
}

void CameraService::requestCurrentZoom(quint8 cameraId)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_cameras.contains(cameraId)) {
        return;
    }
    
    auto& ctx = m_cameras[cameraId];
    
    // 检查连接状态
    if (ctx.connectionState != CameraConnectionState::Online) {
        return;
    }
    
    // 发送当前变焦查询命令 (0x18)
    QByteArray command = CameraCodec::buildCommand(
        CameraCodec::CMD_GET_ZOOM,
        QByteArray(),
        m_sequenceNumber++
    );
    
    sendPtzCommand(cameraId, command);
}

} // namespace RCS
