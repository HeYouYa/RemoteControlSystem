#ifndef RCS_CAMERA_SERVICE_H
#define RCS_CAMERA_SERVICE_H

#include "../../common/interfaces/IService.h"
#include "../../common/types/CoreTypes.h"
#include "../../core/event/EventBus.h"
#include "../../core/state/StateStore.h"
#include "../../core/command/CommandBus.h"
#include <QObject>
#include <QMap>
#include <QMutex>
#include <QImage>
#include <QThread>
#include <memory>

namespace RCS {

// 前向声明
class ICommunicationService;
class VideoDecoderWorker;
class RecordingContext;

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
class CameraService : public QObject
{
    Q_OBJECT
    
public:
    explicit CameraService(QObject* parent = nullptr);
    ~CameraService();
    
    // 服务接口
    bool initialize();
    void shutdown();
    QString name() const { return "CameraService"; }
    
    /**
     * @brief 设置依赖
     */
    void setEventBus(IEventBus* eventBus);
    void setStateStore(IStateStore* stateStore);
    void setCommandBus(ICommandBus* commandBus);
    void setLogService(class LogService* logService);
    void setConfigurationManager(class ConfigurationManager* configManager);
    void setErrorManager(class ErrorManager* errorManager);
    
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
    
    // ==================== 自动跟踪 ====================
    
    /**
     * @brief 开始目标跟踪
     * @param cameraId 相机ID
     * @param bbox 初始边界框（用户框选）
     * @return 成功返回true
     */
    bool startTracking(quint8 cameraId, const QRectF& bbox);
    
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
    bool createUdpConnection(quint8 cameraId);
    void destroyUdpConnection(quint8 cameraId);
    
    bool startVideoDecoder(quint8 cameraId);
    void stopVideoDecoder(quint8 cameraId);
    
    bool sendPtzCommand(quint8 cameraId, const QByteArray& command);
    QByteArray buildPtzControlPacket(quint8 cameraId, const GimbalControl& control);
    
    void updateCameraState(quint8 cameraId);
    void publishCameraEvent(quint8 cameraId, const QString& eventType, const QVariantMap& data);
    
    QString generateRecordingFilename(quint8 cameraId);
    
    // 新增：状态判断相关方法
    void startUdpProbing(quint8 cameraId);
    void stopUdpProbing(quint8 cameraId);
    void sendUdpProbe(quint8 cameraId);
    void updateConnectionState(quint8 cameraId);
    void updateVideoState(quint8 cameraId);
    void checkVideoFrameTimeout(quint8 cameraId);
    
    // 成员变量
    QMap<quint8, CameraContext> m_cameras;      // 相机上下文映射
    mutable QMutex m_mutex;                     // 线程安全
    quint16 m_sequenceNumber;                   // PTZ命令序列号
    
    // 依赖
    IEventBus* m_eventBus;
    IStateStore* m_stateStore;
    ICommandBus* m_commandBus;
    class LogService* m_logService;
    class ConfigurationManager* m_configManager;
    class ErrorManager* m_errorManager;
    
    bool m_initialized;
};

} // namespace RCS

#endif // RCS_CAMERA_SERVICE_H

