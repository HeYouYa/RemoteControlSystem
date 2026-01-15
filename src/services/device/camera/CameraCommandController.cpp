#include "CameraCommandController.h"
#include "../../communication/CommunicationService.h"
#include "../../../domain/devices/camera/codecs/CameraCodec.h"
#include "../../../application/log/LogManager.h"
#include <QDebug>
#include <QLoggingCategory>
#include <QDateTime>

Q_LOGGING_CATEGORY(cameraCommand, "RCS.CameraCommandController")

namespace RCS {

CameraCommandController::CameraCommandController(CommunicationService* commService,
                                                 const QString& connectionId,
                                                 QObject* parent)
    : QObject(parent)
    , m_commService(commService)
    , m_connectionId(connectionId)
    , m_sequenceNumber(0)
{
    qCInfo(cameraCommand) << "[CameraCommandController] 初始化，连接ID:" << connectionId;
}

CameraCommandController::~CameraCommandController()
{
    qCInfo(cameraCommand) << "[CameraCommandController] 析构";
}

// ==================== 核心发送方法 ====================

bool CameraCommandController::sendCommand(quint8 cmdId, const QByteArray& payload)
{
    if (!m_commService) {
        qCCritical(cameraCommand) << "[CameraCommandController] CommunicationService未设置";
        emit commandFailed(cmdId, "CommunicationService未设置");
        return false;
    }
    
    if (m_connectionId.isEmpty()) {
        qCCritical(cameraCommand) << "[CameraCommandController] 连接ID为空";
        emit commandFailed(cmdId, "连接ID为空");
        return false;
    }
    
    // 使用 CameraCodec 构建命令
    QByteArray command = CameraCodec::buildCommand(cmdId, payload, m_sequenceNumber++);
    
    // 构造 CommunicationMessage
    CommunicationMessage message;
    message.messageId = QString("cmd_%1_%2").arg(cmdId).arg(QDateTime::currentMSecsSinceEpoch());
    message.type = MessageType::Command;
    message.priority = MessagePriority::Normal;
    message.payload = command;
    message.timestamp = QDateTime::currentDateTime();
    
    // 发送
    bool success = m_commService->sendMessage(m_connectionId, message);
    
    if (success) {
        emit commandSent(cmdId);
    } else {
        emit commandFailed(cmdId, "UDP发送失败");
    }
    
    return success;
}

// ==================== 设备参数设置 ====================

bool CameraCommandController::setMotionMode(int mode)
{
    if (mode < 0 || mode > 2) {
        qCWarning(cameraCommand) << "[CameraCommandController] 无效的运动模式:" << mode;
        return false;
    }
    
    qCInfo(cameraCommand) << "[CameraCommandController] 设置运动模式:" << mode;
    
    QByteArray payload = CameraCodec::buildSystemParamsPayload(mode);
    bool success = sendCommand(CameraCodec::CMD_SET_SYSTEM_PARAMS, payload);
    
    if (success && m_logManager) {
        QString modeStr;
        switch (mode) {
            case 0: modeStr = "锁定"; break;
            case 1: modeStr = "跟随"; break;
            case 2: modeStr = "FPV"; break;
        }
        m_logManager->logDevice(m_connectionId, "camera", "motion_mode_set",
                               LogLevel::Info, QString("运动模式已设置为: %1").arg(modeStr));
    }
    
    return success;
}

bool CameraCommandController::setEncodingParams(const QString& codec, 
                                                 const QString& resolution, 
                                                 int frameRate)
{
    // 验证参数
    QString codecLower = codec.toLower();
    if (codecLower != "h264" && codecLower != "h265" && codecLower != "hevc") {
        qCWarning(cameraCommand) << "[CameraCommandController] 无效的编码类型:" << codec;
        return false;
    }
    
    if (resolution != "1920x1080" && resolution != "1280x720" && 
        resolution != "1080p" && resolution != "720p") {
        qCWarning(cameraCommand) << "[CameraCommandController] 无效的分辨率:" << resolution;
        return false;
    }
    
    int clampedFrameRate = qBound(1, frameRate, 30);
    
    qCInfo(cameraCommand) << "[CameraCommandController] 设置编码参数:"
                          << "codec=" << codec
                          << "resolution=" << resolution
                          << "frameRate=" << clampedFrameRate;
    
    QByteArray payload = CameraCodec::buildEncodingParamsPayload(codec, resolution, clampedFrameRate);
    bool success = sendCommand(CameraCodec::CMD_SET_ENCODING_PARAMS, payload);
    
    if (success && m_logManager) {
        m_logManager->logDevice(m_connectionId, "camera", "encoding_params_set",
                               LogLevel::Info,
                               QString("编码参数已设置: %1/%2/%3fps")
                                   .arg(codec, resolution).arg(clampedFrameRate));
    }
    
    return success;
}

bool CameraCommandController::setVideoOutputMode(int mode)
{
    if (mode < 0 || mode > 2) {
        qCWarning(cameraCommand) << "[CameraCommandController] 无效的视频输出模式:" << mode;
        return false;
    }
    
    QString modeStr;
    switch (mode) {
        case 0: modeStr = "HDMI输出"; break;
        case 1: modeStr = "CVBS输出"; break;
        case 2: modeStr = "关闭HDMI/CVBS(仅网口输出)"; break;
    }
    
    qCInfo(cameraCommand) << "[CameraCommandController] 设置视频输出模式:" << mode 
                          << "(" << modeStr << ")";
    
    QByteArray payload = CameraCodec::buildVideoOutputModePayload(mode);
    bool success = sendCommand(CameraCodec::CMD_SET_SYSTEM_PARAMS, payload);
    
    if (success && m_logManager) {
        m_logManager->logDevice(m_connectionId, "camera", "video_output_mode_set",
                               LogLevel::Info,
                               QString("视频输出模式已设置为: %1（需要重启相机生效）").arg(modeStr));
    }
    
    return success;
}

// ==================== 设备控制 ====================

bool CameraCommandController::rebootCamera()
{
    qCInfo(cameraCommand) << "[CameraCommandController] 重启相机";
    
    QByteArray payload = CameraCodec::buildRebootPayload(true, false);
    bool success = sendCommand(CameraCodec::CMD_SET_REBOOT, payload);
    
    if (success && m_logManager) {
        m_logManager->logDevice(m_connectionId, "camera", "camera_reboot",
                               LogLevel::Info, "相机重启命令已发送");
    }
    
    return success;
}

bool CameraCommandController::rebootGimbal()
{
    qCInfo(cameraCommand) << "[CameraCommandController] 重启云台";
    
    QByteArray payload = CameraCodec::buildRebootPayload(false, true);
    bool success = sendCommand(CameraCodec::CMD_SET_REBOOT, payload);
    
    if (success && m_logManager) {
        m_logManager->logDevice(m_connectionId, "camera", "gimbal_reboot",
                               LogLevel::Info, "云台重启命令已发送");
    }
    
    return success;
}

bool CameraCommandController::rebootAll()
{
    qCInfo(cameraCommand) << "[CameraCommandController] 重启相机和云台";
    
    QByteArray payload = CameraCodec::buildRebootPayload(true, true);
    bool success = sendCommand(CameraCodec::CMD_SET_REBOOT, payload);
    
    if (success && m_logManager) {
        m_logManager->logDevice(m_connectionId, "camera", "all_reboot",
                               LogLevel::Info, "相机和云台重启命令已发送");
    }
    
    return success;
}

// ==================== 设备信息请求 ====================

bool CameraCommandController::requestFirmwareVersion()
{
    return sendCommand(CameraCodec::CMD_GET_FIRMWARE_VERSION);
}

bool CameraCommandController::requestHardwareId()
{
    return sendCommand(CameraCodec::CMD_GET_HARDWARE_ID);
}

bool CameraCommandController::requestSystemInfo()
{
    return sendCommand(CameraCodec::CMD_GET_SYSTEM_INFO);
}

bool CameraCommandController::requestMaxZoom()
{
    return sendCommand(CameraCodec::CMD_GET_ZOOM_MAX);
}

bool CameraCommandController::requestCurrentZoom()
{
    return sendCommand(CameraCodec::CMD_GET_ZOOM);
}

bool CameraCommandController::requestGimbalAttitude()
{
    return sendCommand(CameraCodec::CMD_GET_GIMBAL_ATTITUDE);
}

bool CameraCommandController::setAttitudeStreamFreq(int freq)
{
    if (freq < 0 || freq > 7) {
        qCWarning(cameraCommand) << "[CameraCommandController] 无效的姿态流频率:" << freq;
        return false;
    }
    
    QString freqStr;
    switch (freq) {
        case 0: freqStr = "关闭"; break;
        case 1: freqStr = "2Hz"; break;
        case 2: freqStr = "4Hz"; break;
        case 3: freqStr = "5Hz"; break;
        case 4: freqStr = "10Hz"; break;
        case 5: freqStr = "20Hz"; break;
        case 6: freqStr = "50Hz"; break;
        case 7: freqStr = "100Hz"; break;
    }
    
    qCInfo(cameraCommand) << "[CameraCommandController] 设置姿态数据流频率:" << freqStr;
    
    QByteArray payload = CameraCodec::buildAttitudeStreamPayload(
        static_cast<CameraCodec::DataStreamFreq>(freq));
    bool success = sendCommand(CameraCodec::CMD_SET_DATA_STREAM, payload);
    
    if (success && m_logManager) {
        m_logManager->logDevice(m_connectionId, "camera", "attitude_stream_set",
                               LogLevel::Info,
                               QString("姿态数据流频率已设置为: %1").arg(freqStr));
    }
    
    return success;
}

bool CameraCommandController::enableAttitudeStream()
{
    // 默认使用20Hz，平衡实时性和带宽
    return setAttitudeStreamFreq(5);  // 5 = 20Hz
}

bool CameraCommandController::disableAttitudeStream()
{
    return setAttitudeStreamFreq(0);  // 0 = 关闭
}

void CameraCommandController::requestAllDeviceInfo()
{
    qCInfo(cameraCommand) << "[CameraCommandController] 批量请求设备信息";
    
    requestFirmwareVersion();
    requestHardwareId();
    requestSystemInfo();
    requestMaxZoom();
    requestCurrentZoom();
    requestGimbalAttitude();
}

} // namespace RCS
