#ifndef RCS_AUTO_MODE_VIEWMODEL_H
#define RCS_AUTO_MODE_VIEWMODEL_H

#include <QObject>
#include <QString>
#include <QMap>
#include <QTimer>
#include <QVariantMap>
#include <QLoggingCategory>

Q_DECLARE_LOGGING_CATEGORY(autoModeViewModel)

namespace RCS {

// 前向声明
class MotorsViewModel;
class CylindersViewModel;
class CommunicationService;
class ConfigurationManager;

/**
 * @brief 自动模式专用ViewModel
 * 
 * 职责：
 * - 管理自动模式的状态机（Idle/Initialized/Executing/Completed/Emergency）
 * - 执行卡扣任务（左上、左下、右上、右下）
 * - 控制初始化、复位、急停等操作
 * - 协调电机和油缸执行自动化轨迹
 * 
 * 设计原则：
 * - 单一职责：只负责自动模式的业务逻辑
 * - 依赖注入：通过setter注入所需的ViewModel
 * - 事件驱动：通过信号通知UI状态变化
 * 
 * 状态机：
 * - Idle: 空闲，等待初始化
 * - Initialized: 已初始化，可选择卡扣位置
 * - Executing: 正在执行任务
 * - Completed: 任务完成，等待复位
 * - Emergency: 急停状态
 */
class AutoModeViewModel : public QObject {
    Q_OBJECT
    
    // ==================== QML属性 ====================
    Q_PROPERTY(bool isEnabled READ isEnabled NOTIFY isEnabledChanged)
    Q_PROPERTY(QString systemState READ systemState NOTIFY systemStateChanged)
    Q_PROPERTY(QString selectedClip READ selectedClip NOTIFY selectedClipChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusMessageChanged)
    Q_PROPERTY(bool emergencyStop READ emergencyStop NOTIFY emergencyStopChanged)
    Q_PROPERTY(int progress READ progress NOTIFY progressChanged)
    Q_PROPERTY(QVariantMap clipCompletedStates READ clipCompletedStates NOTIFY clipCompletedStatesChanged)
    
    // ==================== 按钮启用属性 ====================
    // 这些属性由后端在状态变化时直接设置，前端直接绑定
    Q_PROPERTY(bool canInitializeButton READ canInitializeButton NOTIFY canInitializeButtonChanged)
    Q_PROPERTY(bool canSelectLeftTopButton READ canSelectLeftTopButton NOTIFY canSelectLeftTopButtonChanged)
    Q_PROPERTY(bool canSelectLeftBottomButton READ canSelectLeftBottomButton NOTIFY canSelectLeftBottomButtonChanged)
    Q_PROPERTY(bool canSelectRightTopButton READ canSelectRightTopButton NOTIFY canSelectRightTopButtonChanged)
    Q_PROPERTY(bool canSelectRightBottomButton READ canSelectRightBottomButton NOTIFY canSelectRightBottomButtonChanged)
    Q_PROPERTY(bool canResetButton READ canResetButton NOTIFY canResetButtonChanged)
    Q_PROPERTY(bool canClearButton READ canClearButton NOTIFY canClearButtonChanged)
    
public:
    explicit AutoModeViewModel(QObject* parent = nullptr);
    ~AutoModeViewModel() override;
    
    // ==================== 依赖注入 ====================
    /**
     * @brief 设置电机视图模型
     * @param vm MotorsViewModel 实例
     */
    void setMotorsViewModel(MotorsViewModel* vm);
    
    /**
     * @brief 设置油缸视图模型
     * @param vm CylindersViewModel 实例
     */
    void setCylindersViewModel(CylindersViewModel* vm);
    
    /**
     * @brief 设置通信服务
     * @param service CommunicationService 实例
     */
    void setCommunicationService(CommunicationService* service);
    
    /**
     * @brief 设置配置管理器
     * @param configManager ConfigurationManager 实例
     */
    void setConfigurationManager(ConfigurationManager* configManager);
    
    // ==================== 模式控制 ====================
    /**
     * @brief 启用自动模式
     */
    Q_INVOKABLE void enable();
    
    /**
     * @brief 禁用自动模式
     */
    Q_INVOKABLE void disable();
    
