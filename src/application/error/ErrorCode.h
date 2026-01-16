#pragma once

#include <QString>
#include <QLoggingCategory>
#include <QDateTime>
#include <QVariantMap>
#include "../../common/types/CoreTypes.h"

Q_DECLARE_LOGGING_CATEGORY(errorCode)

namespace RCS {

// ErrorLevel 已在 CoreTypes.h 中定义

/**
 * @brief 错误类别
 */
enum class ErrorCategory {
    System = 0,     // 系统错误
    Application,    // 应用程序错误
    Network,        // 网络错误
    Device,         // 设备错误
    Communication,  // 通信错误
    Hardware,       // 硬件错误
    Software,       // 软件错误
    User,           // 用户错误
    Security,       // 安全错误
    Configuration,  // 配置错误
    Database,       // 数据库错误
    FileSystem,     // 文件系统错误
    Memory,         // 内存错误
    Unknown         // 未知错误
};

/**
 * @brief 错误恢复策略
 */
enum class RecoveryStrategy {
    None = 0,       // 无恢复策略
    Retry,          // 重试
    Restart,        // 重启
    Fallback,       // 降级处理
    Ignore,         // 忽略错误
    UserAction,     // 需要用户操作
    SystemRestart   // 系统重启
};

/**
 * @brief 错误代码定义
 */
class ErrorCode {
public:
    // 构造函数
    ErrorCode() = default;
    ErrorCode(int code, ErrorLevel level, ErrorCategory category, 
              const QString& name, const QString& description,
              RecoveryStrategy strategy = RecoveryStrategy::None);
    
    // 访问器
    int code() const { return m_code; }
    ErrorLevel level() const { return m_level; }
    ErrorCategory category() const { return m_category; }
    QString name() const { return m_name; }
    QString description() const { return m_description; }
    RecoveryStrategy recoveryStrategy() const { return m_strategy; }
    
    // 设置器
    void setCode(int code) { m_code = code; }
    void setLevel(ErrorLevel level) { m_level = level; }
    void setCategory(ErrorCategory category) { m_category = category; }
    void setName(const QString& name) { m_name = name; }
    void setDescription(const QString& description) { m_description = description; }
    void setRecoveryStrategy(RecoveryStrategy strategy) { m_strategy = strategy; }
    
    // 比较操作符
    bool operator==(const ErrorCode& other) const;
    bool operator!=(const ErrorCode& other) const;
    bool operator<(const ErrorCode& other) const;
    
    // 转换为字符串
    QString toString() const;
    
    // 有效性检查
    bool isValid() const;
    
    // 静态工具方法
    static QString levelToString(ErrorLevel level);
    static ErrorLevel stringToLevel(const QString& levelStr);
    static QString categoryToString(ErrorCategory category);
    static ErrorCategory stringToCategory(const QString& categoryStr);
    static QString strategyToString(RecoveryStrategy strategy);
    static RecoveryStrategy stringToStrategy(const QString& strategyStr);

private:
    int m_code = 0;
    ErrorLevel m_level = ErrorLevel::Info;
    ErrorCategory m_category = ErrorCategory::Unknown;
    QString m_name;
    QString m_description;
    RecoveryStrategy m_strategy = RecoveryStrategy::None;
};

/**
 * @brief 错误信息结构体
 */
struct ErrorInfo {
    ErrorCode errorCode;                // 错误代码
    QString message;                    // 错误消息
    QString context;                    // 错误上下文
    QString file;                       // 文件名
    int line = 0;                       // 行号
    QString function;                   // 函数名
    QVariantMap additionalData;         // 附加数据
    QDateTime timestamp;                // 时间戳
    
    ErrorInfo() : timestamp(QDateTime::currentDateTime()) {}
    
    ErrorInfo(const ErrorCode& code, const QString& msg,
              const QString& ctx = QString(),
              const QString& f = QString(), int l = 0,
              const QString& func = QString(),
              const QVariantMap& data = QVariantMap())
        : errorCode(code), message(msg), context(ctx),
          file(f), line(l), function(func), additionalData(data),
          timestamp(QDateTime::currentDateTime()) {}
    
    // 转换为 QVariantMap（用于 QML）
    QVariantMap toVariantMap() const {
        QVariantMap map;
        map["code"] = errorCode.code();
        map["level"] = static_cast<int>(errorCode.level());
        map["category"] = static_cast<int>(errorCode.category());
        map["name"] = errorCode.name();
        map["description"] = errorCode.description();
        map["message"] = message;
        map["context"] = context;
        map["file"] = file;
        map["line"] = line;
        map["function"] = function;
        map["timestamp"] = timestamp.toString(Qt::ISODate);
        map["additionalData"] = additionalData;
        return map;
    }
};

/**
 * @brief 预定义错误代码
 */
namespace   ErrorCodes {
    // 系统错误 (1000-1999)
    extern const ErrorCode SYSTEM_ERROR;
    extern const ErrorCode SYSTEM_INITIALIZATION_FAILED;
    extern const ErrorCode SYSTEM_SHUTDOWN_FAILED;
    extern const ErrorCode SYSTEM_OUT_OF_MEMORY;
    extern const ErrorCode SYSTEM_RESOURCE_EXHAUSTED;
    extern const ErrorCode SYSTEM_PERMISSION_DENIED;
    
    // 应用程序错误 (2000-2999)
    extern const ErrorCode APP_STARTUP_FAILED;
    extern const ErrorCode APP_CONFIG_LOAD_FAILED;
    extern const ErrorCode APP_SERVICE_UNAVAILABLE;
    extern const ErrorCode APP_INVALID_STATE;
    extern const ErrorCode APP_OPERATION_TIMEOUT;
    extern const ErrorCode SERVICE_INIT_FAILED;
    extern const ErrorCode SERVICE_START_FAILED;
    
