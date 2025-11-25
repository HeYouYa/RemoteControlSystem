#ifndef RCS_MOTOR_TEST_VIEWMODEL_H
#define RCS_MOTOR_TEST_VIEWMODEL_H

#include <QObject>
#include <QString>
#include <QStringList>
#include <QDateTime>
#include <QSet>
#include <QTimer>
#include <QMap>
#include <QMutex>
#include "../core/command/CommandBus.h"
#include "../core/event/EventBus.h"
#include "../core/state/StateStore.h"
#include "../common/types/CoreTypes.h"

namespace RCS {

/**
 * @brief 电机测试视图模型
 * 
 * 提供电机测试UI的数据和操作接口
 */
class MotorTestViewModel : public QObject
{
    Q_OBJECT
    
    // 电机选择
    Q_PROPERTY(int selectedMotorId READ selectedMotorId WRITE setSelectedMotorId NOTIFY selectedMotorIdChanged)
    Q_PROPERTY(QStringList motorList READ motorList NOTIFY motorListChanged)
    
    // 控制参数
    Q_PROPERTY(int targetSpeed READ targetSpeed WRITE setTargetSpeed NOTIFY targetSpeedChanged)
    Q_PROPERTY(int targetPosition READ targetPosition WRITE setTargetPosition NOTIFY targetPositionChanged)
    Q_PROPERTY(int targetTorque READ targetTorque WRITE setTargetTorque NOTIFY targetTorqueChanged)
    Q_PROPERTY(QString controlMode READ controlMode WRITE setControlMode NOTIFY controlModeChanged)
    
    // 当前状态
    Q_PROPERTY(double currentSpeed READ currentSpeed NOTIFY currentSpeedChanged)
    Q_PROPERTY(double currentPosition READ currentPosition NOTIFY currentPositionChanged)
    Q_PROPERTY(double currentTorque READ currentTorque NOTIFY currentTorqueChanged)
    Q_PROPERTY(double currentVoltage READ currentVoltage NOTIFY currentVoltageChanged)
    Q_PROPERTY(int currentTemperature READ currentTemperature NOTIFY currentTemperatureChanged)
    Q_PROPERTY(QString motorStatus READ motorStatus NOTIFY motorStatusChanged)
    
    // UI状态
    Q_PROPERTY(bool isRunning READ isRunning NOTIFY isRunningChanged)
    Q_PROPERTY(bool hasError READ hasError NOTIFY hasErrorChanged)
    Q_PROPERTY(bool isCalibrating READ isCalibrating NOTIFY isCalibratingChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusMessageChanged)
    
    // 数据监视
    Q_PROPERTY(QString motorDataLog READ motorDataLog NOTIFY motorDataLogChanged)
    Q_PROPERTY(bool autoScroll READ autoScroll WRITE setAutoScroll NOTIFY autoScrollChanged)
    
    // 连接统计
    Q_PROPERTY(int connectedMotorCount READ connectedMotorCount NOTIFY connectedMotorCountChanged)
    
public:
    explicit MotorTestViewModel(QObject* parent = nullptr);
    ~MotorTestViewModel();
    
    // 依赖注入
    void setCommandBus(ICommandBus* commandBus);
    void setEventBus(IEventBus* eventBus);
    void setStateStore(IStateStore* stateStore);
    
    // 初始化
    Q_INVOKABLE void initialize();
    
    // 属性访问器
    int selectedMotorId() const { return m_selectedMotorId; }
    void setSelectedMotorId(int id);
    
    QStringList motorList() const { return m_motorList; }
    
    int targetSpeed() const { return m_targetSpeed; }
    void setTargetSpeed(int speed);
    
    int targetPosition() const { return m_targetPosition; }
    void setTargetPosition(int position);
    
    int targetTorque() const { return m_targetTorque; }
    void setTargetTorque(int torque);
    
    QString controlMode() const { return m_controlMode; }
    void setControlMode(const QString& mode);
    
    double currentSpeed() const { return m_currentSpeed; }
    double currentPosition() const { return m_currentPosition; }
    double currentTorque() const { return m_currentTorque; }
    double currentVoltage() const { return m_currentVoltage; }
    int currentTemperature() const { return m_currentTemperature; }
    QString motorStatus() const;
    
