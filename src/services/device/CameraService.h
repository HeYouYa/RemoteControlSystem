#ifndef RCS_CAMERA_SERVICE_H
#define RCS_CAMERA_SERVICE_H

#include "../../common/base/BaseService.h"
#include "../../common/types/CoreTypes.h"
#include "../../common/types/AITrackingTypes.h"
#include <QMap>
#include <QMutex>
#include <QImage>
#include <QThread>
#include <memory>

namespace RCS {

// 前向声明
class CommunicationService;
class VideoDecoderWorker;
class RecordingContext;
class AITrackingService;

/**
 * @brief 相机服务
 *
 * 负责管理所有相机设备，处理相机控制命令（PTZ、视频流、录制），
 * 管理相机状态，发布相机事件。
 *
 * 功能包括：
 * - 视频流管理（启动/停止/暂停）
 * - PTZ控制（手动/自动跟踪）
 * - 视频录制
 * - 相机状态管理
 */
class CameraService : public BaseService
{
    Q_OBJECT
    
public:
    explicit CameraService(QObject* parent = nullptr);
    ~CameraService();
    
    /**
     * @brief 设置通信服务依赖
     */
    void setCommunicationService(CommunicationService* communicationService);
    
    /**
     * @brief 设置AI跟踪服务依赖
     * @param aiService AI跟踪服务实例
     * Requirements: 4.1
     */
    void setAITrackingService(AITrackingService* aiService);
    
    /**
     * @brief 注册相机
     * @param cameraId 相机ID (1-2)
     * @param params 相机参数
     * @return 成功返回true
     */
    bool registerCamera(quint8 cameraId, const CameraParams& params);
    
    /**
     * @brief 注销相机
     */
    void unregisterCamera(quint8 cameraId);
    
    /**
     * @brief 获取相机状态
     */
    CameraInfo getCameraState(quint8 cameraId) const;
    
    /**
     * @brief 获取相机参数
     */
    CameraParams getCameraParams(quint8 cameraId) const;
    
    /**
     * @brief 获取所有已注册相机ID
     */
    QList<quint8> getAllCameraIds() const;
    
    /**
     * @brief 从配置文件重新加载相机配置
     */
    void reloadCameraConfigs();
    
    /**
     * @brief 请求相机设备信息
     * @param cameraId 相机ID
     * 批量请求所有设备信息（固件版本、硬件ID、系统信息、变倍信息）
     * Requirements: 3.1, 3.2, 3.3, 3.4, 3.5
     */
    void requestDeviceInfo(quint8 cameraId);

protected:
    // 实现 BaseService 的虚函数
    bool doInitialize() override;
    bool doStart() override;
    void doStop() override;
    void doShutdown() override;

public:
    // ==================== 视频流控制 ====================
    
    /**
     * @brief 启动视频流
     * @param cameraId 相机ID
     * @return 成功返回true
     */
    bool startVideoStream(quint8 cameraId);
    
    /**
     * @brief 停止视频流
     */
    bool stopVideoStream(quint8 cameraId);
    
    /**
     * @brief 暂停视频流
     */
    bool pauseVideoStream(quint8 cameraId);
    
    /**
     * @brief 恢复视频流
     */
    bool resumeVideoStream(quint8 cameraId);
    
    // ==================== PTZ控制 ====================
    
    /**
     * @brief 设置控制模式
     * @param cameraId 相机ID
     * @param mode 控制模式（手动/自动跟踪）
     */
    bool setControlMode(quint8 cameraId, CameraControlMode mode);
    
    /**
     * @brief 手动控制云台
     * @param cameraId 相机ID
     * @param control 云台控制命令
     */
    bool controlGimbal(quint8 cameraId, const GimbalControl& control);
    
    /**
     * @brief 停止云台运动
     */
    bool stopGimbal(quint8 cameraId);
    
    /**
     * @brief 重置云台位置
     */
    bool resetGimbalPosition(quint8 cameraId);
    
    /**
     * @brief 手动变焦控制
     * @param cameraId 相机ID
     * @param direction 变焦方向 (1=放大, -1=缩小, 0=停止)
     * @return 成功返回true
     * Requirements: 4.1, 4.2, 4.3, 4.4, 4.5
     */
    bool setManualZoom(quint8 cameraId, int direction);
    
    /**
     * @brief 重启相机
     * @param cameraId 相机ID
     * @return 成功返回true
     * Requirements: 5.1, 5.3, 5.4
     */
    bool rebootCamera(quint8 cameraId);
    
    /**
     * @brief 重启云台
     * @param cameraId 相机ID
     * @return 成功返回true
     * Requirements: 5.2, 5.3, 5.4
     */
    bool rebootGimbal(quint8 cameraId);
    
