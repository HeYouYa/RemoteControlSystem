#pragma once

#include <QString>
#include <QStringList>
#include <QDateTime>
#include <QVariantMap>
#include <QLoggingCategory>
#include "../../common/types/CoreTypes.h"

Q_DECLARE_LOGGING_CATEGORY(securityPolicy)

namespace RCS {

// UserRole 已在 CoreTypes.h 中定义

/**
 * @brief 权限类型
 */
enum class Permission {
    // 系统权限
    SystemView = 0,         // 系统查看
    SystemControl,          // 系统控制
    SystemConfig,           // 系统配置
    SystemMaintenance,      // 系统维护
    
    // 设备权限
    DeviceView,             // 设备查看
    DeviceControl,          // 设备控制
    DeviceConfig,           // 设备配置
    DeviceMaintenance,      // 设备维护
    
    // 用户权限
    UserView,               // 用户查看
    UserManage,             // 用户管理
    UserConfig,             // 用户配置
    
    // 数据权限
    DataView,               // 数据查看
    DataExport,             // 数据导出
    DataImport,             // 数据导入
    DataDelete,             // 数据删除
    
    // 日志权限
    LogView,                // 日志查看
    LogExport,              // 日志导出
    LogDelete,              // 日志删除
    
    // 安全权限
    SecurityView,           // 安全查看
    SecurityConfig,         // 安全配置
    SecurityAudit           // 安全审计
};

/**
 * @brief 认证方式
 */
enum class AuthenticationMethod {
    Password = 0,           // 密码认证
    Certificate,            // 证书认证
    Biometric,              // 生物识别
    TwoFactor,              // 双因子认证
    Token                   // 令牌认证
};

/**
 * @brief 加密算法
 */
enum class EncryptionAlgorithm {
    None = 0,               // 无加密
    AES128,                 // AES-128
    AES256,                 // AES-256
    RSA1024,                // RSA-1024
    RSA2048,                // RSA-2048
    ChaCha20                // ChaCha20
};

/**
 * @brief 安全事件类型
 */
enum class SecurityEventType {
    LoginSuccess = 0,       // 登录成功
    LoginFailure,           // 登录失败
    Logout,                 // 登出
    PermissionDenied,       // 权限拒绝
    UnauthorizedAccess,     // 未授权访问
    DataBreach,             // 数据泄露
    IntrusionDetected,      // 入侵检测
    ConfigChanged,          // 配置更改
    CertificateExpired,     // 证书过期
    SessionTimeout          // 会话超时
};

/**
 * @brief 用户信息
 */
struct UserInfo {
    QString userId;                     // 用户ID
    QString username;                   // 用户名
    QString displayName;                // 显示名称
    QString email;                      // 邮箱
    UserRole role = UserRole::Operator;    // 用户角色
    QStringList permissions;            // 权限列表
    QDateTime createdTime;              // 创建时间
    QDateTime lastLoginTime;            // 最后登录时间
    bool isActive = true;               // 是否激活
    bool isLocked = false;              // 是否锁定
    int failedLoginAttempts = 0;        // 失败登录次数
    QVariantMap metadata;               // 元数据
    
    UserInfo() : createdTime(QDateTime::currentDateTime()) {}
    
    // 检查是否有指定权限
    bool hasPermission(Permission permission) const;
    bool hasPermission(const QString& permissionStr) const;
    
    // 转换为字符串
    QString toString() const;
    
    // 转换为JSON
    QVariantMap toVariantMap() const;
    
    // 从JSON创建
    static UserInfo fromVariantMap(const QVariantMap& map);
};

/**
 * @brief 会话信息
 */
struct SessionInfo {
    QString sessionId;                  // 会话ID
    QString userId;                     // 用户ID
    QDateTime startTime;                // 开始时间
    QDateTime lastAccessTime;           // 最后访问时间
    QDateTime expiryTime;               // 过期时间
    QString clientIP;                   // 客户端IP
    QString userAgent;                  // 用户代理
    bool isValid = true;                // 是否有效
    QVariantMap sessionData;            // 会话数据
    
    SessionInfo() : startTime(QDateTime::currentDateTime()), 
                   lastAccessTime(QDateTime::currentDateTime()) {}
    
    // 检查会话是否过期
    bool isExpired() const;
    
    // 更新最后访问时间
    void updateLastAccess();
    
    // 比较操作符
    bool operator==(const SessionInfo& other) const;
    bool operator!=(const SessionInfo& other) const;
    
    // 转换为字符串
    QString toString() const;
    
    // 转换为JSON
    QVariantMap toVariantMap() const;
    
    // 从JSON创建
    static SessionInfo fromVariantMap(const QVariantMap& map);
};

/**
 * @brief 安全事件
 */
struct SecurityEvent {
    QString eventId;                    // 事件ID
    SecurityEventType type;             // 事件类型
    QString userId;                     // 用户ID
    QString sessionId;                  // 会话ID
    QDateTime timestamp;                // 时间戳
    QString description;                // 事件描述
    QString sourceIP;                   // 源IP地址
    QString resource;                   // 涉及资源
    QVariantMap details;                // 事件详情
    
