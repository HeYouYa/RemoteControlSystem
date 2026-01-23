/**
 * @file CameraService.h
 * @brief 相机服务 - 统一管理所有相机设备
 * 
 * 本服务作为相机功能的统一入口，通过委托模式将具体功能分发给专门的控制器：
 * - GimbalController: 云台控制（速度/角度控制、姿态查询）
 * - VideoStreamController: 视频流管理（RTSP拉流、解码、录制）
 * - CameraCommandController: 设备命令（重启、编码参数、输出模式）
 * - CameraTrackingController: AI跟踪管理（目标跟踪、居中）
 * - CameraConnectionController: 连接状态管理（心跳、超时检测）
 * 
 * @author RCS Team
 * @date 2025
 */

#ifndef RCS_CAMERA_SERVICE_H
#define RCS_CAMERA_SERVICE_H

#include "../../common/base/BaseService.h"
#include "../../common/types/CoreTypes.h"
#include "../../common/types/AITrackingTypes.h"
#include <QMutex>
#include <QImage>
#include <memory>
#include <map>

namespace RCS {

// ============================================================================
// 前向声明
// ============================================================================

class CommunicationService;
class AITrackingService;
class GimbalController;
class VideoStreamController;
class CameraCommandController;
class CameraTrackingController;
class CameraConnectionController;

// ============================================================================
// CameraService 类定义
// ============================================================================

/**
 * @brief 相机服务类
 * 
 * 负责管理所有相机设备的生命周期和功能协调。
 * 通过委托模式将具体功能分发给专门的控制器处理。
 */
class CameraService : public BaseService
{
    Q_OBJECT
    
public:
    // ========================================================================
    // 构造与析构
    // ========================================================================
    
    explicit CameraService(QObject* parent = nullptr);
    ~CameraService();
    
    // ========================================================================
    // 依赖注入
    // ========================================================================
    
    void setCommunicationService(CommunicationService* service);
    void setAITrackingService(AITrackingService* service);
    
    // ========================================================================
    // 相机注册管理
    // ========================================================================
    
    bool registerCamera(quint8 cameraId, const CameraParams& params);
    void unregisterCamera(quint8 cameraId);
    CameraInfo getCameraState(quint8 cameraId) const;
    CameraParams getCameraParams(quint8 cameraId) const;
    QList<quint8> getAllCameraIds() const;
    void reloadCameraConfigs();
    
    // ========================================================================
    // 视频流控制
    // ========================================================================
    
    bool startVideoStream(quint8 cameraId);
    bool stopVideoStream(quint8 cameraId);
    bool pauseVideoStream(quint8 cameraId);
    bool resumeVideoStream(quint8 cameraId);
    
    // ========================================================================
    // 云台控制 (PTZ)
    // ========================================================================
    
    bool setControlMode(quint8 cameraId, CameraControlMode mode);
    bool controlGimbal(quint8 cameraId, const GimbalControl& control);
    bool stopGimbal(quint8 cameraId);
    bool resetGimbalPosition(quint8 cameraId);
    bool setGimbalAttitude(quint8 cameraId, float pitch, float yaw);
    void requestGimbalAttitude(quint8 cameraId);
    
    /**
     * @brief 设置姿态数据流推送频率 (0x25)
     * @param cameraId 相机ID
     * @param freq 频率 (0=关闭, 1=2Hz, 2=4Hz, 3=5Hz, 4=10Hz, 5=20Hz, 6=50Hz, 7=100Hz)
     * @return 发送成功返回true
     * 
     * 说明：设置后云台会按指定频率主动推送姿态数据，无需轮询0x0D
     */
    bool setAttitudeStreamFreq(quint8 cameraId, int freq);
    
    /**
     * @brief 启用姿态数据流 (便捷方法，默认20Hz)
     */
    bool enableAttitudeStream(quint8 cameraId);
    
    /**
     * @brief 禁用姿态数据流
     */
    bool disableAttitudeStream(quint8 cameraId);
    
    // ========================================================================
    // 变焦控制
    // ========================================================================
    
    bool setManualZoom(quint8 cameraId, int direction);
    void requestCurrentZoom(quint8 cameraId);
    
    // ========================================================================
    // 目标跟踪
    // ========================================================================
    
    struct CenterTargetResult {
        bool success;
        QRectF adjustedBbox;
        float actualDeltaPitch;
        float actualDeltaYaw;
        QString errorMessage;
    };
    
    CenterTargetResult centerTarget(quint8 cameraId, const QRectF& bbox, bool waitForCompletion = true);
    bool startTracking(quint8 cameraId, const QRectF& bbox);
    bool startTrackingWithFrame(quint8 cameraId, const QRectF& bbox, const QImage& initFrame);
    bool stopTracking(quint8 cameraId);
    
    // ========================================================================
    // 视频录制
    // ========================================================================
    
    bool startRecording(quint8 cameraId, const QString& outputPath = QString());
    bool stopRecording(quint8 cameraId);
    bool pauseRecording(quint8 cameraId);
    bool resumeRecording(quint8 cameraId);
    
