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
    , m_motorStatus("未连接") 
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
    
    // 初始化电机状态列表
    for (int i = 1; i <= 6; ++i) {
        QVariantMap motorData;
        motorData["motorId"] = i;
        motorData["isConnected"] = false;
        motorData["speed"] = 0;
        motorData["position"] = 0;
        motorData["torque"] = 0.0;
        motorData["voltage"] = 0.0;
        motorData["temperature"] = 0;
        motorData["status"] = "未连接";
        motorData["isRunning"] = false;
        motorData["hasError"] = false;
        m_motorStates.append(motorData);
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
    
    // 初始化检查 - 确保当前选中电机的状态正确
    // 从 m_motorStates 同步状态到 m_motorStatus
    int index = m_selectedMotorId - 1;
    if (index >= 0 && index < m_motorStates.size()) {
        QString status = m_motorStates[index].toMap().value("status").toString();
        if (m_motorStatus != status) {
            m_motorStatus = status;
            emit motorStatusChanged();
            qDebug() << "[MotorTestViewModel] 初始化：同步电机" << m_selectedMotorId
                     << "状态为" << status;
        }
    }
    
    setStatusMessage("初始化完成，就绪");
    appendLog("电机测试模块已初始化");
}

void MotorTestViewModel::setSelectedMotorId(int id)
{
    if (m_selectedMotorId != id && id >= 1 && id <= 6) {
        m_selectedMotorId = id;
        emit selectedMotorIdChanged();
        
        appendLog(QString("选择电机: %1").arg(id));
        
        // 切换电机时，从 m_motorStates 同步状态
        int index = id - 1;
        if (index >= 0 && index < m_motorStates.size()) {
            QVariantMap motorData = m_motorStates[index].toMap();
            
            // 同步状态
            QString status = motorData.value("status").toString();
            if (m_motorStatus != status) {
                m_motorStatus = status;
                emit motorStatusChanged();
            }
            
            // 同步其他属性
            bool isConnected = motorData.value("isConnected").toBool();
            if (isConnected) {
                double speed = motorData.value("speed").toDouble();
                double position = motorData.value("position").toDouble();
                double torque = motorData.value("torque").toDouble();
                double voltage = motorData.value("voltage").toDouble();
                int temperature = motorData.value("temperature").toInt();
                
                if (qAbs(speed - m_currentSpeed) > VALUE_DEBOUNCE_THRESHOLD) {
                    m_currentSpeed = speed;
                    emit currentSpeedChanged();
                }
                if (qAbs(position - m_currentPosition) > VALUE_DEBOUNCE_THRESHOLD) {
                    m_currentPosition = position;
                    emit currentPositionChanged();
                }
                if (qAbs(torque - m_currentTorque) > VALUE_DEBOUNCE_THRESHOLD) {
                    m_currentTorque = torque;
                    emit currentTorqueChanged();
                }
                if (qAbs(voltage - m_currentVoltage) > VALUE_DEBOUNCE_THRESHOLD) {
                    m_currentVoltage = voltage;
                    emit currentVoltageChanged();
                }
                if (qAbs(temperature - m_currentTemperature) > VALUE_DEBOUNCE_THRESHOLD) {
                    m_currentTemperature = temperature;
                    emit currentTemperatureChanged();
                }
                
                bool isRunning = motorData.value("isRunning").toBool();
                if (m_isRunning != isRunning) {
                    m_isRunning = isRunning;
                    emit isRunningChanged();
                }
                
                bool hasError = motorData.value("hasError").toBool();
                if (m_hasError != hasError) {
                    m_hasError = hasError;
                    emit hasErrorChanged();
                }
            }
        }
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
    // 判断连接状态：只有收到真实反馈数据才认为已连接
    // status_bits为0xFF表示无效数据，其他情况需要综合判断是否有有效数据
    bool hasValidData = (info.status_bits != 0xFF) &&
                        (info.status_bits != 0x00 ||
                         info.voltage != 0 ||
                         info.temperature != 0 ||
                         qAbs(info.speed_rpm) > 0.01 ||
                         qAbs(info.position) > 0.01 ||
                         info.torque != 0);
    
    bool wasConnected = false;
    bool isConnected = hasValidData;
    int newCount = 0;
    
    {
        QMutexLocker locker(&m_connectionMutex);  // 🔒 加锁保护共享数据
        
        wasConnected = m_connectedMotors.contains(motorId);
        
        if (isConnected) {
            // 更新最后反馈时间（在锁内，updateLastFeedbackTime不需要再加锁）
            m_lastFeedbackTime[motorId] = QDateTime::currentMSecsSinceEpoch();
            
            if (!wasConnected) {
                m_connectedMotors.insert(motorId);
                m_connectedMotorCount = m_connectedMotors.size();
                newCount = m_connectedMotorCount;
            }
        } else if (!isConnected && wasConnected) {
            m_connectedMotors.remove(motorId);
            m_lastFeedbackTime.remove(motorId);
            m_connectedMotorCount = m_connectedMotors.size();
            newCount = m_connectedMotorCount;
        }
        
    }  // 🔓 锁自动释放
    
    // 更新 m_motorStates 列表中对应电机的状态
    int index = motorId - 1;
    if (index >= 0 && index < m_motorStates.size()) {
        QVariantMap motorData = m_motorStates[index].toMap();
        motorData["isConnected"] = isConnected;
        
        if (isConnected) {
            // 力矩单位转换：原始单位是0.1N·m，转换为N·m
            double torqueNm = info.torque / 10.0;
            
            motorData["speed"] = info.speed_rpm;
            motorData["position"] = info.position;
            motorData["torque"] = torqueNm;
            motorData["voltage"] = static_cast<double>(info.voltage);
            motorData["temperature"] = info.temperature;
            
            // 判断错误状态：status_bits != 1 表示有报错
            bool hasError = (info.status_bits != 0x0001);
            
            // 判断运行状态：基于速度（> 0.3 RPM）
            bool isRunning = (qAbs(info.speed_rpm) > SPEED_RUNNING_THRESHOLD);
            
            motorData["isRunning"] = isRunning;
            motorData["hasError"] = hasError;
            
            // 更新状态文本（区分正转/反转）
            QString status;
            if (hasError) {
                status = QString("错误 (0x%1)").arg(info.status_bits, 4, 16, QChar('0'));
            } else if (isRunning) {
                // 根据速度正负判断正转/反转
                if (info.speed_rpm > 0) {
                    status = "正转";
                } else {
                    status = "反转";
                }
            } else {
                status = "待机";
            }
            motorData["status"] = status;
        } else {
            // 未连接状态
            motorData["speed"] = 0;
            motorData["position"] = 0;
            motorData["torque"] = 0.0;
            motorData["voltage"] = 0.0;
            motorData["temperature"] = 0;
            motorData["status"] = "未连接";
            motorData["isRunning"] = false;
            motorData["hasError"] = false;
        }
        
        m_motorStates[index] = motorData;
    }
    
    // 在锁外发射信号（避免死锁）
    if (isConnected && !wasConnected) {
        emit connectedMotorCountChanged();
        qDebug() << "[MotorTestViewModel] 电机" << motorId << "已连接, 总数:" << newCount;
    } else if (!isConnected && wasConnected) {
        emit connectedMotorCountChanged();
        qDebug() << "[MotorTestViewModel] 电机" << motorId << "已断开, 总数:" << newCount;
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
    
    // 更新当前状态（带防抖：变化超过0.1才更新）
    double normalizedSpeed = normalizeValue(info.speed_rpm);
    if (qAbs(normalizedSpeed - m_currentSpeed) > VALUE_DEBOUNCE_THRESHOLD) {
        m_currentSpeed = normalizedSpeed;
        emit currentSpeedChanged();
    }
    
    double normalizedPosition = normalizeValue(info.position);
    if (qAbs(normalizedPosition - m_currentPosition) > VALUE_DEBOUNCE_THRESHOLD) {
        m_currentPosition = normalizedPosition;
        emit currentPositionChanged();
    }
    
    // 力矩单位转换：原始单位是0.1N·m，转换为N·m
    double torqueNm = normalizeValue(info.torque / 10.0);
    if (qAbs(torqueNm - m_currentTorque) > VALUE_DEBOUNCE_THRESHOLD) {
        m_currentTorque = torqueNm;
        emit currentTorqueChanged();
    }
    
    double normalizedVoltage = normalizeValue(info.voltage);
    if (qAbs(normalizedVoltage - m_currentVoltage) > VALUE_DEBOUNCE_THRESHOLD) {
        m_currentVoltage = normalizedVoltage;
        emit currentVoltageChanged();
    }
    
    if (qAbs(info.temperature - m_currentTemperature) > VALUE_DEBOUNCE_THRESHOLD) {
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
    // 首先检查是否已连接（需要加锁保护）
    bool isConnected = false;
    {
        QMutexLocker locker(&m_connectionMutex);  // 🔒 加锁保护
        isConnected = m_connectedMotors.contains(m_selectedMotorId);
    }  // 🔓 锁自动释放
    
    if (!isConnected) {
        QString status = "未连接";
        if (m_motorStatus != status) {
            m_motorStatus = status;
            emit motorStatusChanged();
        }
        return;
    }
    
    // 判断错误状态：status_bits != 1 表示有报错
    bool hasError = (info.status_bits != 0x0001);
    
    if (m_hasError != hasError) {
        m_hasError = hasError;
        emit hasErrorChanged();
    }
    
    // 判断运行状态：基于速度（> 0.3 RPM）
    bool isRunning = (qAbs(info.speed_rpm) > SPEED_RUNNING_THRESHOLD);
    
    if (m_isRunning != isRunning) {
        m_isRunning = isRunning;
        emit isRunningChanged();
    }
    
    // 更新状态文本（区分正转/反转）
    QString status;
    if (hasError) {
        status = QString("错误 (0x%1)").arg(info.status_bits, 4, 16, QChar('0'));
    } else if (isRunning) {
        // 根据速度正负判断正转/反转
        if (info.speed_rpm > 0) {
            status = "正转";
        } else {
            status = "反转";
        }
    } else {
        status = "待机";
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
    QList<quint8> timedOutMotors;
    int connectedCount = 0;
    bool selectedMotorTimedOut = false;
    
    {
        QMutexLocker locker(&m_connectionMutex);  // 🔒 加锁保护共享数据
        
        qint64 currentTime = QDateTime::currentMSecsSinceEpoch();
        
        // 检查所有已连接电机的超时情况（在锁内）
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
        
        // 超时不移除电机，只标记为未连接（保留在集合中）
        // 这样当数据恢复时，电机会自动重新连接
        // 只需要从m_connectedMotors中移除，但保留m_lastFeedbackTime用于下次检测
        for (quint8 motorId : timedOutMotors) {
            m_connectedMotors.remove(motorId);
            // 不删除 m_lastFeedbackTime，保留用于下次数据到达时判断
        }
        
        // 更新连接计数（在锁内）
        m_connectedMotorCount = m_connectedMotors.size();
        connectedCount = m_connectedMotorCount;
        
        // 检查当前选中的电机是否超时
        selectedMotorTimedOut = timedOutMotors.contains(m_selectedMotorId);
        
    }  // 🔓 锁自动释放
    
    // 使用QMetaObject::invokeMethod确保信号在主线程中发射
    if (!timedOutMotors.isEmpty()) {
        // 如果当前选中的电机超时，更新状态为"未连接"
        if (selectedMotorTimedOut) {
            QMetaObject::invokeMethod(this, [this]() {
                if (m_motorStatus != "未连接") {
                    m_motorStatus = "未连接";
                    emit motorStatusChanged();
                }
            }, Qt::QueuedConnection);
        }
        
        // 更新连接计数信号（使用QMetaObject::invokeMethod确保线程安全）
        QMetaObject::invokeMethod(this, [this]() {
            emit connectedMotorCountChanged();
        }, Qt::QueuedConnection);
        
        qDebug() << "[MotorTestViewModel] 超时检测：" << timedOutMotors.size()
                 << "个电机标记为未连接，当前连接数:" << connectedCount;
    }
}

void MotorTestViewModel::updateLastFeedbackTime(quint8 motorId)
{
    m_lastFeedbackTime[motorId] = QDateTime::currentMSecsSinceEpoch();
}

QVariantList MotorTestViewModel::getMotorViewModels() const
{
    // 直接返回 m_motorStates，它已经包含了所有6个电机的状态信息
    return m_motorStates;
}

double MotorTestViewModel::normalizeValue(double value) const
{
    // 处理-0显示问题：将接近0的值统一为0
    if (qAbs(value) < 0.001) {
        return 0.0;
    }
    return value;
}

QString MotorTestViewModel::motorStatus() const
{
    // 统一状态管理：从 m_motorStates 读取状态
    int index = m_selectedMotorId - 1;
    if (index >= 0 && index < m_motorStates.size()) {
        return m_motorStates[index].toMap().value("status").toString();
    }
    return "未连接";  // 默认返回"未连接"
}

} // namespace RCS