    SecurityEvent() : timestamp(QDateTime::currentDateTime()) {}
    
    // 转换为字符串
    QString toString() const;
    
    // 转换为JSON
    QVariantMap toVariantMap() const;
    
    // 从JSON创建
    static SecurityEvent fromVariantMap(const QVariantMap& map);
};

/**
 * @brief 安全策略配置
 */
struct SecurityPolicyConfig {
    // 密码策略
    int minPasswordLength = 8;          // 最小密码长度
    bool requireUppercase = true;       // 需要大写字母
    bool requireLowercase = true;       // 需要小写字母
    bool requireDigits = true;          // 需要数字
    bool requireSpecialChars = true;    // 需要特殊字符
    int passwordExpiryDays = 90;        // 密码过期天数
    int passwordHistoryCount = 5;       // 密码历史记录数
    
    // 会话策略
    int sessionTimeoutMinutes = 30;     // 会话超时分钟数
    int maxConcurrentSessions = 3;      // 最大并发会话数
    bool enableSessionBinding = true;   // 启用会话绑定
    
    // 登录策略
    int maxLoginAttempts = 3;           // 最大登录尝试次数
    int lockoutDurationMinutes = 15;    // 锁定持续时间
    bool enableBruteForceProtection = true; // 启用暴力破解保护
    
    // 加密策略
    EncryptionAlgorithm dataEncryption = EncryptionAlgorithm::AES256;
    EncryptionAlgorithm communicationEncryption = EncryptionAlgorithm::AES256;
    bool enableDataEncryption = true;   // 启用数据加密
    bool enableCommunicationEncryption = true; // 启用通信加密
    
    // 审计策略
    bool enableAuditLogging = true;     // 启用审计日志
    bool enableSecurityEvents = true;   // 启用安全事件
    int auditLogRetentionDays = 365;    // 审计日志保留天数
    
    // 访问控制策略
    bool enableRoleBasedAccess = true;  // 启用基于角色的访问控制
    bool enablePermissionCheck = true;  // 启用权限检查
    bool enableResourceProtection = true; // 启用资源保护
    
    SecurityPolicyConfig() = default;
    
    // 验证配置
    bool validate(QString& errorMessage) const;
    
    // 转换为JSON
    QVariantMap toVariantMap() const;
    
    // 从JSON创建
    static SecurityPolicyConfig fromVariantMap(const QVariantMap& map);
};

/**
 * @brief 安全策略工具类
 */
class SecurityPolicyUtils {
public:
    /**
     * @brief 将用户角色转换为字符串
     */
    static QString roleToString(UserRole role);
    
    /**
     * @brief 将字符串转换为用户角色
     */
    static UserRole stringToRole(const QString& roleStr);
    
    /**
     * @brief 将权限转换为字符串
     */
    static QString permissionToString(Permission permission);
    
    /**
     * @brief 将字符串转换为权限
     */
    static Permission stringToPermission(const QString& permissionStr);
    
    /**
     * @brief 将认证方式转换为字符串
     */
    static QString authMethodToString(AuthenticationMethod method);
    
    /**
     * @brief 将字符串转换为认证方式
     */
    static AuthenticationMethod stringToAuthMethod(const QString& methodStr);
    
    /**
     * @brief 将加密算法转换为字符串
     */
    static QString encryptionToString(EncryptionAlgorithm algorithm);
    
    /**
     * @brief 将字符串转换为加密算法
     */
    static EncryptionAlgorithm stringToEncryption(const QString& algorithmStr);
    
    /**
     * @brief 将安全事件类型转换为字符串
     */
    static QString eventTypeToString(SecurityEventType type);
    
    /**
     * @brief 将字符串转换为安全事件类型
     */
    static SecurityEventType stringToEventType(const QString& typeStr);
    
    /**
     * @brief 获取角色的默认权限列表
     */
    static QStringList getDefaultPermissions(UserRole role);
    
    /**
     * @brief 检查密码强度
     */
    static bool validatePassword(const QString& password, const SecurityPolicyConfig& config, QString& errorMessage);
    
    /**
     * @brief 生成安全的随机字符串
     */
    static QString generateSecureRandomString(int length);
    
    /**
     * @brief 生成会话ID
     */
    static QString generateSessionId();
    
    /**
     * @brief 生成事件ID
     */
    static QString generateEventId();
};

} // namespace RCS

// UserRole 的 Q_DECLARE_METATYPE 已在 CoreTypes.h 中声明
Q_DECLARE_METATYPE(RCS::Permission)
Q_DECLARE_METATYPE(RCS::AuthenticationMethod)
Q_DECLARE_METATYPE(RCS::EncryptionAlgorithm)
Q_DECLARE_METATYPE(RCS::SecurityEventType)
Q_DECLARE_METATYPE(RCS::UserInfo)
Q_DECLARE_METATYPE(RCS::SessionInfo)
Q_DECLARE_METATYPE(RCS::SecurityEvent)
Q_DECLARE_METATYPE(RCS::SecurityPolicyConfig)
