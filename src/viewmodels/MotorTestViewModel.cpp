#include "MotorTestViewModel.h"
#include "../commands/DeviceCommands.h"
#include "../events/DeviceEvents.h"
#include <QDebug>
#include <QDateTime>

namespace RCS {

MotorTestViewModel::MotorTestViewModel(QObject* parent)
    : QObject(parent)
    , m_commandBus(nullptr)
    , m_eventBus(nullptr)
    , m_stateStore(nullptr)
    , m_selectedMotorId(1)
    , m_targetSpeed(0)
    , m_targetPosition(0)
    , m_targetTorque(0)
    , m_controlMode("speed")
    , m_currentSpeed(0)
    , m_currentPosition(0)
    , m_currentTorque(0)
    , m_currentVoltage(0.0)
    , m_currentTemperature(0)
    , m_motorStatus("未知")
    , m_isRunning(false)
    , m_hasError(false)
    , m_isCalibrating(false)
    , m_statusMessage("就绪")
    , m_autoScroll(true)
    , m_connectedMotorCount(0)
    , m_connectionCheckTimer(nullptr)
{
    qDebug() << "[MotorTestViewModel] 创建电机测试视图模型";
    
    // 初始化电机列表 (1-6号电机)
    for (int i = 1; i <= 6; ++i) {
        m_motorList.append(QString("电机 %1").arg(i));
    }
    
    // 初始化超时检测定时器
    m_connectionCheckTimer = new QTimer(this);
    m_connectionCheckTimer->setInterval(1000);  // 每秒检查一次
    connect(m_connectionCheckTimer, &QTimer::timeout, this, &MotorTestViewModel::checkConnectionTimeout);
    m_connectionCheckTimer->start();
    
    qDebug() << "[MotorTestViewModel] 超时检测定时器已启动";
}

MotorTestViewModel::~MotorTestViewModel()
{
    qDebug() << "[MotorTestViewModel] 销毁电机测试视图模型";
    
    if (m_connectionCheckTimer) {
        m_connectionCheckTimer->stop();
    }
}

void MotorTestViewModel::setCommandBus(ICommandBus* commandBus)
{
    m_commandBus = commandBus;
    qDebug() << "[MotorTestViewModel] 命令总线已设置";
}

void MotorTestViewModel::setEventBus(IEventBus* eventBus)
{
    m_eventBus = eventBus;
    qDebug() << "[MotorTestViewModel] 事件总线已设置";
}

void MotorTestViewModel::setStateStore(IStateStore* stateStore)
{
    m_stateStore = stateStore;
    qDebug() << "[MotorTestViewModel] 状态存储已设置";
}

void MotorTestViewModel::initialize()
{
    qDebug() << "[MotorTestViewModel] 初始化";
    
    if (!m_commandBus || !m_eventBus || !m_stateStore) {
        qWarning() << "[MotorTestViewModel] 依赖注入未完成";
        setStatusMessage("初始化失败: 依赖注入未完成");
        return;
    }
    
    // 设置事件订阅
    setupEventSubscriptions();
    
    setStatusMessage("初始化完成，就绪");
    appendLog("电机测试模块已初始化");
}

void MotorTestViewModel::setSelectedMotorId(int id)
{
    if (m_selectedMotorId != id && id >= 1 && id <= 6) {
        m_selectedMotorId = id;
        emit selectedMotorIdChanged();
        
        appendLog(QString("选择电机: %1").arg(id));
        
        // TODO: 刷新当前电机状态（从StateStore）
        // 目前StateStore使用Redux模式，需要使用StateSelector
        // 这里暂时注释，通过事件订阅来更新状态
        
        // if (m_stateStore) {
        //     // 需要使用StateSelector lambda来选择状态
        //     auto selector = [id](const QVariantMap& state) -> QVariant {
        //         return state.value(QString("motor_%1").arg(id));
        //     };
        //     QVariant motorState = m_stateStore->getState(selector);
        //     // ...
        // }
    }
}

void MotorTestViewModel::setTargetSpeed(int speed)
{
    if (m_targetSpeed != speed) {
        m_targetSpeed = speed;
        emit targetSpeedChanged();
    }
}

void MotorTestViewModel::setTargetPosition(int position)
{
    if (m_targetPosition != position) {
        m_targetPosition = position;
        emit targetPositionChanged();
    }
}

void MotorTestViewModel::setTargetTorque(int torque)
{
    if (m_targetTorque != torque) {
        m_targetTorque = torque;
        emit targetTorqueChanged();
    }
}

void MotorTestViewModel::setControlMode(const QString& mode)
{
    if (m_controlMode != mode) {
        m_controlMode = mode;
        emit controlModeChanged();
        appendLog(QString("切换控制模式: %1").arg(mode));
    }
}

void MotorTestViewModel::setAutoScroll(bool autoScroll)
{
    if (m_autoScroll != autoScroll) {
        m_autoScroll = autoScroll;
        emit autoScrollChanged();
    }
}

void MotorTestViewModel::startMotor()
{
    if (!m_commandBus) {
        setStatusMessage("命令总线未初始化");
        return;
    }
    
    qDebug() << "[MotorTestViewModel] 启动电机" << m_selectedMotorId 
             << "模式:" << m_controlMode;
    
    MotorControlType controlType;
    qint16 value;
    
    if (m_controlMode == "speed") {
        controlType = MotorControlType::Speed;
        value = static_cast<qint16>(m_targetSpeed);
        appendLog(QString("发送速度控制命令: 电机%1, 速度=%2 RPM")
                  .arg(m_selectedMotorId).arg(value));
    }
    else if (m_controlMode == "position") {
        controlType = MotorControlType::Position;
        value = static_cast<qint16>(m_targetPosition);
        appendLog(QString("发送位置控制命令: 电机%1, 位置=%2")
                  .arg(m_selectedMotorId).arg(value));
    }
    else if (m_controlMode == "torque") {
        controlType = MotorControlType::Torque;
        value = static_cast<qint16>(m_targetTorque);
        appendLog(QString("发送力矩控制命令: 电机%1, 力矩=%2%")
                  .arg(m_selectedMotorId).arg(value));
    }
    else {
        setStatusMessage("未知的控制模式: " + m_controlMode);
        return;
    }
    
    // 创建控制命令
    auto cmd = std::make_shared<ControlMotorCommand>(
        static_cast<quint8>(m_selectedMotorId),
        controlType,
        value
    );
    
    // 执行命令
    m_commandBus->execute(cmd);
    
    setStatusMessage(QString("已发送控制命令: 电机%1").arg(m_selectedMotorId));
}

void MotorTestViewModel::stopMotor()
{
    if (!m_commandBus) {
        setStatusMessage("命令总线未初始化");
        return;
    }
    
    qDebug() << "[MotorTestViewModel] 停止电机" << m_selectedMotorId;
    
    appendLog(QString("发送停止命令: 电机%1").arg(m_selectedMotorId));
    
    // 创建停止命令
    auto cmd = std::make_shared<MotorStopCommand>(
        static_cast<quint8>(m_selectedMotorId)
    );
    
    // 执行命令
    m_commandBus->execute(cmd);
    
    setStatusMessage(QString("已发送停止命令: 电机%1").arg(m_selectedMotorId));
}

void MotorTestViewModel::calibrateMotor()
{
    if (!m_commandBus) {
        setStatusMessage("命令总线未初始化");
        return;
    }
    
    qDebug() << "[MotorTestViewModel] 校准电机" << m_selectedMotorId;
    
    appendLog(QString("发送校准命令: 电机%1").arg(m_selectedMotorId));
    
    // 创建校准命令
    auto cmd = std::make_shared<MotorCalibrateCommand>(
        static_cast<quint8>(m_selectedMotorId)
    );
    
    // 执行命令
    m_commandBus->execute(cmd);
    
    setStatusMessage(QString("已发送校准命令: 电机%1").arg(m_selectedMotorId));
}

void MotorTestViewModel::registerMotor()
{
    // TODO: 实现电机注册功能
    // 这里可以发送一个注册命令，或者直接调用MotorService
    
    appendLog(QString("注册电机功能待实现: 电机%1").arg(m_selectedMotorId));
    setStatusMessage("注册功能待实现");
}

void MotorTestViewModel::clearLog()
{
    m_motorDataLog.clear();
    emit motorDataLogChanged();
    appendLog("日志已清空");
}

void MotorTestViewModel::refreshMotorList()
{
    // 从StateStore刷新电机列表
    if (!m_stateStore) {
        return;
    }
    
    appendLog("刷新电机列表...");
    
    // TODO: 从StateStore查询已注册的电机
    // 目前使用固定列表
    
    setStatusMessage("电机列表已刷新");
}

void MotorTestViewModel::setupEventSubscriptions()
{
    if (!m_eventBus) {
        qWarning() << "[MotorTestViewModel] EventBus未设置，无法订阅事件";
        return;
    }
    
    qDebug() << "[MotorTestViewModel] 设置事件订阅";
    
    // 订阅电机状态变化事件
    m_eventBus->subscribe("MOTOR_STATE_CHANGED", 
        [this](std::shared_ptr<IEvent> event) {
            auto motorEvent = std::dynamic_pointer_cast<MotorStateChangedEvent>(event);
            if (motorEvent) {
//                qDebug() << "[MotorTestViewModel] 收到电机状态变化事件:"
//                         << "电机" << motorEvent->motorId();
                onMotorStateChanged(motorEvent->motorId(), motorEvent->info());
            }
        });
    
    // 订阅电机错误事件
    m_eventBus->subscribe("MOTOR_ERROR", 
        [this](std::shared_ptr<IEvent> event) {
            auto errorEvent = std::dynamic_pointer_cast<MotorErrorEvent>(event);
            if (errorEvent) {
                qDebug() << "[MotorTestViewModel] 收到电机错误事件:"
                         << "电机" << errorEvent->motorId()
                         << "错误:" << errorEvent->error();
                onMotorError(errorEvent->motorId(), errorEvent->error());
            }
        });
    
    // 订阅电机校准完成事件
    m_eventBus->subscribe("MOTOR_CALIBRATED", 
        [this](std::shared_ptr<IEvent> event) {
            auto calibrateEvent = std::dynamic_pointer_cast<MotorCalibratedEvent>(event);
            if (calibrateEvent) {
                qDebug() << "[MotorTestViewModel] 收到电机校准事件:"
                         << "电机" << calibrateEvent->motorId()
                         << "成功:" << calibrateEvent->success();
                onMotorCalibrated(calibrateEvent->motorId(), calibrateEvent->success());
            }
        });
    
    qDebug() << "[MotorTestViewModel] 事件订阅设置完成";
}

void MotorTestViewModel::onMotorStateChanged(quint8 motorId, const MotorInfo& info)
{
    // 更新连接统计
    // 判断连接状态：只有收到真实反馈数据才认为已连接
    // status_bits为0xFF表示无效数据，其他情况需要综合判断是否有有效数据
    bool hasValidData = (info.status_bits != 0xFF) &&
                        (info.status_bits != 0x00 ||
                         info.voltage != 0 ||
                         info.temperature != 0 ||
                         qAbs(info.speed_rpm) > 0.01 ||
                         qAbs(info.position) > 0.01 ||
                         info.torque != 0);
    
    bool wasConnected = m_connectedMotors.contains(motorId);
    bool isConnected = hasValidData;
    
    if (isConnected) {
        // 更新最后反馈时间
        updateLastFeedbackTime(motorId);
        
        if (!wasConnected) {
            m_connectedMotors.insert(motorId);
            m_connectedMotorCount = m_connectedMotors.size();
            emit connectedMotorCountChanged();
            qDebug() << "[MotorTestViewModel] 电机" << motorId << "已连接, 总数:" << m_connectedMotorCount;
        }
    } else if (!isConnected && wasConnected) {
        m_connectedMotors.remove(motorId);
        m_lastFeedbackTime.remove(motorId);
        m_connectedMotorCount = m_connectedMotors.size();
        emit connectedMotorCountChanged();
        qDebug() << "[MotorTestViewModel] 电机" << motorId << "已断开, 总数:" << m_connectedMotorCount;
    }
    
    // 只处理当前选中的电机
    if (motorId != m_selectedMotorId) {
        return;
    }
    
    // 如果电机未连接，显示"未连接"状态
    if (!isConnected) {
        if (m_motorStatus != "未连接") {
            m_motorStatus = "未连接";
            emit motorStatusChanged();
        }
        return;
    }
    
//    qDebug() << "[MotorTestViewModel] 处理电机" << motorId << "状态变化";
    
    // 更新当前状态
    if (m_currentSpeed != info.speed_rpm) {
        m_currentSpeed = info.speed_rpm;
        emit currentSpeedChanged();
    }
    
    if (m_currentPosition != info.position) {
        m_currentPosition = info.position;
        emit currentPositionChanged();
    }
    
    // 力矩单位转换：原始单位是0.1N·m，转换为N·m
    double torqueNm = info.torque / 10.0;
    if (m_currentTorque != torqueNm) {
        m_currentTorque = torqueNm;
        emit currentTorqueChanged();
    }
    
    if (m_currentVoltage != info.voltage) {
        m_currentVoltage = info.voltage;
        emit currentVoltageChanged();
    }
    
    if (m_currentTemperature != info.temperature) {
        m_currentTemperature = info.temperature;
        emit currentTemperatureChanged();
    }
    
    // 更新状态标志
    updateMotorStatus(info);
    
    // 记录日志
    appendLog(QString("电机%1状态更新: 速度=%2 RPM, 位置=%3°, 温度=%4°C, 电压=%5V, 力矩=%6N·m")
              .arg(motorId)
              .arg(info.speed_rpm)
              .arg(info.position)
              .arg(info.temperature)
              .arg(static_cast<double>(info.voltage), 0, 'f', 2)
              .arg(info.torque));
}

void MotorTestViewModel::onMotorError(quint8 motorId, const QString& error)
{
    // 只处理当前选中的电机
    if (motorId != m_selectedMotorId) {
        return;
    }
    
    qWarning() << "[MotorTestViewModel] 电机" << motorId << "错误:" << error;
    
    m_hasError = true;
    emit hasErrorChanged();
    
    setStatusMessage(QString("错误: %1").arg(error));
    appendLog(QString("⚠️ 电机%1错误: %2").arg(motorId).arg(error));
}

void MotorTestViewModel::onMotorCalibrated(quint8 motorId, bool success)
{
    // 只处理当前选中的电机
    if (motorId != m_selectedMotorId) {
        return;
    }
    
    qDebug() << "[MotorTestViewModel] 电机" << motorId << "校准完成:" << success;
    
    m_isCalibrating = false;
    emit isCalibratingChanged();
    
    if (success) {
        setStatusMessage(QString("电机%1校准成功").arg(motorId));
        appendLog(QString("✓ 电机%1校准成功").arg(motorId));
    } else {
        setStatusMessage(QString("电机%1校准失败").arg(motorId));
        appendLog(QString("✗ 电机%1校准失败").arg(motorId));
    }
}

void MotorTestViewModel::appendLog(const QString& message)
{
    QString timestamp = QDateTime::currentDateTime().toString("hh:mm:ss.zzz");
    QString logEntry = QString("[%1] %2\n").arg(timestamp, message);
    
    m_motorDataLog.append(logEntry);
    
    // 限制日志行数
    int lineCount = m_motorDataLog.count('\n');
    if (lineCount > MAX_LOG_LINES) {
        // 移除前面的行
        int removeCount = lineCount - MAX_LOG_LINES;
        int pos = 0;
        for (int i = 0; i < removeCount; ++i) {
            pos = m_motorDataLog.indexOf('\n', pos) + 1;
        }
        m_motorDataLog.remove(0, pos);
    }
    
    emit motorDataLogChanged();
}

void MotorTestViewModel::updateMotorStatus(const MotorInfo& info)
{
    // 首先检查是否已连接
    if (!m_connectedMotors.contains(m_selectedMotorId)) {
        QString status = "未连接";
        if (m_motorStatus != status) {
            m_motorStatus = status;
            emit motorStatusChanged();
        }
        return;
    }
    
    // 解析状态位
    bool running = (info.status_bits & 0x01) != 0;
    bool error = (info.status_bits & 0x02) != 0;
    bool calibrated = (info.status_bits & 0x04) != 0;
    
    if (m_isRunning != running) {
        m_isRunning = running;
        emit isRunningChanged();
    }
    
    if (m_hasError != error) {
        m_hasError = error;
        emit hasErrorChanged();
    }
    
    // 更新状态文本
    QString status;
    if (error) {
        status = "错误";
    } else if (running) {
        status = "运行中";
    } else if (calibrated) {
        status = "已校准";
    } else {
        status = "停止";
    }
    
    if (m_motorStatus != status) {
        m_motorStatus = status;
        emit motorStatusChanged();
    }
}

void MotorTestViewModel::setStatusMessage(const QString& message)
{
    if (m_statusMessage != message) {
        m_statusMessage = message;
        emit statusMessageChanged();
        qDebug() << "[MotorTestViewModel] 状态:" << message;
    }
}

void MotorTestViewModel::checkConnectionTimeout()
{
    qint64 currentTime = QDateTime::currentMSecsSinceEpoch();
    QList<quint8> timedOutMotors;
    
    // 检查所有已连接电机的超时情况
    for (quint8 motorId : m_connectedMotors) {
        if (m_lastFeedbackTime.contains(motorId)) {
            qint64 lastTime = m_lastFeedbackTime[motorId];
            qint64 elapsed = currentTime - lastTime;
            
            if (elapsed > CONNECTION_TIMEOUT_MS) {
                timedOutMotors.append(motorId);
                qDebug() << "[MotorTestViewModel] 电机" << motorId << "超时，已" << elapsed << "ms无反馈";
            }
        }
    }
    
    // 移除超时的电机
    for (quint8 motorId : timedOutMotors) {
        m_connectedMotors.remove(motorId);
        m_lastFeedbackTime.remove(motorId);
        
        // 如果是当前选中的电机，更新状态
        if (motorId == m_selectedMotorId) {
            if (m_motorStatus != "未连接") {
                m_motorStatus = "未连接";
                emit motorStatusChanged();
            }
        }
    }
    
    // 更新连接计数
    if (!timedOutMotors.isEmpty()) {
        m_connectedMotorCount = m_connectedMotors.size();
        emit connectedMotorCountChanged();
        qDebug() << "[MotorTestViewModel] 超时检测：移除" << timedOutMotors.size()
                 << "个电机，剩余" << m_connectedMotorCount << "个";
    }
}

void MotorTestViewModel::updateLastFeedbackTime(quint8 motorId)
{
    m_lastFeedbackTime[motorId] = QDateTime::currentMSecsSinceEpoch();
}

} // namespace RCS

