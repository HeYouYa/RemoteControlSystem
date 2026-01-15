#ifndef RCS_SOFTWARE_AI_TRACKER_H
#define RCS_SOFTWARE_AI_TRACKER_H

#include <QObject>
#include <QMutex>
#include <QImage>
#include <QRectF>
#include <QSize>
#include <QElapsedTimer>
#include <QLoggingCategory>
#include <atomic>
#include "../../common/types/AITrackingTypes.h"

// Forward declarations for OpenCV types
namespace cv {
    class Tracker;
    class Mat;
    template<typename T> class Ptr;
}

Q_DECLARE_LOGGING_CATEGORY(softwareAITracker)

namespace RCS {

// Forward declaration
class CameraService;

/**
 * @brief 软件AI跟踪器
 * 
 * 集成OpenCV跟踪和云台控制：
 * - OpenCV CSRT/KCF跟踪算法
 * - 混合模式云台控制：大误差用角度控制快速接近，小误差用速度控制精确跟踪
 * - 姿态反馈闭环（依赖0x25姿态流）
 */
class SoftwareAITracker : public QObject
{
    Q_OBJECT
    
public:
    /**
     * @brief 跟踪器类型
     */
    enum class TrackerType {
        CSRT,   ///< 判别式相关滤波跟踪器（精度高）
        KCF     ///< 核相关滤波跟踪器（速度快）
    };
    
    /**
     * @brief 云台控制模式
     */
    enum class GimbalControlMode {
        AnglePreferred,   ///< 角度控制优先（默认）
        VelocityFallback  ///< 速度控制回退
    };
    
    /**
     * @brief 云台限位状态
     */
    struct LimitStatus {
        bool yawAtMin = false;
        bool yawAtMax = false;
        bool pitchAtMin = false;
        bool pitchAtMax = false;
        bool isLimited() const { return yawAtMin || yawAtMax || pitchAtMin || pitchAtMax; }
    };
    
    /**
     * @brief FOV标定点
     */
    struct FovCalibrationPoint {
        float zoom;
        float hfov;
        float vfov;
    };

    
    // Minimum bbox size for validation 
    static constexpr int MIN_BBOX_WIDTH = 20;
    static constexpr int MIN_BBOX_HEIGHT = 20;
    
    // 队列深度限制（防止帧积压导致内存耗尽）
    static constexpr int MAX_PENDING_FRAMES = 3;
    
    explicit SoftwareAITracker(QObject* parent = nullptr);
    ~SoftwareAITracker() override;
    
    // ========== 依赖注入 ==========
    void setCameraService(CameraService* service);
    
    // ========== 跟踪配置 ==========
    void setTrackerType(TrackerType type);
    void setVideoSize(const QSize& size);
    void setCameraId(quint8 cameraId);
    
    // ========== 生命周期 ==========
    bool initialize();
    void shutdown();
    
    /**
     * @brief 开始跟踪
     * @param bbox 目标边界框（视频坐标系）
     * @return 成功返回true，失败返回false
     */
    bool startTracking(const QRectF& bbox);
    
    /**
     * @brief 开始跟踪（带初始帧）
     * @param bbox 目标边界框（视频坐标系）
     * @param frame 用户框选时的视频帧
     * @return 成功返回true，失败返回false
     */
    bool startTrackingWithFrame(const QRectF& bbox, const QImage& frame);
    
    /**
     * @brief 缓存当前帧用于跟踪初始化
     * @param frame 当前视频帧
     */
    void cacheInitFrame(const QImage& frame);
    
    bool stopTracking();
    
    // ========== 状态查询 ==========
    AITrackingState getState() const;
    bool isTracking() const;
    float currentYaw() const;
    float currentPitch() const;
    QRectF currentTrackingBox() const;
    
    // ========== 边界框处理（用于测试） ==========
    static bool validateBbox(const QRectF& bbox);
    static QRectF clipBboxToFrame(const QRectF& bbox, const QSize& frameSize);
    
    // ========== 队列深度控制（防止内存积压） ==========
    /**
     * @brief 检查是否可以接收新帧
     * @return true=可以接收（队列未满），false=队列已满，应丢弃此帧
     * 
     * 线程安全：使用原子操作，可在任意线程调用
     */
    bool canAcceptFrame() const;
    
