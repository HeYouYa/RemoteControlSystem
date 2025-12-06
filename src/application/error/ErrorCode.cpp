#include "ErrorCode.h"

Q_LOGGING_CATEGORY(errorCode, "RCS.Error.Code")

namespace RCS {

ErrorCode::ErrorCode(int code, ErrorLevel level, ErrorCategory category, 
                     const QString& name, const QString& description,
                     RecoveryStrategy strategy)
    : m_code(code)
    , m_level(level)
    , m_category(category)
    , m_name(name)
    , m_description(description)
    , m_strategy(strategy)
{
}

bool ErrorCode::operator==(const ErrorCode& other) const
{
    return m_code == other.m_code;
}

bool ErrorCode::operator!=(const ErrorCode& other) const
{
    return !(*this == other);
}

bool ErrorCode::operator<(const ErrorCode& other) const
{
    return m_code < other.m_code;
}

QString ErrorCode::toString() const
{
    return QString("[%1] %2: %3 (Level: %4, Category: %5, Strategy: %6)")
           .arg(m_code)
           .arg(m_name)
           .arg(m_description)
           .arg(levelToString(m_level))
           .arg(categoryToString(m_category))
           .arg(strategyToString(m_strategy));
}

bool ErrorCode::isValid() const
{
    return m_code > 0 && !m_name.isEmpty() && !m_description.isEmpty();
}

QString ErrorCode::levelToString(ErrorLevel level)
{
    switch (level) {
    case ErrorLevel::Info:
        return "INFO";
    case ErrorLevel::Warning:
        return "WARNING";
    case ErrorLevel::Error:
        return "ERROR";
    case ErrorLevel::Critical:
        return "CRITICAL";
    case ErrorLevel::Fatal:
        return "FATAL";
    }
    return "UNKNOWN";
}

ErrorLevel ErrorCode::stringToLevel(const QString& levelStr)
{
    QString upper = levelStr.toUpper();
    if (upper == "INFO") {
        return ErrorLevel::Info;
    } else if (upper == "WARNING" || upper == "WARN") {
        return ErrorLevel::Warning;
    } else if (upper == "ERROR") {
        return ErrorLevel::Error;
    } else if (upper == "CRITICAL" || upper == "CRIT") {
        return ErrorLevel::Critical;
    } else if (upper == "FATAL") {
        return ErrorLevel::Fatal;
    }
    return ErrorLevel::Error;
}

QString ErrorCode::categoryToString(ErrorCategory category)
{
    switch (category) {
    case ErrorCategory::System:
        return "SYSTEM";
    case ErrorCategory::Application:
        return "APPLICATION";
    case ErrorCategory::Network:
        return "NETWORK";
    case ErrorCategory::Device:
        return "DEVICE";
    case ErrorCategory::Communication:
        return "COMMUNICATION";
    case ErrorCategory::Hardware:
        return "HARDWARE";
    case ErrorCategory::Software:
        return "SOFTWARE";
    case ErrorCategory::User:
        return "USER";
    case ErrorCategory::Security:
        return "SECURITY";
    case ErrorCategory::Configuration:
        return "CONFIGURATION";
    case ErrorCategory::Database:
        return "DATABASE";
    case ErrorCategory::FileSystem:
        return "FILESYSTEM";
    case ErrorCategory::Memory:
        return "MEMORY";
    case ErrorCategory::Unknown:
        return "UNKNOWN";
    }
    return "UNKNOWN";
}

ErrorCategory ErrorCode::stringToCategory(const QString& categoryStr)
{
    QString upper = categoryStr.toUpper();
    if (upper == "SYSTEM" || upper == "SYS") {
        return ErrorCategory::System;
    } else if (upper == "APPLICATION" || upper == "APP") {
        return ErrorCategory::Application;
    } else if (upper == "NETWORK" || upper == "NET") {
        return ErrorCategory::Network;
    } else if (upper == "DEVICE" || upper == "DEV") {
        return ErrorCategory::Device;
    } else if (upper == "COMMUNICATION" || upper == "COMM") {
        return ErrorCategory::Communication;
    } else if (upper == "HARDWARE" || upper == "HW") {
        return ErrorCategory::Hardware;
    } else if (upper == "SOFTWARE" || upper == "SW") {
        return ErrorCategory::Software;
    } else if (upper == "USER") {
        return ErrorCategory::User;
    } else if (upper == "SECURITY" || upper == "SEC") {
        return ErrorCategory::Security;
    } else if (upper == "CONFIGURATION" || upper == "CONFIG") {
        return ErrorCategory::Configuration;
    } else if (upper == "DATABASE" || upper == "DB") {
        return ErrorCategory::Database;
    } else if (upper == "FILESYSTEM" || upper == "FS") {
        return ErrorCategory::FileSystem;
    } else if (upper == "MEMORY" || upper == "MEM") {
        return ErrorCategory::Memory;
    }
    return ErrorCategory::Unknown;
}

QString ErrorCode::strategyToString(RecoveryStrategy strategy)
{
    switch (strategy) {
    case RecoveryStrategy::None:
        return "NONE";
    case RecoveryStrategy::Retry:
        return "RETRY";
    case RecoveryStrategy::Restart:
        return "RESTART";
    case RecoveryStrategy::Fallback:
        return "FALLBACK";
    case RecoveryStrategy::Ignore:
        return "IGNORE";
    case RecoveryStrategy::UserAction:
        return "USER_ACTION";
    case RecoveryStrategy::SystemRestart:
        return "SYSTEM_RESTART";
    }
    return "NONE";
}

RecoveryStrategy ErrorCode::stringToStrategy(const QString& strategyStr)
{
    QString upper = strategyStr.toUpper();
    if (upper == "RETRY") {
        return RecoveryStrategy::Retry;
    } else if (upper == "RESTART") {
        return RecoveryStrategy::Restart;
    } else if (upper == "FALLBACK") {
        return RecoveryStrategy::Fallback;
    } else if (upper == "IGNORE") {
        return RecoveryStrategy::Ignore;
    } else if (upper == "USER_ACTION" || upper == "USER") {
        return RecoveryStrategy::UserAction;
    } else if (upper == "SYSTEM_RESTART" || upper == "SYSTEM") {
        return RecoveryStrategy::SystemRestart;
    }
    return RecoveryStrategy::None;
}

// 预定义错误代码实现
namespace ErrorCodes {
    // 系统错误 (1000-1999)
    const ErrorCode SYSTEM_ERROR(1000, ErrorLevel::Error, ErrorCategory::System,
        "SYSTEM_ERROR", "系统错误", RecoveryStrategy::None);
    
