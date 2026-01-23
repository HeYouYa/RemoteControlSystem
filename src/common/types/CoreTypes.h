#pragma once

#include <QObject>
#include <QMap>
#include <QString>
#include <QVariant>
#include <QDateTime>
#include <QStringList>
#include <QUrl>
#include <QRectF>
#include <QPointF>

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
    Sensor,
    Controller,
    Display,
    Network,
    Joystick,
    SerialPort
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
    Connected
};

/**
 * @brief 用户角色
 * 每个角色对应一种工作模式，不是权限继承关系
 */
enum class UserRole {
    Operator = 0,       // 操作人员 - 操作模式（实时控制）
    Engineer = 1,       // 工程师 - 配置模式（参数设置）
    Developer = 2       // 开发人员 - 开发模式（系统管理）
};

/**
 * @brief 工作模式
 * 与用户角色对应，但支持模式切换
 */
enum class WorkMode {
    Operation = 0,      // 操作模式 - 实时设备控制（手柄启用）
    Configuration = 1,  // 配置模式 - 参数设置（手柄禁用）
    Development = 2     // 开发模式 - 系统管理和调试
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
    QString manufacturer;       // 制造商
    QString model;             // 型号
    QString version;           // 版本
    QString serialNumber;      // 序列号
    QVariantMap properties;    // 设备特有属性
    QDateTime lastUpdate;
    QString errorMessage;
    
    DeviceInfo() = default;
};

/**
 * @brief 设备操作结果
 */
struct DeviceOperationResult {
    bool success = false;           // 操作是否成功
    QString errorMessage;           // 错误信息
    QVariantMap data;              // 返回数据
    int errorCode = 0;             // 错误代码
    QDateTime timestamp;           // 操作时间戳
    
    DeviceOperationResult() = default;
    DeviceOperationResult(bool s, const QString& msg = QString(), const QVariantMap& d = QVariantMap())
        : success(s), errorMessage(msg), data(d), timestamp(QDateTime::currentDateTime()) {}
};

/**
 * @brief 设备命令
 */
struct DeviceCommand {
    QString commandId;             // 命令ID
    QString deviceId;              // 目标设备ID
    QString commandType;           // 命令类型
    QVariantMap parameters;        // 命令参数
    int priority = 0;              // 优先级
    int timeout = 5000;            // 超时时间(ms)
    QDateTime timestamp;           // 时间戳
    
    DeviceCommand() = default;
};

/**
 * @brief 设备事件
 */
struct DeviceEvent {
    QString eventId;               // 事件ID
    QString deviceId;              // 设备ID
    QString eventType;             // 事件类型
    ErrorLevel level = ErrorLevel::Info; // 事件级别
    QDateTime timestamp;           // 时间戳
    QVariantMap data;             // 事件数据
    
    DeviceEvent() = default;
};

/**
 * @brief 设备监控数据
 */
struct DeviceMonitorData {
    QString deviceId;              // 设备ID
    QDateTime timestamp;           // 时间戳
    QVariantMap metrics;          // 性能指标
    QVariantMap status;           // 状态信息
    
    DeviceMonitorData() = default;
};

/**
 * @brief 设备统计信息
 */
struct DeviceStatistics {
    int totalOperations = 0;       // 总操作数
    int successfulOperations = 0;  // 成功操作数
    int failedOperations = 0;      // 失败操作数
    QDateTime connectedTime;       // 连接时间
    QDateTime lastActivity;        // 最后活动时间
    
    DeviceStatistics() = default;
};

/**
 * @brief 通信协议类型
 */
enum class CommunicationType {
    Unknown = 0,
    SerialPort,     // 串口通信
    UDP,            // UDP网络通信
};

/**
 * @brief 消息类型
 */
enum class MessageType {
    Unknown = 0,
    Command,        // 命令消息
    Response,       // 响应消息
    Event,          // 事件消息
    Data,           // 数据消息
    Heartbeat,      // 心跳消息
    Error           // 错误消息
};

/**
 * @brief 消息优先级
 */