    /**
     * @brief 增加待处理帧计数（帧进入队列时调用）
     */
    void incrementPendingFrameCount();
    
    /**
     * @brief 获取当前待处理帧数
     */
    int pendingFrameCount() const;
    
public slots:
    /**
     * @brief 处理视频帧（跟踪器线程，由frameReady信号触发）
     */
    void processFrame(const QImage& frame);
    
    /**
     * @brief 姿态反馈（从0x25姿态流）
     */
    void onAttitudeFeedback(float pitch, float yaw, float roll);
    
signals:
    void trackingTargetUpdated(const RCS::AITrackingTargetInfo& target);
    void trackingStateChanged(RCS::AITrackingState state);
    void trackingLost();
    void errorOccurred(const QString& error);
    void gimbalLimitReached(bool yawLimit, bool pitchLimit);
    
    // 云台控制请求（发给CameraService）
    void requestSetGimbalAttitude(quint8 cameraId, float pitch, float yaw);
    void requestSetGimbalSpeed(quint8 cameraId, float panSpeed, float tiltSpeed);

    
private:
    // ========== 跟踪相关 ==========
    void setState(AITrackingState newState);
    void resetTracker();
    cv::Mat qImageToMat(const QImage& image);
    bool initializeTrackerWithFrame(const QImage& frame);

    // ========== 云台控制相关 ==========
    void calculateAndSendGimbalCommand(const QRectF& targetBox);
    void applyAngleLimits(float& yaw, float& pitch, LimitStatus& status);

    /**
     * @brief 速度控制：计算并发送云台速度命令
     * @param targetBox 目标边界框
     */
    void calculateAndSendSpeedCommand(const QRectF& targetBox);
    
    /**
     * @brief 角度误差转速度值
     * @param errorDeg 角度误差（度）
     * @return 速度值 (-100 ~ 100)
     */
    float errorToSpeed(float errorDeg) const;
    
    // OpenCV跟踪器 (使用void* to avoid OpenCV header dependency)
    void* m_tracker = nullptr;
    TrackerType m_trackerType = TrackerType::CSRT;
    
    // 依赖
    CameraService* m_cameraService = nullptr;
    quint8 m_cameraId = 0;
    
    // 跟踪状态
    AITrackingState m_state = AITrackingState::Idle;
    QSize m_videoSize;
    QRectF m_currentBbox;
    int m_lostFrameCount = 0;
    static constexpr int MAX_LOST_FRAMES = 10;
    
    // 缓存的初始帧（用于跟踪器初始化）
    QImage m_initFrame;
    
    // ROI偏移量（用于坐标转换）
    int m_roiOffsetX = 0;
    int m_roiOffsetY = 0;

    // 当前姿态（从0x25姿态流更新）
    float m_yawCur = 0.0f;
    float m_pitchCur = 0.0f;
    float m_rollCur = 0.0f;

    // ========== 速度控制参数 ==========
    
    // 死区：目标在中心附近时不动（防抖动）
    static constexpr float SPEED_DEAD_ZONE_DEG = 0.8f;
    
    // 饱和区：误差超过此值时全速追踪
    static constexpr float SPEED_SATURATION_DEG = 20.0f;
    
    // 最大速度（留余量避免过冲）
    static constexpr float SPEED_MAX = 10.0f;
    
    // 软边界（度）- 用于限位保护
    float m_softMargin = 5.0f;

    // ========== 性能优化参数 ==========

    // 帧率限制
    QElapsedTimer m_lastFrameTimer;
    static constexpr int MIN_FRAME_INTERVAL_MS = 50;  // 20fps跟踪
    
    // 上一次发送的速度（用于平滑和去重）
    float m_lastPanSpeed = 0.0f;
    float m_lastTiltSpeed = 0.0f;

    // ========== 队列深度控制 ==========
    // 待处理帧计数（原子操作，跨线程安全）
    mutable std::atomic<int> m_pendingFrameCount{0};
    
    // 帧丢弃统计
    mutable std::atomic<int> m_droppedFrameCount{0};

    mutable QMutex m_mutex;
};

} // namespace RCS

#endif // RCS_SOFTWARE_AI_TRACKER_H
