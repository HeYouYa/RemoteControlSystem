#ifndef RCS_SOFTWARE_AI_TRACKER_H
#define RCS_SOFTWARE_AI_TRACKER_H

#include <QObject>
#include <QMutex>
#include <QImage>
#include <QRect>
#include <QRectF>
#include <QSize>
#include <QElapsedTimer>
#include <QLoggingCategory>
#include <QFile>
#include <QTextStream>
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
    
    /**
     * @brief 姿态反馈（含角速度，从0x0D完整响应）
     * @param pitch 俯仰角度（度）
     * @param yaw 偏航角度（度）
     * @param roll 横滚角度（度）
     * @param pitchVel 俯仰角速度（°/s）
     * @param yawVel 偏航角速度（°/s）
     * @param rollVel 横滚角速度（°/s）
     */
    void onAttitudeFeedbackWithVelocity(float pitch, float yaw, float roll,
                                         float pitchVel, float yawVel, float rollVel);
    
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
    float errorToSpeed(float errorDeg, float deadZone) const;  // 支持自定义死区
    
    /**
     * @brief 方案4：带预减速的误差转速度（接近死区时提前减速）
     * @param errorDeg 角度误差（度）
     * @param deadZone 死区大小（度）
     * @param preDecelZone 预减速区宽度（度）
     * @return 速度值 (-SPEED_MAX ~ SPEED_MAX)
     * 
     * 映射策略：
     * - 死区 (|err| < deadZone): 速度=0
     * - 预减速区 (deadZone < |err| < deadZone + preDecelZone): 速度逐渐增加，但有上限
     * - 正常区 (|err| >= deadZone + preDecelZone): 正常平方根映射
     */
    float errorToSpeedWithPreDecel(float errorDeg, float deadZone, float preDecelZone) const;
    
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
    static constexpr int MAX_LOST_FRAMES = 45;  // 约1.5秒（30fps × 1.5s），增加容错
    
    // 缓存的初始帧（用于跟踪器初始化）
    QImage m_initFrame;
    
    // ========== ROI区域跟踪参数 ==========
    // ROI偏移量（用于坐标转换：ROI坐标 → 全图坐标）
    int m_roiOffsetX = 0;
    int m_roiOffsetY = 0;
    
    // ROI扩展倍数（目标框每边扩展的倍数）
    // 例如：1.0 表示每边扩展1倍目标尺寸，总ROI = 目标 × 3
    static constexpr float ROI_EXPAND_RATIO_BASE = 1.5f;    // 基础扩展系数（增大以应对快速运动）
    static constexpr float ROI_EXPAND_RATIO_MAX = 5.0f;     // 最大扩展系数（丢帧时大幅扩展）
    float m_dynamicRoiExpandRatio = ROI_EXPAND_RATIO_BASE;  // 动态扩展系数
    
    // ROI最小尺寸（避免ROI太小导致跟踪不稳定）
    static constexpr int ROI_MIN_SIZE = 200;
    
    // ROI最大尺寸（限制计算量）- 增大以支持动态扩展和快速运动
    static constexpr int ROI_MAX_SIZE = 1200;
    
    // ========== ROI降采样参数 ==========
    // 跟踪器内部处理分辨率（ROI会被缩放到这个尺寸）
    // 256×256 ≈ 65K像素，预期耗时 ~15-20ms
    static constexpr int TRACKER_INTERNAL_SIZE = 256;
    
    // 是否启用ROI降采样
    bool m_useRoiDownscale = true;
    
    // 当前降采样比例（用于坐标转换）
    float m_downscaleRatio = 1.0f;
    
    // 是否启用ROI跟踪
    bool m_useRoiTracking = true;
    
    // 上一帧的ROI区域（用于计算下一帧ROI）
    QRect m_lastRoi;

    // 当前姿态（从0x25姿态流更新）
    float m_yawCur = 0.0f;
    float m_pitchCur = 0.0f;
    float m_rollCur = 0.0f;
    
    // 当前角速度反馈（从0x0D完整响应获取，单位：°/s）
    float m_yawVelCur = 0.0f;
    float m_pitchVelCur = 0.0f;
    float m_rollVelCur = 0.0f;
    bool m_hasVelocityFeedback = false;  // 是否有角速度反馈

    // ========== 速度控制参数 ==========
    
    // 死区：目标在中心附近时不动（防抖动）
    static constexpr float SPEED_DEAD_ZONE_DEG = 0.8f;
    
    // 饱和区：误差超过此值时全速追踪
    static constexpr float SPEED_SATURATION_DEG = 20.0f;
    
    // 注意：云台硬件支持±100，但过大可能导致过冲和振荡
    // 降低最大速度以减少超调震荡
    static constexpr float SPEED_MAX = 40.0f;
    
    // ========== 速度标定参数 ==========
    // 速度指令与实际角速度的换算系数
    // 根据 A8Mini 规格：速度值 100 ≈ 实际角速度 60°/s
    // 即：实际角速度(°/s) ≈ 速度值 × 0.6
    // 反过来：速度值 ≈ 目标角速度(°/s) × 1.67
    static constexpr float SPEED_TO_DEG_PER_SEC = 0.6f;   // 速度值 → °/s
    static constexpr float DEG_PER_SEC_TO_SPEED = 1.67f;  // °/s → 速度值
    
    // 软边界（度）- 用于限位保护
    float m_softMargin = 5.0f;

    // ========== 性能优化参数 ==========

    // 帧率限制
    QElapsedTimer m_lastFrameTimer;
    static constexpr int MIN_FRAME_INTERVAL_MS = 33;  // 30fps跟踪（优化：从40ms减少到33ms）
    
    // 上一次发送的速度（用于平滑和去重）
    float m_lastPanSpeed = 0.0f;
    float m_lastTiltSpeed = 0.0f;
    
    // ========== PID控制参数 ==========
    // 上一帧的误差（用于计算微分项）
    float m_lastErrYaw = 0.0f;
    float m_lastErrPitch = 0.0f;
    // 上一帧的时间戳（用于计算dt）
    qint64 m_lastControlTime = 0;
    
    // 微分增益（Kd），增大以提前减速，减少超调
    static constexpr float KD_YAW = 0.25f;    // Yaw微分增益
    static constexpr float KD_PITCH = 0.30f;  // Pitch微分增益
    
    // 积分增益（Ki），用于消除稳态误差
    static constexpr float KI_YAW = 0.02f;    // Yaw积分增益（小值，避免积分饱和）
    static constexpr float KI_PITCH = 0.03f;  // Pitch积分增益（稍大，帮助消除稳态误差）
    // 积分项累积值
    float m_integralYaw = 0.0f;
    float m_integralPitch = 0.0f;
    // 积分限幅（防止积分饱和）
    static constexpr float INTEGRAL_MAX = 5.0f;
    
    // ========== 死区参数（Yaw/Pitch分离）==========
    // 死区：目标在中心附近时不动，避免持续微调
    static constexpr float DEAD_ZONE_YAW = 0.5f;    // Yaw死区（度）
    static constexpr float DEAD_ZONE_PITCH = 0.6f;  // Pitch死区（度）
    
    // ⭐ 速度输出死区：计算出的速度小于此值时，直接设为0
    static constexpr float SPEED_OUTPUT_DEAD_ZONE = 2.0f;
    
    // ========== 接近死区时提前减速 ==========
    // 预减速区：死区外围的减速过渡带（度）
    // 当误差在 [DEAD_ZONE, DEAD_ZONE + PRE_DECEL_ZONE] 范围内时，开始减速
    static constexpr float PRE_DECEL_ZONE_YAW = 3.0f;    // Yaw预减速区宽度（度）
    static constexpr float PRE_DECEL_ZONE_PITCH = 3.0f;  // Pitch预减速区宽度（度）
    
    // 预减速区内的最大速度系数（0~1）
    // 进入预减速区后，速度会从正常值逐渐降到此系数×正常速度
    static constexpr float PRE_DECEL_MAX_FACTOR = 0.4f;  // 预减速区边缘的速度系数
    static constexpr float PRE_DECEL_MIN_FACTOR = 0.1f;  // 接近死区边缘的速度系数
    
    // ========== 一阶速度预测参数 ==========
    // 上一帧目标位置（用于计算目标速度）
    float m_lastTargetX = 0.0f;
    float m_lastTargetY = 0.0f;
    // 目标速度（像素/秒）
    float m_targetVelX = 0.0f;
    float m_targetVelY = 0.0f;
    // 预测时间（秒，用于云台控制）- 减小以减少超调振荡
    static constexpr float PREDICT_TIME = 0.03f;  // 30ms预测（从80ms减小）
    // 是否启用预测
    bool m_enablePrediction = true;
    
    // ========== 目标位置低通滤波参数 ==========
    // 对跟踪器输出的目标位置进行平滑，减少噪声导致的云台抖动
    static constexpr float TARGET_SMOOTH_ALPHA = 0.4f;  // 平滑系数（0~1，越小越平滑）
    float m_smoothedTargetX = 0.0f;  // 平滑后的目标中心X
    float m_smoothedTargetY = 0.0f;  // 平滑后的目标中心Y
    bool m_targetSmootherInitialized = false;  // 是否已初始化
    
    // ========== 速度平滑参数 ==========
    // 平滑系数（0~1，越小越平滑，但响应越慢）
    static constexpr float SPEED_SMOOTH_ALPHA = 0.15f;  // 降低以减少震荡
    // 平滑后的速度
    float m_smoothedPanSpeed = 0.0f;
    float m_smoothedTiltSpeed = 0.0f;

    // ========== 队列深度控制 ==========
    // 待处理帧计数（原子操作，跨线程安全）
    mutable std::atomic<int> m_pendingFrameCount{0};
    
    // 帧丢弃统计
    mutable std::atomic<int> m_droppedFrameCount{0};

    // ========== 论文数据记录 ==========
    /**
     * @brief 跟踪数据记录结构
     */
    struct TrackingLogEntry {
        qint64 timestamp_ms;      ///< 相对时间戳(ms)
        float error_yaw_deg;      ///< Yaw角度误差(°)
        float error_pitch_deg;    ///< Pitch角度误差(°)
        float error_total_deg;    ///< 总角度误差(°)
        float speed_pan;          ///< Pan速度命令
        float speed_tilt;         ///< Tilt速度命令
        float target_center_x;    ///< 目标中心X(像素)
        float target_center_y;    ///< 目标中心Y(像素)
        float gimbal_yaw;         ///< 云台Yaw角度(°)
        float gimbal_pitch;       ///< 云台Pitch角度(°)
        // ⭐ 新增：角速度反馈（用于速度标定）
        float actual_yaw_vel;     ///< 实际Yaw角速度(°/s)
        float actual_pitch_vel;   ///< 实际Pitch角速度(°/s)
    };
    
    QVector<TrackingLogEntry> m_trackingLog;  ///< 跟踪数据日志
    QElapsedTimer m_logStartTimer;            ///< 日志计时器
    bool m_enableDataLogging = false;         ///< 是否启用数据记录
    QString m_logFilePath;                    ///< 日志文件路径
    
public:
    /**
     * @brief 启用/禁用数据记录
     * @param enable 是否启用
     * @param filePath 日志文件路径（CSV格式）
     */
    void setDataLoggingEnabled(bool enable, const QString& filePath = QString());
    
    /**
     * @brief 保存跟踪数据到CSV文件
     * @return 成功返回true
     */
    bool saveTrackingDataToCSV();
    
    /**
     * @brief 获取当前记录的数据点数量
     */
    int getLoggedDataCount() const { return m_trackingLog.size(); }

private:
    mutable QMutex m_mutex;
};

} // namespace RCS

#endif // RCS_SOFTWARE_AI_TRACKER_H
