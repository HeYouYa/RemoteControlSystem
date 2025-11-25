#include "CameraService.h"
#include "../../services/log/LogService.h"
#include "../../commands/UdpCommands.h"
#include "../../application/config/ConfigurationManager.h"
#include "../../application/error/ErrorManager.h"
#include "../../application/error/ErrorCode.h"
#include "../../events/DeviceEvents.h"
#include "../../events/CameraEvents.h"
#include "../../events/UdpEvents.h"
#include "../../core/event/EventBus.h"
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
    constexpr int UDP_PROBE_INTERVAL_MS = 5000;      // UDP探测间隔：5秒
    constexpr int UDP_TIMEOUT_MS = 10000;            // UDP超时：10秒
    constexpr int VIDEO_FRAME_TIMEOUT_MS = 5000;    // 视频帧超时：5秒
    constexpr int MAX_PROBE_FAILURES = 3;            // 最大探测失败次数
}

Q_LOGGING_CATEGORY(cameraService, "RCS.CameraService")

namespace RCS {

CameraService::CameraService(QObject* parent)
    : QObject(parent)
    , m_sequenceNumber(0)
    , m_eventBus(nullptr)
    , m_stateStore(nullptr)
    , m_commandBus(nullptr)
    , m_logService(nullptr)
    , m_configManager(nullptr)
    , m_errorManager(nullptr)
    , m_initialized(false)
{
    qDebug() << "[CameraService] 创建相机服务";
}

CameraService::~CameraService()
{
    shutdown();
    qDebug() << "[CameraService] 销毁相机服务";
}

bool CameraService::initialize()
{
    qDebug() << "[CameraService] 初始化相机服务";
    
    if (!m_eventBus || !m_stateStore || !m_commandBus) {
        qWarning() << "[CameraService] 依赖注入未完成，无法初始化";
        return false;
    }
    
    // 订阅UDP数据接收事件
    m_eventBus->subscribe("UDP_DATA_RECEIVED", [this](std::shared_ptr<IEvent> event) {
        auto udpEvent = std::dynamic_pointer_cast<UdpDataReceivedEvent>(event);
        if (udpEvent) {
            onUdpDataReceived(udpEvent->connectionId(), udpEvent->data());
        }
    });
    
    // 订阅配置重载事件
    m_eventBus->subscribe("CONFIG_RELOADED", [this](std::shared_ptr<IEvent> event) {
        Q_UNUSED(event);
        if (m_configManager) {
            reloadCameraConfigs();
        }
    });
    
    m_initialized = true;
    qDebug() << "[CameraService] 相机服务初始化完成";
    return true;
}

void CameraService::shutdown()
{
    QMutexLocker locker(&m_mutex);
    qDebug() << "[CameraService] 关闭相机服务，当前管理" << m_cameras.size() << "个相机";
    
    // 停止所有相机的视频流和解码器
    auto cameraIds = m_cameras.keys();
    for (quint8 cameraId : cameraIds) {
        stopVideoStream(cameraId);
        unregisterCamera(cameraId);
    }
    
    m_cameras.clear();
    m_initialized = false;
}

void CameraService::setEventBus(IEventBus* eventBus)
{
    m_eventBus = eventBus;
}

void CameraService::setStateStore(IStateStore* stateStore)
{
    m_stateStore = stateStore;
}

void CameraService::setCommandBus(ICommandBus* commandBus)
{
    m_commandBus = commandBus;
}

void CameraService::setLogService(LogService* logService)
{
    m_logService = logService;
    qDebug() << "[CameraService] LogService已注入";
}

void CameraService::setConfigurationManager(ConfigurationManager* configManager)
{
    m_configManager = configManager;
    qDebug() << "[CameraService] ConfigurationManager已注入";
}

void CameraService::setErrorManager(ErrorManager* errorManager)
{
    m_errorManager = errorManager;
    qCDebug(cameraService) << "[CameraService] ErrorManager已注入";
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
    
    m_cameras.insert(cameraId, ctx);
    
    qDebug() << "[CameraService] 注册相机:" << cameraId << params.id << params.name;
    
    // 记录设备日志
    if (m_logService) {
        m_logService->logDevice(QString::number(cameraId), "camera", "registered",
                               LogLevel::Info,
                               QString("注册相机: ID=%1, 名称=%2, RTSP=%3")
                                   .arg(cameraId).arg(params.name).arg(params.rtsp_url));
    }
    
    // 启动UDP探测
    startUdpProbing(cameraId);
    
    // 更新StateStore
    updateCameraState(cameraId);
    
    if (m_eventBus) {
        auto ev = std::make_shared<CameraStateChangedEvent>(cameraId, ctx.state);
        m_eventBus->publish(ev);
    }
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
    
    // 停止UDP探测
    stopUdpProbing(cameraId);
    
    // 停止视频流
    if (ctx.state.streamState != VideoStreamState::Idle) {
        stopVideoStream(cameraId);
    }
    
    // 停止录制
    if (ctx.state.recordingState != RecordingState::Idle) {
        stopRecording(cameraId);
    }
    
    // 断开UDP连接
    destroyUdpConnection(cameraId);
    
    // 停止解码器
    stopVideoDecoder(cameraId);
    
    // 记录日志
    if (m_logService) {
        m_logService->logDevice(QString::number(cameraId), "camera", "unregistered",
                               LogLevel::Info,
                               QString("注销相机: ID=%1").arg(cameraId));
    }
    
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
    if (!m_configManager) {
        qWarning() << "[CameraService] ConfigurationManager未设置";
        return;
    }
    
    qDebug() << "[CameraService] 重载相机配置";
    
    // 从配置文件获取设备配置
    QJsonObject deviceConfig = m_configManager->getDeviceConfig("config/device_config.json");
    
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
        params.username = cameraObj.value("username").toString();
        params.password = cameraObj.value("password").toString();
        params.resolution = cameraObj.value("resolution").toString("1920x1080");
        params.frameRate = static_cast<quint8>(cameraObj.value("frameRate").toInt(25));
        params.codec = cameraObj.value("codec").toString("h264");
        params.flip_vertical = cameraObj.value("flip_vertical").toBool(false);
        params.max_retry = static_cast<quint8>(cameraObj.value("max_retry").toInt(5));
        params.retry_interval_ms = static_cast<quint16>(cameraObj.value("retry_interval_ms").toInt(300));
        params.recording_path = cameraObj.value("recording_path").toString("/tmp/recordings");
        
        // 注册或最小化热更
        quint8 camId = params.camera_id;
        if (!m_cameras.contains(camId)) {
            if (!registerCamera(camId, params)) {
                qWarning() << "[CameraService] 注册相机失败:" << params.id;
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
            if (old.username != params.username || old.password != params.password) { diffs << "auth changed"; needDecoderRestart = true; }

            if (old.ip != params.ip || old.port != params.port) { diffs << QString("udp: %1:%2 -> %3:%4").arg(old.ip).arg(old.port).arg(params.ip).arg(params.port); needUdpReconnect = true; }
            if (old.max_retry != params.max_retry || old.retry_interval_ms != params.retry_interval_ms) { diffs << QString("retry: %1/%2 -> %3/%4").arg(old.max_retry).arg(old.retry_interval_ms).arg(params.max_retry).arg(params.retry_interval_ms); needUdpReconnect = true; }

            if (old.recording_path != params.recording_path) { diffs << QString("recording_path: %1 -> %2").arg(old.recording_path, params.recording_path); }

            // 应用参数
            ctx.params = params;

            // 执行动作（先控制面，后解码）
            if (needUdpReconnect) {
                qCInfo(cameraService) << QString("[CameraService] 相机%1 UDP控制参数变更，重建控制连接").arg(camId);
                destroyUdpConnection(camId);
                createUdpConnection(camId);
            }

            if (needDecoderRestart) {
                qCInfo(cameraService) << QString("[CameraService] 相机%1 视频参数变更，重启解码器").arg(camId);
                // 如果当前在Streaming或Paused，重启解码器
                const auto prevState = ctx.state.streamState;
                bool wasRunning = (prevState == VideoStreamState::Streaming || prevState == VideoStreamState::Paused);
                stopVideoDecoder(camId);
                if (wasRunning) {
                    if (!startVideoDecoder(camId)) {
                        qCCritical(cameraService) << "[CameraService] 解码器重启失败，相机" << camId;
                        if (m_logService) {
                            m_logService->logDevice(QString::number(camId), "camera", "decoder_restart_failed", LogLevel::Critical, "视频参数变更后解码器重启失败");
                        }
                        // 回滚：尽力回滚旧参数（仅记录，详尽回滚可后续实现）
                    }
                }
            }

            if (!diffs.isEmpty()) {
                qCInfo(cameraService) << QString("[CameraService] 相机%1参数变更: ").arg(camId) << diffs.join(", ");
            }

            // 更新状态
            updateCameraState(camId);
            if (m_eventBus) {
                auto ev = std::make_shared<CameraStateChangedEvent>(camId, ctx.state);
                m_eventBus->publish(ev);
            }
            emit cameraStateChanged(camId, ctx.state);
        }
    }
    
    qDebug() << "[CameraService] 相机配置重载完成";
}

// ==================== 私有方法：状态更新 ====================

void CameraService::updateCameraState(quint8 cameraId)
{
    if (!m_cameras.contains(cameraId)) {
        return;
    }
    
    auto& ctx = m_cameras[cameraId];
    ctx.state.lastUpdate = QDateTime::currentDateTime();
    
    // 更新StateStore
    if (m_stateStore) {
        QVariantMap stateData;
        stateData["id"] = ctx.state.id;
        stateData["camera_id"] = ctx.state.camera_id;
        stateData["name"] = ctx.state.name;
        stateData["streamState"] = static_cast<int>(ctx.state.streamState);
        stateData["recordingState"] = static_cast<int>(ctx.state.recordingState);
        stateData["controlMode"] = static_cast<int>(ctx.state.controlMode);
        stateData["isTracking"] = ctx.state.isTracking;
        
        // 两层状态
        stateData["connectionState"] = static_cast<int>(ctx.connectionState);
        stateData["videoState"] = static_cast<int>(ctx.videoState);
        
        m_stateStore->updateDeviceState(QString("camera_%1").arg(cameraId), stateData);
    }
}

void CameraService::publishCameraEvent(quint8 cameraId, const QString& eventType, const QVariantMap& data)
{
    if (!m_eventBus) {
        return;
    }
    
    // 创建并发布相机事件
    auto event = std::make_shared<CameraEvent>(cameraId, eventType, data);
    m_eventBus->publish(event);
    
    qDebug() << "[CameraService] 发布相机事件:" << eventType << "相机ID:" << cameraId;
}

// ==================== UDP连接管理 ====================

bool CameraService::createUdpConnection(quint8 cameraId)
{
    if (!m_cameras.contains(cameraId) || !m_commandBus) {
        qCWarning(cameraService) << "[CameraService] ❌ 创建UDP连接失败：相机不存在或CommandBus未设置，相机ID:" << cameraId;
        return false;
    }
    
    auto& ctx = m_cameras[cameraId];
    const auto& params = ctx.params;
    
    // 构建UDP连接ID
    QString connectionId = QString("camera_udp_%1").arg(cameraId);
    
    qCInfo(cameraService) << "[CameraService] 🔵 准备创建UDP连接:" << connectionId
                          << "目标:" << params.ip << ":" << params.port;
    
    // 使用 CommandBus 创建 UDP 连接
    auto connectCmd = std::make_shared<ConnectUdpCommand>(
        connectionId,
        params.ip,
        params.port
    );
    
    qCInfo(cameraService) << "[CameraService] 🔵 发送CONNECT_UDP命令（同步执行）...";
    m_commandBus->execute(connectCmd);
    qCInfo(cameraService) << "[CameraService] ✅ CONNECT_UDP命令执行完成";
    
    ctx.udpConnectionId = connectionId;
    
    qCInfo(cameraService) << "[CameraService] ✅ UDP连接ID已保存到上下文:" << connectionId;
    
    updateCameraState(cameraId);
    return true;
}

void CameraService::destroyUdpConnection(quint8 cameraId)
{
    if (!m_cameras.contains(cameraId) || !m_commandBus) {
        return;
    }
    
    auto& ctx = m_cameras[cameraId];
    
    if (!ctx.udpConnectionId.isEmpty()) {
        // 使用 CommandBus 断开 UDP 连接
        auto disconnectCmd = std::make_shared<DisconnectUdpCommand>(ctx.udpConnectionId);
        m_commandBus->execute(disconnectCmd);
        
        ctx.udpConnectionId.clear();

        qDebug() << "[CameraService] UDP连接断开命令已发送:" << cameraId;
        
        // 重置状态，触发状态更新
        ctx.connectionState = CameraConnectionState::Offline;
        updateCameraState(cameraId);
    }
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
    ctx.decoderWorker->setMaxRetry(ctx.params.max_retry);
    ctx.decoderWorker->setHardwareAcceleration(true);  // 启用VAAPI硬件加速
    ctx.decoderWorker->setFlipVertical(ctx.params.flip_vertical);  // 设置是否翻转
    
    if (!ctx.params.username.isEmpty()) {
        ctx.decoderWorker->setAuthentication(ctx.params.username, ctx.params.password);
    }
    
    // ✅ 关键修复：连接信号时显式指定Qt::QueuedConnection确保跨线程安全
    // （注意：必须在moveToThread之后，start之前连接）
    VideoDecoderWorker* worker = ctx.decoderWorker;  // 捕获指针
    
    connect(worker, &VideoDecoderWorker::connected,
            this, [this, cameraId]() {
        qDebug() << "[CameraService] ✅ 收到connected信号，相机:" << cameraId;
        QMutexLocker locker(&m_mutex);
        if (m_cameras.contains(cameraId)) {
            m_cameras[cameraId].state.streamState = VideoStreamState::Streaming;
            qDebug() << "[CameraService] ✅ 设置streamState为Streaming，相机:" << cameraId;
            updateCameraState(cameraId);
            
            // 发出事件通知ViewModel
            if (m_eventBus) {
                auto ev = std::make_shared<CameraStateChangedEvent>(cameraId, m_cameras[cameraId].state);
                m_eventBus->publish(ev);
                qDebug() << "[CameraService] ✅ 发出CAMERA_STATE_CHANGED事件";
            }
            
            if (m_logService) {
                m_logService->logDevice(QString::number(cameraId), "camera", "video_stream_connected",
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
            m_cameras[cameraId].state.streamState = VideoStreamState::Idle;
            updateCameraState(cameraId);
        }
    }, Qt::QueuedConnection);
    
    connect(ctx.decoderWorker, &VideoDecoderWorker::error,
            this, [this, cameraId](const QString& errorMsg) {
        qWarning() << "[CameraService] 解码器错误:" << cameraId << errorMsg;
        emit cameraError(cameraId, errorMsg);
        
        if (m_logService) {
            m_logService->logDevice(QString::number(cameraId), "camera", "decoder_error",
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
            
            // 更新视频状态（新增）
            updateVideoState(cameraId);
            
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
        // 停止Worker
        QMetaObject::invokeMethod(ctx.decoderWorker, "stop", Qt::QueuedConnection);
        
        // 等待线程结束
        if (ctx.decoderThread && ctx.decoderThread->isRunning()) {
            ctx.decoderThread->quit();
            if (!ctx.decoderThread->wait(3000)) {
                qWarning() << "[CameraService] 解码器线程未能正常退出，强制终止";
                ctx.decoderThread->terminate();
                ctx.decoderThread->wait();
            }
        }
        
        // 清理
        if (ctx.decoderThread) {
            ctx.decoderThread->deleteLater();
            ctx.decoderThread = nullptr;
        }
        
        ctx.decoderWorker = nullptr;  // Worker会被线程自动删除
    }
    
    ctx.state.streamState = VideoStreamState::Idle;
    ctx.state.currentFps = 0;
    updateCameraState(cameraId);
    
    qDebug() << "[CameraService] 视频解码器已停止:" << cameraId;
}

// ==================== 视频流控制 ====================

bool CameraService::startVideoStream(quint8 cameraId)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_cameras.contains(cameraId)) {
        if (m_errorManager) {
            m_errorManager->reportError(
                ErrorCodes::DEVICE_NOT_FOUND,
                QString("相机%1未注册").arg(cameraId),
                "CameraService::startVideoStream",
                __FILE__, __LINE__, Q_FUNC_INFO
            );
        }
        qWarning() << "[CameraService] 相机未注册:" << cameraId;
        return false;
    }
    
    auto& ctx = m_cameras[cameraId];
    
    if (ctx.state.streamState == VideoStreamState::Streaming) {
        qDebug() << "[CameraService] 视频流已在运行:" << cameraId;
        return true;
    }
    
    // ✅ 检查连接状态
    if (ctx.connectionState != CameraConnectionState::Online) {
        if (m_errorManager) {
            m_errorManager->reportError(
                ErrorCodes::CAMERA_NOT_CONNECTED,
                QString("相机%1未连接，无法启动视频流").arg(cameraId),
                "CameraService::startVideoStream",
                __FILE__, __LINE__, Q_FUNC_INFO
            );
        }
        
        if (m_logService) {
            m_logService->logDevice(QString::number(cameraId), "camera", "stream_start_failed",
                                   LogLevel::Warning,
                                   QString("相机未连接(状态:%1)，无法启动视频流")
                                       .arg(static_cast<int>(ctx.connectionState)));
        }
        
        return false;
    }
    
    qDebug() << "[CameraService] 启动视频流:" << cameraId;
    
    // 立即设置状态为启动中
    ctx.state.streamState = VideoStreamState::Starting;
    updateCameraState(cameraId);
    
    // 启动解码器
    if (!startVideoDecoder(cameraId)) {
        qWarning() << "[CameraService] 启动解码器失败:" << cameraId;
        ctx.state.streamState = VideoStreamState::Idle;
        updateCameraState(cameraId);
        return false;
    }
    
    // 记录日志
    if (m_logService) {
        m_logService->logDevice(QString::number(cameraId), "camera", "stream_started",
                               LogLevel::Info, 
                               QString("启动视频流: %1").arg(ctx.params.rtsp_url));
    }
    
    if (m_eventBus) {
        auto ev = std::make_shared<CameraStateChangedEvent>(cameraId, ctx.state);
        m_eventBus->publish(ev);
    }
    emit cameraStateChanged(cameraId, ctx.state);
    
    return true;
}

bool CameraService::stopVideoStream(quint8 cameraId)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_cameras.contains(cameraId)) {
        return false;
    }
    
    auto& ctx = m_cameras[cameraId];
    
    qDebug() << "[CameraService] 停止视频流:" << cameraId;
    
    // 停止解码器
    stopVideoDecoder(cameraId);
    
    // 立即设置状态为Idle
    ctx.state.streamState = VideoStreamState::Idle;
    updateCameraState(cameraId);
    
    // 记录日志
    if (m_logService) {
        m_logService->logDevice(QString::number(cameraId), "camera", "stream_stopped",
                               LogLevel::Info, "停止视频流");
    }
    
    if (m_eventBus) {
        auto ev = std::make_shared<CameraStateChangedEvent>(cameraId, ctx.state);
        m_eventBus->publish(ev);
    }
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
        if (m_errorManager) {
            m_errorManager->reportError(
                ErrorCodes::CAMERA_STREAM_NOT_STARTED,
                QString("相机%1视频流未运行，无法暂停").arg(cameraId),
                "CameraService::pauseVideoStream",
                __FILE__, __LINE__, Q_FUNC_INFO
            );
        }
        
        if (m_logService) {
            m_logService->logDevice(QString::number(cameraId), "camera", "stream_pause_failed",
                                   LogLevel::Warning, "视频流未运行，无法暂停");
        }
        
        return false;
    }
    
    ctx.state.streamState = VideoStreamState::Paused;
    updateCameraState(cameraId);
    
    qDebug() << "[CameraService] 暂停视频流:" << cameraId;
    if (m_eventBus) {
        auto ev = std::make_shared<CameraStateChangedEvent>(cameraId, ctx.state);
        m_eventBus->publish(ev);
    }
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
        if (m_errorManager) {
            m_errorManager->reportError(
                ErrorCodes::CAMERA_STREAM_NOT_STARTED,
                QString("相机%1视频流未暂停，无法恢复").arg(cameraId),
                "CameraService::resumeVideoStream",
                __FILE__, __LINE__, Q_FUNC_INFO
            );
        }
        
        if (m_logService) {
            m_logService->logDevice(QString::number(cameraId), "camera", "stream_resume_failed",
                                   LogLevel::Warning, "视频流未暂停，无法恢复");
        }
        
        return false;
    }
    