    // ========================================================================
    // 设备管理
    // ========================================================================
    
    void requestDeviceInfo(quint8 cameraId);
    bool rebootCamera(quint8 cameraId);
    bool rebootGimbal(quint8 cameraId);
    
signals:
    // ========================================================================
    // 信号
    // ========================================================================
    
    void cameraStateChanged(quint8 cameraId, const CameraInfo& state);
    void videoFrameReady(quint8 cameraId, const QImage& frame);
    void trackingUpdated(quint8 cameraId, const TrackingTarget& target);
    void trackingLost(quint8 cameraId);
    void recordingStateChanged(quint8 cameraId, RecordingState state, const QString& filePath);
    void cameraError(quint8 cameraId, const QString& errorMessage);
    void gimbalAttitudeUpdated(quint8 cameraId, float pitch, float yaw, float roll);
    
    /**
     * @brief 云台姿态更新（含角速度）
     * @param cameraId 相机ID
     * @param pitch 俯仰角度（度）
     * @param yaw 偏航角度（度）
     * @param roll 横滚角度（度）
     * @param pitchVel 俯仰角速度（°/s）
     * @param yawVel 偏航角速度（°/s）
     * @param rollVel 横滚角速度（°/s）
     */
    void gimbalAttitudeWithVelocityUpdated(quint8 cameraId, 
                                            float pitch, float yaw, float roll,
                                            float pitchVel, float yawVel, float rollVel);

protected:
    // ========================================================================
    // BaseService 生命周期
    // ========================================================================
    
    bool doInitialize() override;
    bool doStart() override;
    void doStop() override;
    void doShutdown() override;

private slots:
    void onUdpDataReceived(const QString& connectionId, const QByteArray& data);

private:
    // ========================================================================
    // 相机上下文
    // ========================================================================
    
    struct CameraContext {
        CameraParams params;
        CameraInfo state;              // 统一的状态存储（包含 connectionState, videoState 等）
        QString udpConnectionId;
        TrackingTarget currentTarget;
        
        std::unique_ptr<GimbalController> gimbalController;
        std::unique_ptr<VideoStreamController> videoController;
        std::unique_ptr<CameraCommandController> commandController;
        std::unique_ptr<CameraTrackingController> trackingController;
        std::unique_ptr<CameraConnectionController> connectionController;
        
        // 注意：connectionState 和 videoState 统一存储在 state 中
        // 不再使用独立的冗余字段
        
        CameraContext();
        ~CameraContext();
        CameraContext(CameraContext&&);
        CameraContext& operator=(CameraContext&&);
        CameraContext(const CameraContext&) = delete;
        CameraContext& operator=(const CameraContext&) = delete;
    };
    
    // ========================================================================
    // 控制器初始化
    // ========================================================================
    
    void initializeGimbalController(quint8 cameraId, CameraContext& ctx, const CameraParams& params);
    void initializeVideoController(quint8 cameraId, CameraContext& ctx, const CameraParams& params);
    void initializeCommandController(quint8 cameraId, CameraContext& ctx);
    void initializeTrackingController(quint8 cameraId, CameraContext& ctx);
    void initializeConnectionController(quint8 cameraId, CameraContext& ctx, const CameraParams& params);
    
    // ========================================================================
    // 内部辅助方法
    // ========================================================================
    
    // 前置检查：检查相机是否在线且视频流运行中
    enum class CheckResult { Ok, CameraNotFound, NotConnected, StreamNotRunning };
    CheckResult checkStreamingReady(quint8 cameraId, CameraContext*& outCtx);
    
    bool stopVideoStreamInternal(quint8 cameraId);
    void processUdpResponse(quint8 cameraId, quint8 cmdId, const QByteArray& payload);
    QString generateRecordingFilename(quint8 cameraId);
    void registerAITrackerForCamera(quint8 cameraId, const AITrackingConfig& config);
    
    /**
     * @brief 重连视频流
     * 在视频帧超时后自动调用，停止当前流并尝试重新连接
     */
    void reconnectVideoStream(quint8 cameraId);
    
    // ========================================================================
    // 设备参数设置（私有）
    // ========================================================================
    
    bool setGimbalMotionMode(quint8 cameraId, int mode);
    bool setEncodingParams(quint8 cameraId, const QString& codec, 
                           const QString& resolution, int frameRate);
    bool setVideoOutputMode(quint8 cameraId, int outputMode);
    
    // ========================================================================
    // 成员变量
    // ========================================================================
    
    std::map<quint8, CameraContext> m_cameras;
    mutable QMutex m_mutex;
    quint16 m_sequenceNumber = 0;
    QString m_cameraDataCallbackId;
    
    CommunicationService* m_communicationService = nullptr;
    AITrackingService* m_aiTrackingService = nullptr;
};

} // namespace RCS

#endif // RCS_CAMERA_SERVICE_H
