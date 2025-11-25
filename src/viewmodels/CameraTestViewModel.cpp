#include "CameraTestViewModel.h"
#include "../events/CameraEvents.h"
#include <QDebug>
#include <QLoggingCategory>

Q_LOGGING_CATEGORY(cameraTestViewModel, "RCS.CameraTestViewModel")

namespace RCS {

CameraTestViewModel::CameraTestViewModel(QObject* parent)
    : QObject(parent)
    , m_eventBus(nullptr)
    , m_stateStore(nullptr)
    , m_cameraService(nullptr)
    , m_videoImageProvider(new VideoImageProvider())
    , m_selectedCameraId(1)
    , m_cameraConnectionState("Offline")
    , m_videoState("Stopped")
    , m_streamState("Idle")
    , m_isStreaming(false)
    , m_isPaused(false)
    , m_currentFps(0)
    , m_droppedFrames(0)
    , m_recordingState("Idle")
    , m_isRecording(false)
    , m_recordingDuration(0)
    , m_panSpeed(50)
    , m_tiltSpeed(50)
    , m_zoomSpeed(50)
    , m_currentPan(0.0f)
    , m_currentTilt(0.0f)
    , m_currentZoom(1.0f)
    , m_controlMode("Manual")
    , m_autoScroll(true)
    , m_logLineCount(0)
{
    qCDebug(cameraTestViewModel) << "[CameraTestViewModel] 创建";
}

CameraTestViewModel::~CameraTestViewModel()
{
    qCDebug(cameraTestViewModel) << "[CameraTestViewModel] 销毁";
}

void CameraTestViewModel::setEventBus(IEventBus* eventBus)
{
    m_eventBus = eventBus;
    
    if (m_eventBus) {
        // 订阅相机事件
        m_eventBus->subscribe("CAMERA_STATE_CHANGED", [this](std::shared_ptr<IEvent> event) {
            onCameraEvent(event);
        });
        
        // 订阅连接状态变化事件
        m_eventBus->subscribe("CONNECTION_STATE_CHANGED", [this](std::shared_ptr<IEvent> event) {
            onCameraEvent(event);
        });
        
        // 订阅视频状态变化事件
        m_eventBus->subscribe("VIDEO_STATE_CHANGED", [this](std::shared_ptr<IEvent> event) {
            onCameraEvent(event);
        });
        
        m_eventBus->subscribe("CAMERA_CONNECTED_STATE_CHANGED", [this](std::shared_ptr<IEvent> event) {
            onCameraEvent(event);
        });
        
        m_eventBus->subscribe("CAMERA_RECORDING_STATE_CHANGED", [this](std::shared_ptr<IEvent> event) {
            onCameraEvent(event);
        });
        
        m_eventBus->subscribe("CAMERA_ERROR", [this](std::shared_ptr<IEvent> event) {
            onCameraEvent(event);
        });
        
        qCDebug(cameraTestViewModel) << "[CameraTestViewModel] EventBus已设置";
    }
}

void CameraTestViewModel::setStateStore(IStateStore* stateStore)
{
    m_stateStore = stateStore;
    
    if (m_stateStore) {
        // 注意：IStateStore::stateChanged信号是QMap，我们在槽中只监听特定key
        // 这里不使用connect，而是直接轮询或通过其他方式获取状态
        qCDebug(cameraTestViewModel) << "[CameraTestViewModel] StateStore已设置";
    }
}

void CameraTestViewModel::setCameraService(CameraService* cameraService)
{
    m_cameraService = cameraService;
    
    if (m_cameraService) {
        // 连接视频帧信号并更新ImageProvider
        connect(m_cameraService, &CameraService::videoFrameReady,
                this, [this](quint8 cameraId, const QImage& frame) {
            // 只处理当前选中相机的视频帧
            if (cameraId == m_selectedCameraId) {
                // 更新ImageProvider
                m_videoImageProvider->updateImage(frame);
                // 通知QML刷新
                emit videoFrameUpdated();
                // 也发出原始信号（兼容）
                emit videoFrameReady(frame);
            }
        });
        
        qCDebug(cameraTestViewModel) << "[CameraTestViewModel] CameraService已设置";
    }
}

void CameraTestViewModel::initialize()
{
    qCDebug(cameraTestViewModel) << "[CameraTestViewModel] 初始化";
    
    refreshCameraList();
    updateCameraState();
    
    setStatusMessage("相机测试视图已就绪");
}

void CameraTestViewModel::setSelectedCameraId(int id)
{
    if (m_selectedCameraId != id) {
        m_selectedCameraId = id;
        emit selectedCameraIdChanged();
        
        addLog(QString("切换到相机 %1").arg(id));
        updateCameraState();
    }
}

void CameraTestViewModel::setPanSpeed(int speed)
{
    if (m_panSpeed != speed) {
        m_panSpeed = speed;
        emit panSpeedChanged();
    }
}

void CameraTestViewModel::setTiltSpeed(int speed)
{
    if (m_tiltSpeed != speed) {
        m_tiltSpeed = speed;
        emit tiltSpeedChanged();
    }
}

void CameraTestViewModel::setZoomSpeed(int speed)
{
    if (m_zoomSpeed != speed) {
        m_zoomSpeed = speed;
        emit zoomSpeedChanged();
    }
}

void CameraTestViewModel::setAutoScroll(bool scroll)
{
    if (m_autoScroll != scroll) {
        m_autoScroll = scroll;
        emit autoScrollChanged();
    }
}

// ==================== 视频流控制 ====================

void CameraTestViewModel::startVideoStream()
{
    if (!m_cameraService) {
        setErrorMessage("CameraService未初始化");
        return;
    }
    
    qDebug() << "[CameraTestViewModel] 调用startVideoStream, 相机ID:" << m_selectedCameraId;
    addLog(QString("启动视频流: 相机%1").arg(m_selectedCameraId));
    
    bool success = m_cameraService->startVideoStream(m_selectedCameraId);
    qDebug() << "[CameraTestViewModel] startVideoStream返回:" << success;
    
    if (success) {
        setStatusMessage("视频流启动中...");
        // 立即更新状态
        qDebug() << "[CameraTestViewModel] 立即调用updateCameraState";
        updateCameraState();
    } else {
        setErrorMessage("启动视频流失败");
    }
}

void CameraTestViewModel::stopVideoStream()
{
    if (!m_cameraService) {
        return;
    }
    
    addLog(QString("停止视频流: 相机%1").arg(m_selectedCameraId));
    
    bool success = m_cameraService->stopVideoStream(m_selectedCameraId);
    if (success) {
        setStatusMessage("视频流已停止");
    }
    // 立即更新状态
    updateCameraState();
}

void CameraTestViewModel::pauseVideoStream()
{
    if (!m_cameraService) {
        return;
    }
    
    addLog(QString("暂停视频流: 相机%1").arg(m_selectedCameraId));
    
    bool success = m_cameraService->pauseVideoStream(m_selectedCameraId);
    if (success) {
        setStatusMessage("视频流已暂停");
    }
    // 立即更新状态
    updateCameraState();
}

void CameraTestViewModel::resumeVideoStream()
{
    if (!m_cameraService) {
        return;
    }
    
    addLog(QString("恢复视频流: 相机%1").arg(m_selectedCameraId));
    
    bool success = m_cameraService->resumeVideoStream(m_selectedCameraId);
    if (success) {
        setStatusMessage("视频流已恢复");
    }
    // 立即更新状态
    updateCameraState();
}

// ==================== 录制控制 ====================

void CameraTestViewModel::startRecording()
{
    if (!m_cameraService) {
        setErrorMessage("CameraService未初始化");
        return;
    }
    
    // 生成录制文件路径
    QString timestamp = QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss");
    QString outputPath = QString("/tmp/camera_%1_%2.mp4")
        .arg(m_selectedCameraId)
        .arg(timestamp);
    
    addLog(QString("开始录制: %1").arg(outputPath));
    
    bool success = m_cameraService->startRecording(m_selectedCameraId, outputPath);
    if (success) {
        setStatusMessage("录制已开始");
    } else {
        setErrorMessage("开始录制失败");
    }
    // 立即更新状态
    updateCameraState();
}

void CameraTestViewModel::stopRecording()
{
    if (!m_cameraService) {
        return;
    }
    
    addLog(QString("停止录制: 相机%1").arg(m_selectedCameraId));
    
    bool success = m_cameraService->stopRecording(m_selectedCameraId);
    if (success) {
        setStatusMessage("录制已停止");
    }
    // 立即更新状态
    updateCameraState();
}

void CameraTestViewModel::pauseRecording()
{
    if (!m_cameraService) {
        return;
    }
    
    addLog(QString("暂停录制: 相机%1").arg(m_selectedCameraId));
    
    bool success = m_cameraService->pauseRecording(m_selectedCameraId);
    if (success) {
        setStatusMessage("录制已暂停");
    }
}

void CameraTestViewModel::resumeRecording()
{
    if (!m_cameraService) {
        return;
    }
    
    addLog(QString("恢复录制: 相机%1").arg(m_selectedCameraId));
    
    bool success = m_cameraService->resumeRecording(m_selectedCameraId);
    if (success) {
        setStatusMessage("录制已恢复");
    }
}

// ==================== PTZ控制 ====================

void CameraTestViewModel::movePanTilt(int panSpeed, int tiltSpeed)
{
    if (!m_cameraService) {
        return;
    }
    
    GimbalControl control;
    control.cameraId = m_selectedCameraId;
    control.panSpeed = panSpeed;
    control.tiltSpeed = tiltSpeed;
    control.zoomSpeed = 0.0f;
    control.stop = false;
    
    bool success = m_cameraService->controlGimbal(m_selectedCameraId, control);
    if (!success) {
        addLog("云台控制失败");
    }
}

void CameraTestViewModel::stopGimbal()
{
    if (!m_cameraService) {
        return;
    }
    
    addLog("停止云台运动");
    
    bool success = m_cameraService->stopGimbal(m_selectedCameraId);
    if (success) {
        setStatusMessage("云台已停止");
    }
}

void CameraTestViewModel::controlZoom(int zoomSpeed)
{
    if (!m_cameraService) {
        return;
    }
    
    GimbalControl control;
    control.cameraId = m_selectedCameraId;
    control.panSpeed = 0.0f;
    control.tiltSpeed = 0.0f;
    control.zoomSpeed = zoomSpeed;
    control.stop = false;
    
    bool success = m_cameraService->controlGimbal(m_selectedCameraId, control);
    if (!success) {
        addLog("变焦控制失败");
    }
}

void CameraTestViewModel::resetGimbalPosition()
{
    if (!m_cameraService) {
        return;
    }
    
    addLog("复位云台位置");
    
    bool success = m_cameraService->resetGimbalPosition(m_selectedCameraId);
    if (success) {
        setStatusMessage("云台复位命令已发送");
    } else {
        setErrorMessage("云台复位失败");
    }
}

// ==================== 相机管理 ====================

void CameraTestViewModel::connectCamera()
{
    if (!m_cameraService) {
        setErrorMessage("CameraService未初始化");
        return;
    }
    
    addLog(QString("连接相机 %1").arg(m_selectedCameraId));
    
    // 创建UDP控制连接
    // CameraService会在注册相机时自动创建连接
    setStatusMessage("正在连接相机...");
}

void CameraTestViewModel::disconnectCamera()
{
    if (!m_cameraService) {
        return;
    }
    
    addLog(QString("断开相机 %1").arg(m_selectedCameraId));
    
    // 先停止视频流
    stopVideoStream();
    
    setStatusMessage("相机已断开");
}

void CameraTestViewModel::refreshCameraList()
{
    if (!m_cameraService) {
        return;
    }
    
    QList<quint8> cameraIds = m_cameraService->getAllCameraIds();
    
    m_cameraList.clear();
    for (quint8 id : cameraIds) {
        CameraParams params = m_cameraService->getCameraParams(id);
        m_cameraList.append(QString("相机%1 - %2").arg(id).arg(params.name));
    }
    
    emit cameraListChanged();
    
    qCDebug(cameraTestViewModel) << "[CameraTestViewModel] 刷新相机列表，共" << m_cameraList.size() << "个相机";
}

// ==================== 日志 ====================

void CameraTestViewModel::clearLog()
{
    m_cameraDataLog.clear();
    m_logLineCount = 0;
    emit cameraDataLogChanged();
}

// ==================== 事件处理 ====================

void CameraTestViewModel::onCameraEvent(std::shared_ptr<IEvent> event)
{
    if (!event) {
        return;
    }
    
    QString eventType = event->getType();
    
    if (eventType == "CAMERA_STATE_CHANGED") {
        auto cameraEvent = std::dynamic_pointer_cast<CameraStateChangedEvent>(event);
        if (cameraEvent && cameraEvent->cameraId() == m_selectedCameraId) {
            updateCameraState();
            addLog("相机状态已更新");
        }
    }
    else if (eventType == "CONNECTION_STATE_CHANGED") {
        // ✅ 处理连接状态变化事件（CameraEvent基类）
        auto cameraEvent = std::dynamic_pointer_cast<CameraEvent>(event);
        if (cameraEvent && cameraEvent->cameraId() == m_selectedCameraId) {
            QVariantMap data = cameraEvent->eventData();
            int connectionState = data.value("connectionState").toInt();
            
            qCDebug(cameraTestViewModel) << "[CameraTestViewModel] 收到CONNECTION_STATE_CHANGED事件"
                                         << "相机ID:" << cameraEvent->cameraId()
                                         << "连接状态:" << connectionState;
            
            updateCameraState();
            addLog(QString("连接状态变化: %1").arg(cameraConnectionStateToString(static_cast<CameraConnectionState>(connectionState))));
        }
    }
    else if (eventType == "VIDEO_STATE_CHANGED") {
        // ✅ 处理视频状态变化事件（CameraEvent基类）
        auto cameraEvent = std::dynamic_pointer_cast<CameraEvent>(event);
        if (cameraEvent && cameraEvent->cameraId() == m_selectedCameraId) {
            QVariantMap data = cameraEvent->eventData();
            int videoState = data.value("videoState").toInt();
            
            qCDebug(cameraTestViewModel) << "[CameraTestViewModel] 收到VIDEO_STATE_CHANGED事件"
                                         << "相机ID:" << cameraEvent->cameraId()
                                         << "视频状态:" << videoState;
            
            updateCameraState();
            addLog(QString("视频状态变化: %1").arg(videoStateToString(static_cast<VideoState>(videoState))));
        }
    }
    else if (eventType == "CAMERA_CONNECTED_STATE_CHANGED") {
        auto cameraEvent = std::dynamic_pointer_cast<CameraConnectedEvent>(event);
        if (cameraEvent && cameraEvent->cameraId() == m_selectedCameraId) {
            updateCameraState();
            
            QString status = QString("连接状态变化: 视频=%1 控制=%2")
                .arg(cameraEvent->videoConnected() ? "已连接" : "未连接")
                .arg(cameraEvent->controlConnected() ? "已连接" : "未连接");
            addLog(status);
        }
    }
    else if (eventType == "CAMERA_RECORDING_STATE_CHANGED") {
        auto cameraEvent = std::dynamic_pointer_cast<RecordingStateChangedEvent>(event);
        if (cameraEvent && cameraEvent->cameraId() == m_selectedCameraId) {
            updateCameraState();
            addLog(QString("录制状态: %1").arg(recordingStateToString(cameraEvent->state())));
        }
    }
    else if (eventType == "CAMERA_ERROR") {
        QVariantMap data = event->getData();
        if (data.value("cameraId").toInt() == m_selectedCameraId) {
            QString errorMsg = data.value("errorMessage").toString();
            setErrorMessage(errorMsg);
            addLog(QString("错误: %1").arg(errorMsg));
        }
    }
}

// ==================== 辅助方法 ====================

void CameraTestViewModel::updateCameraState()
{
    if (!m_cameraService) {
        qWarning() << "[CameraTestViewModel] updateCameraState: CameraService为空";
        return;
    }
    
    CameraInfo state = m_cameraService->getCameraState(m_selectedCameraId);
    qDebug() << "[CameraTestViewModel] updateCameraState: 相机" << m_selectedCameraId
             << "streamState =" << static_cast<int>(state.streamState);
    
    // 更新新的两层状态
    QString newConnectionState = cameraConnectionStateToString(state.connectionState);
    if (m_cameraConnectionState != newConnectionState) {
        m_cameraConnectionState = newConnectionState;
        emit cameraConnectionStateChanged();
    }
    
    QString newVideoState = videoStateToString(state.videoState);
    if (m_videoState != newVideoState) {
        m_videoState = newVideoState;
        emit videoStateChanged();
    }
    
    // 更新视频流状态
    QString newStreamState = videoStreamStateToString(state.streamState);
    if (m_streamState != newStreamState) {
        m_streamState = newStreamState;
        emit streamStateChanged();
    }
    
    bool streaming = (state.streamState == VideoStreamState::Streaming);
    bool paused = (state.streamState == VideoStreamState::Paused);
    
    if (m_isStreaming != streaming) {
        m_isStreaming = streaming;
        qDebug() << "[CameraTestViewModel] isStreaming changed:" << m_isStreaming;
        emit isStreamingChanged();
    }
    
    if (m_isPaused != paused) {
        m_isPaused = paused;
        qDebug() << "[CameraTestViewModel] isPaused changed:" << m_isPaused;
        emit isPausedChanged();
    }
    
    if (m_currentFps != state.currentFps) {
        m_currentFps = state.currentFps;
        emit currentFpsChanged();
    }
    
    if (m_droppedFrames != state.droppedFrames) {
        m_droppedFrames = state.droppedFrames;
        emit droppedFramesChanged();
    }
    
    // 更新录制状态
    QString newRecordingState = recordingStateToString(state.recordingState);
    if (m_recordingState != newRecordingState) {
        m_recordingState = newRecordingState;
        emit recordingStateChanged();
    }
    
    bool recording = (state.recordingState == RecordingState::Recording);
    if (m_isRecording != recording) {
        m_isRecording = recording;
        emit isRecordingChanged();
    }
    
    if (m_recordingFilePath != state.recordingFilePath) {
        m_recordingFilePath = state.recordingFilePath;
        emit recordingFilePathChanged();
    }
    
    if (m_recordingDuration != state.recordingDuration) {
        m_recordingDuration = state.recordingDuration;
        emit recordingDurationChanged();
    }
    
    // 更新PTZ状态
    if (m_currentPan != state.currentPan) {
        m_currentPan = state.currentPan;
        emit currentPanChanged();
    }
    
    if (m_currentTilt != state.currentTilt) {
        m_currentTilt = state.currentTilt;
        emit currentTiltChanged();
    }
    
    if (m_currentZoom != state.currentZoom) {
        m_currentZoom = state.currentZoom;
        emit currentZoomChanged();
    }
    
    // 更新控制模式
    QString mode = (state.controlMode == CameraControlMode::Manual) ? "Manual" : "AutoTrack";
    if (m_controlMode != mode) {
        m_controlMode = mode;
        emit controlModeChanged();
    }
}

void CameraTestViewModel::addLog(const QString& message)
{
    QString timestamp = QDateTime::currentDateTime().toString("HH:mm:ss.zzz");
    QString logLine = QString("[%1] %2\n").arg(timestamp, message);
    
    m_cameraDataLog.append(logLine);
    m_logLineCount++;
    
    // 限制日志行数
    if (m_logLineCount > MAX_LOG_LINES) {
        int removeIndex = m_cameraDataLog.indexOf('\n') + 1;
        if (removeIndex > 0) {
            m_cameraDataLog = m_cameraDataLog.mid(removeIndex);
            m_logLineCount--;
        }
    }
    
    emit cameraDataLogChanged();
}

void CameraTestViewModel::setStatusMessage(const QString& message)
{
    m_statusMessage = message;
    emit statusMessageChanged();
}

void CameraTestViewModel::setErrorMessage(const QString& message)
{
    m_errorMessage = message;
    emit errorMessageChanged();
    addLog(QString("错误: %1").arg(message));
}

QString CameraTestViewModel::cameraConnectionStateToString(CameraConnectionState state) const
{
    switch (state) {
        case CameraConnectionState::Offline: return "Offline";
        case CameraConnectionState::Probing: return "Probing";
        case CameraConnectionState::Online:  return "Online";
        default:                             return "Unknown";
    }
}

QString CameraTestViewModel::videoStateToString(VideoState state) const
{
    switch (state) {
        case VideoState::Stopped:   return "Stopped";
        case VideoState::Playing:   return "Playing";
        case VideoState::Recording: return "Recording";
        default:                    return "Unknown";
    }
}

QString CameraTestViewModel::videoStreamStateToString(VideoStreamState state) const
{
    switch (state) {
        case VideoStreamState::Idle:      return "Idle";
        case VideoStreamState::Starting:  return "Starting";
        case VideoStreamState::Streaming: return "Streaming";
        case VideoStreamState::Paused:    return "Paused";
        case VideoStreamState::Stopping:  return "Stopping";
        case VideoStreamState::Error:     return "Error";
        default:                          return "Unknown";
    }
}

QString CameraTestViewModel::recordingStateToString(RecordingState state) const
{
    switch (state) {
        case RecordingState::Idle:      return "Idle";
        case RecordingState::Recording: return "Recording";
        case RecordingState::Paused:    return "Paused";
        case RecordingState::Stopping:  return "Stopping";
        default:                        return "Unknown";
    }
}

} // namespace RCS

