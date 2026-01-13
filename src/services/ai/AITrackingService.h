#ifndef RCS_AI_TRACKING_SERVICE_H
#define RCS_AI_TRACKING_SERVICE_H

#include <QObject>
#include <QMutex>
#include <QSize>
#include <QThread>
#include <QImage>
#include <memory>
#include <map>
#include <QLoggingCategory>
#include "../../common/base/BaseService.h"
#include "../../common/types/AITrackingTypes.h"

Q_DECLARE_LOGGING_CATEGORY(aiTrackingService)

namespace RCS {

// 前向声明
class CommunicationService;
class CameraService;  // 仅用于软件跟踪器的云台状态反馈
class HardwareAITracker;
class SoftwareAITracker;

/**
 * @brief 软件跟踪配置
 * Requirements: 6.1, 6.2, 6.3, 6.4, 6.5
 */
struct SoftwareTrackingConfig {
    bool enabled = false;
    QString trackerType = "csrt";  // "csrt" 或 "kcf"
    QString controlMode = "angle_preferred";  // "angle_preferred" | "velocity_fallback" | "velocity_only"
    
    // 控制参数
    int deadZonePixels = 50;       // 死区像素
    float slewRateDegPerFrame = 3.0f;  // 目标角限速
    float smoothingAlpha = 0.7f;   // 指数平滑系数
    
    // 比例增益
    float kpYaw = 0.8f;
    float kpPitch = 0.8f;
    
    // 云台限位 (A8mini: Yaw ±135°, Pitch -90°~+25°)
    float minYaw = -135.0f;
    float maxYaw = 135.0f;
    float minPitch = -90.0f;
    float maxPitch = 25.0f;
    float softMarginDeg = 5.0f;
    
    // ACK超时配置
    int ackTimeoutMs = 120;
    int ackFailFallbackCount = 5;
    
    bool isValid() const { return enabled; }
};

/**
 * @brief AI跟踪服务
 * 
 * 管理AI跟踪器实例，提供跟踪控制接口。
 * 
 * 主要职责：
 * 1. 管理HardwareAITracker实例
 * 2. 坐标转换（视频坐标 ↔ AI模块坐标）
 * 3. 跟踪状态管理和事件发布
 * 4. 验证跟踪请求参数
 * 
 */
class AITrackingService : public BaseService
{
    Q_OBJECT
    
public:
    explicit AITrackingService(QObject* parent = nullptr);
    ~AITrackingService() override;
    
    // ========== 依赖注入 ==========
    /**
     * @brief 设置通信服务
     * @param service 通信服务实例
     */
    void setCommunicationService(CommunicationService* service);
    
    /**
     * @brief 设置相机服务（仅用于软件跟踪器的云台状态反馈）
     * @param service 相机服务实例
     * 
     * 注意：云台控制命令通过信号解耦，不直接调用 CameraService
     * 此方法仅用于软件跟踪器获取云台姿态反馈
     */
    void setCameraServiceForSoftwareTracker(CameraService* service);
    
    // ========== 跟踪器管理 ==========
    /**
     * @brief 注册硬件AI跟踪器
     * @param cameraId 相机ID
     * @param config AI跟踪配置
     * @return 注册是否成功
     */
    bool registerHardwareTracker(quint8 cameraId, const AITrackingConfig& config);

    /**
     * @brief 注册软件AI跟踪器
     * @param cameraId 相机ID
     * @param config 软件跟踪配置
     * @return 注册是否成功
     */
    bool registerSoftwareTracker(quint8 cameraId, const SoftwareTrackingConfig& config);

    /**
     * @brief 注销跟踪器
     * @param cameraId 相机ID
     */
    void unregisterTracker(quint8 cameraId);
    
    /**
     * @brief 检查是否存在跟踪器
     * @param cameraId 相机ID
     * @return 是否存在
     */
    bool hasTracker(quint8 cameraId) const;
    
    /**
     * @brief 检查指定相机是否使用软件跟踪器
     * @param cameraId 相机ID
     * @return 是否是软件跟踪器
     */
    bool isSoftwareTracker(quint8 cameraId) const;
    