    /**
     * @brief 设置云台姿态 (角度控制 0x0E)
     * @param cameraId 相机ID
     * @param pitch Pitch角度 (度)
     * @param yaw Yaw角度 (度)
     * @return 成功返回true
     * Requirements: 3.2
     */
    bool setGimbalAttitude(quint8 cameraId, float pitch, float yaw);
    
    /**
     * @brief 请求云台姿态 (查询命令 0x0D)
     * @param cameraId 相机ID
     * @return 成功返回true
     * 
     * 发送姿态查询命令，响应会通过 cameraStateChanged 信号返回
     */
    void requestGimbalAttitude(quint8 cameraId);
    
    /**
     * @brief 请求当前变焦值 (查询命令 0x18)
     * @param cameraId 相机ID
     * 
     * 发送变焦查询命令，响应会通过 cameraStateChanged 信号返回
     */
    void requestCurrentZoom(quint8 cameraId);
    
    // ==================== 自动跟踪 ====================
    
    /**
     * @brief 开始目标跟踪
     * @param cameraId 相机ID
     * @param bbox 初始边界框（用户框选）
     * @return 成功返回true
     */
    bool startTracking(quint8 cameraId, const QRectF& bbox);
    
    /**
     * @brief 开始目标跟踪（带初始帧）
     * @param cameraId 相机ID
     * @param bbox 初始边界框（用户框选）
     * @param initFrame 用户框选时的视频帧
     * @return 成功返回true
     * 
     * 【推荐使用】此方法确保跟踪器使用用户框选时的画面初始化，
     * 避免因帧延迟导致的目标漂移问题。
     */
    bool startTrackingWithFrame(quint8 cameraId, const QRectF& bbox, const QImage& initFrame);
    
    /**
     * @brief 停止目标跟踪
     */
    bool stopTracking(quint8 cameraId);
    
    // ==================== 视频录制 ====================
    
    /**
     * @brief 开始录制
     * @param cameraId 相机ID
     * @param outputPath 输出文件路径（可选，默认使用时间戳）
     * @return 成功返回true
     */
    bool startRecording(quint8 cameraId, const QString& outputPath = QString());
    
    /**
     * @brief 停止录制
     */
    bool stopRecording(quint8 cameraId);
    
    /**
     * @brief 暂停录制
     */
    bool pauseRecording(quint8 cameraId);
    
    /**
     * @brief 恢复录制
     */
    bool resumeRecording(quint8 cameraId);
    
signals:
    /**
     * @brief 相机状态变化信号
     */
    void cameraStateChanged(quint8 cameraId, const CameraInfo& state);
    
    /**
     * @brief 视频帧就绪信号
     * @param cameraId 相机ID
     * @param frame 视频帧
     */
    void videoFrameReady(quint8 cameraId, const QImage& frame);
    
    /**
     * @brief 跟踪状态更新信号
     */
    void trackingUpdated(quint8 cameraId, const TrackingTarget& target);
    
    /**
     * @brief 跟踪丢失信号
     */
    void trackingLost(quint8 cameraId);
    
    /**
     * @brief 录制状态变化信号
     */
    void recordingStateChanged(quint8 cameraId, RecordingState state, const QString& filePath);
    
    /**
     * @brief 相机错误信号
     */
    void cameraError(quint8 cameraId, const QString& errorMessage);
    
    /**
     * @brief 云台姿态更新信号 (从0x0E/0x0D ACK)
     * @param cameraId 相机ID
     * @param pitch Pitch角度 (度)
     * @param yaw Yaw角度 (度)
     * @param roll Roll角度 (度)
     * Requirements: 3.2
     */
    void gimbalAttitudeUpdated(quint8 cameraId, float pitch, float yaw, float roll);
    
private slots:
    /**
     * @brief 处理视频帧
     */
    void onVideoFrameDecoded(const QImage& frame);
    
    /**
     * @brief 处理解码器错误
     */
    void onDecoderError(const QString& errorMessage);
    
    /**
     * @brief 处理UDP响应
     */
    void onUdpDataReceived(const QString& connectionId, const QByteArray& data);
    
private:
    /**
     * @brief 相机运行时上下文
     */
    struct CameraContext {
        CameraParams params;                    // 配置参数
        CameraInfo state;                       // 当前状态
        
        // 连接ID
        QString udpConnectionId;                // UDP控制连接ID
        
        // Worker线程
        VideoDecoderWorker* decoderWorker;      // 解码器Worker
        QThread* decoderThread;                 // 解码器线程
        
        // 录制
        RecordingContext* recordingContext;     // 录制上下文
        QString currentRecordingFile;           // 当前录制文件
        QDateTime recordingStartTime;           // 录制开始时间
        
