#ifndef RCS_SOFTWARE_AI_TRACKER_H
#define RCS_SOFTWARE_AI_TRACKER_H

#include <QObject>
#include <QMutex>
#include <QImage>
#include <QRectF>
#include <QSize>
#include <QVector>
#include <QElapsedTimer>
#include <QLoggingCategory>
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
 * @brief FOV标定点
 */
struct FovCalibrationPoint {
    float zoom;     ///< 变焦倍数
    float hfov;     ///< 水平FOV (度)
    float vfov;     ///< 垂直FOV (度)
};

/**
 * @brief 云台控制模式
 */
enum class GimbalControlMode {
    AnglePreferred,     ///< 角度控制优先（0x0E）
    VelocityFallback,   ///< 已回退到速度控制（0x07）
    VelocityOnly        ///< 仅速度控制
};

/**
 * @brief 软件AI跟踪器
 * 
 * 集成OpenCV跟踪和云台控制：
 * - OpenCV CSRT/KCF跟踪算法
 * - 像素→角度映射（支持变焦FOV标定）
 * - 双模式云台控制：角度优先 + 速度回退
 * - 比例外环 + 目标角限速 + 指数平滑
 * - ACK姿态反馈闭环
 * 
 * Requirements: 2.1, 2.2, 2.3, 2.4, 2.5, 3.1, 3.2, 3.3, 3.4, 3.5, 6.1, 6.3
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
     * @brief 云台限位状态
     */
    struct LimitStatus {
        bool yawAtMin = false;
        bool yawAtMax = false;
        bool pitchAtMin = false;
        bool pitchAtMax = false;
        bool isLimited() const { return yawAtMin || yawAtMax || pitchAtMin || pitchAtMax; }
    };

    
    // Minimum bbox size for validation (Requirements: 1.3)
    static constexpr int MIN_BBOX_WIDTH = 20;
    static constexpr int MIN_BBOX_HEIGHT = 20;
    
    explicit SoftwareAITracker(QObject* parent = nullptr);
    ~SoftwareAITracker() override;
    
    // ========== 依赖注入 ==========
    void setCameraService(CameraService* service);
    
    // ========== 跟踪配置 ==========
    void setTrackerType(TrackerType type);
    void setVideoSize(const QSize& size);
    void setCameraId(quint8 cameraId);
    void setCurrentZoom(float zoom);
    
    // ========== 云台控制配置 ==========
    void setControlMode(GimbalControlMode mode);
    void setAngleLimits(float minYaw, float maxYaw, float minPitch, float maxPitch);
    void setFovTable(const QVector<FovCalibrationPoint>& table);
    void setDeadZonePixels(int pixels);
    void setSlewRateLimit(float degPerFrame);
    void setSmoothingFactor(float alpha);
    void setProportionalGain(float kpYaw, float kpPitch);
    void setAckTimeoutMs(int ms);
    void setAckFailFallbackCount(int count);
    void setSoftMargin(float margin);
    
    // ========== 生命周期 ==========
    bool initialize();
    void shutdown();
    
    /**
     * @brief 开始跟踪
     * @param bbox 目标边界框（视频坐标系）
     * @return 成功返回true，失败返回false
     * 
     * 验证规则（Requirements: 1.3, 1.4, 1.5）：
     * - 边界框宽度和高度必须 >= 20像素
     * - 超出视频边界的部分会被裁剪
     * - 裁剪后面积必须为正
     */
    bool startTracking(const QRectF& bbox);
    
    /**
     * @brief 开始跟踪（带初始帧）
     * @param bbox 目标边界框（视频坐标系）
     * @param frame 用户框选时的视频帧
     * @return 成功返回true，失败返回false
     * 
     * 【推荐使用】此方法确保跟踪器使用用户框选时的画面初始化，
     * 避免因帧延迟导致的目标漂移问题。
     */
    bool startTrackingWithFrame(const QRectF& bbox, const QImage& frame);
    
    /**
     * @brief 缓存当前帧用于跟踪初始化
     * @param frame 当前视频帧
     * 
     * 在用户开始框选时调用，确保跟踪器使用正确的帧初始化
     */
    void cacheInitFrame(const QImage& frame);
    
    bool stopTracking();
    
    // ========== 状态查询 ==========
    AITrackingState getState() const;
    bool isTracking() const;
    GimbalControlMode currentControlMode() const;
    float currentYaw() const;
    float currentPitch() const;
    QRectF currentTrackingBox() const;
    
    // ========== 边界框处理（用于测试） ==========
    /**
     * @brief 验证边界框是否有效
     * @param bbox 边界框
     * @return 有效返回true
     * Requirements: 1.3
     */
    static bool validateBbox(const QRectF& bbox);
    
    /**
     * @brief 裁剪边界框到视频帧范围内
     * @param bbox 原始边界框
     * @param frameSize 视频帧尺寸
     * @return 裁剪后的边界框
     * Requirements: 1.4
     */
    static QRectF clipBboxToFrame(const QRectF& bbox, const QSize& frameSize);
    
    // ========== FOV和角度计算（用于测试） ==========
    /**
     * @brief 获取指定变焦倍数的FOV值（线性插值）
     * @param zoom 变焦倍数
     * @param horizontal true返回水平FOV，false返回垂直FOV
     * @return FOV角度（度）
     * Requirements: 6.5
     */
    float getFovForZoom(float zoom, bool horizontal) const;
    
    /**
     * @brief 计算像素偏移对应的角度误差
     * @param pixelOffsetX 水平像素偏移（相对于画面中心）
     * @param pixelOffsetY 垂直像素偏移（相对于画面中心）
     * @param frameWidth 画面宽度
     * @param frameHeight 画面高度
     * @param zoom 当前变焦倍数
     * @param outYawError 输出：Yaw角度误差（度）
     * @param outPitchError 输出：Pitch角度误差（度）
     * Requirements: 3.1
     */
    void calculateAngleError(float pixelOffsetX, float pixelOffsetY,
                            int frameWidth, int frameHeight, float zoom,
                            float& outYawError, float& outPitchError) const;
    