    // ==================== 任务控制方法 ====================
    /**
     * @brief 执行初始化
     * 
     * 前置条件：systemState == "Idle"
     * 执行流程：
     * 1. 设置状态为 Executing
     * 2. 发送初始化指令给下位机
     * 3. 等待完成后设置状态为 Initialized
     */
    Q_INVOKABLE void doInitialize();
    
    /**
     * @brief 执行卡扣任务
     * @param clipName 卡扣名称 (LeftTop/LeftBottom/RightTop/RightBottom)
     * 
     * 前置条件：systemState == "Initialized" && !isClipCompleted(clipName)
     * 执行流程：
     * 1. 设置选中的卡扣
     * 2. 设置状态为 Executing
     * 3. 发送卡扣轨迹指令
     * 4. 等待完成后标记该卡扣已完成，状态设为 Completed
     */
    Q_INVOKABLE void doClipTask(const QString& clipName);
    
    /**
     * @brief 执行复位
     * 
     * 前置条件：systemState == "Completed"
     * 执行流程：
     * 1. 设置状态为 Executing
     * 2. 发送复位指令
     * 3. 等待完成后设置状态为 Initialized
     */
    Q_INVOKABLE void doReset();
    
    /**
     * @brief 重置系统到初始状态
     * 
     * 清除所有卡扣完成状态，回到 Idle 状态
     */
    Q_INVOKABLE void doClear();
    
    /**
     * @brief 切换急停状态
     */
    Q_INVOKABLE void doEmergencyStop();
    
    /**
     * @brief 发送控制指令
     * @param command 指令名称
     * 
     * 统一的指令发送接口，供内部和外部调用
     */
    Q_INVOKABLE void sendCommand(const QString& command);
    
    // ==================== 状态查询方法 ====================
    Q_INVOKABLE bool canInitialize() const;
    Q_INVOKABLE bool canSelectClip(const QString& clipName = QString()) const;
    Q_INVOKABLE bool canReset() const;
    Q_INVOKABLE bool canClear() const;
    Q_INVOKABLE bool isClipCompleted(const QString& clipName) const;
    
    // ==================== 属性访问器 ====================
    bool isEnabled() const { return m_isEnabled; }
    QString systemState() const { return m_systemState; }
    QString selectedClip() const { return m_selectedClip; }
    QString statusMessage() const { return m_statusMessage; }
    bool emergencyStop() const { return m_emergencyStop; }
    int progress() const { return m_progress; }
    QVariantMap clipCompletedStates() const { return m_clipCompletedStates; }
    
    // ==================== 按钮启用属性访问器 ====================
    bool canInitializeButton() const { return m_canInitializeButton; }
    bool canSelectLeftTopButton() const { return m_canSelectLeftTopButton; }
    bool canSelectLeftBottomButton() const { return m_canSelectLeftBottomButton; }
    bool canSelectRightTopButton() const { return m_canSelectRightTopButton; }
    bool canSelectRightBottomButton() const { return m_canSelectRightBottomButton; }
    bool canResetButton() const { return m_canResetButton; }
    bool canClearButton() const { return m_canClearButton; }
    
signals:
    void isEnabledChanged();
    void systemStateChanged();
    void selectedClipChanged();
    void statusMessageChanged();
    void emergencyStopChanged();
    void progressChanged();
    void clipCompletedStatesChanged();
    
    // 按钮启用属性变化信号
    void canInitializeButtonChanged();
    void canSelectLeftTopButtonChanged();
    void canSelectLeftBottomButtonChanged();
    void canSelectRightTopButtonChanged();
    void canSelectRightBottomButtonChanged();
    void canResetButtonChanged();
    void canClearButtonChanged();
    
    // 任务完成信号
    void initializeCompleted(bool success);
    void clipTaskCompleted(const QString& clipName, bool success);
    void resetCompleted(bool success);
    
public slots:
    /**
     * @brief 清理资源，断开信号连接
     * 
     * 在 ViewModel 销毁前调用，防止悬空指针访问
     */
    void cleanup();
    
    /**
     * @brief 处理下位机轨迹执行反馈
     * @param status 状态码 (0x01=Completed, 0x02=InitCompleted)
     * 
     * 由通信层调用，通知轨迹执行完成
     */
    void onTrajectoryFeedback(quint8 status);
    
private slots:
    /**
     * @brief 初始化完成检测回调
     */
    void onInitCheckTimeout();
    