enum class MessagePriority {
    Low = 0,
    Normal = 1,
    High = 2,
    Critical = 3
};

/**
 * @brief 通信消息
 */
struct CommunicationMessage {
    QString messageId;              // 消息ID
    MessageType type = MessageType::Unknown;  // 消息类型
    MessagePriority priority = MessagePriority::Normal;  // 优先级
    QString sourceId;               // 源ID
    QString targetId;               // 目标ID
    QByteArray payload;             // 消息载荷
    QVariantMap headers;            // 消息头
    QDateTime timestamp;            // 时间戳
    int timeout = 5000;             // 超时时间(ms)
    
    CommunicationMessage() = default;
    CommunicationMessage(const QString& id, MessageType t, const QByteArray& data)
        : messageId(id), type(t), payload(data), timestamp(QDateTime::currentDateTime()) {}
};

/**
 * @brief 连接配置
 */
struct ConnectionConfig {
    QString connectionId;           // 连接ID
    CommunicationType type = CommunicationType::Unknown;  // 通信类型
    QString name;                   // 连接名称
    QVariantMap parameters;         // 连接参数
    bool autoReconnect = false;     // 自动重连
    int reconnectInterval = 5000;   // 重连间隔(ms)
    int maxReconnectAttempts = 3;   // 最大重连次数
    
    ConnectionConfig() = default;
};

/**
 * @brief 连接信息
 */
struct ConnectionInfo {
    QString id;
    ConnectionState state = ConnectionState::Disconnected;
    CommunicationType type = CommunicationType::Unknown;
    QString name;
    QString address;
    int port = 0;
    QDateTime connectedTime;
    QDateTime lastActivity;
    QString errorMessage;
    QVariantMap parameters;     // 连接参数
    
    ConnectionInfo() = default;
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
 * @brief 相机控制模式
 */
enum class CameraControlMode {
    Manual = 0,      // 手动控制
    AutoTrack        // 自动跟踪
};

/**
 * @brief 相机连接状态（Layer 1）
 * 基于UDP探测的相机可达性状态
 */
enum class CameraConnectionState {
    Offline = 0,     // 离线：UDP探测失败或超时
    Probing,         // 探测中：正在发送UDP探测包
    Online           // 在线：UDP探测成功，相机可达
};

/**
 * @brief 视频状态（Layer 2）
 * 包含视频播放和录制状态
 */
enum class VideoState {
    Stopped = 0,     // 已停止：无视频流，未录制
    Playing,         // 播放中：有视频流，未录制
    Recording        // 录制中：有视频流，正在录制
};

/**
 * @brief 视频流状态（已废弃，保留用于兼容）
 * @deprecated 使用 VideoState 替代
 */
enum class VideoStreamState {
    Idle = 0,        // 空闲
    Starting,        // 启动中
    Streaming,       // 流媒体中
    Paused,          // 暂停
    Stopping,        // 停止中
    Error            // 错误
};

/**
 * @brief 录制状态（已废弃，保留用于兼容）
 * @deprecated 录制状态已合并到 VideoState
 */
enum class RecordingState {
    Idle = 0,        // 空闲
    Recording,       // 录制中
    Paused,          // 暂停
    Stopping         // 停止中
};

/**
 * @brief 相机配置参数
 */
struct CameraParams {
    QString id;                      // 相机ID (如: "cam01")
    quint8 camera_id;                // 相机设备ID (1-2)
    QString name;                    // 相机名称

    // 网络配置
    QString ip;                      // IP地址
    quint16 port;                    // UDP控制端口
    QString rtsp_url;                // RTSP流地址

    // PTZ控制参数
    qint16 panSpeed;                 // 水平转速 (0-100)
    qint16 tiltSpeed;                // 垂直转速 (0-100)

    // 视频参数
    QString resolution;              // 分辨率 (如: "1920x1080")
    quint8 frameRate;                // 帧率 (25/30)
    QString codec;                   // 编码格式 (h264/h265)
    bool flip_vertical;              // 是否垂直翻转显示（部分相机固件坐标系差异）