    bool isRunning() const { return m_isRunning; }
    bool hasError() const { return m_hasError; }
    bool isCalibrating() const { return m_isCalibrating; }
    QString statusMessage() const { return m_statusMessage; }
    
    QString motorDataLog() const { return m_motorDataLog; }
    bool autoScroll() const { return m_autoScroll; }
    void setAutoScroll(bool autoScroll);
    
    int connectedMotorCount() const { return m_connectedMotorCount; }
    
    /**
     * @brief 获取所有电机的ViewModel列表
     * @return 包含6个电机状态对象的QVariantList
     */
    Q_INVOKABLE QVariantList getMotorViewModels() const;
    
public slots:
    // 电机控制命令
    void startMotor();      // 根据控制模式启动电机
    void stopMotor();       // 停止电机
    void calibrateMotor();  // 校准电机
    void registerMotor();   // 注册电机
    
    // 工具功能
    void clearLog();        // 清空日志
    void refreshMotorList();  // 刷新电机列表
    
signals:
    // 属性变化信号
    void selectedMotorIdChanged();
    void motorListChanged();
    void targetSpeedChanged();
    void targetPositionChanged();
    void targetTorqueChanged();
    void controlModeChanged();
    void currentSpeedChanged();
    void currentPositionChanged();
    void currentTorqueChanged();
    void currentVoltageChanged();
    void currentTemperatureChanged();
    void motorStatusChanged();
    void isRunningChanged();
    void hasErrorChanged();
    void isCalibratingChanged();
    void statusMessageChanged();
    void motorDataLogChanged();
    void autoScrollChanged();
    void connectedMotorCountChanged();
    
private:
    // 事件订阅
    void setupEventSubscriptions();
    
    // 事件处理
    void onMotorStateChanged(quint8 motorId, const MotorInfo& info);
    void onMotorError(quint8 motorId, const QString& error);
    void onMotorCalibrated(quint8 motorId, bool success);
    
    // 超时检测
    void checkConnectionTimeout();
    void updateLastFeedbackTime(quint8 motorId);
    
    // 工具方法
    void appendLog(const QString& message);
    void updateMotorStatus(const MotorInfo& info);
    void setStatusMessage(const QString& message);
    
    // 数值处理辅助方法
    double normalizeValue(double value) const;  // 处理-0显示问题
    
    // 核心架构依赖
    ICommandBus* m_commandBus;
    IEventBus* m_eventBus;
    IStateStore* m_stateStore;
    
    // 电机选择
    int m_selectedMotorId;
    QStringList m_motorList;
    
    // 控制参数
    int m_targetSpeed;
    int m_targetPosition;
    int m_targetTorque;
    QString m_controlMode;  // "speed", "position", "torque"
    
    // 当前状态
    double m_currentSpeed;
    double m_currentPosition;
    double m_currentTorque;
    double m_currentVoltage;
    int m_currentTemperature;
    QString m_motorStatus;
    
    // UI状态
    bool m_isRunning;
    bool m_hasError;
    bool m_isCalibrating;
    QString m_statusMessage;
    
    // 数据监视
    QString m_motorDataLog;
    bool m_autoScroll;
    
    // 连接统计
    int m_connectedMotorCount;
    QSet<quint8> m_connectedMotors;  // 跟踪已连接的电机
    
    // 所有电机状态列表
    QVariantList m_motorStates;  // 存储6个电机的状态信息
    
    // 超时检测
    QTimer* m_connectionCheckTimer;  // 连接检测定时器
    QMap<quint8, qint64> m_lastFeedbackTime;  // 每个电机的最后反馈时间（毫秒）
    static const int CONNECTION_TIMEOUT_MS = 3000;  // 3秒超时
    
    // 线程安全保护
    QMutex m_connectionMutex;  // 保护 m_connectedMotors 和 m_lastFeedbackTime 的互斥锁
    
    // 日志限制
    static const int MAX_LOG_LINES = 1000;
    
    // 数值防抖阈值（统一为0.1）
    static constexpr double VALUE_DEBOUNCE_THRESHOLD = 0.1;
    
    // 运行状态判断阈值
    static constexpr double SPEED_RUNNING_THRESHOLD = 0.3;
};

} // namespace RCS

#endif // RCS_MOTOR_TEST_VIEWMODEL_H

