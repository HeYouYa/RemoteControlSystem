#ifndef RCS_CYLINDER_SERVICE_H
#define RCS_CYLINDER_SERVICE_H

#include "../../common/interfaces/IService.h"
#include "../../common/types/CoreTypes.h"
#include "../../core/event/EventBus.h"
#include "../../core/state/StateStore.h"
#include "../../core/command/CommandBus.h"
#include <QObject>
#include <QMap>
#include <QMutex>
#include <QTimer>
#include <QDateTime>
#include <memory>

namespace RCS {

// 前向声明
class LogService;
class ErrorManager;

/**
 * @brief 油缸服务
 * 
 * 负责管理所有油缸设备，处理油缸控制命令，
 * 管理油缸状态，发布油缸事件。
 */
class CylinderService : public QObject
{
    Q_OBJECT
    
public:
    explicit CylinderService(QObject* parent = nullptr);
    ~CylinderService();
    
    // ========== 服务接口 ==========
    bool initialize();
    void shutdown();
    QString name() const { return "CylinderService"; }
    
    // ========== 依赖注入 ==========
    void setEventBus(IEventBus* eventBus);
    void setStateStore(IStateStore* stateStore);
    void setCommandBus(ICommandBus* commandBus);
    void setLogService(LogService* logService);
    void setErrorManager(ErrorManager* errorManager);
    
    /**
     * @brief 设置串口连接ID
     * @param connectionId 串口连接ID
     */
    void setSerialConnection(const QString& connectionId);
    
    // ========== 油缸管理 ==========
    /**
     * @brief 注册油缸
     * @param cylinderId 油缸ID (1-6)
     * @param params 油缸参数
     * @return 成功返回true
     */
    bool registerCylinder(quint8 cylinderId, const CylinderParams& params);
    
    /**
     * @brief 注销油缸
     */
    void unregisterCylinder(quint8 cylinderId);
    
    /**
     * @brief 获取所有已注册油缸ID
     */
    QList<quint8> getAllCylinderIds() const;
    
    /**
     * @brief 检查油缸是否已注册
     */
    bool isCylinderRegistered(quint8 cylinderId) const;
    
    // ========== 油缸控制 ==========
    /**
     * @brief 伸出油缸
     * @param cylinderId 油缸ID
     * @return 成功返回true
     */
    bool extendCylinder(quint8 cylinderId);
    
    /**
     * @brief 缩回油缸
     * @param cylinderId 油缸ID
     * @return 成功返回true
     */
    bool retractCylinder(quint8 cylinderId);
    
    /**
     * @brief 停止油缸
     * @param cylinderId 油缸ID
     * @return 成功返回true
     */
    bool stopCylinder(quint8 cylinderId);
    
    // ========== 状态查询 ==========
    /**
     * @brief 获取油缸状态
     */
    CylinderStateEnum getCylinderState(quint8 cylinderId) const;
    
    /**
     * @brief 获取油缸参数
     */
    CylinderParams getCylinderParams(quint8 cylinderId) const;
    
    /**
     * @brief 获取油缸位置
     */
    float getCylinderPosition(quint8 cylinderId) const;
    
    /**
     * @brief 检查油缸是否有传感器
     */
    bool hasSensor(quint8 cylinderId) const;
    
    // ========== 配置管理 ==========
    /**
     * @brief 重新加载油缸配置（用于 UI 保存配置后同步）
     * @param configPath 配置文件路径，为空则使用上次路径
     * @return 是否成功
     */
    bool reloadCylinderConfigs();
    
signals:
    /**
     * @brief 油缸状态变化信号
     */
    void cylinderStateChanged(quint8 cylinderId, quint8 state);
    
    /**
     * @brief 油缸位置变化信号（仅带传感器油缸）
     */
    void cylinderPositionChanged(quint8 cylinderId, float position);
    
    /**
     * @brief 油缸错误信号
     */
    void cylinderError(quint8 cylinderId, const QString& error);
    
    /**
     * @brief 油缸超时信号
     */
    void cylinderTimeout(quint8 cylinderId);
    
private slots:
    /**
     * @brief 处理串口数据接收事件
     */
    void onSerialDataReceived(const QString& connectionId, const CommunicationMessage& message);
    
    /**
     * @brief 处理串口数据发送事件
     */
    void onSerialDataSent(std::shared_ptr<IEvent> event);
    
