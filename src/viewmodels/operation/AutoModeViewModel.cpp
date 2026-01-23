#include "AutoModeViewModel.h"
#include "../devices/MotorsViewModel.h"
#include "../devices/CylindersViewModel.h"
#include "../../services/communication/CommunicationService.h"
#include "../../application/config/ConfigurationManager.h"
#include "../../domain/devices/trajectory/codecs/TrajectoryCodec.h"
#include "../../infrastructure/serialport/MessageProtocol.h"
#include <QDebug>
#include <QJsonObject>
#include <QJsonArray>
#include <QThread>

Q_LOGGING_CATEGORY(autoModeViewModel, "RCS.AutoModeViewModel")

namespace RCS {

AutoModeViewModel::AutoModeViewModel(QObject* parent)
    : QObject(parent)
    , m_motorsViewModel(nullptr)
    , m_cylindersViewModel(nullptr)
    , m_communicationService(nullptr)
    , m_configManager(nullptr)
    , m_isEnabled(false)
    , m_systemState(QStringLiteral("Idle"))
    , m_selectedClip(QString())
    , m_statusMessage(tr("自动模式未启用"))
    , m_emergencyStop(false)
    , m_progress(0)
    , m_initCheckTimer(nullptr)
    , m_cylinderStopTimer(nullptr)
    , m_initCheckCount(0)
    , m_currentTrajectoryGroup(QString())
    , m_hasCompletedTrajectoryGroup(false)
    , m_canInitializeButton(false)
    , m_canSelectLeftTopButton(false)
    , m_canSelectLeftBottomButton(false)
    , m_canSelectRightTopButton(false)
    , m_canSelectRightBottomButton(false)
    , m_canResetButton(false)
    , m_canClearButton(false)
{
    // 初始化卡扣完成状态
    m_clipCompletedStates.insert("LeftTop", false);
    m_clipCompletedStates.insert("LeftBottom", false);
    m_clipCompletedStates.insert("RightTop", false);
    m_clipCompletedStates.insert("RightBottom", false);
    
    // 创建初始化检测定时器（周期性检测是否完成）
    m_initCheckTimer = new QTimer(this);
    m_initCheckTimer->setInterval(INIT_CHECK_INTERVAL_MS);
    connect(m_initCheckTimer, &QTimer::timeout, this, &AutoModeViewModel::onInitCheckTimeout);
    
    // 创建油缸停止延时定时器
    m_cylinderStopTimer = new QTimer(this);
    m_cylinderStopTimer->setSingleShot(true);
    m_cylinderStopTimer->setInterval(CYLINDER_STOP_DELAY_MS);
    connect(m_cylinderStopTimer, &QTimer::timeout, this, &AutoModeViewModel::onCylinderStopTimeout);
    
    qCDebug(autoModeViewModel) << "创建 AutoModeViewModel";
}

AutoModeViewModel::~AutoModeViewModel()
{
    // 断开所有信号连接，防止悬空指针
    disconnect();
    
    // 停止所有定时器
    if (m_initCheckTimer) {
        m_initCheckTimer->stop();
        m_initCheckTimer->deleteLater();
    }
    if (m_cylinderStopTimer) {
        m_cylinderStopTimer->stop();
        m_cylinderStopTimer->deleteLater();
    }
    
    m_motorsViewModel = nullptr;
    m_cylindersViewModel = nullptr;
    m_communicationService = nullptr;
    m_configManager = nullptr;
    
    qCDebug(autoModeViewModel) << "销毁 AutoModeViewModel";
}

// ==================== 清理方法 ====================

void AutoModeViewModel::cleanup()
{
    qCInfo(autoModeViewModel) << "清理 AutoModeViewModel，断开所有信号连接";
    
    // 断开所有信号连接，防止服务停止后仍收到信号
    disconnect();
    
    // 停止所有定时器
    if (m_initCheckTimer) {
        m_initCheckTimer->stop();
    }
    if (m_cylinderStopTimer) {
        m_cylinderStopTimer->stop();
    }
    
    // 清除对服务的引用
    m_communicationService = nullptr;
    m_motorsViewModel = nullptr;
    m_cylindersViewModel = nullptr;
    m_configManager = nullptr;
}

// ==================== 依赖注入 ====================

void AutoModeViewModel::setMotorsViewModel(MotorsViewModel* vm)
{
    m_motorsViewModel = vm;
    qCDebug(autoModeViewModel) << "注入 MotorsViewModel:" << vm;
}

void AutoModeViewModel::setCylindersViewModel(CylindersViewModel* vm)
{
    m_cylindersViewModel = vm;
    qCDebug(autoModeViewModel) << "注入 CylindersViewModel:" << vm;
}

void AutoModeViewModel::setCommunicationService(CommunicationService* service)
{
    m_communicationService = service;
    qCDebug(autoModeViewModel) << "注入 CommunicationService:" << service;
}

void AutoModeViewModel::setConfigurationManager(ConfigurationManager* configManager)
{
    m_configManager = configManager;
    qCDebug(autoModeViewModel) << "注入 ConfigurationManager:" << configManager;
}

// ==================== 模式控制 ====================

void AutoModeViewModel::enable()
{
    if (m_isEnabled) {
        qCDebug(autoModeViewModel) << "自动模式已经启用";
        return;
    }
    
    setIsEnabled(true);
    
    // 根据当前状态设置合适的提示信息
    if (m_systemState == "Idle") {
        setStatusMessage(tr("自动模式已启用，请点击初始化"));
    } else if (m_systemState == "Initialized") {
        setStatusMessage(tr("自动模式已恢复，请选择卡扣位置"));
    } else if (m_systemState == "Completed") {
        // 检查当前组是否还有未完成的轨迹
        bool hasUnfinishedInGroup = false;
        if (m_currentTrajectoryGroup == "Group12") {
            hasUnfinishedInGroup = !isClipCompleted("LeftTop") || !isClipCompleted("LeftBottom");
        } else if (m_currentTrajectoryGroup == "Group34") {
            hasUnfinishedInGroup = !isClipCompleted("RightTop") || !isClipCompleted("RightBottom");
        }
        
        if (hasUnfinishedInGroup) {
            setStatusMessage(tr("自动模式已恢复，可继续执行当前组轨迹"));
        } else {
            setStatusMessage(tr("自动模式已恢复，当前组已完成，请点击复位"));
        }
    }
    
    // 确保按钮状态正确更新
    updateButtonStates();
    
    qCInfo(autoModeViewModel) << "自动模式已启用，当前状态:" << m_systemState 
                              << "轨迹组:" << m_currentTrajectoryGroup;
}

void AutoModeViewModel::disable()
{
    if (!m_isEnabled) {
        qCDebug(autoModeViewModel) << "自动模式已经禁用";
        return;
    }
    
    // 停止所有正在执行的任务
    m_initCheckTimer->stop();
    m_cylinderStopTimer->stop();
    
    // 注意：不重置 m_systemState、m_clipCompletedStates、m_currentTrajectoryGroup 等
    // 这样用户切换到手动模式操作后，可以切换回自动模式继续执行后续轨迹
    
    // 如果当前正在执行任务（Executing），需要特殊处理
    if (m_systemState == "Executing") {
        // 执行中被中断，根据是否已有完成的轨迹决定回退状态
        if (m_hasCompletedTrajectoryGroup || !m_currentTrajectoryGroup.isEmpty()) {
            // 已经有完成的轨迹，回到 Completed 状态
            setSystemState(QStringLiteral("Completed"));
            qCInfo(autoModeViewModel) << "执行中断，回退到 Completed 状态";
        } else if (m_systemState == "Executing" && m_selectedClip.isEmpty()) {
            // 正在初始化过程中被中断，回到 Idle
            setSystemState(QStringLiteral("Idle"));
            qCInfo(autoModeViewModel) << "初始化中断，回退到 Idle 状态";
        }
    }
    // 其他状态（Idle、Initialized、Completed）保持不变
    
    setSelectedClip(QString());
    setProgress(0);
    m_targetMotorPositions.clear();
    
    setIsEnabled(false);
    setStatusMessage(tr("自动模式已暂停，轨迹进度已保留"));
    
    qCInfo(autoModeViewModel) << "自动模式已禁用，保留状态:" << m_systemState 
                              << "轨迹组:" << m_currentTrajectoryGroup;
}

// ==================== 任务控制方法 ====================

void AutoModeViewModel::doInitialize()
{
    qCInfo(autoModeViewModel) << "doInitialize 被调用"
                              << "isEnabled:" << m_isEnabled
                              << "systemState:" << m_systemState
                              << "emergencyStop:" << m_emergencyStop;
                              
    if (!canInitialize()) {
        qCWarning(autoModeViewModel) << "无法执行初始化：条件不满足"
                                     << "isEnabled:" << m_isEnabled
                                     << "systemState:" << m_systemState
                                     << "emergencyStop:" << m_emergencyStop;
        return;
    }
    
    qCInfo(autoModeViewModel) << "开始执行初始化";
    
    setSystemState(QStringLiteral("Executing"));
    setSelectedClip(QString());
    setProgress(0);
    setStatusMessage(tr("正在初始化..."));
    
    // 执行初始化流程：控制电机和油缸到初始位置
    if (!executeInitialization()) {
        // 初始化失败，恢复状态
        setSystemState(QStringLiteral("Idle"));
        emit initializeCompleted(false);
        return;
    }
    
    // 重置初始化检测计数器
    m_initCheckCount = 0;
    
    // 启动初始化完成检测定时器（周期性检查设备是否到位）
    m_initCheckTimer->start();
    
    // 启动油缸停止延时定时器
    m_cylinderStopTimer->start();
}

void AutoModeViewModel::doClipTask(const QString& clipName)
{
    if (!canSelectClip(clipName)) {
        qCWarning(autoModeViewModel) << "无法执行卡扣任务：条件不满足，clipName=" << clipName;
        return;
    }
    
    qCInfo(autoModeViewModel) << "开始执行卡扣任务:" << clipName;
    
    setSystemState(QStringLiteral("Executing"));
    setSelectedClip(clipName);
    setProgress(0);
    setStatusMessage(tr("正在执行 %1 任务...").arg(getClipDisplayName(clipName)));
    
    // 发送卡扣任务指令，多次发送确保下位机接收
    // 重复发送5次，每次间隔50ms，提高通信可靠性
    QString cmd = "clip_" + clipName.toLower();
    for (int i = 0; i < 5; ++i) {
        sendCommand(cmd);
        if (i < 4) {
            QThread::msleep(50);  // 间隔50ms，避免下位机缓冲区溢出
        }
    }
    qCInfo(autoModeViewModel) << "轨迹指令已发送5次:" << cmd;
}

void AutoModeViewModel::doReset()
{
    if (!canReset()) {
        qCWarning(autoModeViewModel) << "无法执行复位：条件不满足";
        return;
    }
    
    qCInfo(autoModeViewModel) << "开始执行复位";
    
    setSystemState(QStringLiteral("Executing"));
    setSelectedClip(QStringLiteral("__reset__"));
    setProgress(0);
    setStatusMessage(tr("正在复位..."));
    
    // 发送复位指令，等待下位机反馈
    sendCommand("reset");
}

void AutoModeViewModel::doClear()
{
    if (!canClear()) {
        qCWarning(autoModeViewModel) << "无法重置：条件不满足";
        return;
    }
    
    qCInfo(autoModeViewModel) << "重置系统";
    
    // 停止所有定时器
    m_initCheckTimer->stop();
    m_cylinderStopTimer->stop();
    
    // 重置状态
    setSystemState(QStringLiteral("Idle"));
    setSelectedClip(QString());
    setEmergencyStop(false);
    setProgress(0);
    m_targetMotorPositions.clear();
    
    // 重置所有卡扣完成状态
    m_clipCompletedStates.clear();
    m_clipCompletedStates.insert("LeftTop", false);
    m_clipCompletedStates.insert("LeftBottom", false);
    m_clipCompletedStates.insert("RightTop", false);
    m_clipCompletedStates.insert("RightBottom", false);
    emit clipCompletedStatesChanged();
    
    // 重置轨迹组状态
    m_currentTrajectoryGroup.clear();
    m_hasCompletedTrajectoryGroup = false;
    
    setStatusMessage(tr("系统已重置"));
}

void AutoModeViewModel::doEmergencyStop()
{
    bool newState = !m_emergencyStop;
    
    qCWarning(autoModeViewModel) << "急停状态切换:" << newState;
    
    if (newState) {
        // 进入急停
        // 停止所有定时器
        m_initCheckTimer->stop();
        m_cylinderStopTimer->stop();
        
        // 停止所有电机和油缸
        int motorsStopped = 0;
        int cylindersStopped = 0;
        
        if (m_motorsViewModel) {
            motorsStopped = m_motorsViewModel->stopAllMotors();
        }
        if (m_cylindersViewModel) {
            cylindersStopped = m_cylindersViewModel->stopAllCylinders();
        }
        
        // 发送急停指令
        sendCommand("emergency_stop");
        
        // 检查急停执行结果
        if (motorsStopped == 0 && cylindersStopped == 0) {
            setStatusMessage(tr("急停失败：所有设备未连接"));
            qCWarning(autoModeViewModel) << "急停失败：没有设备响应";
            // 不改变急停状态，直接返回
            return;
        } else if (motorsStopped < 6 || cylindersStopped < 6) {
            setStatusMessage(tr("急停部分成功（电机%1/6，油缸%2/6）").arg(motorsStopped).arg(cylindersStopped));
        } else {
            setStatusMessage(tr("急停已触发！"));
        }
    } else {
        // 解除急停
        setStatusMessage(tr("急停已解除"));
    }
    
    setEmergencyStop(newState);
}

void AutoModeViewModel::sendCommand(const QString& command)
{
    qCInfo(autoModeViewModel) << "发送自动模式指令:" << command;
    
    if (!m_communicationService) {
        qCWarning(autoModeViewModel) << "通信服务未注入，无法发送命令:" << command;
        setStatusMessage(tr("通信服务未初始化"));
        return;
    }
    
    // 使用配置中指定的主串口连接ID
    static const QString SERIAL_MAIN_ID = QStringLiteral("SERIAL_MAIN");
    
    // 检查串口连接状态
    if (m_communicationService->getConnectionState(SERIAL_MAIN_ID) != ConnectionState::Connected) {
        qCWarning(autoModeViewModel) << "主串口未连接";
        setStatusMessage(tr("串口未连接，请检查连接"));
        return;
    }
    
    // 使用 TrajectoryCodec 编码命令
    ProtocolDataUnit dataUnit;
    QString lowerCommand = command.toLower();
    
    // 处理 clip_ 前缀
    if (lowerCommand.startsWith("clip_")) {
        lowerCommand = lowerCommand.mid(5);
    }
    
    // 根据命令类型构建数据单元
    // 卡扣1-4对应 LeftTop, LeftBottom, RightTop, RightBottom
    if (lowerCommand == "lefttop") {
        dataUnit = TrajectoryCodec::buildRunCommand(TrajectoryCodec::TrajectorySelect::Clip1);
        m_lastTrajectory = "lefttop";  // 记录上一次执行的轨迹
    } else if (lowerCommand == "leftbottom") {
        dataUnit = TrajectoryCodec::buildRunCommand(TrajectoryCodec::TrajectorySelect::Clip2);
        m_lastTrajectory = "leftbottom";  // 记录上一次执行的轨迹
    } else if (lowerCommand == "righttop") {
        dataUnit = TrajectoryCodec::buildRunCommand(TrajectoryCodec::TrajectorySelect::Clip3);
        m_lastTrajectory = "righttop";  // 记录上一次执行的轨迹
    } else if (lowerCommand == "rightbottom") {
        dataUnit = TrajectoryCodec::buildRunCommand(TrajectoryCodec::TrajectorySelect::Clip4);
        m_lastTrajectory = "rightbottom";  // 记录上一次执行的轨迹
    } else if (lowerCommand == "initialize") {
        dataUnit = TrajectoryCodec::buildInitCommand();
    } else if (lowerCommand == "reset") {
        // 复位：沿上一次执行的轨迹逆向移动
        TrajectoryCodec::TrajectorySelect trajectory = TrajectoryCodec::TrajectorySelect::Clip1;  // 默认
        if (m_lastTrajectory == "lefttop") {
            trajectory = TrajectoryCodec::TrajectorySelect::Clip1;
        } else if (m_lastTrajectory == "leftbottom") {
            trajectory = TrajectoryCodec::TrajectorySelect::Clip2;
        } else if (m_lastTrajectory == "righttop") {
            trajectory = TrajectoryCodec::TrajectorySelect::Clip3;
        } else if (m_lastTrajectory == "rightbottom") {
            trajectory = TrajectoryCodec::TrajectorySelect::Clip4;
        }
        qCInfo(autoModeViewModel) << "复位使用轨迹:" << m_lastTrajectory;
        dataUnit = TrajectoryCodec::buildResetCommand(trajectory);
    } else {
        qCWarning(autoModeViewModel) << "未知轨迹命令:" << command;
        return;
    }
    
    // 使用 MessageProtocol 将数据单元序列化为载荷
    QList<ProtocolDataUnit> units;
    units.append(dataUnit);
    QByteArray payload = MessageProtocol::packDataUnits(units);
    
    // 构建通信消息
    CommunicationMessage message;
    message.payload = payload;
    message.timestamp = QDateTime::currentDateTime();
    
    // 发送消息
    bool success = m_communicationService->sendMessage(SERIAL_MAIN_ID, message);
    
    if (success) {
        qCDebug(autoModeViewModel) << "轨迹命令发送成功:" << command
                                   << "dataType:" << Qt::hex << dataUnit.dataType
                                   << "payload:" << dataUnit.data.toHex();
    } else {
        qCWarning(autoModeViewModel) << "轨迹命令发送失败:" << command;
        setStatusMessage(tr("命令发送失败"));
    }
}

// ==================== 状态查询方法 ====================

bool AutoModeViewModel::canInitialize() const
{
    return m_isEnabled && m_systemState == "Idle" && !m_emergencyStop;
}

bool AutoModeViewModel::canSelectClip(const QString& clipName) const
{
    if (!m_isEnabled || m_emergencyStop) {
        return false;
    }
    
    // 允许在 "Initialized" 或 "Completed" 状态下选择卡扣
    if (m_systemState != "Initialized" && m_systemState != "Completed") {
        return false;
    }
    
    // 如果指定了卡扣名称，检查该卡扣是否已完成
    if (!clipName.isEmpty()) {
        if (isClipCompleted(clipName)) {
            return false;
        }
        
        // 检查轨迹组限制：初始化后必须先选择一组（1,2或3,4），复位后只能选择另一组
        if (m_currentTrajectoryGroup.isEmpty()) {
            // 第一次选择，允许任意轨迹
            return true;
        } else {
            // 已经有轨迹组，检查当前卡扣是否属于同一组
            QString clipGroup = getClipGroup(clipName);
            return clipGroup == m_currentTrajectoryGroup;
        }
    }
    
    return true;
}

bool AutoModeViewModel::canReset() const
{
    // 只有在完成了至少一条当前组的轨迹后才能复位
    return m_isEnabled && m_systemState == "Completed" && !m_emergencyStop && m_hasCompletedTrajectoryGroup;
}

bool AutoModeViewModel::canClear() const
{
    // 重置按钮可以随时点击（除了急停状态），用于清除所有状态
    return !m_emergencyStop;
}

bool AutoModeViewModel::isClipCompleted(const QString& clipName) const
{
    return m_clipCompletedStates.value(clipName, false).toBool();
}

// ==================== 私有槽函数 ====================

void AutoModeViewModel::onInitCheckTimeout()
{
    // 增加检测计数
    ++m_initCheckCount;
    
    // 超时检测
    if (m_initCheckCount >= INIT_TIMEOUT_COUNT) {
        m_initCheckTimer->stop();
        m_cylinderStopTimer->stop();
        
        qCWarning(autoModeViewModel) << "初始化超时，已等待" << (INIT_TIMEOUT_COUNT * INIT_CHECK_INTERVAL_MS / 1000) << "秒";
        
        setSystemState(QStringLiteral("Idle"));
        setProgress(0);
        setStatusMessage(tr("初始化超时，请检查设备连接"));
        
        emit initializeCompleted(false);
        return;
    }
    
    // 周期性检查初始化是否完成
    if (checkInitializationComplete()) {
        // 初始化完成
        m_initCheckTimer->stop();
        m_cylinderStopTimer->stop();  // 如果还在运行，也停止
        
        qCInfo(autoModeViewModel) << "初始化完成";
        
        setSystemState(QStringLiteral("Initialized"));
        setProgress(100);
        setStatusMessage(tr("初始化完成，请选择卡扣位置"));
        
        emit initializeCompleted(true);
    } else {
        // 更新进度（基于已到位的设备数量）
        int motorsDone = 0;
        int cylindersDone = 0;
        
        if (m_motorsViewModel) {
            for (auto it = m_targetMotorPositions.constBegin(); it != m_targetMotorPositions.constEnd(); ++it) {
                QVariantMap state = m_motorsViewModel->getMotorState(it.key());
                double currentPos = state.value("position", 0.0).toDouble();
                double targetPos = it.value();
                if (qAbs(currentPos - targetPos) <= POSITION_TOLERANCE) {
                    ++motorsDone;
                }
            }
        }
        
        // 简化：假设油缸缩回后状态变为stopped即完成
        if (m_cylindersViewModel) {
            for (int i = 1; i <= 6; ++i) {
                QVariantMap state = m_cylindersViewModel->getCylinderState(i);
                QString stateStr = state.value("state", "").toString();
                // 油缸状态为 stopped 或 retracted 视为完成
                if (stateStr == "stopped" || stateStr == "retracted") {
                    ++cylindersDone;
                }
            }
        }
        
        int total = m_targetMotorPositions.size() + 6;
        int done = motorsDone + cylindersDone;
        int progress = total > 0 ? (done * 100 / total) : 0;
        setProgress(qBound(0, progress, 99));  // 最多99%，100%表示完成
    }
}

void AutoModeViewModel::onCylinderStopTimeout()
{
    qCInfo(autoModeViewModel) << "油缸延时停止";
    
    // 延时后停止所有油缸
    if (m_cylindersViewModel) {
        m_cylindersViewModel->stopAllCylinders();
    }
    
    setStatusMessage(tr("油缸已停止，等待电机到位..."));
}

void AutoModeViewModel::onTrajectoryFeedback(quint8 status)
{
    qCInfo(autoModeViewModel) << "收到轨迹执行反馈, status:" << Qt::hex << status;
    
    // 状态码定义（与 TrajectoryCodec 一致）
    // 0x01 = Completed (轨迹执行完成)
    // 0x02 = InitCompleted (初始化完成)
    
    if (status == 0x01) {
        // 轨迹执行完成（卡扣任务或复位）
        if (m_selectedClip == "__reset__") {
            // 复位完成
            qCInfo(autoModeViewModel) << "复位完成";
            
            // 切换到另一组轨迹
            if (m_currentTrajectoryGroup == "Group12") {
                m_currentTrajectoryGroup = "Group34";
                qCInfo(autoModeViewModel) << "复位完成，切换到轨迹组 3,4";
                setStatusMessage(tr("复位完成，请选择右侧卡扣（3或4）"));
            } else if (m_currentTrajectoryGroup == "Group34") {
                m_currentTrajectoryGroup = "Group12";
                qCInfo(autoModeViewModel) << "复位完成，切换到轨迹组 1,2";
                setStatusMessage(tr("复位完成，请选择左侧卡扣（1或2）"));
            } else {
                qCWarning(autoModeViewModel) << "复位完成，但当前轨迹组未知:" << m_currentTrajectoryGroup;
                setStatusMessage(tr("复位完成，可继续选择卡扣"));
            }
            
            m_hasCompletedTrajectoryGroup = false;  // 重置完成标志，需要在新组中至少完成一条
            
            setSystemState(QStringLiteral("Initialized"));
            setSelectedClip(QString());
            setProgress(100);
            
            emit resetCompleted(true);
        } else if (!m_selectedClip.isEmpty()) {
            // 卡扣任务完成
            QString clipName = m_selectedClip;
            qCInfo(autoModeViewModel) << "卡扣任务完成:" << clipName;
            
            // 标记该卡扣已完成
            setClipCompleted(clipName, true);
            
            // 更新轨迹组状态
            if (m_currentTrajectoryGroup.isEmpty()) {
                // 第一次完成轨迹，设置当前轨迹组
                m_currentTrajectoryGroup = getClipGroup(clipName);
                qCInfo(autoModeViewModel) << "设置当前轨迹组:" << m_currentTrajectoryGroup;
            }
            
            // 检查当前组是否两条轨迹都完成了
            // Group12: LeftTop(1) 和 LeftBottom(2) 都完成
            // Group34: RightTop(3) 和 RightBottom(4) 都完成
            if (m_currentTrajectoryGroup == "Group12") {
                m_hasCompletedTrajectoryGroup = isClipCompleted("LeftTop") && isClipCompleted("LeftBottom");
            } else if (m_currentTrajectoryGroup == "Group34") {
                m_hasCompletedTrajectoryGroup = isClipCompleted("RightTop") && isClipCompleted("RightBottom");
            }
            qCDebug(autoModeViewModel) << "轨迹组完成状态:" << m_currentTrajectoryGroup 
                                       << "hasCompletedGroup:" << m_hasCompletedTrajectoryGroup;
            
            setSystemState(QStringLiteral("Completed"));
            setProgress(100);
            setStatusMessage(tr("%1 任务完成").arg(getClipDisplayName(clipName)));
            
            emit clipTaskCompleted(clipName, true);
        }
    } else if (status == 0x02) {
        // 初始化完成（下位机反馈）
        // 注意：当前初始化完成是通过检测电机/油缸位置来判断的
        // 此反馈可作为额外确认
        qCInfo(autoModeViewModel) << "收到下位机初始化完成反馈";
    }
}

// ==================== 内部方法 ====================

void AutoModeViewModel::setIsEnabled(bool enabled)
{
    if (m_isEnabled == enabled) return;
    m_isEnabled = enabled;
    emit isEnabledChanged();
    updateButtonStates();  // enabled 变化时更新按钮启用状态
}

void AutoModeViewModel::setSystemState(const QString& state)
{
    if (m_systemState == state) return;
    m_systemState = state;
    emit systemStateChanged();
    updateButtonStates();  // 状态变化时更新按钮启用状态
    qCDebug(autoModeViewModel) << "系统状态变更:" << state;
}

void AutoModeViewModel::setSelectedClip(const QString& clip)
{
    if (m_selectedClip == clip) return;
    m_selectedClip = clip;
    emit selectedClipChanged();
}

void AutoModeViewModel::setStatusMessage(const QString& message)
{
    if (m_statusMessage == message) return;
    m_statusMessage = message;
    emit statusMessageChanged();
}

void AutoModeViewModel::setEmergencyStop(bool stop)
{
    if (m_emergencyStop == stop) return;
    m_emergencyStop = stop;
    emit emergencyStopChanged();
}

void AutoModeViewModel::setProgress(int progress)
{
    if (m_progress == progress) return;
    m_progress = qBound(0, progress, 100);
    emit progressChanged();
}

void AutoModeViewModel::setClipCompleted(const QString& clipName, bool completed)
{
    if (m_clipCompletedStates.value(clipName).toBool() == completed) return;
    m_clipCompletedStates.insert(clipName, completed);
    emit clipCompletedStatesChanged();
    updateButtonStates();  // 卡扣完成状态变化时更新按钮启用状态
    qCDebug(autoModeViewModel) << "卡扣完成状态变更:" << clipName << "=" << completed;
}

// ==================== 按钮启用属性 setter ====================

void AutoModeViewModel::updateButtonStates()
{
    bool enableInit = canInitialize();
    bool enableLeftTop = canSelectClip("LeftTop");
    bool enableLeftBottom = canSelectClip("LeftBottom");
    bool enableRightTop = canSelectClip("RightTop");
    bool enableRightBottom = canSelectClip("RightBottom");
    bool enableReset = canReset();
    bool enableClear = canClear();
    
    if (m_canInitializeButton != enableInit) {
        m_canInitializeButton = enableInit;
        emit canInitializeButtonChanged();
    }
    if (m_canSelectLeftTopButton != enableLeftTop) {
        m_canSelectLeftTopButton = enableLeftTop;
        emit canSelectLeftTopButtonChanged();
    }
    if (m_canSelectLeftBottomButton != enableLeftBottom) {
        m_canSelectLeftBottomButton = enableLeftBottom;
        emit canSelectLeftBottomButtonChanged();
    }
    if (m_canSelectRightTopButton != enableRightTop) {
        m_canSelectRightTopButton = enableRightTop;
        emit canSelectRightTopButtonChanged();
    }
    if (m_canSelectRightBottomButton != enableRightBottom) {
        m_canSelectRightBottomButton = enableRightBottom;
        emit canSelectRightBottomButtonChanged();
    }
    if (m_canResetButton != enableReset) {
        m_canResetButton = enableReset;
        emit canResetButtonChanged();
    }
    if (m_canClearButton != enableClear) {
        m_canClearButton = enableClear;
        emit canClearButtonChanged();
    }
}

QString AutoModeViewModel::getClipDisplayName(const QString& clipName) const
{
    static const QMap<QString, QString> displayNames = {
        {"LeftTop", tr("左上卡扣")},
        {"LeftBottom", tr("左下卡扣")},
        {"RightTop", tr("右上卡扣")},
        {"RightBottom", tr("右下卡扣")}
    };
    return displayNames.value(clipName, clipName);
}

bool AutoModeViewModel::executeInitialization()
{
    qCInfo(autoModeViewModel) << "执行初始化流程：发送编码初始化指令";
    
    // 清除之前的目标位置缓存
    m_targetMotorPositions.clear();
    
    // ==================== 发送编码好的初始化指令 ====================
    // 直接通过 sendCommand 发送初始化指令，由下位机统一控制电机和油缸
    sendCommand("initialize");
    
    setProgress(50);
    setStatusMessage(tr("初始化指令已发送，等待设备到位..."));
    
    qCInfo(autoModeViewModel) << "初始化指令已发送，等待下位机反馈";
    return true;
    
    // ==================== 以下为旧的逐个设置电机位置的代码（已弃用） ====================
    /*
    // 检查依赖是否注入
    if (!m_configManager) {
        qCWarning(autoModeViewModel) << "ConfigurationManager 未注入，使用默认初始化参数";
    }
    
    // 获取配置
    QJsonObject config;
    if (m_configManager) {
        config = m_configManager->getDeviceConfig();
    }
    
    // 初始化电机
    if (m_motorsViewModel) {
        QJsonObject motorsConfig = config.value("motors").toObject();
        
        for (int motorId = 1; motorId <= 6; ++motorId) {
            QString motorKey = QString("motor_%1").arg(motorId);
            QJsonObject motorConfig = motorsConfig.value(motorKey).toObject();
            
            // 读取初始化位置，默认为0
            int initPosition = motorConfig.value("init_position").toInt(0);
            
            // 缓存目标位置用于完成检测
            m_targetMotorPositions.insert(motorId, initPosition);
            
            qCDebug(autoModeViewModel) << "电机" << motorId << "初始化到位置:" << initPosition;
            
            if (!m_motorsViewModel->setMotorPosition(motorId, initPosition)) {
                QString error = tr("电机%1控制失败，初始化中止").arg(motorId);
                qCWarning(autoModeViewModel) << error;
                setStatusMessage(error);
                return false;
            }
        }
        
        setProgress(20);
        setStatusMessage(tr("电机初始化中..."));
    } else {
        qCWarning(autoModeViewModel) << "MotorsViewModel 未注入，跳过电机初始化";
        setStatusMessage(tr("电机控制器未就绪"));
        return false;
    }
    
    // 初始化油缸（发送缩回指令）- 暂时保留注释
    // if (m_cylindersViewModel) {
    //     QJsonObject cylindersConfig = config.value("cylinders").toObject();
        
    //     for (int cylinderId = 1; cylinderId <= 6; ++cylinderId) {
    //         QString cylinderKey = QString("cylinder_%1").arg(cylinderId);
    //         QJsonObject cylinderConfig = cylindersConfig.value(cylinderKey).toObject();
            
    //         // 读取初始化状态，默认为缩回
    //         QString initState = cylinderConfig.value("init_state").toString("retract");
            
    //         qCDebug(autoModeViewModel) << "油缸" << cylinderId << "初始化状态:" << initState;
            
    //         if (initState == "extend") {
    //             m_cylindersViewModel->extendCylinder(cylinderId);
    //         } else {
    //             m_cylindersViewModel->retractCylinder(cylinderId);
    //         }
    //     }
        
    //     setProgress(40);
    //     setStatusMessage(tr("油缸初始化中..."));
    // } else {
    //     qCWarning(autoModeViewModel) << "CylindersViewModel 未注入，跳过油缸初始化";
    // }
    */
}

QString AutoModeViewModel::getClipGroup(const QString& clipName) const
{
    // LeftTop(1) 和 LeftBottom(2) 属于 Group12
    // RightTop(3) 和 RightBottom(4) 属于 Group34
    if (clipName == "LeftTop" || clipName == "LeftBottom") {
        return QStringLiteral("Group12");
    } else if (clipName == "RightTop" || clipName == "RightBottom") {
        return QStringLiteral("Group34");
    }
    return QString();
}

bool AutoModeViewModel::checkInitializationComplete()
{
    // 检查电机1、2、3是否回到初始位置(0度)，偏差容限为2度
    if (m_motorsViewModel) {
        // 检查电机1、2、3
        for (int motorId = 1; motorId <= 3; ++motorId) {
            QVariantMap state = m_motorsViewModel->getMotorState(motorId);
            double currentPosition = state.value("position", 0.0).toDouble();
            double targetPosition = 0.0;  // 初始位置为0度
            
            if (qAbs(currentPosition - targetPosition) > POSITION_TOLERANCE) {
                qCDebug(autoModeViewModel) << "电机" << motorId 
                                           << "未到位: 当前=" << currentPosition 
                                           << "度，目标=" << targetPosition << "度";
                return false;
            }
        }
    }
    
    qCInfo(autoModeViewModel) << "电机1、2、3已到达初始位置";
    return true;
}

} // namespace RCS
