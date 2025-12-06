#ifndef RCS_HARDWARE_AI_TRACKER_H
#define RCS_HARDWARE_AI_TRACKER_H

#include <QObject>
#include <QMutex>
#include <QTimer>
#include <QLoggingCategory>
#include "../../common/types/AITrackingTypes.h"

Q_DECLARE_LOGGING_CATEGORY(hardwareAITracker)

namespace RCS {

// 前向声明
class CommunicationService;

/**
 * @brief 硬件AI跟踪器
 * 
 * 与思翼AI跟踪模块II通信，实现目标跟踪功能。
 * 
 * 主要职责：
 * 1. 通过UDP与AI模块通信
 * 2. 发送跟踪目标命令
 * 3. 接收并解析跟踪坐标流数据
 * 4. 管理跟踪状态
 * 
 * Requirements: 2.1, 6.1, 6.2
 */
class HardwareAITracker : public QObject
{
    Q_OBJECT
    
public:
    explicit HardwareAITracker(QObject* parent = nullptr);
    ~HardwareAITracker() override;
    
    // ========== 依赖注入 ==========
    void setCommunicationService(CommunicationService* service);
    
    // ========== 生命周期管理 ==========
    bool initialize(const QString& aiModuleIp, quint16 aiModulePort);
    void shutdown();
    
    // ========== 跟踪控制 ==========
    bool startTracking(const QRectF& bbox);
    bool stopTracking();
    bool enableTrackingStream(bool enable);
    
    // ========== 状态查询 ==========
    AITrackingState getState() const;
    AITrackingTargetInfo getCurrentTarget() const;
    bool isInitialized() const;
    bool isConnected() const;
    
signals:
    void trackingTargetUpdated(const RCS::AITrackingTargetInfo& target);
    void trackingStateChanged(RCS::AITrackingState state);
    void trackingLost();
    void errorOccurred(const QString& error);
    void connectionStateChanged(bool connected);

private slots:
    void onAIModuleDataReceived(const QString& connectionId, const QByteArray& data);
    void onTimeoutCheck();

private:
    bool sendCommand(const QByteArray& command);
    void processPacket(const QByteArray& packet);
    void setState(AITrackingState newState);
    void resetTimeoutTimer();
    
    CommunicationService* m_commService = nullptr;
    QString m_connectionId;
    QString m_aiCallbackId;
    
    QString m_aiModuleIp;
    quint16 m_aiModulePort = 37260;
    
    quint16 m_sequenceNumber = 0;
    AITrackingState m_state = AITrackingState::Idle;
    AITrackingTargetInfo m_currentTarget;
    
    bool m_initialized = false;
    bool m_connected = false;
    bool m_streamEnabled = false;
    
    QTimer* m_timeoutTimer = nullptr;
    static constexpr int TIMEOUT_MS = 5000;
    
    mutable QMutex m_mutex;
    QByteArray m_receiveBuffer;
};

} // namespace RCS

#endif // RCS_HARDWARE_AI_TRACKER_H
