#include "MotorTestViewModel.h"
#include <QFile>
#include <QTextStream>
#include <QDateTime>

namespace RCS {

// ========== 构造函数/析构函数 ==========

MotorTestViewModel::MotorTestViewModel(quint8 motorId, QObject* parent)
    : MotorsViewModel(parent)  // ⭐ 调用父类构造函数
    , m_motorId(motorId)
    , m_targetSpeed(0)
    , m_targetPosition(0)
    , m_targetTorque(0)
    , m_controlMode("speed")
    , m_autoScroll(true)
    , m_operationCount(0)
    , m_errorCount(0)
    , m_isTestRunning(false)
    , m_testProgress(0)
    , m_testTimer(new QTimer(this))
{
    // 连接测试定时器
    connect(m_testTimer, &QTimer::timeout, this, [this]() {
        if (m_currentTestType == "speed") {
            executeSpeedTestStep();
        } else if (m_currentTestType == "position") {
            executePositionTestStep();
        }
    });
    
    // 记录初始化日志
    appendLog(QString("电机 %1 测试模块已创建").arg(motorId));
}

MotorTestViewModel::~MotorTestViewModel()
{
    if (m_isTestRunning) {
        stopCurrentTest();
    }
}

// ========== 电机控制属性设置器 ==========

void MotorTestViewModel::setMotorId(int motorId)
{
    if (m_motorId != motorId && motorId >= 1 && motorId <= MOTOR_COUNT) {
        m_motorId = motorId;
        emit motorIdChanged();
        appendLog(QString("切换到电机 %1").arg(motorId));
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
    }
}

// ========== 测试属性设置器 ==========

void MotorTestViewModel::setAutoScroll(bool autoScroll)
{
    if (m_autoScroll != autoScroll) {
        m_autoScroll = autoScroll;
        emit autoScrollChanged();
    }
}

int MotorTestViewModel::testDuration() const
{
    if (!m_testStartTime.isValid()) {
        return 0;
    }
    return m_testStartTime.secsTo(QDateTime::currentDateTime());
}

// ========== 电机控制方法 ==========

void MotorTestViewModel::start()
{
    // 记录日志
    appendLog(QString("启动电机 %1，目标速度: %2 RPM，控制模式: %3")
              .arg(m_motorId)
              .arg(m_targetSpeed)
              .arg(m_controlMode));
    
    // 根据控制模式调用父类方法
    if (m_controlMode == "speed") {
        setMotorSpeed(m_motorId, m_targetSpeed);
    } else if (m_controlMode == "position") {
        setMotorPosition(m_motorId, m_targetPosition);
    } else if (m_controlMode == "torque") {
        setMotorTorque(m_motorId, m_targetTorque);
    }
    
    // 增加操作计数
    incrementOperationCount();
}

void MotorTestViewModel::stop()
{
    // 记录日志
    appendLog(QString("停止电机 %1").arg(m_motorId));
    
    // 调用父类方法
    stopMotor(m_motorId);
    
    // 增加操作计数
    incrementOperationCount();
}

void MotorTestViewModel::emergencyStop()
{
    // 记录日志
    appendLog(QString("急停电机 %1").arg(m_motorId), "WARNING");
    
    // 调用父类方法停止所有电机
    stopAllMotors();
    
    // 增加操作计数
    incrementOperationCount();
}

// ========== 日志管理 ==========

void MotorTestViewModel::clearLog()
{
    m_motorDataLog.clear();
    emit motorDataLogChanged();
    
    appendLog("日志已清空");
}

void MotorTestViewModel::exportLog()
{
    // TODO: 实现文件选择对话框
    // 这里先使用默认文件名
    QString fileName = QString("motor_%1_test_log_%2.txt")
                       .arg(m_motorId)
                       .arg(QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss"));
    
    if (exportLogToFile(fileName)) {
        appendLog(QString("日志已导出到: %1").arg(fileName));
    } else {
        appendLog(QString("日志导出失败: %1").arg(fileName), "ERROR");
        incrementErrorCount();
    }
}

bool MotorTestViewModel::exportLogToFile(const QString& filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        return false;
    }
    
    QTextStream out(&file);
    out << "========== 电机测试日志 ==========\n";
    out << "电机ID: " << m_motorId << "\n";
    out << "导出时间: " << QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss") << "\n";
    out << "测试开始时间: " << m_testStartTime.toString("yyyy-MM-dd HH:mm:ss") << "\n";
    out << "测试持续时间: " << testDuration() << " 秒\n";
    out << "操作计数: " << m_operationCount << "\n";
    out << "错误计数: " << m_errorCount << "\n";
    out << "==================================\n\n";
    out << m_motorDataLog;
    
    file.close();
    return true;
}

// ========== 测试控制 ==========

void MotorTestViewModel::startTestSession()
{
    m_testStartTime = QDateTime::currentDateTime();
    m_operationCount = 0;
    m_errorCount = 0;
    
    emit testStartTimeChanged();
    emit operationCountChanged();
    emit errorCountChanged();
    
    appendLog("========== 测试会话开始 ==========");
    appendLog(QString("开始时间: %1").arg(m_testStartTime.toString("yyyy-MM-dd HH:mm:ss")));
}

void MotorTestViewModel::endTestSession()
{
    appendLog("========== 测试会话结束 ==========");
    appendLog(QString("结束时间: %1").arg(QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss")));
    appendLog(QString("测试持续时间: %1 秒").arg(testDuration()));
    appendLog(QString("总操作次数: %1").arg(m_operationCount));
    appendLog(QString("总错误次数: %1").arg(m_errorCount));
    
    emit testDurationChanged();
}

void MotorTestViewModel::stopCurrentTest()
{
    if (!m_isTestRunning) {
        return;
    }
    
    m_testTimer->stop();
    setTestRunning(false);
    
    appendLog(QString("测试已停止: %1").arg(m_currentTestType), "WARNING");
    
    emit testCompleted(m_currentTestType, false, "测试被用户停止");
}

// ========== 高级测试功能 ==========

void MotorTestViewModel::runSpeedTest(int startSpeed, int endSpeed, int step, int duration)
{
    if (m_isTestRunning) {
        appendLog("已有测试正在运行，请先停止", "WARNING");
        return;
    }
    
    // 初始化速度测试参数
    m_speedTestParams.currentSpeed = startSpeed;
    m_speedTestParams.endSpeed = endSpeed;
    m_speedTestParams.step = step;
    m_speedTestParams.duration = duration;
    m_speedTestParams.currentStep = 0;
    m_speedTestParams.totalSteps = (endSpeed - startSpeed) / step + 1;
    
    setTestRunning(true, "speed");
    updateTestProgress(0);
    
    appendLog(QString("开始速度测试: %1 -> %2 RPM, 步进: %3, 持续时间: %4 ms")
              .arg(startSpeed).arg(endSpeed).arg(step).arg(duration));
    
    // 启动定时器
    m_testTimer->start(duration);
    
    // 执行第一步
    executeSpeedTestStep();
}

void MotorTestViewModel::runPositionTest(int startPos, int endPos, int cycles)
{
    if (m_isTestRunning) {
        appendLog("已有测试正在运行，请先停止", "WARNING");
        return;
    }
    
    // 初始化位置测试参数
    m_positionTestParams.startPos = startPos;
    m_positionTestParams.endPos = endPos;
    m_positionTestParams.currentCycle = 0;
    m_positionTestParams.totalCycles = cycles;
    m_positionTestParams.movingToEnd = true;
    
    setTestRunning(true, "position");
    updateTestProgress(0);
    
    appendLog(QString("开始位置测试: %1 <-> %2 度, 循环次数: %3")
              .arg(startPos).arg(endPos).arg(cycles));
    
    // 启动定时器（每2秒切换一次位置）
    m_testTimer->start(2000);
    
    // 执行第一步
    executePositionTestStep();
}

void MotorTestViewModel::runTorqueTest(int torque, int duration)
{
    if (m_isTestRunning) {
        appendLog("已有测试正在运行，请先停止", "WARNING");
        return;
    }
    
    setTestRunning(true, "torque");
    updateTestProgress(0);
    
    appendLog(QString("开始力矩测试: 力矩 %1%, 持续时间: %2 ms")
              .arg(torque).arg(duration));
    
    // 设置力矩并启动
    m_targetTorque = torque;
    emit targetTorqueChanged();
    m_controlMode = "torque";
    emit controlModeChanged();
    start();
    
    // 定时停止
    QTimer::singleShot(duration, this, [this]() {
        stop();
        setTestRunning(false);
        updateTestProgress(100);
        appendLog("力矩测试完成");
        emit testCompleted("torque", true, "测试成功完成");
    });
}

void MotorTestViewModel::runComprehensiveTest()
{
    if (m_isTestRunning) {
        appendLog("已有测试正在运行，请先停止", "WARNING");
        return;
    }
    
    appendLog("========== 开始综合测试 ==========");
    
    // TODO: 实现综合测试流程
    // 1. 速度测试
    // 2. 位置测试
    // 3. 力矩测试
    
    appendLog("综合测试功能待实现", "WARNING");
}

// ========== 快速操作 ==========

void MotorTestViewModel::quickStartWithSpeed(int speed)
{
    appendLog(QString("快速启动: 速度 %1 RPM").arg(speed));
    
    m_controlMode = "speed";
    emit controlModeChanged();
    m_targetSpeed = speed;
    emit targetSpeedChanged();
    start();
}

void MotorTestViewModel::quickMoveToPosition(int position)
{
    appendLog(QString("快速移动: 位置 %1 度").arg(position));
    
    m_controlMode = "position";
    emit controlModeChanged();
    m_targetPosition = position;
    emit targetPositionChanged();
    start();
}

void MotorTestViewModel::applyTestPreset(const QString& presetName)
{
    appendLog(QString("应用测试预设: %1").arg(presetName));
    
    if (presetName == "low_speed") {
        m_controlMode = "speed";
        emit controlModeChanged();
        m_targetSpeed = 500;
        emit targetSpeedChanged();
    } else if (presetName == "high_speed") {
        m_controlMode = "speed";
        emit controlModeChanged();
        m_targetSpeed = 3000;
        emit targetSpeedChanged();
    } else if (presetName == "position_test") {
        m_controlMode = "position";
        emit controlModeChanged();
        m_targetPosition = 90;
        emit targetPositionChanged();
    } else {
        appendLog(QString("未知的预设: %1").arg(presetName), "WARNING");
    }
}

// ========== 保护方法 ==========

void MotorTestViewModel::appendLog(const QString& message, const QString& level)
{
    QString timestamp = QDateTime::currentDateTime().toString("HH:mm:ss.zzz");
    QString logLine = QString("[%1] [%2] %3\n").arg(timestamp).arg(level).arg(message);
    
    m_motorDataLog.append(logLine);
    
    // 限制日志行数
    QStringList lines = m_motorDataLog.split('\n');
    if (lines.size() > MAX_LOG_LINES) {
        lines = lines.mid(lines.size() - MAX_LOG_LINES);
        m_motorDataLog = lines.join('\n');
    }
    
    emit motorDataLogChanged();
}

void MotorTestViewModel::incrementOperationCount()
{
    m_operationCount++;
    emit operationCountChanged();
}

void MotorTestViewModel::incrementErrorCount()
{
    m_errorCount++;
    emit errorCountChanged();
}

void MotorTestViewModel::setTestRunning(bool running, const QString& testType)
{
    if (m_isTestRunning != running) {
        m_isTestRunning = running;
        emit isTestRunningChanged();
    }
    
    if (m_currentTestType != testType) {
        m_currentTestType = testType;
        emit currentTestTypeChanged();
    }
}

void MotorTestViewModel::updateTestProgress(int progress)
{
    if (m_testProgress != progress) {
        m_testProgress = progress;
        emit testProgressChanged();
    }
}

void MotorTestViewModel::executeSpeedTestStep()
{
    // 设置当前速度
    m_targetSpeed = m_speedTestParams.currentSpeed;
    emit targetSpeedChanged();
    m_controlMode = "speed";
    emit controlModeChanged();
    start();
    
    appendLog(QString("速度测试步骤 %1/%2: %3 RPM")
              .arg(m_speedTestParams.currentStep + 1)
              .arg(m_speedTestParams.totalSteps)
              .arg(m_speedTestParams.currentSpeed));
    
    // 更新进度
    int progress = (m_speedTestParams.currentStep * 100) / m_speedTestParams.totalSteps;
    updateTestProgress(progress);
    emit testStepCompleted(m_speedTestParams.currentStep + 1, m_speedTestParams.totalSteps);
    
    // 准备下一步
    m_speedTestParams.currentSpeed += m_speedTestParams.step;
    m_speedTestParams.currentStep++;
    
    // 检查是否完成
    if (m_speedTestParams.currentSpeed > m_speedTestParams.endSpeed) {
        m_testTimer->stop();
        stop();
        setTestRunning(false);
        updateTestProgress(100);
        
        appendLog("速度测试完成");
        emit testCompleted("speed", true, "测试成功完成");
    }
}

void MotorTestViewModel::executePositionTestStep()
{
    // 设置目标位置
    int targetPos = m_positionTestParams.movingToEnd 
                    ? m_positionTestParams.endPos 
                    : m_positionTestParams.startPos;
    
    m_targetPosition = targetPos;
    emit targetPositionChanged();
    m_controlMode = "position";
    emit controlModeChanged();
    start();
    
    appendLog(QString("位置测试循环 %1/%2: 移动到 %3 度")
              .arg(m_positionTestParams.currentCycle + 1)
              .arg(m_positionTestParams.totalCycles)
              .arg(targetPos));
    
    // 切换方向
    m_positionTestParams.movingToEnd = !m_positionTestParams.movingToEnd;
    
    // 如果完成一个往复，增加循环计数
    if (!m_positionTestParams.movingToEnd) {
        m_positionTestParams.currentCycle++;
        
        // 更新进度
        int progress = (m_positionTestParams.currentCycle * 100) / m_positionTestParams.totalCycles;
        updateTestProgress(progress);
        emit testStepCompleted(m_positionTestParams.currentCycle, m_positionTestParams.totalCycles);
    }
    
    // 检查是否完成
    if (m_positionTestParams.currentCycle >= m_positionTestParams.totalCycles) {
        m_testTimer->stop();
        stop();
        setTestRunning(false);
        updateTestProgress(100);
        
        appendLog("位置测试完成");
        emit testCompleted("position", true, "测试成功完成");
    }
}

} // namespace RCS

