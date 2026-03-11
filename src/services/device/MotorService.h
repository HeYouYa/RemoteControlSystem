#ifndef RCS_MOTOR_SERVICE_H
#define RCS_MOTOR_SERVICE_H

#include "../../common/base/BaseService.h"
#include "../../common/types/CoreTypes.h"
#include "../../infrastructure/serialport/MessageProtocol.h"
#include <QMap>
#include <QMutex>
#include <QTimer>
#include <QDateTime>
#include <memory>
#include <functional>

namespace RCS {

/**
 * @brief 电机服务
 *
 * 负责管理所有电机设备，处理电机控制命令，
 * 管理电机状态，发布电机事件。
 */
class MotorService : public BaseService
{
    Q_OBJECT
    
public:
    explicit MotorService(QObject* parent = nullptr);
    ~MotorService();
    
    /**
     * @brief 设置通信服务依赖
     */
    void setCommunicationService(class CommunicationService* communicationService);
    
    // ========== 电机管理 ==========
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
     * @param controlType 控制类型 (Speed=1长动, Position=2点动, Torque=3力矩)
     * @param value 控制值
     * @return 成功返回true
     */
    bool controlMotor(quint8 motorId, MotorControlType controlType, qint16 value);
    
    /**
     * @brief 停止电机
     */
    bool stopMotor(quint8 motorId);
    
    /**
     * @brief 点动控制电机（增量式位置控制）
     * @param motorId 电机ID
     * @param increment 位置增量（正值正转，负值反转）
     * @return 成功返回true
     * 
     * 实现逻辑：目标位置 = 当前位置 + increment
     * 然后通过位置控制发送到下位机
     */
    bool jogMotor(quint8 motorId, qint16 increment);
    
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
     * @brief 重新加载电机配置
     * @return 是否成功
     * @note 会重新读取 device_config.json 并更新所有已注册电机的参数
     */
    bool reloadMotorConfigs();
    
    /**
     * @brief 设置数据记录回调（用于3D模块实验数据记录）
     * @param callback 回调函数，参数为：motorId, info, receiveTime, emitTime
     * @note 如果callback为空，则禁用数据记录
     */
    void setDataLoggingCallback(std::function<void(quint8, const MotorInfo&, const QDateTime&, const QDateTime&)> callback);
    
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
     * @brief 串口连接ID获取信号
     * @param connectionId 串口连接ID
     * @note 当电机服务首次获取到串口连接ID时发射，用于通知其他服务（如油缸服务）
     */
    void serialConnectionIdAcquired(const QString& connectionId);

public:
    /**
     * @brief 获取当前串口连接ID
     * @return 串口连接ID，如果未设置则返回空字符串
     */
    QString getSerialConnectionId() const { return m_serialConnectionId; }

protected:
    // 实现 BaseService 的虚函数
    bool doInitialize() override;
    bool doStart() override;
    void doStop() override;
    void doShutdown() override;
    
private:
    /**
     * @brief 订阅配置重载事件
     * @note 订阅 "config.reloaded.motor" 事件，当电机配置更新时自动重载
     */
    void subscribeToConfigEvents();
    
    /**
     * @brief 电机状态信息
     */
    struct MotorState {
        MotorParams params;        // 电机参数
        MotorInfo currentInfo;     // 当前状态
        QDateTime lastUpdateTime;  // 最后更新时间
        MotorStatus motorStatus;   // 电机状态枚举
        
        MotorState() {
            lastUpdateTime = QDateTime::currentDateTime();
            motorStatus = MotorStatus::Disconnected;
        }
    };
    
    /**
     * @brief 接收电机数据回调
     */
    void onMotorDataReceived(const QString& connectionId, const QList<ProtocolDataUnit>& units);
    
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
    class CommunicationService* m_communicationService;
    
    // 电机状态管理
    QMap<quint8, MotorState> m_motors;  // motorId -> MotorState
    mutable QMutex m_mutex;             // 线程安全
    
    // 串口连接ID（用于发送数据）
    QString m_serialConnectionId;
    
    // 设备数据回调ID（用于接收电机数据）
    QString m_motorDataCallbackId;
    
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
    
    // ====== 连接状态检测（超时触发式，非轮询）======
    /**
     * @brief 每个电机的超时定时器
     * 
     * 设计思路：
     * - 收到数据时重置定时器
     * - 超时后触发一次断开检测
     * - 避免持续轮询，节省资源
     */
    QMap<quint8, QTimer*> m_timeoutTimers;        // motorId -> 超时定时器
    static constexpr int CONNECTION_TIMEOUT_MS = 3000;  // 连接超时3秒
    
    void startTimeoutTimer(quint8 motorId);
    void stopTimeoutTimer(quint8 motorId);
    void stopAllTimeoutTimers();
    void onMotorTimeout(quint8 motorId);
    
    // 数据记录回调（用于3D模块实验）
    std::function<void(quint8, const MotorInfo&, const QDateTime&, const QDateTime&)> m_dataLoggingCallback;
    QMap<quint8, QDateTime> m_motorReceiveTimes;  // motorId -> 数据接收时间
};

} // namespace RCS

#endif // RCS_MOTOR_SERVICE_H