    const ErrorCode SYSTEM_INITIALIZATION_FAILED(1001, ErrorLevel::Critical, ErrorCategory::System,
        "SYSTEM_INITIALIZATION_FAILED", "系统初始化失败", RecoveryStrategy::Restart);
    
    const ErrorCode SYSTEM_SHUTDOWN_FAILED(1002, ErrorLevel::Warning, ErrorCategory::System,
        "SYSTEM_SHUTDOWN_FAILED", "系统关闭失败", RecoveryStrategy::None);
    
    const ErrorCode SYSTEM_OUT_OF_MEMORY(1003, ErrorLevel::Critical, ErrorCategory::Memory,
        "SYSTEM_OUT_OF_MEMORY", "系统内存不足", RecoveryStrategy::Restart);
    
    const ErrorCode SYSTEM_RESOURCE_EXHAUSTED(1004, ErrorLevel::Critical, ErrorCategory::System,
        "SYSTEM_RESOURCE_EXHAUSTED", "系统资源耗尽", RecoveryStrategy::Restart);
    
    const ErrorCode SYSTEM_PERMISSION_DENIED(1005, ErrorLevel::Error, ErrorCategory::System,
        "SYSTEM_PERMISSION_DENIED", "系统权限被拒绝", RecoveryStrategy::UserAction);
    
    // 应用程序错误 (2000-2999)
    const ErrorCode APP_STARTUP_FAILED(2001, ErrorLevel::Critical, ErrorCategory::Application,
        "APP_STARTUP_FAILED", "应用程序启动失败", RecoveryStrategy::Restart);
    
    const ErrorCode APP_CONFIG_LOAD_FAILED(2002, ErrorLevel::Error, ErrorCategory::Configuration,
        "APP_CONFIG_LOAD_FAILED", "应用程序配置加载失败", RecoveryStrategy::Fallback);
    
    const ErrorCode APP_SERVICE_UNAVAILABLE(2003, ErrorLevel::Error, ErrorCategory::Application,
        "APP_SERVICE_UNAVAILABLE", "应用程序服务不可用", RecoveryStrategy::Retry);
    