    // 网络错误 (3000-3999)
    extern const ErrorCode NETWORK_CONNECTION_FAILED;
    extern const ErrorCode NETWORK_TIMEOUT;
    extern const ErrorCode NETWORK_PROTOCOL_ERROR;
    extern const ErrorCode NETWORK_AUTHENTICATION_FAILED;
    extern const ErrorCode NETWORK_SERVER_UNAVAILABLE;
    
    // 设备错误 (4000-4999)
    extern const ErrorCode DEVICE_NOT_FOUND;
    extern const ErrorCode DEVICE_CONNECTION_FAILED;
    extern const ErrorCode DEVICE_COMMUNICATION_ERROR;
    extern const ErrorCode DEVICE_INITIALIZATION_FAILED;
    extern const ErrorCode DEVICE_OPERATION_FAILED;
    
    // 通信错误 (5000-5999)
    extern const ErrorCode COMM_SERIAL_PORT_ERROR;
    extern const ErrorCode COMM_PROTOCOL_MISMATCH;
    extern const ErrorCode COMM_DATA_CORRUPTION;
    extern const ErrorCode COMM_BUFFER_OVERFLOW;
    extern const ErrorCode COMM_CHECKSUM_ERROR;
    
    // 硬件错误 (6000-6999)
    extern const ErrorCode HARDWARE_MALFUNCTION;
    extern const ErrorCode HARDWARE_SENSOR_ERROR;
    extern const ErrorCode HARDWARE_ACTUATOR_ERROR;
    extern const ErrorCode HARDWARE_POWER_FAILURE;
    extern const ErrorCode HARDWARE_OVERHEATING;
    
    // 软件错误 (7000-7999)
    extern const ErrorCode SOFTWARE_ASSERTION_FAILED;
    extern const ErrorCode SOFTWARE_NULL_POINTER;
    extern const ErrorCode SOFTWARE_INVALID_PARAMETER;
    extern const ErrorCode SOFTWARE_LOGIC_ERROR;
    extern const ErrorCode SOFTWARE_VERSION_MISMATCH;
    
    // 用户错误 (8000-8999)
    extern const ErrorCode USER_INVALID_INPUT;
    extern const ErrorCode USER_PERMISSION_DENIED;
    extern const ErrorCode USER_OPERATION_CANCELLED;
    extern const ErrorCode USER_AUTHENTICATION_FAILED;
    extern const ErrorCode USER_SESSION_EXPIRED;
    
    // 安全错误 (9000-9999)
    extern const ErrorCode SECURITY_ACCESS_DENIED;
    extern const ErrorCode SECURITY_ENCRYPTION_FAILED;
    extern const ErrorCode SECURITY_CERTIFICATE_INVALID;
    extern const ErrorCode SECURITY_INTRUSION_DETECTED;
    extern const ErrorCode SECURITY_DATA_BREACH;
    
    // 配置错误 (10000-10999)
    extern const ErrorCode CONFIG_FILE_NOT_FOUND;
    extern const ErrorCode CONFIG_PARSE_ERROR;
    extern const ErrorCode CONFIG_VALIDATION_FAILED;
    extern const ErrorCode CONFIG_SAVE_FAILED;
    extern const ErrorCode CONFIG_CORRUPTED;
    
    // 数据库错误 (11000-11999)
    extern const ErrorCode DB_CONNECTION_FAILED;
    extern const ErrorCode DB_QUERY_FAILED;
    extern const ErrorCode DB_TRANSACTION_FAILED;
    extern const ErrorCode DB_CONSTRAINT_VIOLATION;
    extern const ErrorCode DB_DATA_CORRUPTION;
    
    // 文件系统错误 (12000-12999)
    extern const ErrorCode FS_FILE_NOT_FOUND;
    extern const ErrorCode FS_PERMISSION_DENIED;
    extern const ErrorCode FS_DISK_FULL;
    extern const ErrorCode FS_IO_ERROR;
    extern const ErrorCode FS_PATH_TOO_LONG;
    
    // 相机错误 (4100-4199)
    extern const ErrorCode CAMERA_NOT_CONNECTED;
    extern const ErrorCode CAMERA_STREAM_NOT_STARTED;
    extern const ErrorCode CAMERA_RECORDING_FAILED;
    extern const ErrorCode CAMERA_PTZ_CONTROL_FAILED;
    
    // 电机错误 (4200-4299)
    extern const ErrorCode MOTOR_NOT_CONNECTED;
    extern const ErrorCode MOTOR_CONTROL_FAILED;
    extern const ErrorCode MOTOR_OVER_TEMPERATURE;
    extern const ErrorCode MOTOR_STATUS_ERROR;
    
    // 油缸错误 (4300-4399)
    extern const ErrorCode CYLINDER_NOT_CONNECTED;
    extern const ErrorCode CYLINDER_CONTROL_FAILED;
    
    // AI跟踪错误 (4400-4499)
    extern const ErrorCode AI_TRACKER_NOT_FOUND;
    extern const ErrorCode AI_MODULE_NOT_CONNECTED;
    extern const ErrorCode AI_TRACKING_FAILED;
    extern const ErrorCode AI_INVALID_BBOX;
}

} // namespace RCS

// ErrorLevel 的 Q_DECLARE_METATYPE 已在 CoreTypes.h 中声明
Q_DECLARE_METATYPE(RCS::ErrorCategory)
Q_DECLARE_METATYPE(RCS::RecoveryStrategy)
Q_DECLARE_METATYPE(RCS::ErrorCode)