        // 跟踪
        TrackingTarget currentTarget;           // 当前跟踪目标
        
        // 状态判断相关
        CameraConnectionState connectionState;  // 连接状态（Layer 1）
        VideoState videoState;                  // 视频状态（Layer 2）
        QTimer* probeTimer;                     // UDP探测定时器
        QDateTime lastUdpResponseTime;          // 最后UDP响应时间
        QDateTime lastVideoFrameTime;           // 最后视频帧时间
        int probeFailureCount;                  // 探测失败计数
        
        CameraContext()
            : decoderWorker(nullptr)
            , decoderThread(nullptr)
            , recordingContext(nullptr)
            , connectionState(CameraConnectionState::Offline)
            , videoState(VideoState::Stopped)
            , probeTimer(nullptr)
            , probeFailureCount(0)
        {}
    };
    
    // 私有方法
    bool startVideoDecoder(quint8 cameraId);
    void stopVideoDecoder(quint8 cameraId);
    
    // 内部版本（不加锁，供已持有锁的方法调用）
    bool stopVideoStreamInternal(quint8 cameraId);
    
    bool sendPtzCommand(quint8 cameraId, const QByteArray& command);
    QByteArray buildPtzControlPacket(quint8 cameraId, const GimbalControl& control);
    
    /**
     * @brief 处理单个UDP响应包
     * @param cameraId 相机ID
     * @param cmdId 命令ID
     * @param payload 数据载荷
     */
    void processUdpResponse(quint8 cameraId, quint8 cmdId, const QByteArray& payload);
    
    QString generateRecordingFilename(quint8 cameraId);
    
    // 心跳监测相关方法
    void startCameraHeartbeat(quint8 cameraId);
    void stopCameraHeartbeat(quint8 cameraId);
    void sendHeartbeatPacket(quint8 cameraId);
    
    // 状态判断相关方法
    void updateConnectionState(quint8 cameraId);
    void updateVideoState(quint8 cameraId);
    void checkVideoFrameTimeout(quint8 cameraId);
    
    // AI跟踪器注册方法
    /**
     * @brief 为相机注册AI跟踪器
     * @param cameraId 相机ID
     * @param config AI跟踪配置
     * Requirements: 3.1, 3.2, 3.3, 3.4
     */
    void registerAITrackerForCamera(quint8 cameraId, const AITrackingConfig& config);
    
    // ==================== 设备参数设置私有方法 ====================
    
    /**
     * @brief 设置云台运动模式
     * @param cameraId 相机ID
     * @param mode 运动模式 (0=锁定, 1=跟随, 2=FPV)
     * @return 成功返回true
     * Requirements: 2.1, 2.2, 2.3, 2.4, 2.5, 2.6
     */
    bool setGimbalMotionMode(quint8 cameraId, int mode);
    
    /**
     * @brief 设置视频编码参数
     * @param cameraId 相机ID
     * @param codec 编码类型 ("h264" 或 "h265")
     * @param resolution 分辨率 ("1920x1080" 或 "1280x720")
     * @param frameRate 帧率 (1-30)
     * @return 成功返回true
     * Requirements: 3.1, 3.2, 3.3, 3.4, 3.5, 3.6
     */
    bool setEncodingParams(quint8 cameraId, const QString& codec, 
                           const QString& resolution, int frameRate);
    
    /**
     * @brief 设置视频输出模式（用于AI跟踪模块）
     * @param cameraId 相机ID
     * @param outputMode 视频输出模式 (0=HDMI, 1=CVBS, 2=关闭HDMI/CVBS仅网口输出)
     * @return 成功返回true
     * 
     * 说明：
     * - 模式0: 启用HDMI输出，关闭CVBS
     * - 模式1: 启用CVBS输出，关闭HDMI
     * - 模式2: 关闭HDMI和CVBS，视频只通过网口输出（用于AI跟踪模块）
     * 
     * ⚠️ 设置后需要重启相机才能生效！
     * 
     * 使用场景：当连接AI跟踪模块时，必须设置为模式2，确保相机视频
     * 通过网口输出给AI模块，AI模块才能接收视频流并生成坐标数据。
     */
    bool setVideoOutputMode(quint8 cameraId, int outputMode);
    
    // 成员变量
    QMap<quint8, CameraContext> m_cameras;      // 相机上下文映射
    mutable QMutex m_mutex;                     // 线程安全
    quint16 m_sequenceNumber;                   // PTZ命令序列号
    QString m_cameraDataCallbackId;             // 相机数据回调ID
    
    // 依赖
    CommunicationService* m_communicationService;
    AITrackingService* m_aiTrackingService = nullptr;
};

} // namespace RCS

#endif // RCS_CAMERA_SERVICE_H