    const ErrorCode SERVICE_INIT_FAILED(2006, ErrorLevel::Error, ErrorCategory::Application,
        "SERVICE_INIT_FAILED", "服务初始化失败", RecoveryStrategy::Restart);
    
    const ErrorCode SERVICE_START_FAILED(2007, ErrorLevel::Error, ErrorCategory::Application,
        "SERVICE_START_FAILED", "服务启动失败", RecoveryStrategy::Restart);
    
    const ErrorCode APP_INVALID_STATE(2004, ErrorLevel::Warning, ErrorCategory::Application,
        "APP_INVALID_STATE", "应用程序状态无效", RecoveryStrategy::Restart);
    
    const ErrorCode APP_OPERATION_TIMEOUT(2005, ErrorLevel::Warning, ErrorCategory::Application,
        "APP_OPERATION_TIMEOUT", "应用程序操作超时", RecoveryStrategy::Retry);
    
    // 网络错误 (3000-3999)
    const ErrorCode NETWORK_CONNECTION_FAILED(3001, ErrorLevel::Error, ErrorCategory::Network,
        "NETWORK_CONNECTION_FAILED", "网络连接失败", RecoveryStrategy::Retry);
    
    const ErrorCode NETWORK_TIMEOUT(3002, ErrorLevel::Warning, ErrorCategory::Network,
        "NETWORK_TIMEOUT", "网络超时", RecoveryStrategy::Retry);
    
    const ErrorCode NETWORK_PROTOCOL_ERROR(3003, ErrorLevel::Error, ErrorCategory::Network,
        "NETWORK_PROTOCOL_ERROR", "网络协议错误", RecoveryStrategy::Restart);
    
    const ErrorCode NETWORK_AUTHENTICATION_FAILED(3004, ErrorLevel::Error, ErrorCategory::Security,
        "NETWORK_AUTHENTICATION_FAILED", "网络认证失败", RecoveryStrategy::UserAction);
    
    const ErrorCode NETWORK_SERVER_UNAVAILABLE(3005, ErrorLevel::Error, ErrorCategory::Network,
        "NETWORK_SERVER_UNAVAILABLE", "网络服务器不可用", RecoveryStrategy::Retry);
    
    // 设备错误 (4000-4999)
    const ErrorCode DEVICE_NOT_FOUND(4001, ErrorLevel::Error, ErrorCategory::Device,
        "DEVICE_NOT_FOUND", "设备未找到", RecoveryStrategy::UserAction);
    
    const ErrorCode DEVICE_CONNECTION_FAILED(4002, ErrorLevel::Error, ErrorCategory::Device,
        "DEVICE_CONNECTION_FAILED", "设备连接失败", RecoveryStrategy::Retry);
    
    const ErrorCode DEVICE_COMMUNICATION_ERROR(4003, ErrorLevel::Warning, ErrorCategory::Communication,
        "DEVICE_COMMUNICATION_ERROR", "设备通信错误", RecoveryStrategy::Retry);
    
    const ErrorCode DEVICE_INITIALIZATION_FAILED(4004, ErrorLevel::Error, ErrorCategory::Device,
        "DEVICE_INITIALIZATION_FAILED", "设备初始化失败", RecoveryStrategy::Restart);
    
    const ErrorCode DEVICE_OPERATION_FAILED(4005, ErrorLevel::Warning, ErrorCategory::Device,
        "DEVICE_OPERATION_FAILED", "设备操作失败", RecoveryStrategy::Retry);
    
    // 通信错误 (5000-5999)
    const ErrorCode COMM_SERIAL_PORT_ERROR(5001, ErrorLevel::Error, ErrorCategory::Communication,
        "COMM_SERIAL_PORT_ERROR", "串口通信错误", RecoveryStrategy::Restart);
    
    const ErrorCode COMM_PROTOCOL_MISMATCH(5002, ErrorLevel::Error, ErrorCategory::Communication,
        "COMM_PROTOCOL_MISMATCH", "通信协议不匹配", RecoveryStrategy::UserAction);
    
    const ErrorCode COMM_DATA_CORRUPTION(5003, ErrorLevel::Warning, ErrorCategory::Communication,
        "COMM_DATA_CORRUPTION", "通信数据损坏", RecoveryStrategy::Retry);
    
