#ifndef RCS_CYLINDER_SERVICE_H
#define RCS_CYLINDER_SERVICE_H

#include "../../common/base/BaseService.h"
#include "../../common/types/CoreTypes.h"
#include "../../infrastructure/serialport/MessageProtocol.h"
#include <QMap>
#include <QMutex>
#include <QTimer>
#include <QDateTime>
#include <memory>

namespace RCS {

// 前向声明
class LogService;
class CommunicationService;

/**
 * @brief 油缸服务
 *
 * 负责管理所有油缸设备，处理油缸控制命令，
 * 管理油缸状态，发布油缸事件。
 */
class CylinderService : public BaseService
{
    Q_OBJECT
    
public:
    explicit CylinderService(QObject* parent = nullptr);
    ~CylinderService() override;
    
    // ========== 依赖注入 ==========
    void setCommunicationService(CommunicationService* communicationService);
    
    /**
     * @brief 设置串口连接ID
     * @param connectionId 串口连接ID
     * @note 用于与电机服务共享串口连接，解决油缸无主动上报数据的问题
     */
    void setSerialConnectionId(const QString& connectionId);
    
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
     * @brief 检查油缸是否有位移传感器
     */
    bool hasSensor(quint8 cylinderId) const;
    
    /**
     * @brief 检查油缸是否有接近开关
     */
    bool hasProximitySensor(quint8 cylinderId) const;
    
    /**
     * @brief 检查油缸是否有距离传感器
     */
    bool hasDistanceSensor(quint8 cylinderId) const;
    
    /**
     * @brief 检查油缸是否连接（基于数据接收超时判断）
     * @param cylinderId 油缸ID
     * @return 如果在超时时间内收到过数据则返回true
     */
    bool isCylinderConnected(quint8 cylinderId) const;
    
    // ========== 传感器数据查询 ==========
    /**
     * @brief 获取最新的传感器数据
     * @return 传感器数据结构
     */
    CylinderSensorData getSensorData() const;
    
    /**
     * @brief 获取指定油缸的接近开关状态
     * @param cylinderId 油缸ID (2或3)
     * @return 接近开关是否触发
     */
    bool getProximitySensorState(quint8 cylinderId) const;
    
    /**
     * @brief 获取指定油缸的距离传感器值
     * @param cylinderId 油缸ID (5或6)
     * @return 距离传感器值
     */
    quint8 getDistanceSensorValue(quint8 cylinderId) const;
    
    /**
     * @brief 获取指定油缸的位移传感器ADC值
     * @param cylinderId 油缸ID (4、5或6)
     * @return 位移传感器ADC值
     */
    quint8 getPositionSensorAdc(quint8 cylinderId) const;
    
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
    
    /**
     * @brief 传感器数据更新信号
     * @param sensorData 最新的传感器数据
     */
    void sensorDataChanged(const CylinderSensorData& sensorData);
    
protected:
    // ========== BaseService 生命周期实现 ==========
    /**
     * @brief 初始化服务（程序启动时）
     * - 注册油缸数据回调
     * - 订阅配置重载事件
     * - 创建超时检测定时器
     */
    bool doInitialize() override;
    
    /**
     * @brief 启动服务（登录后）
     * - 启动超时检测定时器
     * - 启动批量刷新定时器
     *
     * 注意：BaseService::start() 会在 doStart() 返回 true 后设置 m_isRunning = true
     */
    bool doStart() override;
    
    /**
     * @brief 停止服务（登出时）
     * - 停止所有油缸
     * - 停止超时检测定时器
     * - 停止批量刷新定时器
     *
     * 注意：BaseService::stop() 会在 doStop() 后设置 m_isRunning = false
     */
    void doStop() override;
    
    /**
     * @brief 关闭服务（程序退出时）
     * - 取消事件订阅
     * - 取消油缸数据回调
     * - 清空油缸数据
     */
    void doShutdown() override;
    
private:
    /**
     * @brief 订阅配置重载事件
     * @note 订阅 "config.reloaded.cylinder" 事件，当油缸配置更新时自动重载
     */
    void subscribeToConfigEvents();
    
    /**
     * @brief 处理油缸数据接收（直接回调）
     */
    void onCylinderDataReceived(const QString& connectionId, const QList<ProtocolDataUnit>& units);
    
    /**
     * @brief 处理传感器数据接收
     */
    void onSensorDataReceived(const QString& connectionId, const QList<ProtocolDataUnit>& units);
    
    /**
     * @brief 解析传感器反馈数据
     */
    void parseSensorFeedback(const QByteArray& data);
    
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
            lastUpdateTime = QDateTime();  // 初始为无效时间，表示未收到数据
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
     * @brief 更新油缸状态（CylinderStatus）
     */
    void updateCylinderStatus(quint8 cylinderId);
    
    /**
     * @brief 获取油缸状态（CylinderStatus）
     */
    CylinderStatus getCylinderStatus(quint8 cylinderId) const;
    
    // ========== 依赖项 ==========
    CommunicationService* m_communicationService;
    
    // 油缸数据回调ID
    QString m_cylinderDataCallbackId;
    
    // ========== 油缸状态管理 ==========
    QMap<quint8, CylinderRuntimeState> m_cylinders;  // cylinderId -> State
    mutable QMutex m_mutex;                          // 线程安全
    
    // ========== 传感器数据 ==========
    CylinderSensorData m_sensorData;                 // 最新传感器数据
    QString m_sensorDataCallbackId;                  // 传感器数据回调ID
    
    // ========== 通信和配置 ==========
    QString m_serialConnectionId;                    // 串口连接ID
    
    // ====== 设备侧节流/合并（油缸）======
    QTimer m_flushTimer;                               // 批量刷新定时器（默认~60Hz）
    QMap<quint8, float> m_pendingPositions;            // 等待发布的最新位置（有传感器）
    QMap<quint8, quint8> m_pendingStates;              // 等待发布的最新状态
    QMap<quint8, QDateTime> m_lastPublishTime;         // 单缸最小发布间隔控制
    static constexpr int FLUSH_INTERVAL_MS = 16;        // 刷新周期
    static constexpr int MIN_PUBLISH_INTERVAL_MS = 20;  // 最小发布间隔
    static constexpr float MIN_POSITION_DELTA = 0.1f;  // 位置变化阈值（mm）
    void startFlushTimer();
    void stopFlushTimer();
    void flushPending();

    // ====== 连接超时检测 ======
    QTimer m_connectionCheckTimer;                     // 连接状态检测定时器
    static constexpr int CONNECTION_CHECK_INTERVAL_MS = 1000;  // 检测间隔（1秒）
    void startConnectionCheckTimer();
    void stopConnectionCheckTimer();
    void checkCylinderConnections();
};

} // namespace RCS

#endif // RCS_CYLINDER_SERVICE_H
