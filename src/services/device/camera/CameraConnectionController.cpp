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

void CameraConnectionController::setAttitudeStreamFreq(int freq)
{
    m_attitudeStreamFreq = freq;
    m_attitudeStreamEnabled = (freq > 0);
    qDebug() << TAG << "姿态流配置: freq=" << freq 
             << "enabled=" << m_attitudeStreamEnabled
             << "相机:" << m_cameraId;
}

// ==================== 心跳控制 ====================

void CameraConnectionController::startHeartbeat()
{
    // 如果已有定时器，先停止
    stopHeartbeat();
    
    // 创建重连定时器（用于离线时尝试重连）
    m_heartbeatTimer = new QTimer(this);
    m_heartbeatTimer->setInterval(m_config.heartbeatOfflineMs);
    
    // 连接定时器信号
    connect(m_heartbeatTimer, &QTimer::timeout, this, &CameraConnectionController::onReconnectTimer);
    
    // 启动定时器
    m_heartbeatTimer->start();
    
    // 立即触发第一次探测
    onReconnectTimer();
    
    qDebug() << TAG << "重连定时器已启动，相机:" << m_cameraId
             << "间隔:" << m_config.heartbeatOfflineMs << "ms";
}

void CameraConnectionController::stopHeartbeat()
{
    if (m_heartbeatTimer) {
        m_heartbeatTimer->stop();
        delete m_heartbeatTimer;
        m_heartbeatTimer = nullptr;
        
        qDebug() << TAG << "重连定时器已停止，相机:" << m_cameraId;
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
    
    // 检查是否需要更新连接状态
    if (m_connectionState != CameraConnectionState::Online) {
        // 收到响应，相机上线
        setConnectionState(CameraConnectionState::Online);
        
        qDebug() << TAG << "收到UDP响应，相机上线:" << m_cameraId;
        
        if (m_logManager) {
            m_logManager->logDevice(QString::number(m_cameraId), "camera", "connection_online",
                                   LogLevel::Info, "相机连接正常，相机在线");
        }
        
        // 相机上线后，停止重连定时器（依赖姿态流保持连接）
        if (m_attitudeStreamEnabled) {
            stopHeartbeat();
            qDebug() << TAG << "相机上线，姿态流模式，停止重连定时器:" << m_cameraId;
        }
        
        emit cameraOnline();
    }
    
    // 启动连接超时检测定时器（如果还没启动）
    startTimeoutChecker();
}

void CameraConnectionController::onVideoFrameReceived()
{
    m_lastVideoFrameTime = QDateTime::currentDateTime();
    
    // 收到帧后重置超时状态
    if (m_videoFrameTimeoutTriggered) {
        m_videoFrameTimeoutTriggered = false;
        qDebug() << TAG << "视频帧恢复，重置超时状态:" << m_cameraId;
    }
}

void CameraConnectionController::resetVideoFrameTime()
{
    m_lastVideoFrameTime = QDateTime();  // 清空，视频流启动后会自动设置
    m_videoFrameTimeoutTriggered = false;
    qDebug() << TAG << "视频帧时间戳已重置:" << m_cameraId;
}

// ==================== 定时器回调 ====================

void CameraConnectionController::onReconnectTimer()
{
    // 发送心跳请求信号（通知外部）
    emit heartbeatRequired();
    
    // 尝试发送0x25启用姿态流（如果配置了）
    if (m_attitudeStreamEnabled && m_commandController) {
        bool sent = m_commandController->setAttitudeStreamFreq(m_attitudeStreamFreq);
        if (sent) {
            qDebug() << TAG << "发送0x25姿态流请求，相机:" << m_cameraId
                     << "freq=" << m_attitudeStreamFreq;
        } else {
            m_probeFailureCount++;
            qDebug() << TAG << "发送0x25失败，相机:" << m_cameraId
                     << "失败次数:" << m_probeFailureCount;
        }
    } else if (m_commandController) {
        // 传统模式：发送0x0D查询
        bool sent = m_commandController->requestGimbalAttitude();
        if (sent) {
            qDebug() << TAG << "发送0x0D心跳，相机:" << m_cameraId;
        } else {
            m_probeFailureCount++;
            qDebug() << TAG << "发送0x0D失败，相机:" << m_cameraId
                     << "失败次数:" << m_probeFailureCount;
        }
    } else {
        m_probeFailureCount++;
    }
    
    // 检查是否连续失败过多
    if (m_probeFailureCount >= m_config.maxHeartbeatFailures) {
        if (m_connectionState != CameraConnectionState::Offline) {
            setConnectionState(CameraConnectionState::Offline);
            
            qWarning() << TAG << "连续探测失败，相机离线:" << m_cameraId
                       << "失败次数:" << m_probeFailureCount;
            
            if (m_logManager) {
                m_logManager->logDevice(QString::number(m_cameraId), "camera", "probe_failed",
                                       LogLevel::Warning,
                                       QString("连续探测失败%1次，相机离线").arg(m_probeFailureCount));
            }
        }
    } else if (m_probeFailureCount > 0 && m_connectionState == CameraConnectionState::Offline) {
        // 正在探测中
        setConnectionState(CameraConnectionState::Probing);
        qDebug() << TAG << "相机探测中:" << m_cameraId;
    }
}

void CameraConnectionController::onTimeoutChecker()
{
    // 检查姿态数据是否超时（用于判断连接是否断开）
    if (m_lastUdpResponseTime.isNull()) {
        return;
    }
    
    qint64 msSinceLastResponse = m_lastUdpResponseTime.msecsTo(QDateTime::currentDateTime());
    
    if (msSinceLastResponse > m_config.connectionTimeoutMs) {
        // 姿态数据超时，相机可能离线
        if (m_connectionState == CameraConnectionState::Online) {
            setConnectionState(CameraConnectionState::Offline);
            m_probeFailureCount = 0;
            
            qWarning() << TAG << "姿态数据超时，相机离线:" << m_cameraId
                       << "最后响应:" << msSinceLastResponse << "ms前";
            
            if (m_logManager) {
                m_logManager->logDevice(QString::number(m_cameraId), "camera", "attitude_timeout",
                                       LogLevel::Warning,
                                       QString("姿态数据超时（%1ms无数据），相机离线").arg(msSinceLastResponse));
            }
            
            emit cameraOffline();
            
            // 启动重连定时器
            startHeartbeat();
        }
    }
    
    // 检查视频帧超时
    checkVideoFrameTimeout();
}

// ==================== 私有方法 ====================

void CameraConnectionController::startTimeoutChecker()
{
    if (!m_timeoutChecker) {
        m_timeoutChecker = new QTimer(this);
        // 检查间隔为1秒，确保能及时检测到3秒超时
        m_timeoutChecker->setInterval(1000);
        connect(m_timeoutChecker, &QTimer::timeout, this, &CameraConnectionController::onTimeoutChecker);
    }
    
    if (!m_timeoutChecker->isActive()) {
        m_timeoutChecker->start();
        qDebug() << TAG << "超时检测器已启动，相机:" << m_cameraId
                 << "间隔:" << m_timeoutChecker->interval() << "ms";
    }
}

void CameraConnectionController::stopTimeoutChecker()
{
    if (m_timeoutChecker) {
        m_timeoutChecker->stop();
        delete m_timeoutChecker;
        m_timeoutChecker = nullptr;
        qDebug() << TAG << "超时检测器已停止，相机:" << m_cameraId;
    }
}

void CameraConnectionController::checkVideoFrameTimeout()
{
    // 如果从未收到过视频帧，跳过检查
    if (m_lastVideoFrameTime.isNull()) {
        return;
    }
    
    // 如果已经触发过超时，不再重复触发（等待重置）
    if (m_videoFrameTimeoutTriggered) {
        return;
    }
    
    qint64 msSinceLastFrame = m_lastVideoFrameTime.msecsTo(QDateTime::currentDateTime());
    
    if (msSinceLastFrame > m_config.videoFrameTimeoutMs) {
        m_videoFrameTimeoutTriggered = true;  // 标记已触发，避免重复
        
        qWarning() << TAG << "视频帧超时，相机:" << m_cameraId
                   << "最后帧:" << msSinceLastFrame << "ms前"
                   << "将请求重连";
        
        if (m_logManager) {
            m_logManager->logDevice(QString::number(m_cameraId), "camera", "video_frame_timeout",
                                   LogLevel::Warning,
                                   QString("视频帧超时（%1ms无帧），请求重连").arg(msSinceLastFrame));
        }
        
        emit videoFrameTimeout();
        
        // 发出重连请求信号
        emit videoStreamReconnectRequired();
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
    }
}

} // namespace RCS