    // 重连参数
    quint16 retry_interval_ms;       // 重试间隔(ms)

    // 录制路径
    QString recording_path;          // 录制文件保存路径

    // 云台运动模式
    int motionMode;                  // 运动模式 (0=锁定, 1=跟随, 2=FPV)
    
    // 云台姿态反馈频率 (0x25指令)
    int attitudeStreamFreq;          // 姿态反馈频率 (0=关闭, 1=2Hz, 2=4Hz, 3=5Hz, 4=10Hz, 5=20Hz, 6=50Hz, 7=100Hz)

    // 默认构造函数
    CameraParams()
        : camera_id(0)
        , port(37260)
        , panSpeed(50)
        , tiltSpeed(50)
        , resolution("1920x1080")
        , frameRate(25)
        , codec("h264")
        , flip_vertical(false)
        , retry_interval_ms(300)
        , recording_path("/tmp/recordings")
        , motionMode(0)
        , attitudeStreamFreq(4)      // 默认10Hz，平衡实时性和性能
    {}
};

/**
 * @brief 相机状态信息
 */
struct CameraInfo {
    QString id;                      // 相机ID
    quint8 camera_id;                // 设备ID
    QString name;                    // 名称

    // ==================== 新的两层状态模型 ====================
    CameraConnectionState connectionState;  // Layer 1: 相机连接状态 (Offline/Probing/Online)
    VideoState videoState;                  // Layer 2: 视频状态 (Stopped/Playing/Recording)

    // ==================== 设备信息 ====================
    QString cameraFirmwareVer;       // 相机固件版本
    QString gimbalFirmwareVer;       // 云台固件版本
    QString hardwareId;              // 硬件ID
    QString mountingDirection;       // 安装方向 (正常/倒立)
    float zoomMax;                   // 最大变倍
    int motionMode;                  // 运动模式 (0=锁定, 1=跟随, 2=FPV)

    // ==================== PTZ当前状态 ====================
    float currentPan;                // 当前水平角度
    float currentTilt;               // 当前垂直角度
    float currentZoom;               // 当前缩放倍数

    // ==================== 视频流内部状态 ====================
    VideoStreamState streamState;    // 内部流状态 (Idle/Starting/Streaming/Paused)
    quint16 currentFps;              // 当前帧率
    quint32 droppedFrames;           // 丢帧数

    // ==================== 录制状态 ====================
    RecordingState recordingState;   // 录制状态
    QString recordingFilePath;       // 当前录制文件路径
    qint64 recordingDuration;        // 录制时长(秒)

    // ==================== 控制模式 ====================
    CameraControlMode controlMode;   // 控制模式 (Manual/AutoTrack)

    // ==================== 跟踪信息（自动模式）====================
    bool isTracking;                 // 是否正在跟踪
    QRectF trackingBox;              // 跟踪框

    // ==================== 错误信息 ====================
    QString errorMessage;            // 错误消息
    QDateTime lastUpdate;            // 最后更新时间

    // 默认构造函数
    CameraInfo()
        : camera_id(0)
        , connectionState(CameraConnectionState::Offline)
        , videoState(VideoState::Stopped)
        , cameraFirmwareVer("")
        , gimbalFirmwareVer("")
        , hardwareId("")
        , mountingDirection("")
        , zoomMax(1.0f)
        , motionMode(0)
        , currentPan(0.0f)
        , currentTilt(0.0f)
        , currentZoom(1.0f)
        , streamState(VideoStreamState::Idle)
        , currentFps(0)
        , droppedFrames(0)
        , recordingState(RecordingState::Idle)
        , recordingDuration(0)
        , controlMode(CameraControlMode::Manual)
        , isTracking(false)
    {}
};

/**
 * @brief 云台控制命令
 */
struct GimbalControl {
    quint8 cameraId;                 // 目标相机ID
    float panSpeed;                  // 水平转速 (-100 到 100)
    float tiltSpeed;                 // 垂直转速 (-100 到 100)
    float zoomSpeed;                 // 缩放速度 (-100 到 100)
    bool stop;                       // 停止标志

