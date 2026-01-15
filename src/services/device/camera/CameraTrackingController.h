#ifndef RCS_CAMERA_TRACKING_CONTROLLER_H
#define RCS_CAMERA_TRACKING_CONTROLLER_H

#include <QObject>
#include <QRectF>
#include <QImage>
#include <QSize>
#include <memory>

#include "../../../common/types/CoreTypes.h"
#include "../../../common/types/AITrackingTypes.h"

namespace RCS {

// 前向声明
class AITrackingService;
class GimbalController;
class LogManager;
class ErrorManager;

/**
 * @brief 相机跟踪控制器
 * 
 * 负责管理单个相机的AI跟踪相关功能：
 * - 跟踪启动/停止
 * - 跟踪状态管理
 * - AI跟踪器注册
 * - 与AITrackingService的协调
 * 
 * 设计原则：
 * - 每个相机一个 CameraTrackingController 实例
 * - 内聚跟踪相关的所有状态和逻辑
 * - CameraService 通过简单接口调用
 */
class CameraTrackingController : public QObject
{
    Q_OBJECT

public:
    /**
     * @brief 跟踪配置
     */
    struct Config {
        QString resolution = "1920x1080";  ///< 视频分辨率
        bool aiEnabled = false;            ///< 是否启用AI跟踪
        AITrackingConfig aiConfig;         ///< AI跟踪配置
    };

    explicit CameraTrackingController(quint8 cameraId, QObject* parent = nullptr);
    ~CameraTrackingController();

    // ==================== 依赖注入 ====================
    void setAITrackingService(AITrackingService* service);
    void setGimbalController(GimbalController* controller);
    void setLogManager(LogManager* manager) { m_logManager = manager; }
    void setErrorManager(ErrorManager* manager) { m_errorManager = manager; }

    // ==================== 配置 ====================
    void setConfig(const Config& config);
    Config config() const { return m_config; }
    void setVideoSize(const QSize& size) { m_videoSize = size; }
    QSize videoSize() const { return m_videoSize; }

    // ==================== 状态查询 ====================
    bool isTracking() const { return m_isTracking; }
    QRectF trackingBox() const { return m_trackingBox; }
    bool hasAITracker() const;

    // ==================== 跟踪控制 ====================
    
    /**
     * @brief 启动跟踪
     * @param bbox 初始边界框
     * @param centerFirst 是否先将目标居中（默认false，居中功能待修复）
     * @return 成功返回true
     */
    bool startTracking(const QRectF& bbox, bool centerFirst = false);

    /**
     * @brief 启动跟踪（带初始帧）
     * @param bbox 初始边界框
     * @param initFrame 初始帧
     * @param centerFirst 是否先将目标居中（默认false，居中功能待修复）
     * @return 成功返回true
     */
    bool startTrackingWithFrame(const QRectF& bbox, const QImage& initFrame, bool centerFirst = false);
    
    /**
     * @brief 停止跟踪
     * @return 成功返回true
     */
    bool stopTracking();

    // ==================== AI跟踪器管理 ====================
    
    /**
     * @brief 注册AI跟踪器
     * @param config AI跟踪配置
     * @return 成功返回true
     */
    bool registerAITracker(const AITrackingConfig& config);
    
    /**
     * @brief 注销AI跟踪器
     */
    void unregisterAITracker();
    
    /**
     * @brief 连接视频帧信号到跟踪器
     * @param videoFrameSignalSource 视频帧信号源对象（通常是 VideoStreamController）
     * 
     * 【性能优化】直接将视频帧信号连接到跟踪器，
     * 避免通过 AITrackingService 中转导致的主线程锁竞争和 QImage 深拷贝。
     */
    void connectVideoFrameSignal(QObject* videoFrameSignalSource);
    
    /**
     * @brief 断开视频帧信号连接
     */
    void disconnectVideoFrameSignal();

signals:
    /**
     * @brief 跟踪状态变化
     * @param isTracking 是否正在跟踪
     */
    void trackingStateChanged(bool isTracking);
    
    /**
     * @brief 跟踪目标更新
     * @param target 跟踪目标信息
     */
    void trackingUpdated(const TrackingTarget& target);
    
    /**
     * @brief 跟踪丢失
     */
    void trackingLost();
    
    /**
     * @brief 跟踪错误
     * @param error 错误信息
     */
    void trackingError(const QString& error);
    
    /**
     * @brief AI跟踪器注册成功
     */
    void aiTrackerRegistered();
    
    /**
     * @brief 需要设置视频输出模式
     * @param mode 输出模式 (2=仅网口输出)
     */
    void videoOutputModeRequired(int mode);

private slots:
    void onAITargetUpdated(quint8 cameraId, const AITrackingTargetInfo& target);
    void onAIStateChanged(quint8 cameraId, AITrackingState state);
    void onAITrackingLost(quint8 cameraId);
    void onAITrackerError(quint8 cameraId, const QString& error);
    
    /**
     * @brief 视频帧过滤槽（防止帧队列积压）
     * @param frame 视频帧
     * 
     * 使用 DirectConnection 连接到视频源，在帧进入队列前检查跟踪器是否可接收。
     * 如果队列已满，丢弃此帧以防止内存积压导致系统卡死。
     */
    void onVideoFrameReceived(const QImage& frame);

private:
    // ==================== 私有方法 ====================
    QSize parseResolution(const QString& resolution) const;
    void connectAISignals();
    void disconnectAISignals();
    
    /**
     * @brief 执行目标居中
     * @param bbox 原始边界框
     * @param adjustedBbox 输出：调整后的边界框
     * @return 成功返回true
     */
    bool performCentering(const QRectF& bbox, QRectF& adjustedBbox);

    // ==================== 成员变量 ====================
    quint8 m_cameraId;
    Config m_config;
    QSize m_videoSize{1920, 1080};
    
    // 跟踪状态
    bool m_isTracking = false;
    QRectF m_trackingBox;
    
    // 依赖
    AITrackingService* m_aiTrackingService = nullptr;
    GimbalController* m_gimbalController = nullptr;
    LogManager* m_logManager = nullptr;
    ErrorManager* m_errorManager = nullptr;
    
    // 信号连接
    QMetaObject::Connection m_targetConn;
    QMetaObject::Connection m_stateConn;
    QMetaObject::Connection m_lostConn;
    QMetaObject::Connection m_errorConn;
    QMetaObject::Connection m_videoFrameConn;  ///< 视频帧过滤器连接
    
    // 帧过滤相关（防止队列积压）
    class SoftwareAITracker* m_cachedSoftwareTracker = nullptr;  ///< 缓存的软件跟踪器指针
    int m_droppedFrameCount = 0;  ///< 丢弃的帧计数（用于监控）
    int m_totalFrameCount = 0;    ///< 总帧计数
};

} // namespace RCS

#endif // RCS_CAMERA_TRACKING_CONTROLLER_H
