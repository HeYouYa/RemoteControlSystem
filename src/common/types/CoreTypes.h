#pragma once

#include <QObject>
#include <QMap>
#include <QString>
#include <QVariant>
#include <QDateTime>
#include <QStringList>
#include <QUrl>

namespace RCS {

// ==================== 枚举类型 ====================

/**
 * @brief 设备类型
 */
enum class DeviceType {
    Unknown = 0,
    Camera,
    Motor,
    Cylinder,
    Joystick,
    SerialPort,
    Network
};

/**
 * @brief 设备状态
 */
enum class DeviceStatus {
    Disconnected = 0,    // 未连接/离线
    Connecting,          // 连接中
    Connected,           // 已连接/在线
    Initializing,        // 初始化中
    Running,             // 运行中
    Stopped,             // 已停止
    Paused,              // 暂停
    Recording,           // 录制中
    Error,               // 错误状态
    Warning,             // 警告状态
    Calibrating          // 校准中
};

/**
 * @brief 连接状态
 */
enum class ConnectionState {
    Disconnected = 0,
    Connecting,
    Connected,
    Reconnecting,
    Error
};

/**
 * @brief 用户角色
 */
enum class UserRole {
    Guest = 0,
    Operator,
    Supervisor,
    Administrator,
    SuperAdmin
};

/**
 * @brief 错误级别
 */
enum class ErrorLevel {
    Info = 0,
    Warning,
    Error,
    Critical,
    Fatal
};

/**
 * @brief 日志级别
 */
enum class LogLevel {
    Trace = 0,
    Debug,
    Info,
    Warning,
    Critical,
    Fatal
};

// ==================== 数据结构 ====================

/**
 * @brief 设备信息
 */
struct DeviceInfo {
    QString id;
    QString name;
    DeviceType type = DeviceType::Unknown;
    DeviceStatus status = DeviceStatus::Disconnected;
    QVariantMap properties;     // 设备特有属性
    QDateTime lastUpdate;
    QString errorMessage;
    
    DeviceInfo() = default;
};

/**
 * @brief 连接信息
 */
struct ConnectionInfo {
    QString id;
    ConnectionState state = ConnectionState::Disconnected;
    QString address;
    int port = 0;
    QDateTime connectedTime;
    QDateTime lastActivity;
    QString errorMessage;
    QVariantMap parameters;     // 连接参数
    
    ConnectionInfo() = default;
};

/**
 * @brief 用户会话
 */
struct UserSession {
    QString userId;
    QString username;
    UserRole role = UserRole::Guest;
    QDateTime loginTime;
    QDateTime lastActivity;
    QStringList permissions;
    QVariantMap preferences;
    bool isActive = false;
    
    UserSession() = default;
};

/**
 * @brief 系统配置
 */
struct SystemConfig {
    QVariantMap deviceConfigs;      // 设备配置
    QVariantMap networkConfigs;     // 网络配置
    QVariantMap uiConfigs;          // UI配置
    QVariantMap securityConfigs;    // 安全配置
    QString configVersion;
    QDateTime lastModified;
    
    SystemConfig() = default;
};

/**
 * @brief UI状态
 */
struct UIState {
    QString currentView;
    QMap<QString, bool> dialogStates;   // 对话框状态
    QMap<QString, bool> loadingStates;  // 加载状态
    QVariantMap selections;             // 当前选择
    
    UIState() = default;
};

/**
 * @brief 3D场景状态
 */
struct Scene3DState {
    QMap<QString, QVariantMap> modelStates; // 模型状态
    bool isLoaded = false;
    QString currentModelPath;
    
    Scene3DState() = default;
};

/**
 * @brief 系统错误
 */
struct SystemError {
    QString id;
    QString module;
    ErrorLevel level = ErrorLevel::Info;
    QString message;
    QDateTime timestamp;
    QVariantMap context;
    QString stackTrace;
    
