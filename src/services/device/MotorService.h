#ifndef RCS_MOTOR_SERVICE_H
#define RCS_MOTOR_SERVICE_H

#include "../../common/interfaces/IService.h"
#include "../../common/types/CoreTypes.h"
#include "../../core/event/EventBus.h"
#include "../../core/state/StateStore.h"
#include "../../core/command/CommandBus.h"
#include <QObject>
#include <QMap>
#include <QMutex>
#include <QTimer>
#include <memory>

namespace RCS {

/**
 * @brief 电机服务
 * 
 * 负责管理所有电机设备，处理电机控制命令，
 * 管理电机状态，发布电机事件。
 */
class MotorService : public QObject
{
    Q_OBJECT
    
public:
    explicit MotorService(QObject* parent = nullptr);
    ~MotorService();
    
    // 服务接口
    bool initialize();
    void shutdown();
    QString name() const { return "MotorService"; }
    
    /**
     * @brief 设置依赖
     */
    void setEventBus(IEventBus* eventBus);
    void setStateStore(IStateStore* stateStore);
    void setCommandBus(ICommandBus* commandBus);
    void setLogService(class LogService* logService);
    void setErrorManager(class ErrorManager* errorManager);
    
    /**
     * @brief 设置串口连接ID
     * @param connectionId 串口连接ID
     */
    void setSerialConnection(const QString& connectionId);
    
    /**
     * @brief 注册电机
     * @param motorId 电机ID (1-6)
     * @param params 电机参数
     * @return 成功返回true
     */
    bool registerMotor(quint8 motorId, const MotorParams& params);
    
    /**
     * @brief 注销电机
     */
    void unregisterMotor(quint8 motorId);
    
    /**
     * @brief 控制电机
     * @param motorId 电机ID
     * @param controlType 控制类型
     * @param value 控制值
     * @return 成功返回true
     */
    bool controlMotor(quint8 motorId, MotorControlType controlType, qint16 value);
    
    /**
     * @brief 停止电机
     */
    bool stopMotor(quint8 motorId);
    
    /**
     * @brief 校准电机
     */
    bool calibrateMotor(quint8 motorId);
    
    /**
     * @brief 获取电机状态
     */
    MotorInfo getMotorState(quint8 motorId) const;
    
    /**
     * @brief 获取电机状态枚举
     */
    RCS::MotorStatus getMotorStatus(quint8 motorId) const;
    
    /**
     * @brief 获取电机参数
     */
    MotorParams getMotorParams(quint8 motorId) const;
    
    /**
     * @brief 获取所有已注册电机ID
     */
    QList<quint8> getAllMotorIds() const;
    
    /**
     * @brief 检查电机是否已注册
     */
    bool isMotorRegistered(quint8 motorId) const;
    
    /**
     * @brief 重新加载电机配置（用于 UI 保存配置后同步）
     * @param configPath 配置文件路径，为空则使用上次路径
     * @return 是否成功
     * @note 会重新读取 device_config.json 并更新所有已注册电机的参数
     */
    bool reloadMotorConfigs();
    
signals:
    /**
     * @brief 电机状态变化信号
     */
    void motorStateChanged(quint8 motorId, const MotorInfo& info);
    
    /**
     * @brief 电机错误信号
     */
    void motorError(quint8 motorId, const QString& error);
    
    /**
     * @brief 电机校准完成信号
     */
    void motorCalibrated(quint8 motorId, bool success);
    
private slots:
    /**
     * @brief 处理串口数据接收事件
     */
    void onSerialDataReceived(const QString& connectionId, const CommunicationMessage& message);
    
    /**
     * @brief 处理串口数据发送事件
     */
    void onSerialDataSent(std::shared_ptr<IEvent> event);
    
private:
    /**
     * @brief 电机状态信息
     */
    struct MotorState {
        MotorParams params;        // 电机参数
        MotorInfo currentInfo;     // 当前状态
        QDateTime lastUpdateTime;  // 最后更新时间
        bool isCalibrating;        // 是否正在校准
        MotorStatus motorStatus;  // 电机状态枚举
        
        MotorState() {
            isCalibrating = false;
            lastUpdateTime = QDateTime::currentDateTime();
            motorStatus = MotorStatus::Disconnected;
        }
    };
    
    /**
     * @brief 发送电机控制数据单元
     */
    bool sendMotorDataUnit(quint8 motorId, const QByteArray& dataUnit);
    
    /**
     * @brief 解析电机反馈数据
     */
    void parseMotorFeedback(quint8 motorId, const QByteArray& data);
    
    /**
     * @brief 发布电机状态变化事件
     */
    void publishMotorStateChanged(quint8 motorId, const MotorInfo& info);
    
    /**
     * @brief 发布电机错误事件
     */
    void publishMotorError(quint8 motorId, const QString& error);
    
    /**
     * @brief 更新StateStore中的电机状态
     */
    void updateStateStore(quint8 motorId);
    
    /**
     * @brief 安全限制检查（简化版）
     */
    qint16 checkSpeedLimit(quint8 motorId, qint16 speed);
    qint16 checkPositionLimit(quint8 motorId, qint16 position);
    quint8 checkTorqueLimit(quint8 motorId, quint8 torque);
    void checkTemperatureProtection(quint8 motorId, qint8 temperature);
    
    /**
     * @brief 更新电机状态枚举
     * @param motorId 电机ID
     * @param info 电机信息
     * @return 更新后的状态
     */
    MotorStatus updateMotorStatus(quint8 motorId, const MotorInfo& info);
    
    /**
     * @brief 检查电机连接状态（基于超时）
     * @param motorId 电机ID
     * @return 是否连接
     */
    bool isMotorConnected(quint8 motorId) const;
    
    // 依赖项
    IEventBus* m_eventBus;
    IStateStore* m_stateStore;
    ICommandBus* m_commandBus;
    class LogService* m_logService;
    class ErrorManager* m_errorManager;
    
    // 电机状态管理
    QMap<quint8, MotorState> m_motors;  // motorId -> MotorState
    mutable QMutex m_mutex;             // 线程安全
    
    // 串口连接ID（用于发送数据）
    QString m_serialConnectionId;
    
    // 事件订阅ID
    QString m_dataSentSubscriptionId;
    
    // 待确认的发送请求（messageId -> motorId）
    QMap<QString, quint8> m_pendingSends;

    // ====== 设备侧节流/合并（限频+合并，减少总线与存储压力）======
    QTimer m_flushTimer;                          // 批量刷新定时器
    QMap<quint8, MotorInfo> m_pendingInfos;       // 等待发布的最新电机状态（last-write-wins）
    QMap<quint8, MotorInfo> m_lastPublishedInfo;  // 上次发布的状态（用于变化检测）
    QMap<quint8, QDateTime> m_lastPublishTime;    // 上次发布时间（用于低频限流）
    static constexpr int FLUSH_INTERVAL_MS = 50;  // 刷新周期改为50ms，~20Hz
    static constexpr int MIN_PUBLISH_INTERVAL_MS = 100; // 最小发布间隔改为100ms，~10Hz
    static constexpr double SIGNIFICANT_CHANGE_THRESHOLD = 2.0; // 显著变化阈值
    void startFlushTimer();
    void stopFlushTimer();
    void flushPending();
    bool hasSignificantChange(const MotorInfo& oldInfo, const MotorInfo& newInfo) const;
    
};

} // namespace RCS

#endif // RCS_MOTOR_SERVICE_H