    const ErrorCode COMM_BUFFER_OVERFLOW(5004, ErrorLevel::Error, ErrorCategory::Communication,
        "COMM_BUFFER_OVERFLOW", "通信缓冲区溢出", RecoveryStrategy::Restart);
    
    const ErrorCode COMM_CHECKSUM_ERROR(5005, ErrorLevel::Warning, ErrorCategory::Communication,
        "COMM_CHECKSUM_ERROR", "通信校验和错误", RecoveryStrategy::Retry);
    
    // 硬件错误 (6000-6999)
    const ErrorCode HARDWARE_MALFUNCTION(6001, ErrorLevel::Critical, ErrorCategory::Hardware,
        "HARDWARE_MALFUNCTION", "硬件故障", RecoveryStrategy::UserAction);
    
    const ErrorCode HARDWARE_SENSOR_ERROR(6002, ErrorLevel::Error, ErrorCategory::Hardware,
        "HARDWARE_SENSOR_ERROR", "传感器错误", RecoveryStrategy::Fallback);
    
    const ErrorCode HARDWARE_ACTUATOR_ERROR(6003, ErrorLevel::Error, ErrorCategory::Hardware,
        "HARDWARE_ACTUATOR_ERROR", "执行器错误", RecoveryStrategy::UserAction);
    
    const ErrorCode HARDWARE_POWER_FAILURE(6004, ErrorLevel::Critical, ErrorCategory::Hardware,
        "HARDWARE_POWER_FAILURE", "硬件电源故障", RecoveryStrategy::SystemRestart);
    
    const ErrorCode HARDWARE_OVERHEATING(6005, ErrorLevel::Critical, ErrorCategory::Hardware,
        "HARDWARE_OVERHEATING", "硬件过热", RecoveryStrategy::SystemRestart);
    
    // 软件错误 (7000-7999)
    const ErrorCode SOFTWARE_ASSERTION_FAILED(7001, ErrorLevel::Critical, ErrorCategory::Software,
        "SOFTWARE_ASSERTION_FAILED", "软件断言失败", RecoveryStrategy::Restart);
    
    const ErrorCode SOFTWARE_NULL_POINTER(7002, ErrorLevel::Critical, ErrorCategory::Software,
        "SOFTWARE_NULL_POINTER", "空指针错误", RecoveryStrategy::Restart);
    
    const ErrorCode SOFTWARE_INVALID_PARAMETER(7003, ErrorLevel::Error, ErrorCategory::Software,
        "SOFTWARE_INVALID_PARAMETER", "无效参数", RecoveryStrategy::Ignore);
    
    const ErrorCode SOFTWARE_LOGIC_ERROR(7004, ErrorLevel::Error, ErrorCategory::Software,
        "SOFTWARE_LOGIC_ERROR", "逻辑错误", RecoveryStrategy::Restart);
    
    const ErrorCode SOFTWARE_VERSION_MISMATCH(7005, ErrorLevel::Warning, ErrorCategory::Software,
        "SOFTWARE_VERSION_MISMATCH", "软件版本不匹配", RecoveryStrategy::UserAction);
    
    // 用户错误 (8000-8999)
    const ErrorCode USER_INVALID_INPUT(8001, ErrorLevel::Warning, ErrorCategory::User,
        "USER_INVALID_INPUT", "用户输入无效", RecoveryStrategy::UserAction);
    
    const ErrorCode USER_PERMISSION_DENIED(8002, ErrorLevel::Error, ErrorCategory::Security,
        "USER_PERMISSION_DENIED", "用户权限被拒绝", RecoveryStrategy::UserAction);
    
    const ErrorCode USER_OPERATION_CANCELLED(8003, ErrorLevel::Info, ErrorCategory::User,
        "USER_OPERATION_CANCELLED", "用户操作已取消", RecoveryStrategy::None);
    
    const ErrorCode USER_AUTHENTICATION_FAILED(8004, ErrorLevel::Error, ErrorCategory::Security,
        "USER_AUTHENTICATION_FAILED", "用户认证失败", RecoveryStrategy::UserAction);
    
    const ErrorCode USER_SESSION_EXPIRED(8005, ErrorLevel::Warning, ErrorCategory::Security,
        "USER_SESSION_EXPIRED", "用户会话已过期", RecoveryStrategy::UserAction);
    
