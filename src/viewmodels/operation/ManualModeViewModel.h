#ifndef RCS_MANUAL_MODE_VIEWMODEL_H
#define RCS_MANUAL_MODE_VIEWMODEL_H

#include <QObject>
#include <QString>
#include <QMap>
#include <QTimer>
#include <QElapsedTimer>
#include <QLoggingCategory>
#include "../../services/input/JoystickService.h"

Q_DECLARE_LOGGING_CATEGORY(manualModeViewModel)

namespace RCS {

// 前向声明 - 使用正确的设备 ViewModel
class MotorsViewModel;
class CylindersViewModel;
class JoysticksViewModel;

/**
 * @brief 手动模式专用ViewModel
 * 
 * 职责：
 * - 处理手柄输入事件（按钮、轴）
 * - 根据映射配置控制设备（电机、油缸）
 * - 管理手动模式下的设备状态
 * - 提供手动控制的业务逻辑
 * 
 * 设计原则：
 * - 单一职责：只负责手动模式的业务逻辑
 * - 依赖注入：通过setter注入所需的ViewModel
 * - 事件驱动：监听手柄事件，控制设备
 * 
 * 重构说明（Requirements 6.1-6.7）：
 * - 从 src/viewmodels/ 移动到 src/viewmodels/operation/
 * - 使用 MotorsViewModel 替代 MotorTestViewModel
 * - 使用 CylindersViewModel 替代 CylinderTestViewModel
 * - 使用 JoysticksViewModel 替代 JoystickViewModel（不存在）和 JoystickService
 * - 连接 JoysticksViewModel 的信号而非直接依赖服务
 */
class ManualModeViewModel : public QObject {
    Q_OBJECT
    
    Q_PROPERTY(bool isEnabled READ isEnabled NOTIFY isEnabledChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusMessageChanged)
    
public:
    explicit ManualModeViewModel(QObject* parent = nullptr);
    ~ManualModeViewModel() override;
    
    // ==================== 依赖注入 ====================
    /**
     * @brief 设置电机视图模型
     * @param vm MotorsViewModel 实例
     * @note Requirements 6.2: 注入 MotorsViewModel 用于电机控制
     */
    void setMotorsViewModel(MotorsViewModel* vm);
    
    /**
     * @brief 设置油缸视图模型
     * @param vm CylindersViewModel 实例
     * @note Requirements 6.3: 注入 CylindersViewModel 用于油缸控制
     */
    void setCylindersViewModel(CylindersViewModel* vm);
    
    /**
     * @brief 设置手柄视图模型
     * @param vm JoysticksViewModel 实例
     * @note Requirements 6.4: 注入 JoysticksViewModel 用于手柄事件和映射
     */
    void setJoysticksViewModel(JoysticksViewModel* vm);
    
    // ==================== 模式控制 ====================
    /**
     * @brief 启用手动模式
     * 
     * 执行流程：
     * 1. 连接手柄事件信号
     * 2. 更新状态为启用
     * 3. 发布模式切换事件
     */
    Q_INVOKABLE void enable();
    
    /**
     * @brief 禁用手动模式
     * 
     * 执行流程：
     * 1. 断开手柄事件信号
     * 2. 停止所有正在控制的设备
     * 3. 更新状态为禁用
     * 4. 发布模式切换事件
     */
    Q_INVOKABLE void disable();
    
    /**
     * @brief 清理资源（登出时调用）
     * 
     * 执行流程：
     * 1. 停止定时器
     * 2. 断开手柄事件信号
     * 3. 清空活动按钮状态
     * 4. 清空依赖指针
     * 
     * @note 必须在依赖的 ViewModel 被删除之前调用
     */
    Q_INVOKABLE void cleanup();
    
    /**
     * @brief 紧急停止
     * 
     * 执行流程：
     * 1. 立即停止所有设备
     * 2. 清除活动按钮状态
     * 3. 发布紧急停止事件
     */
    Q_INVOKABLE void emergencyStop();
    
    // ==================== 属性访问器 ====================
    bool isEnabled() const { return m_isEnabled; }
    QString statusMessage() const { return m_statusMessage; }
    
signals:
    void isEnabledChanged();
    void statusMessageChanged();
    
private slots:
    // ==================== 手柄事件处理 ====================
    /**
     * @brief 处理按钮按下事件
     * @param joystickId 手柄ID
     * @param button 按钮编号
     */
    void onJoystickButtonPressed(int joystickId, int button);
    
    /**
     * @brief 处理按钮释放事件
     * @param joystickId 手柄ID
     * @param button 按钮编号
     */
    void onJoystickButtonReleased(int joystickId, int button);
    
    /**
     * @brief 处理轴变化事件
     * @param joystickId 手柄ID
     * @param axis 轴编号
     * @param value 轴值（-1.0 ~ 1.0）
     */
    void onJoystickAxisChanged(int joystickId, int axis, double value);
    
private:
    // ==================== 内部方法 ====================
    void setIsEnabled(bool enabled);
    void setStatusMessage(const QString& message);

    /**
     * @brief 处理按钮按下的业务逻辑
     * 
     * 执行流程：
     * 1. 从 JoysticksViewModel 查询按钮映射配置
     * 2. 根据映射类型（电机/油缸）执行控制
     * 3. 记录活动按钮状态
     * 4. 更新状态消息
     * 
     * @note Requirements 6.5: 使用 JoysticksViewModel 获取按钮映射
     */
    void handleButtonPress(int joystickId, int button);
    
