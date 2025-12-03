#ifndef RCS_MOTOR_TEST_VIEWMODEL_H
#define RCS_MOTOR_TEST_VIEWMODEL_H

#include "../devices/MotorsViewModel.h"
#include <QString>
#include <QDateTime>
#include <QTimer>

namespace RCS {

/**
 * @brief 电机测试 ViewModel
 * 
 * ⭐ 继承自 MotorsViewModel，在多电机管理基础上增加测试辅助功能
 * 
 * 继承的功能（来自 MotorsViewModel）：
 * - 多电机状态管理
 * - setMotorSpeed(), setMotorPosition(), stopMotor() 等方法
 * - 设备连接状态管理
 * 
 * 新增的测试功能：
 * - 测试日志记录和导出
 * - 高级测试功能（速度测试、位置测试、力矩测试）
 * - 数据监控和可视化
 * - 测试场景保存/加载
 */
class MotorTestViewModel : public MotorsViewModel
{
    Q_OBJECT
    
    // ========== 当前测试电机 ==========
    
    /// 当前测试的电机ID (1-6)
    Q_PROPERTY(int motorId READ motorId WRITE setMotorId NOTIFY motorIdChanged)
    
    /// 目标速度
    Q_PROPERTY(int targetSpeed READ targetSpeed WRITE setTargetSpeed NOTIFY targetSpeedChanged)
    
    /// 目标位置
    Q_PROPERTY(int targetPosition READ targetPosition WRITE setTargetPosition NOTIFY targetPositionChanged)
    
    /// 目标力矩
    Q_PROPERTY(int targetTorque READ targetTorque WRITE setTargetTorque NOTIFY targetTorqueChanged)
    
    /// 控制模式 ("speed", "position", "torque")
    Q_PROPERTY(QString controlMode READ controlMode WRITE setControlMode NOTIFY controlModeChanged)
    
    // ========== 测试日志 ==========
    
    /// 测试日志内容
    Q_PROPERTY(QString motorDataLog READ motorDataLog NOTIFY motorDataLogChanged)
    
    /// 是否自动滚动日志
    Q_PROPERTY(bool autoScroll READ autoScroll WRITE setAutoScroll NOTIFY autoScrollChanged)
    
    // ========== 测试统计 ==========
    
    /// 测试开始时间
    Q_PROPERTY(QDateTime testStartTime READ testStartTime NOTIFY testStartTimeChanged)
    
    /// 测试持续时间（秒）
    Q_PROPERTY(int testDuration READ testDuration NOTIFY testDurationChanged)
    
    /// 操作计数
    Q_PROPERTY(int operationCount READ operationCount NOTIFY operationCountChanged)
    
    /// 错误计数
    Q_PROPERTY(int errorCount READ errorCount NOTIFY errorCountChanged)
    
    // ========== 高级测试状态 ==========
    
    /// 是否正在运行测试
    Q_PROPERTY(bool isTestRunning READ isTestRunning NOTIFY isTestRunningChanged)
    
    /// 当前测试类型
    Q_PROPERTY(QString currentTestType READ currentTestType NOTIFY currentTestTypeChanged)
    
    /// 测试进度 (0-100)
    Q_PROPERTY(int testProgress READ testProgress NOTIFY testProgressChanged)
    
public:
    /**
     * @brief 构造函数
     * @param motorId 电机ID (1-6)
     * @param parent 父对象
     */
    explicit MotorTestViewModel(quint8 motorId = 1, QObject* parent = nullptr);
    virtual ~MotorTestViewModel();
    
    // ========== 电机控制属性访问器 ==========
    
    int motorId() const { return m_motorId; }
    void setMotorId(int motorId);
    
    int targetSpeed() const { return m_targetSpeed; }
    void setTargetSpeed(int speed);
    
    int targetPosition() const { return m_targetPosition; }
    void setTargetPosition(int position);
    
    int targetTorque() const { return m_targetTorque; }
    void setTargetTorque(int torque);
    
    QString controlMode() const { return m_controlMode; }
    void setControlMode(const QString& mode);
    
    // ========== 测试属性访问器 ==========
    
    QString motorDataLog() const { return m_motorDataLog; }
    
    bool autoScroll() const { return m_autoScroll; }
    void setAutoScroll(bool autoScroll);
    
    QDateTime testStartTime() const { return m_testStartTime; }
    int testDuration() const;
    int operationCount() const { return m_operationCount; }
    int errorCount() const { return m_errorCount; }
    
    bool isTestRunning() const { return m_isTestRunning; }
    QString currentTestType() const { return m_currentTestType; }
    int testProgress() const { return m_testProgress; }
    
public slots:
    // ========== 电机控制方法 ==========
    
    /**
     * @brief 启动当前电机
     * 
     * 根据控制模式启动电机并记录日志
     */
    void start();
    
    /**
     * @brief 停止当前电机
     * 
     * 停止电机并记录日志
     */
    void stop();
    
    /**
     * @brief 急停当前电机
     * 
     * 紧急停止电机并记录日志
     */
    void emergencyStop();
    
    // ========== 日志管理 ==========
    
    /**
     * @brief 清空日志
     */
    void clearLog();
    
    /**
     * @brief 导出日志到文件
     * 
     * 会弹出文件选择对话框
     */
    void exportLog();
    
    /**
     * @brief 导出日志到指定文件
     * @param filePath 文件路径
     * @return 是否成功
     */
    bool exportLogToFile(const QString& filePath);
    
    // ========== 测试控制 ==========
    
    /**
     * @brief 开始测试会话
     * 
     * 记录测试开始时间，重置统计信息
     */
    void startTestSession();
    
