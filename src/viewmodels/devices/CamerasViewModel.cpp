#include "CamerasViewModel.h"
#include "../../services/device/CameraService.h"
#include <QQmlApplicationEngine>
#include <QDebug>

namespace RCS {

// ==================== CameraImageProvider 实现 ====================

CameraImageProvider::CameraImageProvider()
    : QQuickImageProvider(QQuickImageProvider::Image)
{
}

QImage CameraImageProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    Q_UNUSED(id)
    
    QMutexLocker locker(&m_mutex);
    
    QImage result = m_currentFrame;
    
    if (result.isNull()) {
        // 返回一个默认的黑色图像
        result = QImage(640, 480, QImage::Format_RGB32);
        result.fill(Qt::black);
    }
    
    if (size) {
        *size = result.size();
    }
    
    if (requestedSize.isValid() && requestedSize != result.size()) {
        result = result.scaled(requestedSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    
    return result;
}

void CameraImageProvider::updateFrame(const QImage& frame)
{
    QMutexLocker locker(&m_mutex);
    m_currentFrame = frame;
}

QImage CameraImageProvider::currentFrame() const
{
    QMutexLocker locker(&m_mutex);
    return m_currentFrame;
}

// ==================== CamerasViewModel 实现 ====================

CamerasViewModel::CamerasViewModel(QObject* parent)
    : BaseMultiDeviceViewModel(CAMERA_COUNT, parent)
    , m_cameraService(nullptr)
    , m_engine(nullptr)
{
    // 基类构造函数已调用 initializeDeviceStates()
    // 使用 createDefaultDeviceState() 初始化 2 个相机状态
}

CamerasViewModel::~CamerasViewModel()
{
    cleanup();
}

// ========== 依赖注入 ==========

void CamerasViewModel::setCameraService(CameraService* service)
{
    if (m_cameraService == service) {
        return;
    }
    
    // 断开旧服务的信号
    if (m_cameraService) {
        disconnect(m_cameraService, nullptr, this, nullptr);
    }
    
    m_cameraService = service;
}

// ========== 重写基类方法 ==========

void CamerasViewModel::initialize(QQmlApplicationEngine* engine)
{
    // 调用基类初始化
    BaseMultiDeviceViewModel::initialize();
    
    m_engine = engine;
    
    if (!m_cameraService) {
        qWarning() << "CamerasViewModel::initialize - CameraService not set";
        return;
    }
    
    // 连接 CameraService 信号
    connect(m_cameraService, &CameraService::cameraStateChanged,
            this, &CamerasViewModel::onCameraStateChanged);
    connect(m_cameraService, &CameraService::videoFrameReady,
            this, &CamerasViewModel::onVideoFrameReceived);
    
    // 连接 AI跟踪信号
    connect(m_cameraService, &CameraService::trackingUpdated,
            this, &CamerasViewModel::onTrackingUpdated);
    connect(m_cameraService, &CameraService::trackingLost,
            this, &CamerasViewModel::onTrackingLost);
    
    // 注册 ImageProvider 到 QML 引擎
    if (m_engine) {
        for (int cameraId = 1; cameraId <= CAMERA_COUNT; ++cameraId) {
            CameraImageProvider* provider = new CameraImageProvider();
            m_imageProviders[cameraId] = provider;
            
            // 注册到 QML 引擎，如 "camera1", "camera2"
            QString providerId = QString("camera%1").arg(cameraId);
            m_engine->addImageProvider(providerId, provider);
            
            qDebug() << "CamerasViewModel: Registered ImageProvider" << providerId;
        }
    }
    
    // 从服务获取当前所有相机状态
    QList<quint8> cameraIds = m_cameraService->getAllCameraIds();
    for (quint8 cameraId : cameraIds) {
        if (isValidCameraId(cameraId)) {
            CameraInfo info = m_cameraService->getCameraState(cameraId);
            onCameraStateChanged(cameraId, info);
            
            // 对于已经在线的相机，主动请求设备信息（包括云台姿态）
            // 确保进入界面时能显示正确的偏航角、俯仰角等参数
            if (info.connectionState == CameraConnectionState::Online) {
                qDebug() << "CamerasViewModel: Camera" << cameraId << "is online, requesting device info";
                m_cameraService->requestDeviceInfo(cameraId);
            }
        }
    }
    
    qDebug() << "CamerasViewModel initialized with" << CAMERA_COUNT << "cameras";
}

void CamerasViewModel::cleanup()
{
    // 断开服务信号
    if (m_cameraService) {
        disconnect(m_cameraService, nullptr, this, nullptr);
    }
    
    // ImageProvider 由 QML 引擎管理，不需要手动删除
    m_imageProviders.clear();
    
    // 调用基类清理
    BaseMultiDeviceViewModel::cleanup();
}

void CamerasViewModel::refreshDevices()
{
    if (!m_cameraService) {
        setStatusMessage(QStringLiteral("相机服务未设置"));
        return;
    }
    
    // 从服务获取当前所有相机状态
    QList<quint8> cameraIds = m_cameraService->getAllCameraIds();
    for (quint8 cameraId : cameraIds) {
        if (isValidCameraId(cameraId)) {
            CameraInfo info = m_cameraService->getCameraState(cameraId);
            onCameraStateChanged(cameraId, info);
        }
    }
    
    setStatusMessage(QStringLiteral("相机状态已刷新"));
}

// ========== 兼容旧 API ==========

QVariantMap CamerasViewModel::getCameraState(int cameraId) const
{
    if (!isValidCameraId(cameraId)) {
        qWarning() << "CamerasViewModel::getCameraState - Invalid cameraId:" << cameraId;
        return QVariantMap();
    }
    
    // cameraId 1-2 对应 deviceId 0-1
    int deviceIndex = cameraIdToDeviceIndex(cameraId);
    return getDeviceState(deviceIndex);
}

// ========== 视频流控制 ==========

void CamerasViewModel::startVideoStream(int cameraId)
{
    if (!isValidCameraId(cameraId)) {
        qWarning() << "CamerasViewModel::startVideoStream - Invalid cameraId:" << cameraId;
        return;
    }
    
    if (!m_cameraService) {
        qWarning() << "CamerasViewModel::startVideoStream - CameraService not set";
        return;
    }
    
    m_cameraService->startVideoStream(static_cast<quint8>(cameraId));
}

void CamerasViewModel::stopVideoStream(int cameraId)
{
    if (!isValidCameraId(cameraId)) {
        qWarning() << "CamerasViewModel::stopVideoStream - Invalid cameraId:" << cameraId;
        return;
    }
    
    if (!m_cameraService) {
        qWarning() << "CamerasViewModel::stopVideoStream - CameraService not set";
        return;
    }
    
    m_cameraService->stopVideoStream(static_cast<quint8>(cameraId));
}

void CamerasViewModel::pauseVideoStream(int cameraId)
{
    if (!isValidCameraId(cameraId)) {
        qWarning() << "CamerasViewModel::pauseVideoStream - Invalid cameraId:" << cameraId;
        return;
    }
    
    if (!m_cameraService) {
        qWarning() << "CamerasViewModel::pauseVideoStream - CameraService not set";
        return;
    }
    
    m_cameraService->pauseVideoStream(static_cast<quint8>(cameraId));
}

void CamerasViewModel::resumeVideoStream(int cameraId)
{
    if (!isValidCameraId(cameraId)) {
        qWarning() << "CamerasViewModel::resumeVideoStream - Invalid cameraId:" << cameraId;
        return;
    }
    
    if (!m_cameraService) {
        qWarning() << "CamerasViewModel::resumeVideoStream - CameraService not set";
        return;
    }
    
    m_cameraService->resumeVideoStream(static_cast<quint8>(cameraId));
}


// ========== PTZ 云台控制 ==========

void CamerasViewModel::controlPTZ(int cameraId, int pan, int tilt, int zoom)
{
    if (!isValidCameraId(cameraId)) {
        qWarning() << "CamerasViewModel::controlPTZ - Invalid cameraId:" << cameraId;
        return;
    }
    
    if (!m_cameraService) {
        qWarning() << "CamerasViewModel::controlPTZ - CameraService not set";
        return;
    }
    
    GimbalControl control;
    control.cameraId = static_cast<quint8>(cameraId);
    control.panSpeed = static_cast<float>(pan);
    control.tiltSpeed = static_cast<float>(tilt);
    control.zoomSpeed = static_cast<float>(zoom);
    control.stop = false;
    
    m_cameraService->controlGimbal(static_cast<quint8>(cameraId), control);
}

void CamerasViewModel::stopPTZ(int cameraId)
{
    if (!isValidCameraId(cameraId)) {
        qWarning() << "CamerasViewModel::stopPTZ - Invalid cameraId:" << cameraId;
        return;
    }
    
    if (!m_cameraService) {
        qWarning() << "CamerasViewModel::stopPTZ - CameraService not set";
        return;
    }
    
    m_cameraService->stopGimbal(static_cast<quint8>(cameraId));
}

void CamerasViewModel::resetPTZ(int cameraId)
{
    if (!isValidCameraId(cameraId)) {
        qWarning() << "CamerasViewModel::resetPTZ - Invalid cameraId:" << cameraId;
        return;
    }
    
    if (!m_cameraService) {
        qWarning() << "CamerasViewModel::resetPTZ - CameraService not set";
        return;
    }
    
    m_cameraService->resetGimbalPosition(static_cast<quint8>(cameraId));
}

// ========== 录制控制 ==========

void CamerasViewModel::startRecording(int cameraId)
{
    if (!isValidCameraId(cameraId)) {
        qWarning() << "CamerasViewModel::startRecording - Invalid cameraId:" << cameraId;
        return;
    }
    
    if (!m_cameraService) {
        qWarning() << "CamerasViewModel::startRecording - CameraService not set";
        return;
    }
    
    m_cameraService->startRecording(static_cast<quint8>(cameraId));
}

void CamerasViewModel::stopRecording(int cameraId)
{
    if (!isValidCameraId(cameraId)) {
        qWarning() << "CamerasViewModel::stopRecording - Invalid cameraId:" << cameraId;
        return;
    }
    
    if (!m_cameraService) {
        qWarning() << "CamerasViewModel::stopRecording - CameraService not set";
        return;
    }
    
    m_cameraService->stopRecording(static_cast<quint8>(cameraId));
}

// ========== 变焦控制 ==========

void CamerasViewModel::zoomIn(int cameraId)
{
    if (!isValidCameraId(cameraId)) {
        qWarning() << "CamerasViewModel::zoomIn - Invalid cameraId:" << cameraId;
        return;
    }
    
    if (!m_cameraService) {
        qWarning() << "CamerasViewModel::zoomIn - CameraService not set";
        return;
    }
    
    m_cameraService->setManualZoom(static_cast<quint8>(cameraId), 1);
}

void CamerasViewModel::zoomOut(int cameraId)
{
    if (!isValidCameraId(cameraId)) {
        qWarning() << "CamerasViewModel::zoomOut - Invalid cameraId:" << cameraId;
        return;
    }
    
    if (!m_cameraService) {
        qWarning() << "CamerasViewModel::zoomOut - CameraService not set";
        return;
    }
    
    m_cameraService->setManualZoom(static_cast<quint8>(cameraId), -1);
}

void CamerasViewModel::zoomStop(int cameraId)
{
    if (!isValidCameraId(cameraId)) {
        qWarning() << "CamerasViewModel::zoomStop - Invalid cameraId:" << cameraId;
        return;
    }
    
    if (!m_cameraService) {
        qWarning() << "CamerasViewModel::zoomStop - CameraService not set";
        return;
    }
    
    m_cameraService->setManualZoom(static_cast<quint8>(cameraId), 0);
}

// ========== 设备控制 ==========

void CamerasViewModel::rebootCamera(int cameraId)
{
    if (!isValidCameraId(cameraId)) {
        qWarning() << "CamerasViewModel::rebootCamera - Invalid cameraId:" << cameraId;
        return;
    }
    
    if (!m_cameraService) {
        qWarning() << "CamerasViewModel::rebootCamera - CameraService not set";
        return;
    }
    
    m_cameraService->rebootCamera(static_cast<quint8>(cameraId));
}

void CamerasViewModel::rebootGimbal(int cameraId)
{
    if (!isValidCameraId(cameraId)) {
        qWarning() << "CamerasViewModel::rebootGimbal - Invalid cameraId:" << cameraId;
        return;
    }
    
    if (!m_cameraService) {
        qWarning() << "CamerasViewModel::rebootGimbal - CameraService not set";
        return;
    }
    
    m_cameraService->rebootGimbal(static_cast<quint8>(cameraId));
}

void CamerasViewModel::refreshDeviceInfo(int cameraId)
{
    if (!isValidCameraId(cameraId)) {
        qWarning() << "CamerasViewModel::refreshDeviceInfo - Invalid cameraId:" << cameraId;
        return;
    }
    
    if (!m_cameraService) {
        qWarning() << "CamerasViewModel::refreshDeviceInfo - CameraService not set";
        return;
    }
    
    m_cameraService->requestDeviceInfo(static_cast<quint8>(cameraId));
}

// ========== AI跟踪控制 ==========

bool CamerasViewModel::startTracking(int cameraId, qreal x, qreal y, qreal width, qreal height)
{
    // 验证相机ID (Requirements: 4.2)
    if (!isValidCameraId(cameraId)) {
        qWarning() << "CamerasViewModel::startTracking - Invalid cameraId:" << cameraId;
        return false;
    }
    
    // 检查相机连接状态 - 未连接时不允许启动跟踪
    QVariantMap state = getCameraState(cameraId);
    if (!state.value(QStringLiteral("isConnected"), false).toBool()) {
        qWarning() << "CamerasViewModel::startTracking - Camera" << cameraId << "is not connected";
        return false;
    }
    
    // 验证bbox有效性 - 宽高必须 >= 10像素 (Requirements: 1.6)
    if (width < 10.0 || height < 10.0) {
        qWarning() << "CamerasViewModel::startTracking - Invalid bbox: width=" << width << "height=" << height;
        return false;
    }
    
    if (!m_cameraService) {
        qWarning() << "CamerasViewModel::startTracking - CameraService not set";
        return false;
    }
    
    // 退出框选模式
    if (m_selectionModeCameraId == cameraId) {
        m_selectionModeCameraId = -1;
        emit selectionModeChanged();
    }
    
    // 【关键修复】获取当前帧用于跟踪器初始化
    // 这样可以确保跟踪器使用用户框选时的画面，避免目标漂移
    QImage initFrame;
    if (m_imageProviders.contains(cameraId)) {
        initFrame = m_imageProviders[cameraId]->currentFrame();
        qDebug() << "CamerasViewModel::startTracking - Got init frame, size:" << initFrame.size();
    }
    
    // 调用CameraService启动跟踪
    QRectF bbox(x, y, width, height);
    bool result;
    
    if (!initFrame.isNull()) {
        // 使用带帧的启动方法（推荐）
        result = m_cameraService->startTrackingWithFrame(static_cast<quint8>(cameraId), bbox, initFrame);
    } else {
        // 回退到普通方法
        result = m_cameraService->startTracking(static_cast<quint8>(cameraId), bbox);
    }
    
    if (result) {
        // 更新跟踪状态为tracking
        m_trackingStates[cameraId] = QStringLiteral("tracking");
        emit trackingStateChanged(cameraId, QStringLiteral("tracking"));
        
        // 如果是当前活动相机，发出属性变化信号
        if (cameraId == m_activeCameraId) {
            emit trackingStatusChanged();
        }
        
        qDebug() << "CamerasViewModel::startTracking - Started tracking for camera" << cameraId
                 << "with init frame:" << !initFrame.isNull();
    }
    
    return result;
}

bool CamerasViewModel::stopTracking(int cameraId)
{
    // 验证相机ID (Requirements: 4.3)
    if (!isValidCameraId(cameraId)) {
        qWarning() << "CamerasViewModel::stopTracking - Invalid cameraId:" << cameraId;
        return false;
    }
    
    if (!m_cameraService) {
        qWarning() << "CamerasViewModel::stopTracking - CameraService not set";
        return false;
    }
    
    // 调用CameraService停止跟踪 (Requirements: 4.3)
    bool result = m_cameraService->stopTracking(static_cast<quint8>(cameraId));
    
    if (result) {
        // 更新跟踪状态为idle
        m_trackingStates[cameraId] = QStringLiteral("idle");
        m_trackingBoxes.remove(cameraId);
        emit trackingStateChanged(cameraId, QStringLiteral("idle"));
        
        // 如果是当前活动相机，发出属性变化信号 (Requirements: 7.1, 7.2, 7.3)
        if (cameraId == m_activeCameraId) {
            emit trackingStatusChanged();
            emit trackingBoxChanged();
        }
        
        qDebug() << "CamerasViewModel::stopTracking - Stopped tracking for camera" << cameraId;
    }
    
    return result;
}

void CamerasViewModel::enterSelectionMode(int cameraId)
{
    if (!isValidCameraId(cameraId)) {
        qWarning() << "CamerasViewModel::enterSelectionMode - Invalid cameraId:" << cameraId;
        return;
    }
    
    // 如果已经在其他相机的框选模式，先退出
    if (m_selectionModeCameraId != -1 && m_selectionModeCameraId != cameraId) {
        m_trackingStates[m_selectionModeCameraId] = QStringLiteral("idle");
        emit trackingStateChanged(m_selectionModeCameraId, QStringLiteral("idle"));
    }
    
    m_selectionModeCameraId = cameraId;
    m_trackingStates[cameraId] = QStringLiteral("selecting");
    
    emit selectionModeChanged();
    emit trackingStateChanged(cameraId, QStringLiteral("selecting"));
    
    qDebug() << "CamerasViewModel::enterSelectionMode - Camera" << cameraId << "entered selection mode";
}

void CamerasViewModel::exitSelectionMode(int cameraId)
{
    if (!isValidCameraId(cameraId)) {
        qWarning() << "CamerasViewModel::exitSelectionMode - Invalid cameraId:" << cameraId;
        return;
    }
    
    if (m_selectionModeCameraId == cameraId) {
        m_selectionModeCameraId = -1;
        m_trackingStates[cameraId] = QStringLiteral("idle");
        
        emit selectionModeChanged();
        emit trackingStateChanged(cameraId, QStringLiteral("idle"));
        
        qDebug() << "CamerasViewModel::exitSelectionMode - Camera" << cameraId << "exited selection mode";
    }
}

bool CamerasViewModel::isSelectionMode() const
{
    return m_selectionModeCameraId != -1;
}

QString CamerasViewModel::getTrackingState(int cameraId) const
{
    if (!isValidCameraId(cameraId)) {
        return QStringLiteral("idle");
    }
    
    return m_trackingStates.value(cameraId, QStringLiteral("idle"));
}

QVariantMap CamerasViewModel::getTrackingBox(int cameraId) const
{
    if (!isValidCameraId(cameraId)) {
        return QVariantMap();
    }
    
    return m_trackingBoxes.value(cameraId, QVariantMap());
}

// ========== 当前活动相机跟踪属性访问器 (Requirements: 7.1, 7.2, 7.3, 7.4) ==========

bool CamerasViewModel::isTracking() const
{
    QString state = m_trackingStates.value(m_activeCameraId, QStringLiteral("idle"));
    return state == QStringLiteral("tracking");
}

QString CamerasViewModel::trackingStatus() const
{
    return m_trackingStates.value(m_activeCameraId, QStringLiteral("idle"));
}

QRectF CamerasViewModel::trackingBox() const
{
    QVariantMap box = m_trackingBoxes.value(m_activeCameraId, QVariantMap());
    if (box.isEmpty()) {
        return QRectF();
    }
    
    return QRectF(
        box.value(QStringLiteral("x"), 0.0).toReal(),
        box.value(QStringLiteral("y"), 0.0).toReal(),
        box.value(QStringLiteral("width"), 0.0).toReal(),
        box.value(QStringLiteral("height"), 0.0).toReal()
    );
}

void CamerasViewModel::setActiveCameraId(int cameraId)
{
    if (!isValidCameraId(cameraId) || m_activeCameraId == cameraId) {
        return;
    }
    
    m_activeCameraId = cameraId;
    
    // 发出所有跟踪属性变化信号
    emit trackingStatusChanged();
    emit trackingBoxChanged();
}

// ========== AI跟踪信号处理 ==========

void CamerasViewModel::onTrackingUpdated(quint8 cameraId, const TrackingTarget& target)
{
    if (!isValidCameraId(cameraId)) {
        return;
    }
    
    qDebug() << "[CamerasViewModel] onTrackingUpdated - cameraId:" << cameraId
             << "bbox:" << target.boundingBox
             << "trackStatus:" << target.trackStatus;
    
    // 构建跟踪框数据 (Requirements: 4.4)
    QVariantMap box;
    box[QStringLiteral("x")] = target.boundingBox.x();
    box[QStringLiteral("y")] = target.boundingBox.y();
    box[QStringLiteral("width")] = target.boundingBox.width();
    box[QStringLiteral("height")] = target.boundingBox.height();
    box[QStringLiteral("trackStatus")] = static_cast<int>(target.trackStatus);  // 使用跟踪状态代替置信度
    
    m_trackingBoxes[cameraId] = box;
    
    // 确保状态为tracking
    if (m_trackingStates.value(cameraId) != QStringLiteral("tracking")) {
        m_trackingStates[cameraId] = QStringLiteral("tracking");
        emit trackingStateChanged(cameraId, QStringLiteral("tracking"));
        
        // 如果是当前活动相机，发出属性变化信号 (Requirements: 7.1, 7.2)
        if (cameraId == m_activeCameraId) {
            emit trackingStatusChanged();
        }
    }
    
    // 发出跟踪更新信号 (Requirements: 4.4)
    qDebug() << "[CamerasViewModel] 发出 trackingUpdated 信号 - cameraId:" << cameraId
             << "box:" << box;
    emit trackingUpdated(cameraId, box);
    
    // 如果是当前活动相机，发出属性变化信号 (Requirements: 7.3, 7.4)
    if (cameraId == m_activeCameraId) {
        emit trackingBoxChanged();
    }
}

void CamerasViewModel::onTrackingLost(quint8 cameraId)
{
    if (!isValidCameraId(cameraId)) {
        return;
    }
    
    // 更新状态为lost (Requirements: 4.5)
    m_trackingStates[cameraId] = QStringLiteral("lost");
    m_trackingBoxes.remove(cameraId);
    
    emit trackingStateChanged(cameraId, QStringLiteral("lost"));
    emit trackingLost(cameraId);
    
    // 如果是当前活动相机，发出属性变化信号 (Requirements: 7.2, 7.3)
    if (cameraId == m_activeCameraId) {
        emit trackingStatusChanged();
        emit trackingBoxChanged();
    }
    
    qDebug() << "CamerasViewModel::onTrackingLost - Tracking lost for camera" << cameraId;
}

// ========== Protected 方法 ==========

QVariantMap CamerasViewModel::createDefaultDeviceState(int deviceId) const
{
    // deviceId 0-1 对应 cameraId 1-2
    int cameraId = deviceIndexToCameraId(deviceId);
    
    QVariantMap state;
    state[QStringLiteral("deviceId")] = deviceId;
    state[QStringLiteral("cameraId")] = cameraId;
    state[QStringLiteral("isConnected")] = false;
    state[QStringLiteral("name")] = QString("相机%1").arg(cameraId);
    state[QStringLiteral("connectionState")] = QStringLiteral("Offline");
    state[QStringLiteral("videoState")] = QStringLiteral("Stopped");
    state[QStringLiteral("isStreaming")] = false;
    state[QStringLiteral("isRecording")] = false;
    state[QStringLiteral("currentFps")] = 0;
    state[QStringLiteral("pan")] = 0.0;
    state[QStringLiteral("tilt")] = 0.0;
    state[QStringLiteral("zoom")] = 1.0;
    state[QStringLiteral("errorCode")] = 0;
    state[QStringLiteral("errorMessage")] = QString();
    
    // 设备信息字段默认值 (Requirements: 3.1, 3.2, 3.3, 3.4, 3.5)
    state[QStringLiteral("cameraFirmwareVer")] = QString();
    state[QStringLiteral("gimbalFirmwareVer")] = QString();
    state[QStringLiteral("hardwareId")] = QString();
    state[QStringLiteral("mountingDirection")] = QString();
    state[QStringLiteral("zoomMax")] = 1.0;
    state[QStringLiteral("motionMode")] = 0;
    
    return state;
}

// ========== 状态更新处理 ==========

void CamerasViewModel::onCameraStateChanged(quint8 cameraId, const CameraInfo& info)
{
    if (!isValidCameraId(cameraId)) {
        return;
    }
    
    int deviceIndex = cameraIdToDeviceIndex(cameraId);
    
    // 判断连接状态
    bool isConnected = (info.connectionState == CameraConnectionState::Online);
    bool isStreaming = (info.videoState == VideoState::Playing || 
                        info.videoState == VideoState::Recording);
    
    qDebug() << "[CamerasViewModel] onCameraStateChanged: cameraId=" << cameraId
             << "videoState=" << static_cast<int>(info.videoState)
             << "streamState=" << static_cast<int>(info.streamState)
             << "isStreaming=" << isStreaming;
    
    QVariantMap stateMap;
    stateMap[QStringLiteral("deviceId")] = deviceIndex;
    stateMap[QStringLiteral("cameraId")] = static_cast<int>(cameraId);
    stateMap[QStringLiteral("isConnected")] = isConnected;
    stateMap[QStringLiteral("name")] = QString("相机%1").arg(cameraId);
    stateMap[QStringLiteral("connectionState")] = connectionStateToString(info.connectionState);
    stateMap[QStringLiteral("videoState")] = videoStateToString(info.videoState);
    stateMap[QStringLiteral("isStreaming")] = isStreaming;
    stateMap[QStringLiteral("isRecording")] = (info.videoState == VideoState::Recording);
    stateMap[QStringLiteral("currentFps")] = static_cast<int>(info.currentFps);
    stateMap[QStringLiteral("pan")] = static_cast<double>(info.currentPan);
    stateMap[QStringLiteral("tilt")] = static_cast<double>(info.currentTilt);
    stateMap[QStringLiteral("zoom")] = static_cast<double>(info.currentZoom);
    stateMap[QStringLiteral("errorCode")] = 0;
    stateMap[QStringLiteral("errorMessage")] = QString();
    
    // 设备信息字段 (Requirements: 3.1, 3.2, 3.3, 3.4, 3.5)
    stateMap[QStringLiteral("cameraFirmwareVer")] = info.cameraFirmwareVer;
    stateMap[QStringLiteral("gimbalFirmwareVer")] = info.gimbalFirmwareVer;
    stateMap[QStringLiteral("hardwareId")] = info.hardwareId;
    stateMap[QStringLiteral("mountingDirection")] = info.mountingDirection;
    stateMap[QStringLiteral("zoomMax")] = static_cast<double>(info.zoomMax);
    stateMap[QStringLiteral("motionMode")] = info.motionMode;
    
    // 使用基类方法更新状态
    updateDeviceState(deviceIndex, stateMap);
    
    // 发出兼容信号
    emit cameraStateChanged(cameraId);
    emit cameraStatesChanged();
    
    // 更新连接计数
    int connected = 0;
    for (int i = 0; i < CAMERA_COUNT; ++i) {
        QVariantMap s = m_deviceStates.at(i).toMap();
        if (s.value(QStringLiteral("isConnected"), false).toBool()) {
            ++connected;
        }
    }
    setConnectedCount(connected);
}

void CamerasViewModel::onVideoFrameReceived(quint8 cameraId, const QImage& frame)
{
    if (!isValidCameraId(cameraId)) {
        return;
    }
    
    // 更新 ImageProvider 的帧数据
    if (m_imageProviders.contains(cameraId)) {
        m_imageProviders[cameraId]->updateFrame(frame);
        emit videoFrameUpdated(cameraId);
    }
}

// ========== Private 方法 ==========

bool CamerasViewModel::isValidCameraId(int cameraId) const
{
    return cameraId >= 1 && cameraId <= CAMERA_COUNT;
}

int CamerasViewModel::cameraIdToDeviceIndex(int cameraId) const
{
    // cameraId 1-2 对应 deviceIndex 0-1
    return cameraId - 1;
}

int CamerasViewModel::deviceIndexToCameraId(int deviceIndex) const
{
    // deviceIndex 0-1 对应 cameraId 1-2
    return deviceIndex + 1;
}

QString CamerasViewModel::connectionStateToString(CameraConnectionState state) const
{
    switch (state) {
        case CameraConnectionState::Offline:
            return QStringLiteral("Offline");
        case CameraConnectionState::Probing:
            return QStringLiteral("Probing");
        case CameraConnectionState::Online:
            return QStringLiteral("Online");
        default:
            return QStringLiteral("Unknown");
    }
}

QString CamerasViewModel::videoStateToString(VideoState state) const
{
    switch (state) {
        case VideoState::Stopped:
            return QStringLiteral("Stopped");
        case VideoState::Playing:
            return QStringLiteral("Playing");
        case VideoState::Recording:
            return QStringLiteral("Recording");
        default:
            return QStringLiteral("Unknown");
    }
}

} // namespace RCS
