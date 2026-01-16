#ifndef RCS_CAMERA_CONNECTION_CONTROLLER_H
#define RCS_CAMERA_CONNECTION_CONTROLLER_H

#include <QObject>
#include <QTimer>
#include <QDateTime>

#include "../../../common/types/CoreTypes.h"

namespace RCS {

// 前向声明
class CameraCommandController;
class LogManager;

/**
 * @brief 相机连接控制器
 * 
 * 负责管理单个相机的连接状态：
 * - 心跳定时器管理
 * - 连接状态判断 (Offline → Probing → Online)
 * - UDP响应超时检测
 * - 视频帧超时检测
 * 
 * 设计原则：
 * - 每个相机一个 CameraConnectionController 实例
 * - 通过信号通知状态变化
 * - CameraService 负责协调
 */
class CameraConnectionController : public QObject
{
    Q_OBJECT

public:
    /**
     * @brief 连接配置
     */
    struct Config {
        int heartbeatOnlineMs = 10000;   ///< 在线时心跳间隔（ms）- 姿态流模式下不使用
        int heartbeatOfflineMs = 3000;   ///< 离线时重连间隔（ms）
        int connectionTimeoutMs = 3000;  ///< 姿态数据超时时间（ms）- 3秒无数据判定离线
        int videoFrameTimeoutMs = 5000;  ///< 视频帧超时时间（ms）
        int maxHeartbeatFailures = 2;    ///< 最大重连失败次数
    };

    explicit CameraConnectionController(quint8 cameraId, QObject* parent = nullptr);
    ~CameraConnectionController();

    // ==================== 依赖注入 ====================
    void setCommandController(CameraCommandController* controller);
    void setLogManager(LogManager* manager) { m_logManager = manager; }

    // ==================== 配置 ====================
    void setConfig(const Config& config);
    Config config() const { return m_config; }
    
    /**
     * @brief 设置姿态流模式
     * @param freq 姿态流频率 (0=关闭, 1=2Hz, ..., 7=100Hz)
     * 
     * 当启用姿态流时，连接检测依赖0x25推送的数据，
     * 离线时通过定时器周期性发送0x25尝试重连
     */
    void setAttitudeStreamFreq(int freq);
    bool isAttitudeStreamEnabled() const { return m_attitudeStreamEnabled; }
    int attitudeStreamFreq() const { return m_attitudeStreamFreq; }

    // ==================== 状态查询 ====================
    CameraConnectionState connectionState() const { return m_connectionState; }
    QDateTime lastUdpResponseTime() const { return m_lastUdpResponseTime; }
    QDateTime lastVideoFrameTime() const { return m_lastVideoFrameTime; }
    int probeFailureCount() const { return m_probeFailureCount; }

    // ==================== 心跳控制 ====================
    
    /**
     * @brief 启动心跳监测
     */
    void startHeartbeat();
    
    /**
     * @brief 停止心跳监测
     */
    void stopHeartbeat();
    
    /**
     * @brief 心跳是否运行中
     */
    bool isHeartbeatRunning() const;

    // ==================== 响应更新 ====================
    
    /**
     * @brief 记录收到UDP响应
     * 由 CameraService 在收到 UDP 数据时调用
     */
    void onUdpResponseReceived();
    
    /**
     * @brief 记录收到视频帧
     * 由 VideoStreamController 帧回调时调用
     */
    void onVideoFrameReceived();
    
    /**
     * @brief 重置视频帧时间戳
     * 在视频流重新启动时调用，避免旧时间戳导致立即超时
     */
    void resetVideoFrameTime();

signals:
    /**
     * @brief 连接状态变化
     * @param state 新的连接状态
     */
    void connectionStateChanged(CameraConnectionState state);
    
    /**
     * @brief 相机刚上线（从非在线变为在线）
     * 可用于触发设备信息请求
     */
    void cameraOnline();
    
    /**
     * @brief 相机离线
     */
    void cameraOffline();
    
    /**
     * @brief 视频帧超时（首次）
     * 外部响应此信号停止并重连视频流
     */
    void videoFrameTimeout();
    
    /**
     * @brief 请求重连视频流
     * 在视频流超时后自动触发，外部应停止当前流并重新启动
     */
    void videoStreamReconnectRequired();
    
    /**
     * @brief 需要发送心跳
     * 外部响应此信号发送心跳包
     */
    void heartbeatRequired();

private slots:
    void onReconnectTimer();
    void onTimeoutChecker();

private:
    // ==================== 私有方法 ====================
    void startTimeoutChecker();
    void stopTimeoutChecker();
    void checkVideoFrameTimeout();
    void setConnectionState(CameraConnectionState newState);

    // ==================== 成员变量 ====================
    quint8 m_cameraId;
    Config m_config;
    
    // 连接状态
    CameraConnectionState m_connectionState = CameraConnectionState::Offline;
    QDateTime m_lastUdpResponseTime;
    QDateTime m_lastVideoFrameTime;
    int m_probeFailureCount = 0;
    
    // 视频帧超时状态
    bool m_videoFrameTimeoutTriggered = false;  ///< 是否已触发超时（避免重复触发）
    
    // 心跳定时器（用于离线时重连）
    QTimer* m_heartbeatTimer = nullptr;
    
    // 超时检测定时器（用于在线时检测断连）
    QTimer* m_timeoutChecker = nullptr;
    
    // 依赖
    CameraCommandController* m_commandController = nullptr;
    LogManager* m_logManager = nullptr;
    
    // 姿态流配置
    bool m_attitudeStreamEnabled = false;
    int m_attitudeStreamFreq = 0;
};

} // namespace RCS

#endif // RCS_CAMERA_CONNECTION_CONTROLLER_H
