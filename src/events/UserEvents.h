#ifndef RCS_USER_EVENTS_H
#define RCS_USER_EVENTS_H

#include "../common/base/BaseEvent.h"
#include "../common/interfaces/IUserService.h"
#include <QString>
#include <QDateTime>

namespace RCS {

/**
 * @brief 用户登录事件
 */
class UserLoggedInEvent : public BaseEvent
{
    Q_OBJECT
    
public:
    explicit UserLoggedInEvent(const UserInfo& userInfo, QObject* parent = nullptr)
        : BaseEvent("UserLoggedIn", QString(), parent)
        , m_userId(userInfo.userId)
        , m_username(userInfo.username)
        , m_displayName(userInfo.displayName)
        , m_role(userInfo.role)
    {
    }
    
    QVariantMap getData() const override
    {
        QVariantMap data;
        data["userId"] = m_userId;
        data["username"] = m_username;
        data["displayName"] = m_displayName;
        data["role"] = static_cast<int>(m_role);
        data["timestamp"] = QDateTime::currentDateTime();
        return data;
    }
    
    QString getUserId() const { return m_userId; }
    QString getUsername() const { return m_username; }
    QString getDisplayName() const { return m_displayName; }
    UserRole getRole() const { return m_role; }
    
private:
    QString m_userId;
    QString m_username;
    QString m_displayName;
    UserRole m_role;
};

/**
 * @brief 用户登出事件
 */
class UserLoggedOutEvent : public BaseEvent
{
    Q_OBJECT
    
public:
    explicit UserLoggedOutEvent(const QString& userId, QObject* parent = nullptr)
        : BaseEvent("UserLoggedOut", QString(), parent)
        , m_userId(userId)
    {
    }
    
    QVariantMap getData() const override
    {
        QVariantMap data;
        data["userId"] = m_userId;
        data["timestamp"] = QDateTime::currentDateTime();
        return data;
    }
    
    const QString& getUserId() const { return m_userId; }
    
private:
    QString m_userId;
};

/**
 * @brief 登录失败事件
 */
class LoginFailedEvent : public BaseEvent
{
    Q_OBJECT
    
public:
    explicit LoginFailedEvent(const QString& username, const QString& reason, QObject* parent = nullptr)
        : BaseEvent("LoginFailed", QString(), parent)
        , m_username(username)
        , m_reason(reason)
    {
    }
    
    QVariantMap getData() const override
    {
        QVariantMap data;
        data["username"] = m_username;
        data["reason"] = m_reason;
        data["timestamp"] = QDateTime::currentDateTime();
        return data;
    }
    
    const QString& getUsername() const { return m_username; }
    const QString& getReason() const { return m_reason; }
    
private:
    QString m_username;
    QString m_reason;
};

/**
 * @brief 用户创建事件
 */
class UserCreatedEvent : public BaseEvent
{
    Q_OBJECT
    
public:
    explicit UserCreatedEvent(const UserInfo& userInfo, QObject* parent = nullptr)
        : BaseEvent("UserCreated", QString(), parent)
        , m_userId(userInfo.userId)
        , m_username(userInfo.username)
        , m_role(userInfo.role)
    {
    }
    
    QVariantMap getData() const override
    {
        QVariantMap data;
        data["userId"] = m_userId;
        data["username"] = m_username;
        data["role"] = static_cast<int>(m_role);
        data["timestamp"] = QDateTime::currentDateTime();
        return data;
    }
    
    QString getUserId() const { return m_userId; }
    QString getUsername() const { return m_username; }
    UserRole getRole() const { return m_role; }
    
private:
    QString m_userId;
    QString m_username;
    UserRole m_role;
};

/**
 * @brief 用户更新事件
 */
class UserUpdatedEvent : public BaseEvent
{
    Q_OBJECT
    
public:
    explicit UserUpdatedEvent(const UserInfo& userInfo, QObject* parent = nullptr)
        : BaseEvent("UserUpdated", QString(), parent)
        , m_userId(userInfo.userId)
        , m_username(userInfo.username)
    {
    }
    
    QVariantMap getData() const override
    {
        QVariantMap data;
        data["userId"] = m_userId;
        data["username"] = m_username;
        data["timestamp"] = QDateTime::currentDateTime();
        return data;
    }
    