    /**
     * @brief 油缸停止延时回调
     */
    void onCylinderStopTimeout();
    
private:
    // ==================== 内部方法 ====================
    void setIsEnabled(bool enabled);
    void setSystemState(const QString& state);
    void setSelectedClip(const QString& clip);
    void setStatusMessage(const QString& message);
    void setEmergencyStop(bool stop);
    void setProgress(int progress);
    void setClipCompleted(const QString& clipName, bool completed);
    
    /**
     * @brief 获取卡扣显示名称
     */
    QString getClipDisplayName(const QString& clipName) const;
    
    /**
     * @brief 执行初始化流程（控制电机和油缸到初始位置）
     * @return true 成功发送所有初始化指令，false 有设备未连接或控制失败
     */
    bool executeInitialization();
    
    /**
     * @brief 获取卡扣所属的轨迹组
     * @param clipName 卡扣名称
     * @return "Group12" (LeftTop/LeftBottom) 或 "Group34" (RightTop/RightBottom)
     */
    QString getClipGroup(const QString& clipName) const;
    
    /**
     * @brief 检查初始化是否完成
     * @return true 如果所有设备都都已到达初始位置
     */
    bool checkInitializationComplete();
    
    /**
     * @brief 更新所有按钮启用状态
     * 
     * 根据当前的系统状态调用各个 can*() 函数，并更新对应的属性
     * 在状态变化时调用，确保前端按钮启用状态与后端逻辑同步
     */
    void updateButtonStates();
    
    // ==================== 依赖对象 ====================
    MotorsViewModel* m_motorsViewModel;
    CylindersViewModel* m_cylindersViewModel;
    CommunicationService* m_communicationService;
    ConfigurationManager* m_configManager;
    
    // ==================== 状态 ====================
    bool m_isEnabled;
    QString m_systemState;      // "Idle" | "Initialized" | "Executing" | "Completed" | "Emergency"
    QString m_selectedClip;     // "" | "LeftTop" | "LeftBottom" | "RightTop" | "RightBottom"
    QString m_statusMessage;
    bool m_emergencyStop;
    int m_progress;             // 0-100
    
    /**
     * @brief 各卡扣完成状态
     * key: clipName, value: bool
     */
    QVariantMap m_clipCompletedStates;
    
    // ==================== 按钮启用状态属性 ====================
    bool m_canInitializeButton;
    bool m_canSelectLeftTopButton;
    bool m_canSelectLeftBottomButton;
    bool m_canSelectRightTopButton;
    bool m_canSelectRightBottomButton;
    bool m_canResetButton;
    bool m_canClearButton;
    
    // ==================== 定时器 ====================
    QTimer* m_initCheckTimer;      // 初始化完成检测定时器
    QTimer* m_cylinderStopTimer;   // 油缸停止延时定时器
    
    // ==================== 初始化目标位置缓存 ====================
    QMap<int, int> m_targetMotorPositions;    // 电机目标位置 <motorId, position>
    int m_initCheckCount;                      // 初始化检测计数器
    
    // ==================== 轨迹记录 ====================
    QString m_lastTrajectory;                  // 上一次执行的轨迹名称（用于复位）
    QString m_currentTrajectoryGroup;          // 当前执行的轨迹组 ("Group12" 或 "Group34")
    bool m_hasCompletedTrajectoryGroup;        // 当前轨迹组是否已完成（至少完成一条轨迹）
    
    // ==================== 常量 ====================
    static constexpr int CYLINDER_STOP_DELAY_MS = 2000;  // 油缸停止延时(ms)
    static constexpr int INIT_CHECK_INTERVAL_MS = 500;   // 初始化检测间隔(ms) - 从200改为500减少CPU负载
    static constexpr int INIT_TIMEOUT_COUNT = 60;        // 初始化超时次数 (60 * 500ms = 30秒)
    static constexpr double POSITION_TOLERANCE = 2.0;    // 位置误差容限(度)
};

} // namespace RCS

#endif // RCS_AUTO_MODE_VIEWMODEL_H
