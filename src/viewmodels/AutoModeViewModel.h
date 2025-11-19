#ifndef RCS_AUTO_MODE_VIEWMODEL_H
#define RCS_AUTO_MODE_VIEWMODEL_H

#include <QObject>
#include <QString>
#include <QTimer>
#include <QStringList>
#include <QLoggingCategory>

Q_DECLARE_LOGGING_CATEGORY(autoModeViewModel)

namespace RCS {

class MotorTestViewModel;
class CylinderTestViewModel;
class CameraTestViewModel;
class IStateStore;
class IEventBus;

/**
 * @brief 自动模式专用ViewModel
 * 
 * 职责：
 * - 管理自动流程的状态（空闲/运行/暂停/错误/完成）
 * - 控制流程的启动、暂停、恢复、停止
 * - 跟踪流程进度和当前步骤
 * - 协调多个设备ViewModel执行自动化任务
 * 
 * 设计原则：
 * - 单一职责：只负责自动模式的业务逻辑
 * - 依赖注入：通过setter注入所需的ViewModel和服务
 * - 事件驱动：通过信号通知UI状态变化
 */
class AutoModeViewModel : public QObject {
    Q_OBJECT
    
    // 流程状态属性
    Q_PROPERTY(QString flowState READ flowState NOTIFY flowStateChanged)
    Q_PROPERTY(int flowProgress READ flowProgress NOTIFY flowProgressChanged)
    Q_PROPERTY(QString currentStep READ currentStep NOTIFY currentStepChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)
    
public:
    explicit AutoModeViewModel(QObject* parent = nullptr);
    ~AutoModeViewModel() override;
    
    // ==================== 依赖注入 ====================
    void setMotorViewModel(MotorTestViewModel* vm);
    void setCylinderViewModel(CylinderTestViewModel* vm);
    void setPrimaryCameraViewModel(CameraTestViewModel* vm);
    void setSecondaryCameraViewModel(CameraTestViewModel* vm);
    void setStateStore(IStateStore* store);
    void setEventBus(IEventBus* bus);
    
    // ==================== 流程控制方法 ====================
    /**
     * @brief 启动自动流程
     * 
     * 前置条件：
     * - 流程状态为 Idle 或 Completed
     * - 所有设备就绪
     * 
     * 执行流程：
     * 1. 检查设备就绪状态
     * 2. 重置流程状态
     * 3. 启动流程定时器
     * 4. 更新StateStore
     */
    Q_INVOKABLE void startAutoFlow();
    
    /**
     * @brief 暂停自动流程
     * 
     * 前置条件：流程状态为 Running
     * 
     * 执行流程：
     * 1. 停止流程定时器
     * 2. 保持当前进度
     * 3. 更新状态为 Paused
     */
    Q_INVOKABLE void pauseAutoFlow();
    
    /**
     * @brief 恢复自动流程
     * 
     * 前置条件：流程状态为 Paused
     * 
     * 执行流程：
     * 1. 重启流程定时器
     * 2. 从暂停点继续执行
     * 3. 更新状态为 Running
     */
    Q_INVOKABLE void resumeAutoFlow();
    
    /**
     * @brief 停止自动流程
     * 
     * 前置条件：流程状态为 Running 或 Paused
     * 
     * 执行流程：
     * 1. 停止流程定时器
     * 2. 停止所有设备
     * 3. 重置流程状态
     */
    Q_INVOKABLE void stopAutoFlow();
    
    /**
     * @brief 紧急停止
     * 
     * 无前置条件，任何时候都可以执行
     * 
     * 执行流程：
     * 1. 立即停止流程定时器
     * 2. 立即停止所有设备
     * 3. 重置流程状态
     * 4. 发布紧急停止事件
     * 5. 记录错误日志
     */
    Q_INVOKABLE void emergencyStop();
    
    // ==================== 属性访问器 ====================
    QString flowState() const { return m_flowState; }
    int flowProgress() const { return m_flowProgress; }
    QString currentStep() const { return m_currentStep; }
    QString errorMessage() const { return m_errorMessage; }
    
signals:
    void flowStateChanged();
    void flowProgressChanged();
    void currentStepChanged();
    void errorMessageChanged();
    
private slots:
    /**
     * @brief 执行下一个流程步骤
     * 
     * 由定时器触发，按顺序执行流程步骤
     */
    void executeNextStep();
    
private:
    // ==================== 内部方法 ====================
    void setFlowState(const QString& state);
    void setFlowProgress(int progress);
    void setCurrentStep(const QString& step);
    void setErrorMessage(const QString& message);
    
    /**
     * @brief 检查设备就绪状态
     * @return true 如果所有设备就绪，false 否则
     */
    bool checkDevicesReady();
    
    /**
     * @brief 停止所有设备
     * 
     * 停止所有电机、油缸、相机等设备
     */
    void stopAllDevices();
    
    /**
     * @brief 更新StateStore中的流程状态
     */
    void updateStateStore();
    
    /**
     * @brief 执行具体的流程步骤
     * @param step 步骤名称
     */
    void executeStep(const QString& step);
    
    // ==================== 依赖对象 ====================
    MotorTestViewModel* m_motorViewModel;
    CylinderTestViewModel* m_cylinderViewModel;
    CameraTestViewModel* m_primaryCameraViewModel;
    CameraTestViewModel* m_secondaryCameraViewModel;
    IStateStore* m_stateStore;
    IEventBus* m_eventBus;
    
    // ==================== 流程状态 ====================
    QString m_flowState;      // "Idle" | "Running" | "Paused" | "Error" | "Completed"
    int m_flowProgress;       // 0-100
    QString m_currentStep;    // 当前步骤描述
    QString m_errorMessage;   // 错误信息
    
    // ==================== 流程执行 ====================
    QTimer* m_flowTimer;           // 流程执行定时器
    QStringList m_flowSteps;       // 流程步骤列表
    int m_currentStepIndex;        // 当前步骤索引
};

} // namespace RCS

#endif // RCS_AUTO_MODE_VIEWMODEL_H