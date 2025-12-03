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
    
    QVariantMap stateMap;
    stateMap[QStringLiteral("deviceId")] = deviceIndex;
    stateMap[QStringLiteral("cameraId")] = static_cast<int>(cameraId);
    stateMap[QStringLiteral("isConnected")] = isConnected;
    stateMap[QStringLiteral("name")] = QString("相机%1").arg(cameraId);
    stateMap[QStringLiteral("connectionState")] = connectionStateToString(info.connectionState);
    stateMap[QStringLiteral("videoState")] = videoStateToString(info.videoState);
    stateMap[QStringLiteral("isStreaming")] = (info.videoState == VideoState::Playing || 
                                                info.videoState == VideoState::Recording);
    stateMap[QStringLiteral("isRecording")] = (info.videoState == VideoState::Recording);
    stateMap[QStringLiteral("currentFps")] = static_cast<int>(info.currentFps);
    stateMap[QStringLiteral("pan")] = static_cast<double>(info.currentPan);
    stateMap[QStringLiteral("tilt")] = static_cast<double>(info.currentTilt);
    stateMap[QStringLiteral("zoom")] = static_cast<double>(info.currentZoom);
    stateMap[QStringLiteral("errorCode")] = 0;
    stateMap[QStringLiteral("errorMessage")] = QString();
    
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
