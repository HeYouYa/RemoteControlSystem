#include "AutoModeViewModel.h"
#include "MotorTestViewModel.h"
#include "CylinderTestViewModel.h"
#include "CameraTestViewModel.h"
#include "../core/state/StateStore.h"
#include "../core/event/EventBus.h"

Q_LOGGING_CATEGORY(autoModeViewModel, "RCS.AutoModeViewModel")

namespace RCS {

AutoModeViewModel::AutoModeViewModel(QObject* parent)
    : QObject(parent)
    , m_motorViewModel(nullptr)
    , m_cylinderViewModel(nullptr)
    , m_primaryCameraViewModel(nullptr)
    , m_secondaryCameraViewModel(nullptr)
    , m_stateStore(nullptr)
    , m_eventBus(nullptr)
    , m_flowState(QStringLiteral("Idle"))
    , m_flowProgress(0)
    , m_currentStep(QStringLiteral("等待启动"))
    , m_currentStepIndex(0)
{
    // 初始化流程定时器
    m_flowTimer = new QTimer(this);
    m_flowTimer->setInterval(2000); // 每2秒执行一步
    connect(m_flowTimer, &QTimer::timeout, this, &AutoModeViewModel::executeNextStep);
    
    // 定义流程步骤
    m_flowSteps << QStringLiteral("初始化设备")
                << QStringLiteral("校准电机1-3")
                << QStringLiteral("校准电机4-6")
                << QStringLiteral("复位油缸1-3")
                << QStringLiteral("复位油缸4-6")
                << QStringLiteral("启动相机")
                << QStringLiteral("执行作业流程")
                << QStringLiteral("停止相机")
                << QStringLiteral("设备归位")
                << QStringLiteral("完成");
    
    qCDebug(autoModeViewModel) << "AutoModeViewModel 已创建";
}

AutoModeViewModel::~AutoModeViewModel()
{
    if (m_flowTimer && m_flowTimer->isActive()) {
        m_flowTimer->stop();
    }
    qCDebug(autoModeViewModel) << "AutoModeViewModel 已销毁";
}

// ==================== 依赖注入方法 ====================

void AutoModeViewModel::setMotorViewModel(MotorTestViewModel* vm)
{
    m_motorViewModel = vm;
    qCDebug(autoModeViewModel) << "MotorViewModel 已注入";
}

void AutoModeViewModel::setCylinderViewModel(CylinderTestViewModel* vm)
{
    m_cylinderViewModel = vm;
    qCDebug(autoModeViewModel) << "CylinderViewModel 已注入";
}

void AutoModeViewModel::setPrimaryCameraViewModel(CameraTestViewModel* vm)
{
    m_primaryCameraViewModel = vm;
    qCDebug(autoModeViewModel) << "PrimaryCameraViewModel 已注入";
}

void AutoModeViewModel::setSecondaryCameraViewModel(CameraTestViewModel* vm)
{
    m_secondaryCameraViewModel = vm;
    qCDebug(autoModeViewModel) << "SecondaryCameraViewModel 已注入";
}

void AutoModeViewModel::setStateStore(IStateStore* store)
{
    m_stateStore = store;
    qCDebug(autoModeViewModel) << "StateStore 已注入";
}

void AutoModeViewModel::setEventBus(IEventBus* bus)
{
    m_eventBus = bus;
    qCDebug(autoModeViewModel) << "EventBus 已注入";
}

// ==================== 流程控制方法 ====================

void AutoModeViewModel::startAutoFlow()
{
    if (m_flowState != "Idle" && m_flowState != "Completed") {
        qCWarning(autoModeViewModel) << "流程已在运行中，无法启动";
        setErrorMessage(QStringLiteral("流程已在运行中"));
        return;
    }
    
    // 检查设备就绪状态
    if (!checkDevicesReady()) {
        setErrorMessage(QStringLiteral("设备未就绪，无法启动流程"));
        setFlowState(QStringLiteral("Error"));
        qCWarning(autoModeViewModel) << "设备未就绪，无法启动流程";
        return;
    }
    
    // 重置状态
    m_currentStepIndex = 0;
    setFlowState(QStringLiteral("Running"));
    setFlowProgress(0);
    setCurrentStep(QStringLiteral("初始化设备..."));
    setErrorMessage(QString());
    
    // 启动流程定时器
    m_flowTimer->start();
    
    qCInfo(autoModeViewModel) << "自动流程已启动";
}

void AutoModeViewModel::pauseAutoFlow()
{
    if (m_flowState != "Running") {
        qCWarning(autoModeViewModel) << "流程未运行，无法暂停";
        return;
    }
    
    m_flowTimer->stop();
    setFlowState(QStringLiteral("Paused"));
    qCInfo(autoModeViewModel) << "自动流程已暂停";
}

void AutoModeViewModel::resumeAutoFlow()
{
    if (m_flowState != "Paused") {
        qCWarning(autoModeViewModel) << "流程未暂停，无法恢复";
        return;
    }
    
    m_flowTimer->start();
    setFlowState(QStringLiteral("Running"));
    qCInfo(autoModeViewModel) << "自动流程已恢复";
}

void AutoModeViewModel::stopAutoFlow()
{
    if (m_flowState != "Running" && m_flowState != "Paused") {
        qCWarning(autoModeViewModel) << "流程未运行，无法停止";
        return;
    }
    
    m_flowTimer->stop();
    stopAllDevices();
    setFlowState(QStringLiteral("Idle"));
    setFlowProgress(0);
    setCurrentStep(QStringLiteral("已停止"));
    qCInfo(autoModeViewModel) << "自动流程已停止";
}

void AutoModeViewModel::emergencyStop()
{
    qCCritical(autoModeViewModel) << "紧急停止！";
    
    // 立即停止定时器
    if (m_flowTimer && m_flowTimer->isActive()) {
        m_flowTimer->stop();
    }
    
    // 停止所有设备
    stopAllDevices();
    
    // 更新状态
    setFlowState(QStringLiteral("Idle"));
    setFlowProgress(0);
    setCurrentStep(QStringLiteral("紧急停止"));
    setErrorMessage(QStringLiteral("用户触发紧急停止"));
    
    // TODO: 发布紧急停止事件
    // if (m_eventBus) {
    //     auto event = std::make_shared<EmergencyStopEvent>();
    //     m_eventBus->publish(event);
    // }
}

// ==================== 私有槽函数 ====================

void AutoModeViewModel::executeNextStep()
{
    if (m_currentStepIndex >= m_flowSteps.size()) {
        // 流程完成
        m_flowTimer->stop();
        setFlowState(QStringLiteral("Completed"));
        setCurrentStep(QStringLiteral("流程执行完成"));
        setFlowProgress(100);
        qCInfo(autoModeViewModel) << "自动流程执行完成";
        return;
    }
    
    // 获取当前步骤
    QString step = m_flowSteps[m_currentStepIndex];
    setCurrentStep(step);
    
    // 更新进度
    int progress = (m_currentStepIndex + 1) * 100 / m_flowSteps.size();
    setFlowProgress(progress);
    
    qCDebug(autoModeViewModel) << "执行步骤" << (m_currentStepIndex + 1) 
                               << "/" << m_flowSteps.size() << ":" << step;
    
    // 执行具体步骤
    executeStep(step);
    
    m_currentStepIndex++;
}

// ==================== 私有方法 ====================

void AutoModeViewModel::setFlowState(const QString& state)
{
    if (m_flowState == state) {
        return;
    }
    m_flowState = state;
    emit flowStateChanged();
    updateStateStore();
}

void AutoModeViewModel::setFlowProgress(int progress)
{
    if (m_flowProgress == progress) {
        return;
    }
    m_flowProgress = progress;
    emit flowProgressChanged();
    updateStateStore();
}

void AutoModeViewModel::setCurrentStep(const QString& step)
{
    if (m_currentStep == step) {
        return;
    }
    m_currentStep = step;
    emit currentStepChanged();
    updateStateStore();
}

void AutoModeViewModel::setErrorMessage(const QString& message)
{
    if (m_errorMessage == message) {
        return;
    }
    m_errorMessage = message;
    emit errorMessageChanged();
    updateStateStore();
}

bool AutoModeViewModel::checkDevicesReady()
{
    // TODO: 实现完整的设备就绪检查
    // 1. 检查串口连接
    // 2. 检查电机连接数
    // 3. 检查油缸连接数
    // 4. 检查相机连接
    
    // 简化实现：检查ViewModel是否已注入
    if (!m_motorViewModel) {
        qCWarning(autoModeViewModel) << "MotorViewModel 未注入";
        return false;
    }
    
    if (!m_cylinderViewModel) {
        qCWarning(autoModeViewModel) << "CylinderViewModel 未注入";
        return false;
    }
    
    // 检查电机连接数
    if (m_motorViewModel->connectedMotorCount() == 0) {
        qCWarning(autoModeViewModel) << "没有电机连接";
        return false;
    }
    
    // 检查油缸连接数
    if (m_cylinderViewModel->connectedCylinderCount() == 0) {
        qCWarning(autoModeViewModel) << "没有油缸连接";
        return false;
    }
    
    qCDebug(autoModeViewModel) << "设备就绪检查通过";
    return true;
}

void AutoModeViewModel::stopAllDevices()
{
    qCDebug(autoModeViewModel) << "停止所有设备";
    
    // 停止所有电机
    if (m_motorViewModel) {
        for (int i = 1; i <= 6; i++) {
            // TODO: 添加停止电机的方法
            // m_motorViewModel->stopMotor(i);
        }
    }
    
    // 停止所有油缸
    if (m_cylinderViewModel) {
        for (int i = 1; i <= 6; i++) {
            // TODO: 添加停止油缸的方法
            // m_cylinderViewModel->stopCylinder(i);
        }
    }
    
    // 停止相机录制
    if (m_primaryCameraViewModel && m_primaryCameraViewModel->isRecording()) {
        m_primaryCameraViewModel->stopRecording();
    }
    
    if (m_secondaryCameraViewModel && m_secondaryCameraViewModel->isRecording()) {
        m_secondaryCameraViewModel->stopRecording();
    }
}

void AutoModeViewModel::updateStateStore()
{
    if (!m_stateStore) {
        return;
    }
    
    // TODO: 实现StateStore更新（需要创建Action并dispatch）
    // 暂时注释掉，等待后续完善
    /*
    QVariantMap autoState;
    autoState[QStringLiteral("flowState")] = m_flowState;
    autoState[QStringLiteral("flowProgress")] = m_flowProgress;
    autoState[QStringLiteral("currentStep")] = m_currentStep;
    autoState[QStringLiteral("errorMessage")] = m_errorMessage;
    
    // 需要创建Action并dispatch
    // m_stateStore->dispatch(action);
    */
}

void AutoModeViewModel::executeStep(const QString& step)
{
    // TODO: 实现具体的步骤执行逻辑
    // 根据步骤名称调用相应的设备操作
    
    if (step == QStringLiteral("初始化设备")) {
        qCDebug(autoModeViewModel) << "执行：初始化设备";
        // 检查所有设备状态
        
    } else if (step == QStringLiteral("校准电机1-3")) {
        qCDebug(autoModeViewModel) << "执行：校准电机1-3";
        // if (m_motorViewModel) {
        //     m_motorViewModel->calibrateMotor(1);
        //     m_motorViewModel->calibrateMotor(2);
        //     m_motorViewModel->calibrateMotor(3);
        // }
        
    } else if (step == QStringLiteral("校准电机4-6")) {
        qCDebug(autoModeViewModel) << "执行：校准电机4-6";
        // if (m_motorViewModel) {
        //     m_motorViewModel->calibrateMotor(4);
        //     m_motorViewModel->calibrateMotor(5);
        //     m_motorViewModel->calibrateMotor(6);
        // }
        
    } else if (step == QStringLiteral("复位油缸1-3")) {
        qCDebug(autoModeViewModel) << "执行：复位油缸1-3";
        // if (m_cylinderViewModel) {
        //     m_cylinderViewModel->retractCylinder(1);
        //     m_cylinderViewModel->retractCylinder(2);
        //     m_cylinderViewModel->retractCylinder(3);
        // }
        
    } else if (step == QStringLiteral("复位油缸4-6")) {
        qCDebug(autoModeViewModel) << "执行：复位油缸4-6";
        // if (m_cylinderViewModel) {
        //     m_cylinderViewModel->retractCylinder(4);
        //     m_cylinderViewModel->retractCylinder(5);
        //     m_cylinderViewModel->retractCylinder(6);
        // }
        
    } else if (step == QStringLiteral("启动相机")) {
        qCDebug(autoModeViewModel) << "执行：启动相机";
        if (m_primaryCameraViewModel && !m_primaryCameraViewModel->isRecording()) {
            m_primaryCameraViewModel->startRecording();
        }
        if (m_secondaryCameraViewModel && !m_secondaryCameraViewModel->isRecording()) {
            m_secondaryCameraViewModel->startRecording();
        }
        
    } else if (step == QStringLiteral("执行作业流程")) {
        qCDebug(autoModeViewModel) << "执行：作业流程";
        // 这里可以执行具体的作业任务
        
    } else if (step == QStringLiteral("停止相机")) {
        qCDebug(autoModeViewModel) << "执行：停止相机";
        if (m_primaryCameraViewModel && m_primaryCameraViewModel->isRecording()) {
            m_primaryCameraViewModel->stopRecording();
        }
        if (m_secondaryCameraViewModel && m_secondaryCameraViewModel->isRecording()) {
            m_secondaryCameraViewModel->stopRecording();
        }
        
    } else if (step == QStringLiteral("设备归位")) {
        qCDebug(autoModeViewModel) << "执行：设备归位";
        // 将所有设备移动到安全位置
        
    } else if (step == QStringLiteral("完成")) {
        qCDebug(autoModeViewModel) << "流程完成";
    }
}

} // namespace RCS