    /**
     * @brief 处理按钮释放的业务逻辑
     * 
     * 执行流程：
     * 1. 检查是否有活动按钮
     * 2. 停止对应的设备
     * 3. 清除活动按钮状态
     * 4. 更新状态消息
     */
    void handleButtonRelease(int joystickId, int button);
    
    /**
     * @brief 处理轴变化的业务逻辑
     * 
     * 执行流程：
     * 1. 检查是否有活动按钮（按钮+轴组合模式）
     * 2. 查询轴映射配置（如果没有活动按钮）
     * 3. 应用死区过滤
     * 4. 计算控制值
     * 5. 控制设备
     */
    void handleAxisChange(int joystickId, int axis, double value);
    
    /**
     * @brief 控制电机
     * @param mapping 设备映射配置
     * @param axisValue 轴值（-1.0 ~ 1.0）
     * 
     * 控制逻辑：
     * - 固定值模式：sign(axisValue) * 方向系数 * 固定值
     * - 比例模式：axisValue * 方向系数 * 固定值
     * - 方向系数：Forward=+1, Reverse=-1
     * - 死区内发送0（停止）
     * 
     * @note 使用 MotorsViewModel 获取电机参数并控制
     */
    void controlMotor(const DeviceMapping& mapping, double axisValue);
    
    /**
     * @brief 控制油缸
     * @param mapping 设备映射配置
     * @param axisValue 轴值（-1.0 ~ 1.0）
     * 
     * 控制逻辑：
     * - 前推(axisValue > 死区) + action=Extend → 伸出
     * - 前推(axisValue > 死区) + action=Retract → 缩回
     * - 后推(axisValue < -死区) + action=Extend → 缩回
     * - 后推(axisValue < -死区) + action=Retract → 伸出
     * - 死区内 → 停止
     * 
     * @note 使用 CylindersViewModel 的 extendCylinder/retractCylinder/stopCylinder
     */
    void controlCylinder(const DeviceMapping& mapping, double axisValue);
    
    /**
     * @brief 计算电机控制值
     * @param mapping 设备映射配置
     * @param inputValue 输入值（-1.0 ~ 1.0）
     * @param params 电机参数
     * @return 控制值（根据电机参数范围计算）
     * 
     * @note Requirements 9.3, 9.4: 根据控制模式使用对应的参数限制
     */
    qint16 calculateControlValue(const DeviceMapping& mapping, double inputValue, const MotorParams& params);
    
    /**
     * @brief 停止所有正在控制的设备
     */
    void stopAllActiveDevices();
    
    /**
     * @brief 连接手柄事件信号
     * @note Requirements 6.7: 连接 JoysticksViewModel 的信号
     */
    void connectJoystickSignals();
    
    /**
     * @brief 断开手柄事件信号
     * @note Requirements 6.7: 断开 JoysticksViewModel 的信号
     */
    void disconnectJoystickSignals();
    
    // ==================== 依赖对象 ====================
    // Requirements 6.2, 6.3, 6.4, 6.6: 使用正确的设备 ViewModel
    MotorsViewModel* m_motorsViewModel;
    CylindersViewModel* m_cylindersViewModel;
    JoysticksViewModel* m_joysticksViewModel;
    
    // ==================== 状态 ====================
    bool m_isEnabled;
    QString m_statusMessage;
    
    /**
     * @brief 活动按钮状态
     * 
     * key: "js{joystickId}_btn{button}"
     * value: DeviceMapping
     * 
     * 用途：
     * - 记录当前按下的按钮及其映射
     * - 在按钮释放时停止对应设备
     * - 在按钮+轴组合模式下，轴事件使用此映射
     */
    QMap<QString, DeviceMapping> m_activeButtons;
    
    // ==================== 持续发送定时器 ====================
    QTimer* m_sendTimer;                            // 持续发送定时器
    static constexpr int SEND_INTERVAL_MS = 50;    // 发送间隔 50ms (20Hz)

    // ==================== 实验数据记录 ====================
    // 用于记录电机控制响应曲线
    QElapsedTimer m_motorLogTimer;                  // 日志计时器
    qint64 m_motorLogStartTime = 0;                  // 日志开始时间
    bool m_motorLogInitialized = false;              // 日志是否已初始化
    int m_motor1Command = 0;                         // 1号电机当前指令值
    int m_motor5Command = 0;                         // 5号电机当前指令值

    /**
     * @brief 记录电机控制响应数据到CSV文件
     * @param motor1Cmd 1号电机指令值
     * @param motor5Cmd 5号电机指令值
     */
    void recordMotorResponseData(int motor1Cmd, int motor5Cmd);

    /**
     * @brief 持续发送控制指令
     * @note 定时器回调，按住按钮期间持续发送（点动模式除外）
     */
    void sendControlCommands();
    
    /**
     * @brief 为单个按钮发送控制指令
     * @param key 按钮标识 "js{joystickId}_btn{button}"
     * @param mapping 设备映射配置
     */
    void sendControlCommandForButton(const QString& key, const DeviceMapping& mapping);
    
    // ==================== 常量 ====================
    static constexpr double AXIS_DEADZONE = 0.05;   // 轴死区阈值（5%）
    static constexpr int STOP_COMMAND_REPEAT_COUNT = 5;  // 停止指令冗余发送次数（增加到5次）
    static constexpr int STOP_COMMAND_INTERVAL_MS = 20;  // 停止指令发送间隔（毫秒）
};

} // namespace RCS

#endif // RCS_MANUAL_MODE_VIEWMODEL_H
