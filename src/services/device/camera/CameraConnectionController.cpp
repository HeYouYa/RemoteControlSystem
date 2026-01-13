#include "CameraConnectionController.h"
#include "CameraCommandController.h"
#include "../../../application/log/LogManager.h"

#include <QDebug>

namespace RCS {

static const char* TAG = "[CameraConnectionController]";

// ==================== 构造/析构 ====================

CameraConnectionController::CameraConnectionController(quint8 cameraId, QObject* parent)
    : QObject(parent)
    , m_cameraId(cameraId)
{
    qDebug() << TAG << "创建连接控制器，相机ID:" << cameraId;
}

CameraConnectionController::~CameraConnectionController()
{
    stopHeartbeat();
    qDebug() << TAG << "销毁连接控制器，相机ID:" << m_cameraId;
}

// ==================== 依赖注入 ====================

void CameraConnectionController::setCommandController(CameraCommandController* controller)
{
    m_commandController = controller;
}

// ==================== 配置 ====================

void CameraConnectionController::setConfig(const Config& config)
{
    m_config = config;
}

// ==================== 心跳控制 ====================

void CameraConnectionController::startHeartbeat()
{
    // 如果已有定时器，先停止
    stopHeartbeat();
    
    // 创建心跳定时器（初始状态为离线，使用较短间隔快速探测）
    m_heartbeatTimer = new QTimer(this);
    m_heartbeatTimer->setInterval(m_config.heartbeatOfflineMs);
    
    // 连接定时器信号
    connect(m_heartbeatTimer, &QTimer::timeout, this, &CameraConnectionController::onHeartbeatTimer);
    
    // 启动定时器
    m_heartbeatTimer->start();
    
    // 立即触发第一次心跳
    onHeartbeatTimer();
    
    qDebug() << TAG << "心跳已启动，相机:" << m_cameraId
             << "间隔:" << m_config.heartbeatOfflineMs << "ms（离线模式）";
}

void CameraConnectionController::stopHeartbeat()
{
    if (m_heartbeatTimer) {
        m_heartbeatTimer->stop();
        delete m_heartbeatTimer;
        m_heartbeatTimer = nullptr;
        
        qDebug() << TAG << "心跳已停止，相机:" << m_cameraId;
    }
}

bool CameraConnectionController::isHeartbeatRunning() const
{
    return m_heartbeatTimer && m_heartbeatTimer->isActive();
}

// ==================== 响应更新 ====================

void CameraConnectionController::onUdpResponseReceived()
{
    m_lastUdpResponseTime = QDateTime::currentDateTime();
    m_probeFailureCount = 0;  // 重置失败计数
    
    // 更新连接状态
    updateConnectionState();
}

void CameraConnectionController::onVideoFrameReceived()
{
    m_lastVideoFrameTime = QDateTime::currentDateTime();
}

// ==================== 定时器回调 ====================

void CameraConnectionController::onHeartbeatTimer()
{
    // 发送心跳请求信号
    emit heartbeatRequired();
    
    // 如果命令控制器可用，通过它发送心跳（姿态查询）
    if (m_commandController) {
        bool sent = m_commandController->requestGimbalAttitude();
        if (!sent) {
            m_probeFailureCount++;
            qDebug() << TAG << "心跳发送失败，相机:" << m_cameraId
                     << "失败次数:" << m_probeFailureCount;
        } else {
            qDebug() << TAG << "心跳已发送，相机:" << m_cameraId;
        }
    } else {
        m_probeFailureCount++;
    }
    
    // 更新连接状态
    updateConnectionState();
    
    // 检查视频帧超时
    checkVideoFrameTimeout();
}

// ==================== 状态管理 ====================

void CameraConnectionController::updateConnectionState()
{
    CameraConnectionState oldState = m_connectionState;
    
    // 检查UDP响应超时
    if (!m_lastUdpResponseTime.isNull()) {
        qint64 msSinceLastResponse = m_lastUdpResponseTime.msecsTo(QDateTime::currentDateTime());
        
        if (msSinceLastResponse > m_config.connectionTimeoutMs) {
            // 相机连接超时，标记为离线
            if (m_connectionState != CameraConnectionState::Offline) {
                setConnectionState(CameraConnectionState::Offline);
                m_probeFailureCount = 0;
                
                qWarning() << TAG << "相机连接超时，相机离线:" << m_cameraId
                           << "最后响应:" << msSinceLastResponse << "ms前";
                
                if (m_logManager) {
                    m_logManager->logDevice(QString::number(m_cameraId), "camera", "connection_timeout",
                                           LogLevel::Warning,
                                           QString("相机连接超时，相机离线（%1ms无响应）").arg(msSinceLastResponse));
                }
                
                // 切换到离线心跳间隔（更频繁，快速发现重新上线）
                if (m_heartbeatTimer) {
                    m_heartbeatTimer->setInterval(m_config.heartbeatOfflineMs);
                    qDebug() << TAG << "切换到离线心跳间隔:" << m_config.heartbeatOfflineMs << "ms";
                }
            }
        } else {
            // 相机响应正常，标记为在线
            if (m_connectionState != CameraConnectionState::Online) {
                CameraConnectionState previousState = m_connectionState;
                setConnectionState(CameraConnectionState::Online);
                m_probeFailureCount = 0;
                
                qDebug() << TAG << "相机响应正常，相机在线:" << m_cameraId;
                
                if (m_logManager) {
                    m_logManager->logDevice(QString::number(m_cameraId), "camera", "connection_online",
                                           LogLevel::Info, "相机连接正常，相机在线");
                }
                
                // 切换到在线心跳间隔（更长，节省资源）
                if (m_heartbeatTimer) {
                    m_heartbeatTimer->setInterval(m_config.heartbeatOnlineMs);
                    qDebug() << TAG << "切换到在线心跳间隔:" << m_config.heartbeatOnlineMs << "ms";
                }
                
                // 相机刚上线时，发出信号
                if (previousState != CameraConnectionState::Online) {
                    qDebug() << TAG << "相机刚上线，发出 cameraOnline 信号:" << m_cameraId;
                    emit cameraOnline();
                }
            }
        }
    } else {
        // 如果从未收到过响应，检查心跳失败次数
        if (m_probeFailureCount >= m_config.maxHeartbeatFailures) {
            // 连续心跳失败，标记为离线
            if (m_connectionState != CameraConnectionState::Offline) {
                setConnectionState(CameraConnectionState::Offline);
                
                qWarning() << TAG << "连续心跳失败，相机离线:" << m_cameraId
                           << "失败次数:" << m_probeFailureCount;
                
                if (m_logManager) {
                    m_logManager->logDevice(QString::number(m_cameraId), "camera", "heartbeat_failed",
                                           LogLevel::Warning,
                                           QString("连续心跳失败%1次，相机离线").arg(m_probeFailureCount));
                }
            }
        } else if (m_probeFailureCount > 0) {
            // 正在检测中
            if (m_connectionState != CameraConnectionState::Probing) {
                setConnectionState(CameraConnectionState::Probing);
                
                qDebug() << TAG << "相机检测中:" << m_cameraId
                         << "失败次数:" << m_probeFailureCount;
            }
        } else {
            // probeFailureCount == 0 且从未收到响应：初始状态
            // 保持Offline状态
            if (m_connectionState != CameraConnectionState::Offline) {
                setConnectionState(CameraConnectionState::Offline);
                
                qDebug() << TAG << "相机初始状态（离线）:" << m_cameraId;
            }
        }
    }
}

void CameraConnectionController::checkVideoFrameTimeout()
{
    // 如果从未收到过视频帧，跳过检查
    if (m_lastVideoFrameTime.isNull()) {
        return;
    }
    
    qint64 msSinceLastFrame = m_lastVideoFrameTime.msecsTo(QDateTime::currentDateTime());
    
    if (msSinceLastFrame > m_config.videoFrameTimeoutMs) {
        qWarning() << TAG << "视频帧超时，相机:" << m_cameraId
                   << "最后帧:" << msSinceLastFrame << "ms前";
        
        if (m_logManager) {
            m_logManager->logDevice(QString::number(m_cameraId), "camera", "video_frame_timeout",
                                   LogLevel::Warning,
                                   QString("视频帧超时（%1ms无帧）").arg(msSinceLastFrame));
        }
        
        emit videoFrameTimeout();
    }
}

void CameraConnectionController::setConnectionState(CameraConnectionState newState)
{
    if (m_connectionState != newState) {
        CameraConnectionState oldState = m_connectionState;
        m_connectionState = newState;
        
        qDebug() << TAG << "连接状态变化:" << m_cameraId
                 << "从" << static_cast<int>(oldState)
                 << "到" << static_cast<int>(newState);
        
        emit connectionStateChanged(newState);
        
        // 发出离线信号
        if (newState == CameraConnectionState::Offline && 
            oldState == CameraConnectionState::Online) {
            emit cameraOffline();
        }
    }
}

} // namespace RCS