    GimbalControl()
        : cameraId(0)
        , panSpeed(0.0f)
        , tiltSpeed(0.0f)
        , zoomSpeed(0.0f)
        , stop(false)
    {}
};

/**
 * @brief 跟踪目标信息
 */
struct TrackingTarget {
    QRectF boundingBox;              // 边界框
    QString className;               // 目标类别
    quint32 trackId;                 // 跟踪ID
    QPointF velocity;                // 速度向量
    quint8 trackStatus;              // 跟踪状态 (0:AI跟踪中, 1:短暂遮挡, 2:目标丢失, 3:已取消, 4:任意跟踪中)

    TrackingTarget()
        : trackId(0)
        , trackStatus(0)
    {}
};

// ==================== 电机相关类型 ====================

/**
 * @brief 电机状态枚举
 * 用于表示电机的运行状态，包含连接状态和运行方向
 */
enum class MotorStatus {
    Disconnected = 0,   ///< 未连接：超时未收到数据
    Idle,               ///< 待机：已连接但速度为0
    Forward,            ///< 正转：速度 > 0
    Reverse,            ///< 反转：速度 < 0
    Error               ///< 错误：温度过高或其他异常
};

/**
 * @brief 油缸状态枚举
 * 用于表示油缸的连接状态和运行状态
 * 与电机状态设计保持一致（5个状态）
 */
enum class CylinderStatus {
    Disconnected = 0,   ///< 未连接：超时未收到数据
    Idle,               ///< 待机：已连接但未运行（包含IDLE、EXTENDED、RETRACTED）
    Extending,          ///< 伸出：正在伸出
    Retracting,         ///< 缩回：正在缩回
    Error               ///< 错误：操作超时或其他异常
};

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

// ==================== 设备协议层类型（V1兼容） ====================

/**
 * @brief 电机控制类型（协议层）
 * Speed(1): 长动模式 - 速度控制，持续运行直到停止命令
 * Position(2): 点动模式 - 增量式位置控制，按下移动松开停止
 * Torque(3): 力矩模式 - 力矩控制
 */
enum class MotorControlType : quint8 {
    Speed = 0x01,      ///< 长动（速度控制）
    Position = 0x02,   ///< 点动（增量式位置控制）
    Torque = 0x03,     ///< 力矩控制
    Stop = 0x04        ///< 停止
};

/**
 * @brief 电机数据单元（14字节）
 */
struct __attribute__((packed)) MotorInfo {
    float   speed_rpm;       // 转速（单位：RPM）
    float   position;        // 位置（单位：度）
    quint8  temperature;     // 温度（单位：1℃）
    qint8   voltage;         // 电压（单位：V）
    qint16  torque;          // 力矩（单位：0.1N·m）
    quint16 status_bits;     // 状态位
    
    MotorInfo() {
        speed_rpm = 0;
        position = 0;
        temperature = 0;
        voltage = 0;
        torque = 0;
        status_bits = 0;
    }
};

/**
 * @brief 电机控制命令（4字节，协议层）
 */
struct __attribute__((packed)) MotorControlCommand {
    quint8  control_mode;    // 控制类型
    qint16  control_value;   // 控制值
    qint8   status_bits;     // 状态位
};

/**
 * @brief 电机参数配置
 */
struct MotorParams {
    QString id;              // 电机ID
    quint8 device_id;        // 设备ID (1-6)
    
    // 基本限位参数
    qint16 max_speed;        // 最大速度 (RPM)，范围: -3000 ~ 3000
    qint16 min_speed;        // 最小速度 (RPM)
    qint16 max_position;     // 最大位置
    qint16 min_position;     // 最小位置
    quint8 max_torque;       // 最大力矩 (%)，范围: 0 ~ 100
    
    // 温度保护阈值
    qint8 max_temperature;   // 最大允许温度 (°C)，默认60
    
    // 控制参数
    quint8 control_mode;     // 控制模式: 0=点动(增量位置), 1=长动(速度), 2=力矩
    qint16 control_value;    // 控制值
    