    // 安全错误 (9000-9999)
    const ErrorCode SECURITY_ACCESS_DENIED(9001, ErrorLevel::Error, ErrorCategory::Security,
        "SECURITY_ACCESS_DENIED", "安全访问被拒绝", RecoveryStrategy::UserAction);
    
    const ErrorCode SECURITY_ENCRYPTION_FAILED(9002, ErrorLevel::Critical, ErrorCategory::Security,
        "SECURITY_ENCRYPTION_FAILED", "加密失败", RecoveryStrategy::Restart);
    
    const ErrorCode SECURITY_CERTIFICATE_INVALID(9003, ErrorLevel::Error, ErrorCategory::Security,
        "SECURITY_CERTIFICATE_INVALID", "证书无效", RecoveryStrategy::UserAction);
    
    const ErrorCode SECURITY_INTRUSION_DETECTED(9004, ErrorLevel::Critical, ErrorCategory::Security,
        "SECURITY_INTRUSION_DETECTED", "检测到入侵", RecoveryStrategy::SystemRestart);
    
    const ErrorCode SECURITY_DATA_BREACH(9005, ErrorLevel::Critical, ErrorCategory::Security,
        "SECURITY_DATA_BREACH", "数据泄露", RecoveryStrategy::SystemRestart);
    
    // 配置错误 (10000-10999)
    const ErrorCode CONFIG_FILE_NOT_FOUND(10001, ErrorLevel::Error, ErrorCategory::Configuration,
        "CONFIG_FILE_NOT_FOUND", "配置文件未找到", RecoveryStrategy::Fallback);
    
    const ErrorCode CONFIG_PARSE_ERROR(10002, ErrorLevel::Error, ErrorCategory::Configuration,
        "CONFIG_PARSE_ERROR", "配置文件解析错误", RecoveryStrategy::Fallback);
    
    const ErrorCode CONFIG_VALIDATION_FAILED(10003, ErrorLevel::Error, ErrorCategory::Configuration,
        "CONFIG_VALIDATION_FAILED", "配置验证失败", RecoveryStrategy::Fallback);
    
    const ErrorCode CONFIG_SAVE_FAILED(10004, ErrorLevel::Warning, ErrorCategory::Configuration,
        "CONFIG_SAVE_FAILED", "配置保存失败", RecoveryStrategy::Retry);
    
    const ErrorCode CONFIG_CORRUPTED(10005, ErrorLevel::Error, ErrorCategory::Configuration,
        "CONFIG_CORRUPTED", "配置文件损坏", RecoveryStrategy::Fallback);
    
    // 数据库错误 (11000-11999)
    const ErrorCode DB_CONNECTION_FAILED(11001, ErrorLevel::Error, ErrorCategory::Database,
        "DB_CONNECTION_FAILED", "数据库连接失败", RecoveryStrategy::Retry);
    
    const ErrorCode DB_QUERY_FAILED(11002, ErrorLevel::Warning, ErrorCategory::Database,
        "DB_QUERY_FAILED", "数据库查询失败", RecoveryStrategy::Retry);
    
    const ErrorCode DB_TRANSACTION_FAILED(11003, ErrorLevel::Error, ErrorCategory::Database,
        "DB_TRANSACTION_FAILED", "数据库事务失败", RecoveryStrategy::Retry);
    
    const ErrorCode DB_CONSTRAINT_VIOLATION(11004, ErrorLevel::Error, ErrorCategory::Database,
        "DB_CONSTRAINT_VIOLATION", "数据库约束违反", RecoveryStrategy::UserAction);
    
    const ErrorCode DB_DATA_CORRUPTION(11005, ErrorLevel::Critical, ErrorCategory::Database,
        "DB_DATA_CORRUPTION", "数据库数据损坏", RecoveryStrategy::UserAction);
    
    // 文件系统错误 (12000-12999)
    const ErrorCode FS_FILE_NOT_FOUND(12001, ErrorLevel::Error, ErrorCategory::FileSystem,
        "FS_FILE_NOT_FOUND", "文件未找到", RecoveryStrategy::UserAction);
    
    const ErrorCode FS_PERMISSION_DENIED(12002, ErrorLevel::Error, ErrorCategory::FileSystem,
        "FS_PERMISSION_DENIED", "文件权限被拒绝", RecoveryStrategy::UserAction);
    