    // ========== 跟踪控制 ==========
    /**
     * @brief 启动跟踪
     * @param cameraId 相机ID
     * @param bbox 目标边界框（视频坐标系）
     * @param videoSize 视频尺寸
     * @return 启动是否成功
     * Requirements: 1.1, 1.4
     */
    bool startTracking(quint8 cameraId, const QRectF& bbox, const QSize& videoSize);
    
    /**
     * @brief 启动跟踪（带初始帧）
     * @param cameraId 相机ID
     * @param bbox 目标边界框（视频坐标系）
     * @param videoSize 视频尺寸
     * @param initFrame 用户框选时的视频帧
     * @return 启动是否成功
     * 
     * 【推荐使用】此方法确保跟踪器使用用户框选时的画面初始化，
     * 避免因帧延迟导致的目标漂移问题。
     */
    bool startTrackingWithFrame(quint8 cameraId, const QRectF& bbox, const QSize& videoSize, const QImage& initFrame);
    
    /**
     * @brief 停止跟踪
     * @param cameraId 相机ID
     * @return 停止是否成功
     */
    bool stopTracking(quint8 cameraId);
    
    // ========== 状态查询 ==========
    /**
     * @brief 获取跟踪状态
     * @param cameraId 相机ID
     * @return 跟踪状态
     */
    AITrackingState getTrackingState(quint8 cameraId) const;
    
    /**
     * @brief 获取当前跟踪目标信息
     * @param cameraId 相机ID
     * @return 目标信息
     */
    AITrackingTargetInfo getCurrentTarget(quint8 cameraId) const;
    
signals:
    /**
     * @brief 跟踪目标更新信号
     * @param cameraId 相机ID
     * @param target 目标信息
     */
    void trackingTargetUpdated(quint8 cameraId, const RCS::AITrackingTargetInfo& target);
    
    /**
     * @brief 跟踪状态变化信号
     * @param cameraId 相机ID
     * @param state 新状态
     */
    void trackingStateChanged(quint8 cameraId, RCS::AITrackingState state);
    
    /**
     * @brief 跟踪丢失信号
     * @param cameraId 相机ID
     */
    void trackingLost(quint8 cameraId);
    
    /**
     * @brief 跟踪器错误信号
     * @param cameraId 相机ID
     * @param error 错误信息
     */
    void trackerError(quint8 cameraId, const QString& error);
    
    // ========== 云台控制请求信号（解耦 CameraService）==========
    
    /**
     * @brief 请求将目标居中到画面中心
     * @param cameraId 相机ID
     * @param bbox 目标边界框（视频坐标系）
     * @param videoSize 视频尺寸
     * 
     * 连接到 CameraService::centerTarget
     */
    void centerTargetRequested(quint8 cameraId, const QRectF& bbox, const QSize& videoSize);
    
    /**
     * @brief 请求云台速度控制
     * @param cameraId 相机ID
     * @param panSpeed 水平速度 (-100~100)
     * @param tiltSpeed 垂直速度 (-100~100)
     * 
     * 连接到 CameraService::controlGimbal
     */
    void gimbalSpeedControlRequested(quint8 cameraId, float panSpeed, float tiltSpeed);
    
    /**
     * @brief 请求停止云台运动
     * @param cameraId 相机ID
     * 
     * 连接到 CameraService::stopGimbal
     */
    void gimbalStopRequested(quint8 cameraId);
    
    /**
     * @brief 请求云台角度控制（绝对角度）
     * @param cameraId 相机ID
     * @param pitch 俯仰角度（归一化，居中为0）
     * @param yaw 偏航角度（居中为0）
     * 
     * 连接到 CameraService::setGimbalAttitude
     * 用于软件跟踪器 AnglePreferred 模式
     */
    void gimbalAttitudeControlRequested(quint8 cameraId, float pitch, float yaw);

protected:
    // ========== BaseService生命周期方法 ==========
    bool doInitialize() override;
    bool doStart() override;
    void doStop() override;
    void doShutdown() override;

public slots:
    /**
     * @brief 处理视频帧（转发给软件跟踪器）
     * @param cameraId 相机ID
     * @param frame 视频帧
     */
    void onVideoFrameReady(quint8 cameraId, const QImage& frame);

private slots:
    void onTrackerTargetUpdated(const RCS::AITrackingTargetInfo& target);
    void onTrackerStateChanged(RCS::AITrackingState state);
    void onTrackerLost();
    void onTrackerError(const QString& error);
    
