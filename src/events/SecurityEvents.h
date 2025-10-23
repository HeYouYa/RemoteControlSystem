#pragma once

#include "common/base/BaseEvent.h"
#include <QString>
#include <QVariantMap>
#include <QDateTime>

namespace RCS {

/**
 * @brief 用户登录事件
 */
class UserLoggedInEvent : public BaseEvent
{
    Q_OBJECT
    
public:
    explicit UserLoggedInEvent(const QString& username, const QString& userId, const QString& role)
        : BaseEvent("USER_LOGGED_IN", "SecurityManager")
        , m_username(username)
        , m_userId(userId)
        , m_role(role)
        , m_loginTime(QDateTime::currentDateTime())
    {
    }
    
    QVariantMap getData() const override {
        QVariantMap data;
        data["username"] = m_username;
        data["userId"] = m_userId;
        data["role"] = m_role;
        data["loginTime"] = m_loginTime;
        return data;
    }
    
    QString username() const { return m_username; }
    QString userId() const { return m_userId; }
    QString role() const { return m_role; }
    QDateTime loginTime() const { return m_loginTime; }
    
private:
    QString m_username;
    QString m_userId;
    QString m_role;
    QDateTime m_loginTime;
};

/**
 * @brief 用户登出事件
 */
class UserLoggedOutEvent : public BaseEvent
{
    Q_OBJECT
    
public:
    explicit UserLoggedOutEvent(const QString& username, const QString& userId)
        : BaseEvent("USER_LOGGED_OUT", "SecurityManager")
        , m_username(username)
        , m_userId(userId)
        , m_logoutTime(QDateTime::currentDateTime())
    {
    }
    
    QVariantMap getData() const override {
        QVariantMap data;
        data["username"] = m_username;
        data["userId"] = m_userId;
        data["logoutTime"] = m_logoutTime;
        return data;
    }
    
    QString username() const { return m_username; }
    QString userId() const { return m_userId; }
    QDateTime logoutTime() const { return m_logoutTime; }
    
private:
    QString m_username;
    QString m_userId;
    QDateTime m_logoutTime;
};

/**
 * @brief 登录失败事件
 */
class LoginFailedEvent : public BaseEvent
{
    Q_OBJECT
    
public:
    explicit LoginFailedEvent(const QString& username, const QString& reason)
        : BaseEvent("LOGIN_FAILED", "SecurityManager")
        , m_username(username)
        , m_reason(reason)
    {
    }
    
    QVariantMap getData() const override {
        QVariantMap data;
        data["username"] = m_username;
        data["reason"] = m_reason;
        return data;
    }
    
    QString username() const { return m_username; }
    QString reason() const { return m_reason; }
    
private:
    QString m_username;
    QString m_reason;
};

/**
 * @brief 权限变更事件
 */
class PermissionChangedEvent : public BaseEvent
{
    Q_OBJECT
    
public:
    explicit PermissionChangedEvent(const QString& userId, const QString& resource, bool granted)
        : BaseEvent("PERMISSION_CHANGED", "SecurityManager")
        , m_userId(userId)
        , m_resource(resource)
        , m_granted(granted)
    {
    }
    
    QVariantMap getData() const override {
        QVariantMap data;
        data["userId"] = m_userId;
        data["resource"] = m_resource;
        data["granted"] = m_granted;
        return data;
    }
    
    QString userId() const { return m_userId; }
    QString resource() const { return m_resource; }
    bool granted() const { return m_granted; }
    
private:
    QString m_userId;
    QString m_resource;
    bool m_granted;
};

/**
 * @brief 会话过期事件
 */
class SessionExpiredEvent : public BaseEvent
{
    Q_OBJECT
    
public:
    explicit SessionExpiredEvent(const QString& sessionId, const QString& username)
        : BaseEvent("SESSION_EXPIRED", "SecurityManager")
        , m_sessionId(sessionId)
        , m_username(username)
    {
    }
    
    QVariantMap getData() const override {
        QVariantMap data;
        data["sessionId"] = m_sessionId;
        data["username"] = m_username;
        return data;
    }
    
    QString sessionId() const { return m_sessionId; }
    QString username() const { return m_username; }
    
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
    
    explicit SecurityAuditEvent(AuditType type, const QString& userId, const QString& details)
        : BaseEvent("SECURITY_AUDIT", "SecurityManager")
        , m_auditType(type)
        , m_userId(userId)
        , m_details(details)
    {
    }
    
    QVariantMap getData() const override {
        QVariantMap data;
        data["auditType"] = static_cast<int>(m_auditType);
        data["userId"] = m_userId;
        data["details"] = m_details;
        return data;
    }
    
    AuditType auditType() const { return m_auditType; }
    QString userId() const { return m_userId; }
    QString details() const { return m_details; }
    
private:
    AuditType m_auditType;
    QString m_userId;
    QString m_details;
};

} // namespace RCS