    ctx.state.streamState = VideoStreamState::Streaming;
    updateCameraState(cameraId);
    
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
        if (m_errorManager) {
            m_errorManager->reportError(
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
    
    updateCameraState(cameraId);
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
        if (m_errorManager) {
            m_errorManager->reportError(
                ErrorCodes::CAMERA_PTZ_CONTROL_FAILED,
                QString("相机%1未连接，无法控制云台").arg(cameraId),
                "CameraService::controlGimbal",
                __FILE__, __LINE__, Q_FUNC_INFO
            );
        }
        return false;
    }
    
    // 检查控制模式
    if (ctx.state.controlMode != CameraControlMode::Manual) {
        if (m_errorManager) {
            m_errorManager->reportError(
                ErrorCodes::CAMERA_PTZ_CONTROL_FAILED,
                QString("相机%1非手动模式，无法控制云台").arg(cameraId),
                "CameraService::controlGimbal",
                __FILE__, __LINE__, Q_FUNC_INFO
            );
        }
        qWarning() << "[CameraService] 非手动模式，无法控制云台:" << cameraId;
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
    
    // ✅ 检查连接状态
    if (ctx.connectionState != CameraConnectionState::Online) {
        if (m_errorManager) {
            m_errorManager->reportError(
                ErrorCodes::CAMERA_PTZ_CONTROL_FAILED,
                QString("相机%1未连接，无法停止云台").arg(cameraId),
                "CameraService::stopGimbal",
                __FILE__, __LINE__, Q_FUNC_INFO
            );
        }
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
        if (m_errorManager) {
            m_errorManager->reportError(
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
        
        if (m_logService) {
            m_logService->logDevice(QString::number(cameraId), "camera", "gimbal_reset",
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
    
    if (!m_commandBus) {
        qCCritical(cameraService) << "[CameraService] ❌ 发送PTZ命令失败：CommandBus未设置";
        return false;
    }
    
    auto& ctx = m_cameras[cameraId];
    
    if (ctx.udpConnectionId.isEmpty()) {
        qCWarning(cameraService) << "[CameraService] ⚠️ UDP连接ID为空，尝试创建连接...";
        // 创建UDP连接
        if (!createUdpConnection(cameraId)) {
            qCCritical(cameraService) << "[CameraService] ❌ 创建UDP连接失败";
            return false;
        }
        qCInfo(cameraService) << "[CameraService] ✅ UDP连接创建成功";
    }
    
    qCInfo(cameraService) << "[CameraService] 🔵 准备发送UDP数据，连接ID:" << ctx.udpConnectionId
                          << "数据长度:" << command.size();
    
    // 使用 CommandBus 发送 UDP 数据
    auto sendCmd = std::make_shared<SendUdpDataCommand>(
        ctx.udpConnectionId,
        command
    );
    
    qCInfo(cameraService) << "[CameraService] 🔵 发送SEND_UDP_DATA命令（同步执行）...";
    m_commandBus->execute(sendCmd);
    qCInfo(cameraService) << "[CameraService] ✅ SEND_UDP_DATA命令执行完成";
    
    return true;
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
        if (m_errorManager) {
            m_errorManager->reportError(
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
        if (m_errorManager) {
            m_errorManager->reportError(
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
        if (m_errorManager) {
            m_errorManager->reportError(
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
    
    updateCameraState(cameraId);
    emit recordingStateChanged(cameraId, RecordingState::Recording, filePath);
    
    // 记录日志
    if (m_logService) {
        m_logService->logDevice(QString::number(cameraId), "camera", "recording_started",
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
    
    updateCameraState(cameraId);
    emit recordingStateChanged(cameraId, RecordingState::Idle, QString());
    
    // 记录日志
    if (m_logService) {
        m_logService->logDevice(QString::number(cameraId), "camera", "recording_stopped",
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
        if (m_errorManager) {
            m_errorManager->reportError(
                ErrorCodes::CAMERA_RECORDING_FAILED,
                QString("相机%1未在录制，无法暂停").arg(cameraId),
                "CameraService::pauseRecording",
                __FILE__, __LINE__, Q_FUNC_INFO
            );
        }
        return false;
    }
    
    ctx.state.recordingState = RecordingState::Paused;
    updateCameraState(cameraId);
    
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
        if (m_errorManager) {
            m_errorManager->reportError(
                ErrorCodes::CAMERA_RECORDING_FAILED,
                QString("相机%1录制未暂停，无法恢复").arg(cameraId),
                "CameraService::resumeRecording",
                __FILE__, __LINE__, Q_FUNC_INFO
            );
        }
        return false;
    }
    
    ctx.state.recordingState = RecordingState::Recording;
    updateCameraState(cameraId);
    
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
        if (m_errorManager) {
            m_errorManager->reportError(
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
        if (m_errorManager) {
            m_errorManager->reportError(
                ErrorCodes::DEVICE_OPERATION_FAILED,
                QString("相机%1视频流未运行，无法开始跟踪").arg(cameraId),
                "CameraService::startTracking",
                __FILE__, __LINE__, Q_FUNC_INFO
            );
        }
        return false;
    }
    
    // 切换到自动跟踪模式
    ctx.state.controlMode = CameraControlMode::AutoTrack;
    ctx.state.isTracking = true;
    ctx.state.trackingBox = bbox;
    
    qDebug() << "[CameraService] 开始目标跟踪（占位）:" << cameraId << bbox;
    
    // TODO: 启动跟踪Worker
    
    updateCameraState(cameraId);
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
    
    ctx.state.isTracking = false;
    ctx.state.trackingBox = QRectF();
    ctx.state.trackingConfidence = 0.0f;
    
    qDebug() << "[CameraService] 停止目标跟踪:" << cameraId;
    
    // TODO: 停止跟踪Worker
    
    updateCameraState(cameraId);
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
            updateCameraState(cameraId);
            
            // 发布错误事件
            QVariantMap eventData;
            eventData["errorType"] = "decoder_error";
            eventData["errorMessage"] = errorMessage;
            publishCameraEvent(cameraId, "CAMERA_ERROR", eventData);
            
            // 记录日志
            if (m_logService) {
                m_logService->logDevice(QString::number(cameraId), "camera", "decoder_error",
                                       LogLevel::Critical, errorMessage);
            }
            
            break;
        }
    }
}

void CameraService::onUdpDataReceived(const QString& connectionId, const QByteArray& data)
{
    qDebug() << "[CameraService] UDP数据接收:" << connectionId << data.size() << "bytes";
    
    // 查找对应的相机并更新最后响应时间（新增）
    QMutexLocker locker(&m_mutex);
    for (auto it = m_cameras.begin(); it != m_cameras.end(); ++it) {
        if (it.value().udpConnectionId == connectionId) {
            quint8 cameraId = it.key();
            it.value().lastUdpResponseTime = QDateTime::currentDateTime();
            it.value().probeFailureCount = 0;  // 重置失败计数
            
            // 更新连接状态
            updateConnectionState(cameraId);
            break;
        }
    }
    locker.unlock();
    
    // 解析PTZ响应
    quint8 cmdId;
    QByteArray payload;
    
    if (CameraCodec::parsePacket(data, cmdId, payload)) {
        qDebug() << "[CameraService] 解析UDP响应成功, CMD ID:" << QString::number(cmdId, 16);
        
        // 根据命令ID处理响应
        switch (cmdId) {
            case CameraCodec::CMD_GET_GIMBAL_ATTITUDE:
                // 云台姿态响应
                if (payload.size() >= 4) {
                    qint16 pan = static_cast<quint8>(payload[0]) |
                                (static_cast<quint8>(payload[1]) << 8);
                    qint16 tilt = static_cast<quint8>(payload[2]) |
                                 (static_cast<quint8>(payload[3]) << 8);
                    
                    qDebug() << "[CameraService] 云台当前姿态: Pan=" << pan << "Tilt=" << tilt;
                    
                    // TODO: 更新相机状态中的PTZ位置
                }
                break;
                
            case CameraCodec::CMD_GET_ZOOM:
                // 变焦响应
                if (payload.size() >= 2) {
                    qint16 zoom = static_cast<quint8>(payload[0]) |
                                 (static_cast<quint8>(payload[1]) << 8);
                    qDebug() << "[CameraService] 当前变焦倍数:" << zoom;
                }
                break;
                
            case CameraCodec::CMD_GET_SYSTEM_INFO:
                // 系统信息响应（探测包）
                qDebug() << "[CameraService] 系统信息（探测响应）:" << payload.toHex();
                break;
                
            default:
                // 其他响应
                qDebug() << "[CameraService] 未处理的响应类型:" << QString::number(cmdId, 16);
                break;
        }
    } else {
        qWarning() << "[CameraService] UDP响应解析失败";
    }
}

// ==================== 状态判断相关方法实现 ====================

void CameraService::startUdpProbing(quint8 cameraId)
{
    if (!m_cameras.contains(cameraId)) {
        return;
    }
    
    auto& ctx = m_cameras[cameraId];
    
    // 如果已有定时器，先停止
    if (ctx.probeTimer) {
        stopUdpProbing(cameraId);
    }
    
    // 创建探测定时器
    ctx.probeTimer = new QTimer(this);
    ctx.probeTimer->setInterval(UDP_PROBE_INTERVAL_MS);
    
    // 连接定时器信号
    connect(ctx.probeTimer, &QTimer::timeout, this, [this, cameraId]() {
        sendUdpProbe(cameraId);
        checkVideoFrameTimeout(cameraId);
    });
    
    // 启动定时器
    ctx.probeTimer->start();
    
    // 立即发送第一次探测
    sendUdpProbe(cameraId);
    
    qCDebug(cameraService) << "[CameraService] UDP探测已启动，相机:" << cameraId
                           << "间隔:" << UDP_PROBE_INTERVAL_MS << "ms";
}

void CameraService::stopUdpProbing(quint8 cameraId)
{
    if (!m_cameras.contains(cameraId)) {
        return;
    }
    
    auto& ctx = m_cameras[cameraId];
    
    if (ctx.probeTimer) {
        ctx.probeTimer->stop();
        ctx.probeTimer->deleteLater();
        ctx.probeTimer = nullptr;
        
        qCDebug(cameraService) << "[CameraService] UDP探测已停止，相机:" << cameraId;
    }
}

void CameraService::sendUdpProbe(quint8 cameraId)
{
    if (!m_cameras.contains(cameraId)) {
        qCWarning(cameraService) << "[CameraService] ❌ 发送探测失败：相机不存在，ID:" << cameraId;
        return;
    }
    
    auto& ctx = m_cameras[cameraId];
    
    qCInfo(cameraService) << "[CameraService] 🔵 准备发送UDP探测，相机:" << cameraId
                          << "连接ID:" << ctx.udpConnectionId;
    
    // 构建探测命令（获取系统信息）
    QByteArray probePacket = CameraCodec::buildCommand(
        CameraCodec::CMD_GET_SYSTEM_INFO,
        QByteArray(),
        m_sequenceNumber++
    );
    
    qCInfo(cameraService) << "[CameraService] 🔵 探测包已构建，大小:" << probePacket.size() << "bytes";
    
    // 发送UDP探测包
    bool sent = sendPtzCommand(cameraId, probePacket);
    
    if (!sent) {
        ctx.probeFailureCount++;
        qCWarning(cameraService) << "[CameraService] ❌ UDP探测发送失败，相机:" << cameraId
                                 << "失败次数:" << ctx.probeFailureCount;
    } else {
        qCInfo(cameraService) << "[CameraService] ✅ UDP探测发送成功，相机:" << cameraId;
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
        
        if (msSinceLastResponse > UDP_TIMEOUT_MS) {
            // UDP超时，标记为离线
            if (ctx.connectionState != CameraConnectionState::Offline) {
                ctx.connectionState = CameraConnectionState::Offline;
                ctx.probeFailureCount = 0;
                
                qCWarning(cameraService) << "[CameraService] UDP超时，相机离线:" << cameraId
                                         << "最后响应:" << msSinceLastResponse << "ms前";
                
                if (m_logService) {
                    m_logService->logDevice(QString::number(cameraId), "camera", "udp_timeout",
                                           LogLevel::Warning,
                                           QString("UDP超时，相机离线（%1ms无响应）").arg(msSinceLastResponse));
                }
            }
        } else {
            // UDP正常响应，标记为在线
            if (ctx.connectionState != CameraConnectionState::Online) {
                ctx.connectionState = CameraConnectionState::Online;
                ctx.probeFailureCount = 0;
                
                qCInfo(cameraService) << "[CameraService] UDP响应正常，相机在线:" << cameraId;
                
                if (m_logService) {
                    m_logService->logDevice(QString::number(cameraId), "camera", "udp_online",
                                           LogLevel::Info, "UDP连接正常，相机在线");
                }
            }
        }
    } else {
        // 如果从未收到过UDP响应，检查探测失败次数
        if (ctx.probeFailureCount >= MAX_PROBE_FAILURES) {
            // 连续探测失败，标记为离线
            if (ctx.connectionState != CameraConnectionState::Offline) {
                ctx.connectionState = CameraConnectionState::Offline;
                
                qCWarning(cameraService) << "[CameraService] 连续探测失败，相机离线:" << cameraId
                                         << "失败次数:" << ctx.probeFailureCount;
                
                if (m_logService) {
                    m_logService->logDevice(QString::number(cameraId), "camera", "probe_failed",
                                           LogLevel::Warning,
                                           QString("连续探测失败%1次，相机离线").arg(ctx.probeFailureCount));
                }
            }
        } else if (ctx.probeFailureCount > 0) {
            // 正在探测中
            if (ctx.connectionState != CameraConnectionState::Probing) {
                ctx.connectionState = CameraConnectionState::Probing;
                
                qCDebug(cameraService) << "[CameraService] 相机探测中:" << cameraId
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
    
    // 如果状态发生变化，更新StateStore并发布事件
    if (oldState != ctx.connectionState) {
        updateCameraState(cameraId);
        
        if (m_eventBus) {
            QVariantMap eventData;
            eventData["connectionState"] = static_cast<int>(ctx.connectionState);
            eventData["oldState"] = static_cast<int>(oldState);
            publishCameraEvent(cameraId, "CONNECTION_STATE_CHANGED", eventData);
        }
        
        emit cameraStateChanged(cameraId, ctx.state);
    }
}

void CameraService::updateVideoState(quint8 cameraId)
{
    if (!m_cameras.contains(cameraId)) {
        return;
    }
    
    auto& ctx = m_cameras[cameraId];
    VideoState oldState = ctx.videoState;
    VideoState newState = VideoState::Stopped;
    
    // 判断视频状态
    bool hasVideoFrames = !ctx.lastVideoFrameTime.isNull() &&
                          ctx.lastVideoFrameTime.msecsTo(QDateTime::currentDateTime()) < VIDEO_FRAME_TIMEOUT_MS;
    
    bool isRecording = (ctx.state.recordingState == RecordingState::Recording);
    
    if (hasVideoFrames) {
        if (isRecording) {
            newState = VideoState::Recording;
        } else {
            newState = VideoState::Playing;
        }
    } else {
        newState = VideoState::Stopped;
    }
    
    ctx.videoState = newState;
    
    // 如果状态发生变化，更新并通知
    if (oldState != newState) {
        qCDebug(cameraService) << "[CameraService] 视频状态变化，相机:" << cameraId
                               << "旧状态:" << static_cast<int>(oldState)
                               << "新状态:" << static_cast<int>(newState);
        
        updateCameraState(cameraId);
        
        if (m_eventBus) {
            QVariantMap eventData;
            eventData["videoState"] = static_cast<int>(newState);
            eventData["oldState"] = static_cast<int>(oldState);
            publishCameraEvent(cameraId, "VIDEO_STATE_CHANGED", eventData);
        }
        
        emit cameraStateChanged(cameraId, ctx.state);
    }
}

void CameraService::checkVideoFrameTimeout(quint8 cameraId)
{
    if (!m_cameras.contains(cameraId)) {
        return;
    }
    
    auto& ctx = m_cameras[cameraId];
    
    // 检查视频帧超时
    if (!ctx.lastVideoFrameTime.isNull()) {
        qint64 msSinceLastFrame = ctx.lastVideoFrameTime.msecsTo(QDateTime::currentDateTime());
        
        if (msSinceLastFrame > VIDEO_FRAME_TIMEOUT_MS) {
            // 视频帧超时
            if (ctx.videoState != VideoState::Stopped) {
                qCWarning(cameraService) << "[CameraService] 视频帧超时，相机:" << cameraId
                                         << "最后帧:" << msSinceLastFrame << "ms前";
                
                if (m_logService) {
                    m_logService->logDevice(QString::number(cameraId), "camera", "video_frame_timeout",
                                           LogLevel::Warning,
                                           QString("视频帧超时（%1ms无帧）").arg(msSinceLastFrame));
                }
                
                // 更新视频状态
                updateVideoState(cameraId);
            }
        }
    }
}

} // namespace RCS