    SystemError() = default;
};

// ==================== 相机相关类型 ====================

/**
 * @brief 相机参数
 */
struct CameraParams {
    int zoom = 1;
    int brightness = 50;
    int contrast = 50;
    int saturation = 50;
    bool autoFocus = true;
    QString resolution = "1920x1080";
    int frameRate = 30;
    
    CameraParams() = default;
};

/**
 * @brief 云台控制
 */
struct GimbalControl {
    float panSpeed = 0.0f;      // 水平转速 (-1.0 到 1.0)
    float tiltSpeed = 0.0f;     // 垂直转速 (-1.0 到 1.0)
    float zoomSpeed = 0.0f;     // 缩放速度 (-1.0 到 1.0)
    bool resetPosition = false;  // 重置位置
    
    GimbalControl() = default;
};

// ==================== 电机相关类型 ====================

/**
 * @brief 电机状态
 */
struct MotorState {
    QString id;
    float position = 0.0f;      // 当前位置
    float velocity = 0.0f;      // 当前速度
    float torque = 0.0f;        // 当前扭矩
    float temperature = 0.0f;   // 温度
    bool isEnabled = false;     // 是否使能
    bool isHomed = false;       // 是否已回零
    QString errorCode;          // 错误代码
    
    MotorState() = default;
};

/**
 * @brief 电机控制命令
 */
struct MotorCommand {
    QString motorId;
    QString commandType;        // "move", "stop", "home", "enable", "disable"
    float targetPosition = 0.0f;
    float targetVelocity = 0.0f;
    float acceleration = 0.0f;
    QVariantMap parameters;
    
    MotorCommand() = default;
};

// ==================== 油缸相关类型 ====================

/**
 * @brief 油缸状态
 */
struct CylinderState {
    QString id;
    float position = 0.0f;      // 当前位置 (0.0-1.0)
    float pressure = 0.0f;      // 当前压力
    bool isExtended = false;    // 是否伸出
    bool isRetracted = false;   // 是否缩回
    QString errorCode;          // 错误代码
    
    CylinderState() = default;
};

/**
 * @brief 油缸控制命令
 */
struct CylinderCommand {
    QString cylinderId;
    QString commandType;        // "extend", "retract", "stop", "move"
    float targetPosition = 0.0f;
    float speed = 1.0f;
    QVariantMap parameters;
    
    CylinderCommand() = default;
};

// ==================== 手柄相关类型 ====================

/**
 * @brief 手柄状态
 */
struct JoystickState {
    QString id;
    bool isConnected = false;
    QMap<QString, float> axes;      // 轴值 (-1.0 到 1.0)
    QMap<QString, bool> buttons;    // 按钮状态
    QDateTime lastUpdate;
    
    JoystickState() = default;
};

} // namespace RCS

// Qt元类型声明必须在命名空间外
Q_DECLARE_METATYPE(RCS::DeviceType)
Q_DECLARE_METATYPE(RCS::DeviceStatus)
Q_DECLARE_METATYPE(RCS::ConnectionState)
Q_DECLARE_METATYPE(RCS::UserRole)
Q_DECLARE_METATYPE(RCS::ErrorLevel)
Q_DECLARE_METATYPE(RCS::LogLevel)
Q_DECLARE_METATYPE(RCS::DeviceInfo)
Q_DECLARE_METATYPE(RCS::ConnectionInfo)
Q_DECLARE_METATYPE(RCS::UserSession)
Q_DECLARE_METATYPE(RCS::SystemConfig)
Q_DECLARE_METATYPE(RCS::UIState)
Q_DECLARE_METATYPE(RCS::Scene3DState)
Q_DECLARE_METATYPE(RCS::SystemError)
Q_DECLARE_METATYPE(RCS::CameraParams)
Q_DECLARE_METATYPE(RCS::GimbalControl)
Q_DECLARE_METATYPE(RCS::MotorState)
Q_DECLARE_METATYPE(RCS::MotorCommand)
Q_DECLARE_METATYPE(RCS::CylinderState)
Q_DECLARE_METATYPE(RCS::CylinderCommand)
Q_DECLARE_METATYPE(RCS::JoystickState)