    const ErrorCode FS_DISK_FULL(12003, ErrorLevel::Critical, ErrorCategory::FileSystem,
        "FS_DISK_FULL", "磁盘空间不足", RecoveryStrategy::UserAction);
    
    const ErrorCode FS_IO_ERROR(12004, ErrorLevel::Error, ErrorCategory::FileSystem,
        "FS_IO_ERROR", "文件IO错误", RecoveryStrategy::Retry);
    
    const ErrorCode FS_PATH_TOO_LONG(12005, ErrorLevel::Error, ErrorCategory::FileSystem,
        "FS_PATH_TOO_LONG", "文件路径过长", RecoveryStrategy::UserAction);
    
    // ========== 相机错误 (4100-4199) ==========
    const ErrorCode CAMERA_NOT_CONNECTED(4100, ErrorLevel::Warning, ErrorCategory::Device,
        "CAMERA_NOT_CONNECTED", "相机未连接", RecoveryStrategy::UserAction);
    
    const ErrorCode CAMERA_STREAM_NOT_STARTED(4101, ErrorLevel::Warning, ErrorCategory::Device,
        "CAMERA_STREAM_NOT_STARTED", "视频流未启动", RecoveryStrategy::UserAction);
    
    const ErrorCode CAMERA_RECORDING_FAILED(4102, ErrorLevel::Error, ErrorCategory::Device,
        "CAMERA_RECORDING_FAILED", "录制失败", RecoveryStrategy::Retry);
    
    const ErrorCode CAMERA_PTZ_CONTROL_FAILED(4103, ErrorLevel::Error, ErrorCategory::Device,
        "CAMERA_PTZ_CONTROL_FAILED", "云台控制失败", RecoveryStrategy::Retry);
    
    // ========== 电机错误 (4200-4299) ==========
    const ErrorCode MOTOR_NOT_CONNECTED(4200, ErrorLevel::Warning, ErrorCategory::Device,
        "MOTOR_NOT_CONNECTED", "电机未连接", RecoveryStrategy::UserAction);
    
    const ErrorCode MOTOR_CONTROL_FAILED(4201, ErrorLevel::Error, ErrorCategory::Device,
        "MOTOR_CONTROL_FAILED", "电机控制失败", RecoveryStrategy::Retry);
    
    const ErrorCode MOTOR_OVER_TEMPERATURE(4202, ErrorLevel::Critical, ErrorCategory::Device,
        "MOTOR_OVER_TEMPERATURE", "电机温度过高", RecoveryStrategy::SystemRestart);
    
    const ErrorCode MOTOR_STATUS_ERROR(4203, ErrorLevel::Error, ErrorCategory::Device,
        "MOTOR_STATUS_ERROR", "电机状态异常", RecoveryStrategy::Retry);
    
    // ========== 油缸错误 (4300-4399) ==========
    const ErrorCode CYLINDER_NOT_CONNECTED(4300, ErrorLevel::Warning, ErrorCategory::Device,
        "CYLINDER_NOT_CONNECTED", "油缸未连接", RecoveryStrategy::UserAction);
    
    const ErrorCode CYLINDER_CONTROL_FAILED(4301, ErrorLevel::Error, ErrorCategory::Device,
        "CYLINDER_CONTROL_FAILED", "油缸控制失败", RecoveryStrategy::Retry);
    
    // ========== AI跟踪错误 (4400-4499) ==========
    const ErrorCode AI_TRACKER_NOT_FOUND(4400, ErrorLevel::Error, ErrorCategory::Device,
        "AI_TRACKER_NOT_FOUND", "AI跟踪器未找到", RecoveryStrategy::UserAction);
    
    const ErrorCode AI_MODULE_NOT_CONNECTED(4401, ErrorLevel::Warning, ErrorCategory::Device,
        "AI_MODULE_NOT_CONNECTED", "AI模块未连接", RecoveryStrategy::Retry);
    
    const ErrorCode AI_TRACKING_FAILED(4402, ErrorLevel::Error, ErrorCategory::Device,
        "AI_TRACKING_FAILED", "AI跟踪失败", RecoveryStrategy::Retry);
    
    const ErrorCode AI_INVALID_BBOX(4403, ErrorLevel::Warning, ErrorCategory::Device,
        "AI_INVALID_BBOX", "无效的边界框", RecoveryStrategy::UserAction);
}

} // namespace RCS