    // 默认构造函数
    MotorParams() 
        : device_id(0)
        , max_speed(3000)
        , min_speed(-3000)
        , max_position(10000)
        , min_position(0)
        , max_torque(100)
        , max_temperature(60)
        , control_mode(0)
        , control_value(0)
    {}
};

/**
 * @brief 油缸运行状态
 */
enum class CylinderStateEnum : quint8 {
    IDLE = 0x00,           ///< 待机
    EXTENDING = 0x01,      ///< 正在伸出
    RETRACTING = 0x02,     ///< 正在缩回
    EXTENDED = 0x03,       ///< 已伸出到位
    RETRACTED = 0x04,      ///< 已缩回到位
    ERROR = 0xFF           ///< 错误状态
};

/**
 * @brief 油缸控制类型（协议层）
 */
enum class CylinderControlType : quint8 {
    STOP = 0x00,       ///< 停止
    EXTEND = 0x01,     ///< 伸出
    RETRACT = 0x02     ///< 缩回
};

/**
 * @brief 油缸数据单元（3字节)
 */
struct __attribute__((packed)) CylinderInfo {
    quint8  status;      // 状态字节
    quint16 position;    // 位置（单位：mm）
    
    CylinderInfo() {
        status = 0;
        position = 0;
    }
};

/**
 * @brief 油缸参数配置
 */
struct CylinderParams {
    QString id;                    // 油缸ID
    quint8 device_id;              // 设备ID
    bool hasPositionSensor;        // 是否有位移传感器
    bool hasProximitySensor;       // 是否有接近开关
    bool hasDistanceSensor;        // 是否有距离传感器
    float maxPosition;             // 最大位置 (mm)
    float minPosition;             // 最小位置 (mm)
    float safetyMargin;            // 安全边界 (mm)
    quint16 extendTimeout;         // 伸出超时 (ms)
    quint16 retractTimeout;        // 缩回超时 (ms)
    
    CylinderParams() {
        id = "";
        device_id = 0;
        hasPositionSensor = false;
        hasProximitySensor = false;
        hasDistanceSensor = false;
        maxPosition = 150.0f;
        minPosition = 0.0f;
        safetyMargin = 5.0f;
        extendTimeout = 5000;
        retractTimeout = 5000;
    }
};

/**
 * @brief 油缸传感器数据（10字节，不含DataHeader）
 * 
 * 下位机发送的传感器反馈数据结构：
 * - JjFlag1/2: 接近开关，对应油缸2和3
 * - MfsFlag1/2: 距离传感器，对应油缸5和6
 * - CxFlag1/2: 暂未使用
 * - DsFlag: 暂未使用
 * - adc_position[3]: 位移传感器ADC值，对应油缸4、5、6
 */
struct __attribute__((packed)) SensorValue {
    quint8 jjFlag1;           ///< 接近开关 - 油缸2 (0=未触发, 1=触发)
    quint8 jjFlag2;           ///< 接近开关 - 油缸3 (0=未触发, 1=触发)
    quint8 mfsFlag1;          ///< 距离传感器 - 油缸5
    quint8 mfsFlag2;          ///< 距离传感器 - 油缸6
    quint8 cxFlag1;           ///< 暂未使用
    quint8 cxFlag2;           ///< 暂未使用
    quint8 dsFlag;            ///< 暂未使用
    quint8 adcPosition[3];    ///< 位移传感器ADC值 [0]=油缸4, [1]=油缸5, [2]=油缸6
    
    SensorValue() {
        jjFlag1 = 0;
        jjFlag2 = 0;
        mfsFlag1 = 0;
        mfsFlag2 = 0;
        cxFlag1 = 0;
        cxFlag2 = 0;
        dsFlag = 0;
        adcPosition[0] = 0;
        adcPosition[1] = 0;
        adcPosition[2] = 0;
    }
};

/**
 * @brief 油缸传感器解析结果（业务层使用）
 * 
 * 将原始传感器数据转换为业务层可用的结构
 */
struct CylinderSensorData {
    // 接近开关状态（油缸2、3）
    bool cylinder2ProximityTriggered;   ///< 油缸2接近开关是否触发
    bool cylinder3ProximityTriggered;   ///< 油缸3接近开关是否触发
    