    QString getUserId() const { return m_userId; }
    QString getUsername() const { return m_username; }
    
private:
    QString m_userId;
    QString m_username;
};

/**
 * @brief 用户删除事件
 */
class UserDeletedEvent : public BaseEvent
{
    Q_OBJECT
    
public:
    explicit UserDeletedEvent(const QString& userId, const QString& username, QObject* parent = nullptr)
        : BaseEvent("UserDeleted", QString(), parent)
        , m_userId(userId)
        , m_username(username)
    {
    }
    
    QVariantMap getData() const override
    {
        QVariantMap data;
        data["userId"] = m_userId;
        data["username"] = m_username;
        data["timestamp"] = QDateTime::currentDateTime();
        return data;
    }
    
    const QString& getUserId() const { return m_userId; }
    const QString& getUsername() const { return m_username; }
    
private:
    QString m_userId;
    QString m_username;
};

/**
 * @brief 用户激活/停用事件
 */
class UserActivationChangedEvent : public BaseEvent
{
    Q_OBJECT
    
public:
    explicit UserActivationChangedEvent(const QString& userId, bool active, QObject* parent = nullptr)
        : BaseEvent("UserActivationChanged", QString(), parent)
        , m_userId(userId)
        , m_active(active)
    {
    }
    
    QVariantMap getData() const override
    {
        QVariantMap data;
        data["userId"] = m_userId;
        data["active"] = m_active;
        data["timestamp"] = QDateTime::currentDateTime();
        return data;
    }
    
    const QString& getUserId() const { return m_userId; }
    bool isActive() const { return m_active; }
    
private:
    QString m_userId;
    bool m_active;
};

/**
 * @brief 用户权限变更事件
 */
class UserPermissionsChangedEvent : public BaseEvent
{
    Q_OBJECT
    
public:
    explicit UserPermissionsChangedEvent(const QString& userId, Permissions permissions, QObject* parent = nullptr)
        : BaseEvent("UserPermissionsChanged", QString(), parent)
        , m_userId(userId)
        , m_permissions(permissions)
    {
    }
    
    QVariantMap getData() const override
    {
        QVariantMap data;
        data["userId"] = m_userId;
        data["permissions"] = static_cast<int>(m_permissions);
        data["timestamp"] = QDateTime::currentDateTime();
        return data;
    }
    
    const QString& getUserId() const { return m_userId; }
    Permissions getPermissions() const { return m_permissions; }
    
private:
    QString m_userId;
    Permissions m_permissions;
};

/**
 * @brief 会话过期事件
 */
class SessionExpiredEvent : public BaseEvent
{
    Q_OBJECT
    
public:
    explicit SessionExpiredEvent(const QString& sessionId, const QString& username, QObject* parent = nullptr)
        : BaseEvent("SessionExpired", QString(), parent)
        , m_sessionId(sessionId)
        , m_username(username)
    {
    }
    
    QVariantMap getData() const override
    {
        QVariantMap data;
        data["sessionId"] = m_sessionId;
        data["username"] = m_username;
        data["timestamp"] = QDateTime::currentDateTime();
        return data;
    }
    
    const QString& getSessionId() const { return m_sessionId; }
    const QString& getUsername() const { return m_username; }
    
private:
    QString m_sessionId;
    QString m_username;
};

/**
 * @brief 安全审计事件
 */
class SecurityAuditEvent : public BaseEvent
{
    Q_OBJECT
    
public:
    enum class AuditType {
        PasswordChanged,
        PermissionDenied,
        UnauthorizedAccess,
        AccountLocked,
        AccountUnlocked
    };
    
    explicit SecurityAuditEvent(AuditType type, const QString& userId, const QString& details, QObject* parent = nullptr)
        : BaseEvent("SecurityAudit", QString(), parent)
        , m_auditType(type)
        , m_userId(userId)
        , m_details(details)
    {
    }
    
    QVariantMap getData() const override
    {
        QVariantMap data;
        data["auditType"] = static_cast<int>(m_auditType);
        data["userId"] = m_userId;
        data["details"] = m_details;
        data["timestamp"] = QDateTime::currentDateTime();
        return data;
    }
    
    AuditType getAuditType() const { return m_auditType; }
    const QString& getUserId() const { return m_userId; }
    const QString& getDetails() const { return m_details; }
    
private:
    AuditType m_auditType;
    QString m_userId;
    QString m_details;
};

} // namespace RCS

#endif // RCS_USER_EVENTS_H