    /**
     * @brief 超时检测定时器
     */
    void onTimeoutCheck();
    
private:
    /**
     * @brief 油缸运行时状态
     */
    struct CylinderRuntimeState {
        CylinderParams params;              // 油缸参数
        CylinderStateEnum currentState;     // 当前状态（协议层）
        CylinderStatus cylinderStatus;      // 油缸状态（业务层）
        float currentPosition;              // 当前位置 (mm)
        QDateTime lastUpdateTime;           // 最后更新时间
        QDateTime operationStartTime;       // 操作开始时间
        QString lastError;                  // 最后错误信息
        int consecutiveErrors;              // 连续错误计数
        bool isOperating;                   // 是否正在运行
        
        CylinderRuntimeState() {
            currentState = CylinderStateEnum::IDLE;
            cylinderStatus = CylinderStatus::Disconnected;
            currentPosition = 0.0f;
            lastUpdateTime = QDateTime::currentDateTime();
            operationStartTime = QDateTime();
            consecutiveErrors = 0;
            isOperating = false;
        }
    };
    
    // ========== 内部方法 ==========
    /**
     * @brief 发送油缸控制命令
     */
    bool sendCylinderCommand(quint8 cylinderId, CylinderControlType controlType);
    
    /**
     * @brief 解析油缸反馈数据
     */
    void parseCylinderFeedback(quint8 cylinderId, const QByteArray& data);
    
    /**
     * @brief 发布油缸状态变化事件
     */
    void publishCylinderStateChanged(quint8 cylinderId);
    
    /**
     * @brief 发布油缸位置变化事件
     */
    void publishCylinderPositionChanged(quint8 cylinderId);
    
    /**
     * @brief 发布油缸错误事件
     */
    void publishCylinderError(quint8 cylinderId, const QString& error);
    
    /**
     * @brief 更新StateStore中的油缸状态
     */
    void updateStateStore(quint8 cylinderId);
    
    /**
     * @brief 检查操作超时
     */
    void checkOperationTimeout(quint8 cylinderId);
    
    /**
     * @brief 更新油缸状态（CylinderStatus）
     */
    void updateCylinderStatus(quint8 cylinderId);
    
    /**
     * @brief 检查油缸是否连接
     */
    bool isCylinderConnected(quint8 cylinderId) const;
    
    /**
     * @brief 获取油缸状态（CylinderStatus）
     */
    CylinderStatus getCylinderStatus(quint8 cylinderId) const;
    
    // ========== 依赖项 ==========
    IEventBus* m_eventBus;
    IStateStore* m_stateStore;
    ICommandBus* m_commandBus;
    LogService* m_logService;
    ErrorManager* m_errorManager;
    
    // ========== 连接超时常量 ==========
    static constexpr int CONNECTION_TIMEOUT_MS = 3000;  // 连接超时（3秒）
    
    // ========== 油缸状态管理 ==========
    QMap<quint8, CylinderRuntimeState> m_cylinders;  // cylinderId -> State
    mutable QMutex m_mutex;                          // 线程安全
    
    // ========== 通信和配置 ==========
    QString m_serialConnectionId;                    // 串口连接ID
    
    // 事件订阅ID
    QString m_dataSentSubscriptionId;
    
    // 待确认的发送请求（messageId -> cylinderId）
    QMap<QString, quint8> m_pendingSends;
    
    // ========== 超时检测 ==========
    QTimer* m_timeoutCheckTimer;                     // 超时检测定时器
    static constexpr int TIMEOUT_CHECK_INTERVAL = 100;  // 检测间隔(ms)

    // ====== 设备侧节流/合并（油缸）======
    QTimer m_flushTimer;                               // 批量刷新定时器（默认~60Hz）
    QMap<quint8, float> m_pendingPositions;            // 等待发布的最新位置（有传感器）
    QMap<quint8, quint8> m_pendingStates;              // 等待发布的最新状态
    QMap<quint8, QDateTime> m_lastPublishTime;         // 单缸最小发布间隔控制
    static constexpr int FLUSH_INTERVAL_MS = 16;       // 刷新周期
    static constexpr int MIN_PUBLISH_INTERVAL_MS = 20; // 最小发布间隔
    static constexpr float MIN_POSITION_DELTA = 0.1f;  // 位置变化阈值（mm）
    void startFlushTimer();
    void stopFlushTimer();
    void flushPending();
};

} // namespace RCS

#endif // RCS_CYLINDER_SERVICE_H
