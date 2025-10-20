#include "SecurityPolicy.h"
#include <QCryptographicHash>
#include <QRandomGenerator>
#include <QUuid>
#include <QRegularExpression>

Q_LOGGING_CATEGORY(securityPolicy, "RCS.Security.Policy")

namespace RCS {

// UserInfo 实现
bool UserInfo::hasPermission(Permission permission) const
{
    QString permissionStr = SecurityPolicyUtils::permissionToString(permission);
    return permissions.contains(permissionStr);
}

bool UserInfo::hasPermission(const QString& permissionStr) const
{
    return permissions.contains(permissionStr);
}

QString UserInfo::toString() const
{
    return QString("User[%1] %2 (%3) - Role: %4, Active: %5, Locked: %6")
           .arg(userId)
           .arg(username)
           .arg(displayName)
           .arg(SecurityPolicyUtils::roleToString(role))
           .arg(isActive ? "Yes" : "No")
           .arg(isLocked ? "Yes" : "No");
}

QVariantMap UserInfo::toVariantMap() const
{
    QVariantMap map;
    map["userId"] = userId;
    map["username"] = username;
    map["displayName"] = displayName;
    map["email"] = email;
    map["role"] = static_cast<int>(role);
    map["permissions"] = permissions;
    map["createdTime"] = createdTime.toString(Qt::ISODate);
    map["lastLoginTime"] = lastLoginTime.toString(Qt::ISODate);
    map["isActive"] = isActive;
    map["isLocked"] = isLocked;
    map["failedLoginAttempts"] = failedLoginAttempts;
    map["metadata"] = metadata;
    return map;
}

UserInfo UserInfo::fromVariantMap(const QVariantMap& map)
{
    UserInfo info;
    info.userId = map.value("userId").toString();
    info.username = map.value("username").toString();
    info.displayName = map.value("displayName").toString();
    info.email = map.value("email").toString();
    info.role = static_cast<UserRole>(map.value("role", 0).toInt());
    info.permissions = map.value("permissions").toStringList();
    info.createdTime = QDateTime::fromString(map.value("createdTime").toString(), Qt::ISODate);
    info.lastLoginTime = QDateTime::fromString(map.value("lastLoginTime").toString(), Qt::ISODate);
    info.isActive = map.value("isActive", true).toBool();
    info.isLocked = map.value("isLocked", false).toBool();
    info.failedLoginAttempts = map.value("failedLoginAttempts", 0).toInt();
    info.metadata = map.value("metadata").toMap();
    return info;
}

// SessionInfo 实现
bool SessionInfo::isExpired() const
{
    return QDateTime::currentDateTime() > expiryTime;
}

void SessionInfo::updateLastAccess()
{
    lastAccessTime = QDateTime::currentDateTime();
}

bool SessionInfo::operator==(const SessionInfo& other) const
{
    return sessionId == other.sessionId;
}

bool SessionInfo::operator!=(const SessionInfo& other) const
{
    return !(*this == other);
}

QString SessionInfo::toString() const
{
    return QString("Session[%1] User: %2, Valid: %3, Expires: %4")
           .arg(sessionId)
           .arg(userId)
           .arg(isValid ? "Yes" : "No")
           .arg(expiryTime.toString("yyyy-MM-dd hh:mm:ss"));
}

QVariantMap SessionInfo::toVariantMap() const
{
    QVariantMap map;
    map["sessionId"] = sessionId;
    map["userId"] = userId;
    map["startTime"] = startTime.toString(Qt::ISODate);
    map["lastAccessTime"] = lastAccessTime.toString(Qt::ISODate);
    map["expiryTime"] = expiryTime.toString(Qt::ISODate);
    map["clientIP"] = clientIP;
    map["userAgent"] = userAgent;
    map["isValid"] = isValid;
    map["sessionData"] = sessionData;
    return map;
}

SessionInfo SessionInfo::fromVariantMap(const QVariantMap& map)
{
    SessionInfo info;
    info.sessionId = map.value("sessionId").toString();
    info.userId = map.value("userId").toString();
    info.startTime = QDateTime::fromString(map.value("startTime").toString(), Qt::ISODate);
    info.lastAccessTime = QDateTime::fromString(map.value("lastAccessTime").toString(), Qt::ISODate);
    info.expiryTime = QDateTime::fromString(map.value("expiryTime").toString(), Qt::ISODate);
    info.clientIP = map.value("clientIP").toString();
    info.userAgent = map.value("userAgent").toString();
    info.isValid = map.value("isValid", true).toBool();
    info.sessionData = map.value("sessionData").toMap();
    return info;
}

// SecurityEvent 实现
QString SecurityEvent::toString() const
{
    return QString("SecurityEvent[%1] %2 - User: %3, Time: %4, Description: %5")
           .arg(eventId)
           .arg(SecurityPolicyUtils::eventTypeToString(type))
           .arg(userId)
           .arg(timestamp.toString("yyyy-MM-dd hh:mm:ss"))
           .arg(description);
}

QVariantMap SecurityEvent::toVariantMap() const
{
    QVariantMap map;
    map["eventId"] = eventId;
    map["type"] = static_cast<int>(type);
    map["userId"] = userId;
    map["sessionId"] = sessionId;
    map["timestamp"] = timestamp.toString(Qt::ISODate);
    map["description"] = description;
    map["sourceIP"] = sourceIP;
    map["resource"] = resource;
    map["details"] = details;
    return map;
}

SecurityEvent SecurityEvent::fromVariantMap(const QVariantMap& map)
{
    SecurityEvent event;
    event.eventId = map.value("eventId").toString();
    event.type = static_cast<SecurityEventType>(map.value("type", 0).toInt());
    event.userId = map.value("userId").toString();
    event.sessionId = map.value("sessionId").toString();
    event.timestamp = QDateTime::fromString(map.value("timestamp").toString(), Qt::ISODate);
    event.description = map.value("description").toString();
    event.sourceIP = map.value("sourceIP").toString();
    event.resource = map.value("resource").toString();
    event.details = map.value("details").toMap();
    return event;
}

// SecurityPolicyConfig 实现
bool SecurityPolicyConfig::validate(QString& errorMessage) const
{
    if (minPasswordLength < 4) {
        errorMessage = "最小密码长度不能小于4";
        return false;
    }
    
    if (passwordExpiryDays < 1) {
        errorMessage = "密码过期天数不能小于1";
        return false;
    }
    
    if (sessionTimeoutMinutes < 1) {
        errorMessage = "会话超时时间不能小于1分钟";
        return false;
    }
    
    if (maxLoginAttempts < 1) {
        errorMessage = "最大登录尝试次数不能小于1";
        return false;
    }
    
    if (lockoutDurationMinutes < 1) {
        errorMessage = "锁定持续时间不能小于1分钟";
        return false;
    }
    
    if (auditLogRetentionDays < 1) {
        errorMessage = "审计日志保留天数不能小于1";
        return false;
    }
    
    return true;
}

QVariantMap SecurityPolicyConfig::toVariantMap() const
{
    QVariantMap map;
    
    // 密码策略
    map["minPasswordLength"] = minPasswordLength;
    map["requireUppercase"] = requireUppercase;
    map["requireLowercase"] = requireLowercase;
    map["requireDigits"] = requireDigits;
    map["requireSpecialChars"] = requireSpecialChars;
    map["passwordExpiryDays"] = passwordExpiryDays;
    map["passwordHistoryCount"] = passwordHistoryCount;
    
    // 会话策略
    map["sessionTimeoutMinutes"] = sessionTimeoutMinutes;
    map["maxConcurrentSessions"] = maxConcurrentSessions;
    map["enableSessionBinding"] = enableSessionBinding;
    
    // 登录策略
    map["maxLoginAttempts"] = maxLoginAttempts;
    map["lockoutDurationMinutes"] = lockoutDurationMinutes;
    map["enableBruteForceProtection"] = enableBruteForceProtection;
    
    // 加密策略
    map["dataEncryption"] = static_cast<int>(dataEncryption);
    map["communicationEncryption"] = static_cast<int>(communicationEncryption);
    map["enableDataEncryption"] = enableDataEncryption;
    map["enableCommunicationEncryption"] = enableCommunicationEncryption;
    
    // 审计策略
    map["enableAuditLogging"] = enableAuditLogging;
    map["enableSecurityEvents"] = enableSecurityEvents;
    map["auditLogRetentionDays"] = auditLogRetentionDays;
    
    // 访问控制策略
    map["enableRoleBasedAccess"] = enableRoleBasedAccess;
    map["enablePermissionCheck"] = enablePermissionCheck;
    map["enableResourceProtection"] = enableResourceProtection;
    
    return map;
}

SecurityPolicyConfig SecurityPolicyConfig::fromVariantMap(const QVariantMap& map)
{
    SecurityPolicyConfig config;
    
    // 密码策略
    config.minPasswordLength = map.value("minPasswordLength", 8).toInt();
    config.requireUppercase = map.value("requireUppercase", true).toBool();
    config.requireLowercase = map.value("requireLowercase", true).toBool();
    config.requireDigits = map.value("requireDigits", true).toBool();
    config.requireSpecialChars = map.value("requireSpecialChars", true).toBool();
    config.passwordExpiryDays = map.value("passwordExpiryDays", 90).toInt();
    config.passwordHistoryCount = map.value("passwordHistoryCount", 5).toInt();
    
    // 会话策略
    config.sessionTimeoutMinutes = map.value("sessionTimeoutMinutes", 30).toInt();
    config.maxConcurrentSessions = map.value("maxConcurrentSessions", 3).toInt();
    config.enableSessionBinding = map.value("enableSessionBinding", true).toBool();
    
    // 登录策略
    config.maxLoginAttempts = map.value("maxLoginAttempts", 3).toInt();
    config.lockoutDurationMinutes = map.value("lockoutDurationMinutes", 15).toInt();
    config.enableBruteForceProtection = map.value("enableBruteForceProtection", true).toBool();
    
    // 加密策略
    config.dataEncryption = static_cast<EncryptionAlgorithm>(map.value("dataEncryption", static_cast<int>(EncryptionAlgorithm::AES256)).toInt());
    config.communicationEncryption = static_cast<EncryptionAlgorithm>(map.value("communicationEncryption", static_cast<int>(EncryptionAlgorithm::AES256)).toInt());
    config.enableDataEncryption = map.value("enableDataEncryption", true).toBool();
    config.enableCommunicationEncryption = map.value("enableCommunicationEncryption", true).toBool();
    
    // 审计策略
    config.enableAuditLogging = map.value("enableAuditLogging", true).toBool();
    config.enableSecurityEvents = map.value("enableSecurityEvents", true).toBool();
    config.auditLogRetentionDays = map.value("auditLogRetentionDays", 365).toInt();
    
    // 访问控制策略
    config.enableRoleBasedAccess = map.value("enableRoleBasedAccess", true).toBool();
    config.enablePermissionCheck = map.value("enablePermissionCheck", true).toBool();
    config.enableResourceProtection = map.value("enableResourceProtection", true).toBool();
    
    return config;
}

// SecurityPolicyUtils 实现
QString SecurityPolicyUtils::roleToString(UserRole role)
{
    switch (role) {
    case UserRole::Guest:
        return "Guest";
    case UserRole::Operator:
        return "Operator";
    case UserRole::Supervisor:
        return "Supervisor";
    case UserRole::Administrator:
        return "Administrator";
    case UserRole::SuperAdmin:
        return "SuperAdmin";
    }
    return "Unknown";
}

UserRole SecurityPolicyUtils::stringToRole(const QString& roleStr)
{
    QString upper = roleStr.toUpper();
    if (upper == "GUEST") {
        return UserRole::Guest;
    } else if (upper == "OPERATOR") {
        return UserRole::Operator;
    } else if (upper == "SUPERVISOR") {
        return UserRole::Supervisor;
    } else if (upper == "ADMINISTRATOR" || upper == "ADMIN") {
        return UserRole::Administrator;
    } else if (upper == "SUPERADMIN" || upper == "SUPER") {
        return UserRole::SuperAdmin;
    }
    return UserRole::Guest;
}

QString SecurityPolicyUtils::permissionToString(Permission permission)
{
    switch (permission) {
    case Permission::SystemView:
        return "SystemView";
    case Permission::SystemControl:
        return "SystemControl";
    case Permission::SystemConfig:
        return "SystemConfig";
    case Permission::SystemMaintenance:
        return "SystemMaintenance";
    case Permission::DeviceView:
        return "DeviceView";
    case Permission::DeviceControl:
        return "DeviceControl";
    case Permission::DeviceConfig:
        return "DeviceConfig";
    case Permission::DeviceMaintenance:
        return "DeviceMaintenance";
    case Permission::UserView:
        return "UserView";
    case Permission::UserManage:
        return "UserManage";
    case Permission::UserConfig:
        return "UserConfig";
    case Permission::DataView:
        return "DataView";
    case Permission::DataExport:
        return "DataExport";
    case Permission::DataImport:
        return "DataImport";
    case Permission::DataDelete:
        return "DataDelete";
    case Permission::LogView:
        return "LogView";
    case Permission::LogExport:
        return "LogExport";
    case Permission::LogDelete:
        return "LogDelete";
    case Permission::SecurityView:
        return "SecurityView";
    case Permission::SecurityConfig:
        return "SecurityConfig";
    case Permission::SecurityAudit:
        return "SecurityAudit";
    }
    return "Unknown";
}

Permission SecurityPolicyUtils::stringToPermission(const QString& permissionStr)
{
    QString str = permissionStr;
    if (str == "SystemView") return Permission::SystemView;
    if (str == "SystemControl") return Permission::SystemControl;
    if (str == "SystemConfig") return Permission::SystemConfig;
    if (str == "SystemMaintenance") return Permission::SystemMaintenance;
    if (str == "DeviceView") return Permission::DeviceView;
    if (str == "DeviceControl") return Permission::DeviceControl;
    if (str == "DeviceConfig") return Permission::DeviceConfig;
    if (str == "DeviceMaintenance") return Permission::DeviceMaintenance;
    if (str == "UserView") return Permission::UserView;
    if (str == "UserManage") return Permission::UserManage;
    if (str == "UserConfig") return Permission::UserConfig;
    if (str == "DataView") return Permission::DataView;
    if (str == "DataExport") return Permission::DataExport;
    if (str == "DataImport") return Permission::DataImport;
    if (str == "DataDelete") return Permission::DataDelete;
    if (str == "LogView") return Permission::LogView;
    if (str == "LogExport") return Permission::LogExport;
    if (str == "LogDelete") return Permission::LogDelete;
    if (str == "SecurityView") return Permission::SecurityView;
    if (str == "SecurityConfig") return Permission::SecurityConfig;
    if (str == "SecurityAudit") return Permission::SecurityAudit;
    return Permission::SystemView;
}

QString SecurityPolicyUtils::authMethodToString(AuthenticationMethod method)
{
    switch (method) {
    case AuthenticationMethod::Password:
        return "Password";
    case AuthenticationMethod::Certificate:
        return "Certificate";
    case AuthenticationMethod::Biometric:
        return "Biometric";
    case AuthenticationMethod::TwoFactor:
        return "TwoFactor";
    case AuthenticationMethod::Token:
        return "Token";
    }
    return "Unknown";
}

AuthenticationMethod SecurityPolicyUtils::stringToAuthMethod(const QString& methodStr)
{
    QString upper = methodStr.toUpper();
    if (upper == "PASSWORD") {
        return AuthenticationMethod::Password;
    } else if (upper == "CERTIFICATE" || upper == "CERT") {
        return AuthenticationMethod::Certificate;
    } else if (upper == "BIOMETRIC" || upper == "BIO") {
        return AuthenticationMethod::Biometric;
    } else if (upper == "TWOFACTOR" || upper == "2FA") {
        return AuthenticationMethod::TwoFactor;
    } else if (upper == "TOKEN") {
        return AuthenticationMethod::Token;
    }
    return AuthenticationMethod::Password;
}

QString SecurityPolicyUtils::encryptionToString(EncryptionAlgorithm algorithm)
{
    switch (algorithm) {
    case EncryptionAlgorithm::None:
        return "None";
    case EncryptionAlgorithm::AES128:
        return "AES128";
    case EncryptionAlgorithm::AES256:
        return "AES256";
    case EncryptionAlgorithm::RSA1024:
        return "RSA1024";
    case EncryptionAlgorithm::RSA2048:
        return "RSA2048";
    case EncryptionAlgorithm::ChaCha20:
        return "ChaCha20";
    }
    return "Unknown";
}

EncryptionAlgorithm SecurityPolicyUtils::stringToEncryption(const QString& algorithmStr)
{
    QString upper = algorithmStr.toUpper();
    if (upper == "NONE") {
        return EncryptionAlgorithm::None;
    } else if (upper == "AES128") {
        return EncryptionAlgorithm::AES128;
    } else if (upper == "AES256") {
        return EncryptionAlgorithm::AES256;
    } else if (upper == "RSA1024") {
        return EncryptionAlgorithm::RSA1024;
    } else if (upper == "RSA2048") {
        return EncryptionAlgorithm::RSA2048;
    } else if (upper == "CHACHA20") {
        return EncryptionAlgorithm::ChaCha20;
    }
    return EncryptionAlgorithm::AES256;
}

QString SecurityPolicyUtils::eventTypeToString(SecurityEventType type)
{
    switch (type) {
    case SecurityEventType::LoginSuccess:
        return "LoginSuccess";
    case SecurityEventType::LoginFailure:
        return "LoginFailure";
    case SecurityEventType::Logout:
        return "Logout";
    case SecurityEventType::PermissionDenied:
        return "PermissionDenied";
    case SecurityEventType::UnauthorizedAccess:
        return "UnauthorizedAccess";
    case SecurityEventType::DataBreach:
        return "DataBreach";
    case SecurityEventType::IntrusionDetected:
        return "IntrusionDetected";
    case SecurityEventType::ConfigChanged:
        return "ConfigChanged";
    case SecurityEventType::CertificateExpired:
        return "CertificateExpired";
    case SecurityEventType::SessionTimeout:
        return "SessionTimeout";
    }
    return "Unknown";
}

SecurityEventType SecurityPolicyUtils::stringToEventType(const QString& typeStr)
{
    QString str = typeStr;
    if (str == "LoginSuccess") return SecurityEventType::LoginSuccess;
    if (str == "LoginFailure") return SecurityEventType::LoginFailure;
    if (str == "Logout") return SecurityEventType::Logout;
    if (str == "PermissionDenied") return SecurityEventType::PermissionDenied;
    if (str == "UnauthorizedAccess") return SecurityEventType::UnauthorizedAccess;
    if (str == "DataBreach") return SecurityEventType::DataBreach;
    if (str == "IntrusionDetected") return SecurityEventType::IntrusionDetected;
    if (str == "ConfigChanged") return SecurityEventType::ConfigChanged;
    if (str == "CertificateExpired") return SecurityEventType::CertificateExpired;
    if (str == "SessionTimeout") return SecurityEventType::SessionTimeout;
    return SecurityEventType::LoginSuccess;
}

QStringList SecurityPolicyUtils::getDefaultPermissions(UserRole role)
{
    QStringList permissions;
    
    switch (role) {
    case UserRole::Guest:
        permissions << permissionToString(Permission::SystemView);
        break;
        
    case UserRole::Operator:
        permissions << permissionToString(Permission::SystemView)
                   << permissionToString(Permission::DeviceView)
                   << permissionToString(Permission::DeviceControl)
                   << permissionToString(Permission::DataView);
        break;
        
    case UserRole::Supervisor:
        permissions << permissionToString(Permission::SystemView)
                   << permissionToString(Permission::SystemControl)
                   << permissionToString(Permission::DeviceView)
                   << permissionToString(Permission::DeviceControl)
                   << permissionToString(Permission::DeviceConfig)
                   << permissionToString(Permission::DataView)
                   << permissionToString(Permission::DataExport)
                   << permissionToString(Permission::LogView);
        break;
        
    case UserRole::Administrator:
        permissions << permissionToString(Permission::SystemView)
                   << permissionToString(Permission::SystemControl)
                   << permissionToString(Permission::SystemConfig)
                   << permissionToString(Permission::DeviceView)
                   << permissionToString(Permission::DeviceControl)
                   << permissionToString(Permission::DeviceConfig)
                   << permissionToString(Permission::DeviceMaintenance)
                   << permissionToString(Permission::UserView)
                   << permissionToString(Permission::UserManage)
                   << permissionToString(Permission::DataView)
                   << permissionToString(Permission::DataExport)
                   << permissionToString(Permission::DataImport)
                   << permissionToString(Permission::LogView)
                   << permissionToString(Permission::LogExport)
                   << permissionToString(Permission::SecurityView);
        break;
        
    case UserRole::SuperAdmin:
        // 超级管理员拥有所有权限
        for (int i = static_cast<int>(Permission::SystemView); i <= static_cast<int>(Permission::SecurityAudit); ++i) {
            permissions << permissionToString(static_cast<Permission>(i));
        }
        break;
    }
    
    return permissions;
}

bool SecurityPolicyUtils::validatePassword(const QString& password, const SecurityPolicyConfig& config, QString& errorMessage)
{
    if (password.length() < config.minPasswordLength) {
        errorMessage = QString("密码长度不能少于%1个字符").arg(config.minPasswordLength);
        return false;
    }
    
    if (config.requireUppercase && !password.contains(QRegularExpression("[A-Z]"))) {
        errorMessage = "密码必须包含大写字母";
        return false;
    }
    
    if (config.requireLowercase && !password.contains(QRegularExpression("[a-z]"))) {
        errorMessage = "密码必须包含小写字母";
        return false;
    }
    
    if (config.requireDigits && !password.contains(QRegularExpression("[0-9]"))) {
        errorMessage = "密码必须包含数字";
        return false;
    }
    
    if (config.requireSpecialChars && !password.contains(QRegularExpression("[!@#$%^&*()_+\\-=\\[\\]{};':\"\\\\|,.<>\\/?]"))) {
        errorMessage = "密码必须包含特殊字符";
        return false;
    }
    
    return true;
}

QString SecurityPolicyUtils::generateSecureRandomString(int length)
{
    const QString chars = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789";
    QString result;
    
    for (int i = 0; i < length; ++i) {
        int index = QRandomGenerator::global()->bounded(chars.length());
        result.append(chars.at(index));
    }
    
    return result;
}

QString SecurityPolicyUtils::generateSessionId()
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

QString SecurityPolicyUtils::generateEventId()
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

} // namespace RCS