    // 距离传感器值（油缸5、6）
    quint8 cylinder5Distance;           ///< 油缸5距离传感器值
    quint8 cylinder6Distance;           ///< 油缸6距离传感器值
    
    // 位移传感器ADC值（油缸4、5、6）
    quint8 cylinder4Position;           ///< 油缸4位移传感器ADC值
    quint8 cylinder5Position;           ///< 油缸5位移传感器ADC值
    quint8 cylinder6Position;           ///< 油缸6位移传感器ADC值
    
    // 预留字段
    quint8 cxFlag1;                     ///< 暂未使用
    quint8 cxFlag2;                     ///< 暂未使用
    quint8 dsFlag;                      ///< 暂未使用
    
    CylinderSensorData() {
        cylinder2ProximityTriggered = false;
        cylinder3ProximityTriggered = false;
        cylinder5Distance = 0;
        cylinder6Distance = 0;
        cylinder4Position = 0;
        cylinder5Position = 0;
        cylinder6Position = 0;
        cxFlag1 = 0;
        cxFlag2 = 0;
        dsFlag = 0;
    }
};

/**
 * @brief 相机命令ID
 */
enum class CameraCmdId : quint8 {
    TakePhoto = 0x01,         ///< 拍照
    StartRecording = 0x02,    ///< 开始录像
    StopRecording = 0x03,     ///< 停止录像
    StartStream = 0x04,       ///< 开始视频流
    StopStream = 0x05,        ///< 停止视频流
    SetResolution = 0x06,     ///< 设置分辨率
    SetExposure = 0x07,       ///< 设置曝光
    SetWhiteBalance = 0x08,   ///< 设置白平衡
    GetStatus = 0x09,         ///< 获取状态
    Reset = 0x0A              ///< 重置相机
};

} // namespace RCS

// Qt元类型声明必须在命名空间外
Q_DECLARE_METATYPE(RCS::DeviceType)
Q_DECLARE_METATYPE(RCS::DeviceStatus)
Q_DECLARE_METATYPE(RCS::ConnectionState)
Q_DECLARE_METATYPE(RCS::UserRole)
Q_DECLARE_METATYPE(RCS::WorkMode)
Q_DECLARE_METATYPE(RCS::ErrorLevel)
Q_DECLARE_METATYPE(RCS::LogLevel)
Q_DECLARE_METATYPE(RCS::DeviceInfo)
Q_DECLARE_METATYPE(RCS::ConnectionInfo)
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
Q_DECLARE_METATYPE(RCS::MotorStatus)
Q_DECLARE_METATYPE(RCS::CylinderStatus)
Q_DECLARE_METATYPE(RCS::MotorControlType)
Q_DECLARE_METATYPE(RCS::MotorInfo)
Q_DECLARE_METATYPE(RCS::MotorParams)
Q_DECLARE_METATYPE(RCS::CylinderStateEnum)
Q_DECLARE_METATYPE(RCS::CylinderControlType)
Q_DECLARE_METATYPE(RCS::CylinderInfo)
Q_DECLARE_METATYPE(RCS::CylinderParams)
Q_DECLARE_METATYPE(RCS::SensorValue)
Q_DECLARE_METATYPE(RCS::CylinderSensorData)
Q_DECLARE_METATYPE(RCS::CameraCmdId)
Q_DECLARE_METATYPE(RCS::CameraControlMode)
Q_DECLARE_METATYPE(RCS::CameraConnectionState)
Q_DECLARE_METATYPE(RCS::VideoState)
Q_DECLARE_METATYPE(RCS::VideoStreamState)
Q_DECLARE_METATYPE(RCS::RecordingState)
Q_DECLARE_METATYPE(RCS::CameraInfo)
Q_DECLARE_METATYPE(RCS::TrackingTarget)
Q_DECLARE_METATYPE(RCS::CommunicationMessage)
Q_DECLARE_METATYPE(RCS::ConnectionConfig)