    // 软件跟踪器信号处理
    void onSoftwareTrackerTargetUpdated(const RCS::AITrackingTargetInfo& target);
    void onSoftwareTrackerStateChanged(RCS::AITrackingState state);
    void onSoftwareTrackerLost();
    void onSoftwareTrackerError(const QString& error);
    
    // 云台控制请求处理（转换信号参数）
    void onRequestSetGimbalSpeed(quint8 cameraId, float panSpeed, float tiltSpeed);
    void onRequestSetGimbalAttitude(quint8 cameraId, float pitch, float yaw);

private:
    // ========== 辅助方法 ==========
    /**
     * @brief 验证边界框有效性
     * @param bbox 边界框（视频坐标系）
     * @param videoSize 视频尺寸
     * @return 是否有效
     */
    bool validateBbox(const QRectF& bbox, const QSize& videoSize) const;
    
    /**
     * @brief 获取跟踪器对应的相机ID
     * @param tracker 跟踪器指针
     * @return 相机ID，未找到返回255
     */
    quint8 findCameraIdByTracker(HardwareAITracker* tracker) const;
    
    /**
     * @brief 获取软件跟踪器对应的相机ID
     * @param tracker 跟踪器指针
     * @return 相机ID，未找到返回255
     */
    quint8 findCameraIdBySoftwareTracker(SoftwareAITracker* tracker) const;
    
    /**
     * @brief 连接跟踪器信号
     * @param tracker 跟踪器指针
     */
    void connectTrackerSignals(HardwareAITracker* tracker);
    
    /**
     * @brief 连接软件跟踪器信号
     * @param tracker 跟踪器指针
     */
    void connectSoftwareTrackerSignals(SoftwareAITracker* tracker);
    
    /**
     * @brief 创建并启动跟踪器线程
     * @param cameraId 相机ID
     * @return 线程指针
     */
    QThread* createTrackerThread(quint8 cameraId);
    
    /**
     * @brief 停止并销毁跟踪器线程
     * @param cameraId 相机ID
     */
    void destroyTrackerThread(quint8 cameraId);
    
    // 最小边界框尺寸（像素）
    static constexpr int MIN_BBOX_SIZE = 10;
    
    // 硬件跟踪器映射表 (使用std::map支持unique_ptr)
    std::map<quint8, std::unique_ptr<HardwareAITracker>> m_trackers;
    
    // 软件跟踪器映射表
    // 将跟踪器存储在tracker map中
    std::map<quint8, std::unique_ptr<SoftwareAITracker>> m_softwareTrackers;
    
    // 跟踪器线程映射表
    // 跟踪器运行在独立线程
    std::map<quint8, QThread*> m_trackerThreads;
    
    mutable QMutex m_mutex;
    
    // 依赖项
    CommunicationService* m_communicationService = nullptr;
    // 仅用于软件跟踪器的云台状态反馈（不用于控制命令）
    CameraService* m_cameraServiceForSoftware = nullptr;
    
    // 居中操作结果缓存（用于异步居中流程）
    struct PendingCenterRequest {
        quint8 cameraId;
        QRectF originalBbox;
        QSize videoSize;
        bool waitingForResult = false;
    };
    std::map<quint8, PendingCenterRequest> m_pendingCenterRequests;
    
public slots:
    /**
     * @brief 处理居中操作完成结果
     * @param cameraId 相机ID
     * @param success 是否成功
     * @param adjustedBbox 调整后的边界框
     * @param actualDeltaPitch 实际移动的pitch
     * @param actualDeltaYaw 实际移动的yaw
     * @param errorMessage 错误信息
     */
    void onCenterTargetCompleted(quint8 cameraId, bool success, const QRectF& adjustedBbox,
                                 float actualDeltaPitch, float actualDeltaYaw,
                                 const QString& errorMessage);
};

} // namespace RCS

#endif // RCS_AI_TRACKING_SERVICE_H