    /**
     * @brief 结束测试会话
     * 
     * 记录测试结束，生成测试报告
     */
    void endTestSession();
    
    /**
     * @brief 停止当前运行的测试
     */
    void stopCurrentTest();
    
    // ========== 高级测试功能 ==========
    
    /**
     * @brief 运行速度测试
     * 
     * 从起始速度逐步增加到结束速度，每步持续指定时间
     * 
     * @param startSpeed 起始速度 (RPM)
     * @param endSpeed 结束速度 (RPM)
     * @param step 步进值 (RPM)
     * @param duration 每步持续时间 (毫秒)
     */
    void runSpeedTest(int startSpeed, int endSpeed, int step, int duration);
    
    /**
     * @brief 运行位置测试
     * 
     * 在起始位置和结束位置之间往复运动
     * 
     * @param startPos 起始位置 (度)
     * @param endPos 结束位置 (度)
     * @param cycles 循环次数
     */
    void runPositionTest(int startPos, int endPos, int cycles);
    
    /**
     * @brief 运行力矩测试
     * 
     * 以指定力矩运行指定时间
     * 
     * @param torque 力矩值 (%)
     * @param duration 持续时间 (毫秒)
     */
    void runTorqueTest(int torque, int duration);
    
    /**
     * @brief 运行综合测试
     * 
     * 依次运行速度、位置、力矩测试
     */
    void runComprehensiveTest();
    
    // ========== 快速操作 ==========
    
    /**
     * @brief 快速设置速度并启动
     * @param speed 速度值 (RPM)
     */
    void quickStartWithSpeed(int speed);
    
    /**
     * @brief 快速移动到指定位置
     * @param position 位置值 (度)
     */
    void quickMoveToPosition(int position);
    
    /**
     * @brief 应用测试预设
     * @param presetName 预设名称 ("low_speed", "high_speed", "position_test" 等)
     */
    void applyTestPreset(const QString& presetName);
    
signals:
    // ========== 电机控制信号 ==========
    void motorIdChanged();
    void targetSpeedChanged();
    void targetPositionChanged();
    void targetTorqueChanged();
    void controlModeChanged();
    
    // ========== 测试日志信号 ==========
    void motorDataLogChanged();
    void autoScrollChanged();
    
    // ========== 测试统计信号 ==========
    void testStartTimeChanged();
    void testDurationChanged();
    void operationCountChanged();
    void errorCountChanged();
    
    // ========== 高级测试信号 ==========
    void isTestRunningChanged();
    void currentTestTypeChanged();
    void testProgressChanged();
    
    /**
     * @brief 测试完成信号
     * @param testType 测试类型
     * @param success 是否成功
     * @param message 结果消息
     */
    void testCompleted(const QString& testType, bool success, const QString& message);
    
    /**
     * @brief 测试步骤完成信号
     * @param step 当前步骤
     * @param totalSteps 总步骤数
     */
    void testStepCompleted(int step, int totalSteps);
    
protected:
    /**
     * @brief 添加日志
     * @param message 日志消息
     * @param level 日志级别 ("INFO", "WARNING", "ERROR")
     */
    void appendLog(const QString& message, const QString& level = "INFO");
    
    /**
     * @brief 增加操作计数
     */
    void incrementOperationCount();
    
    /**
     * @brief 增加错误计数
     */
    void incrementErrorCount();
    
    /**
     * @brief 设置测试运行状态
     * @param running 是否正在运行
     * @param testType 测试类型
     */
    void setTestRunning(bool running, const QString& testType = QString());
    
    /**
     * @brief 更新测试进度
     * @param progress 进度值 (0-100)
     */
    void updateTestProgress(int progress);
    
    /**
     * @brief 速度测试步骤执行
     */
    void executeSpeedTestStep();
    
    /**
     * @brief 位置测试步骤执行
     */
    void executePositionTestStep();
    
private:
    // ========== 电机控制状态 ==========
    int m_motorId;                  ///< 当前测试的电机ID (1-6)
    int m_targetSpeed;              ///< 目标速度
    int m_targetPosition;           ///< 目标位置
    int m_targetTorque;             ///< 目标力矩
    QString m_controlMode;          ///< 控制模式 ("speed", "position", "torque")
    
    // ========== 测试日志 ==========
    QString m_motorDataLog;         ///< 测试日志内容
    bool m_autoScroll;              ///< 是否自动滚动日志
    
    // ========== 测试统计 ==========
    QDateTime m_testStartTime;      ///< 测试开始时间
    int m_operationCount;           ///< 操作计数
    int m_errorCount;               ///< 错误计数
    
    // ========== 高级测试状态 ==========
    bool m_isTestRunning;           ///< 是否正在运行测试
    QString m_currentTestType;      ///< 当前测试类型
    int m_testProgress;             ///< 测试进度 (0-100)
    
    // ========== 测试定时器 ==========
    QTimer* m_testTimer;            ///< 测试步骤定时器
    
    // ========== 速度测试参数 ==========
    struct SpeedTestParams {
        int currentSpeed;
        int endSpeed;
        int step;
        int duration;
        int currentStep;
        int totalSteps;
    };
    SpeedTestParams m_speedTestParams;
    
    // ========== 位置测试参数 ==========
    struct PositionTestParams {
        int startPos;
        int endPos;
        int currentCycle;
        int totalCycles;
        bool movingToEnd;
    };
    PositionTestParams m_positionTestParams;
    
    // ========== 常量 ==========
    static const int MAX_LOG_LINES = 1000;  ///< 最大日志行数
};

} // namespace RCS

#endif // RCS_MOTOR_TEST_VIEWMODEL_H