public slots:
    /**
     * @brief 处理视频帧（跟踪器线程，由frameReady信号触发）
     */
    void processFrame(const QImage& frame);
    
    /**
     * @brief 姿态反馈（从0x0E ACK或0x0D查询）
     */
    void onAttitudeFeedback(float pitch, float yaw, float roll);
    
    /**
     * @brief ACK超时处理
     */
    void onAckTimeout();
    
signals:
    void trackingTargetUpdated(const RCS::AITrackingTargetInfo& target);
    void trackingStateChanged(RCS::AITrackingState state);
    void trackingLost();
    void errorOccurred(const QString& error);
    void gimbalLimitReached(bool yawLimit, bool pitchLimit);
    void controlModeChanged(GimbalControlMode newMode);
    
    // 云台控制请求（发给CameraService）
    void requestSetGimbalAttitude(quint8 cameraId, float pitch, float yaw);
    void requestSetGimbalSpeed(quint8 cameraId, float panSpeed, float tiltSpeed);

    
private:
    // ========== 跟踪相关 ==========
    void setState(AITrackingState newState);
    void resetTracker();
    cv::Mat qImageToMat(const QImage& image);
    
    /**
     * @brief 使用指定帧初始化跟踪器
     * @param frame 用于初始化的视频帧
     * @return 成功返回true
     */
    bool initializeTrackerWithFrame(const QImage& frame);
    
    // ========== 云台控制相关 ==========
    void calculateAndSendGimbalCommand(const QRectF& targetBox);
    float interpolateFov(float zoom, bool horizontal) const;
    bool isInDeadZone(const QPointF& targetCenter) const;
    void applyAngleLimits(float& yaw, float& pitch, LimitStatus& status);
    void switchToVelocityMode();
    void switchToAngleMode();
    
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
    
    // 云台控制模式
    GimbalControlMode m_controlMode = GimbalControlMode::AnglePreferred;
    
    // 当前姿态（从ACK更新）
    float m_yawCur = 0.0f;
    float m_pitchCur = 0.0f;
    float m_rollCur = 0.0f;
    float m_currentZoom = 1.0f;
    
    // 上一帧目标角（用于限速和平滑）
    float m_yawPrev = 0.0f;
    float m_pitchPrev = 0.0f;
    
    // 角度限位 (根据实际云台范围: Yaw -125°~+135°, Pitch -155°~+90°)
    // 注意：Pitch范围跨越±180°不连续点（上90° → 中180° → 下-180°到-155°）
    float m_minYaw = -125.0f;
    float m_maxYaw = 135.0f;
    float m_minPitch = -155.0f;
    float m_maxPitch = 90.0f;
    float m_softMargin = 5.0f;
    
    // FOV标定表 (A8mini 1倍: 水平81°, 垂直~52°, 最大5倍变焦)
    QVector<FovCalibrationPoint> m_fovTable = {
        {1.0f, 81.0f, 52.0f},
        {5.0f, 16.2f, 10.4f}
    };
    
    // 控制参数
    int m_deadZonePx = 50;
    float m_slewRate = 3.0f;
    float m_smoothAlpha = 0.7f;
    float m_kpYaw = 0.8f;
    float m_kpPitch = 0.8f;
    
    // ACK超时与回退
    int m_ackTimeoutMs = 120;
    int m_ackFailFallbackCount = 5;
    int m_lostAckCount = 0;
    QElapsedTimer m_lastAckTimer;
    
    // 帧率限制（避免处理过多帧导致UI卡顿）
    QElapsedTimer m_lastFrameTimer;
    static constexpr int MIN_FRAME_INTERVAL_MS = 50;  // 最多20fps处理
    
    // 速度模式（回退用）
    float m_lastPanSpeed = 0.0f;
    float m_lastTiltSpeed = 0.0f;
    
    mutable QMutex m_mutex;
};

} // namespace RCS

Q_DECLARE_METATYPE(RCS::GimbalControlMode)
Q_DECLARE_METATYPE(RCS::FovCalibrationPoint)

#endif // RCS_SOFTWARE_AI_TRACKER_H
