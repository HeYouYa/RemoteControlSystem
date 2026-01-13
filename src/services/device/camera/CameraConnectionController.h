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
        int heartbeatOnlineMs = 10000;   ///< 在线时心跳间隔（ms）
        int heartbeatOfflineMs = 3000;   ///< 离线时心跳间隔（ms）
        int connectionTimeoutMs = 15000; ///< 连接超时时间（ms）
        int videoFrameTimeoutMs = 5000;  ///< 视频帧超时时间（ms）
        int maxHeartbeatFailures = 2;    ///< 最大心跳失败次数
    };

    explicit CameraConnectionController(quint8 cameraId, QObject* parent = nullptr);
    ~CameraConnectionController();

    // ==================== 依赖注入 ====================
    void setCommandController(CameraCommandController* controller);
    void setLogManager(LogManager* manager) { m_logManager = manager; }

    // ==================== 配置 ====================
    void setConfig(const Config& config);
    Config config() const { return m_config; }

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
     * @brief 视频帧超时
     */
    void videoFrameTimeout();
    
    /**
     * @brief 需要发送心跳
     * 外部响应此信号发送心跳包
     */
    void heartbeatRequired();

private slots:
    void onHeartbeatTimer();

private:
    // ==================== 私有方法 ====================
    void updateConnectionState();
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
    
    // 心跳定时器
    QTimer* m_heartbeatTimer = nullptr;
    
    // 依赖
    CameraCommandController* m_commandController = nullptr;
    LogManager* m_logManager = nullptr;
};

} // namespace RCS

#endif // RCS_CAMERA_CONNECTION_CONTROLLER_H
