#pragma once

#include "common/base/BaseCommand.h"
#include <QString>
#include <QVariantMap>

namespace RCS {

/**
 * @brief 登录命令
 */
class LoginCommand : public BaseCommand
{
    Q_OBJECT
    
public:
    explicit LoginCommand(const QString& username, const QString& password)
        : BaseCommand("LOGIN")
        , m_username(username)
        , m_password(password)
    {
    }
    
    QVariantMap getPayload() const override {
        QVariantMap payload;
        payload["username"] = m_username;
        payload["password"] = m_password;
        return payload;
    }
    
    QString username() const { return m_username; }
    QString password() const { return m_password; }
    
private:
    QString m_username;
    QString m_password;
};

/**
 * @brief 登出命令
 */
class LogoutCommand : public BaseCommand
{
    Q_OBJECT
    
public:
    explicit LogoutCommand(const QString& userId = QString())
        : BaseCommand("LOGOUT")
        , m_userId(userId)
    {
    }
    
    QVariantMap getPayload() const override {
        QVariantMap payload;
        payload["userId"] = m_userId;
        return payload;
    }
    
    QString userId() const { return m_userId; }
    
private:
    QString m_userId;
};

/**
 * @brief 修改密码命令
 */
class ChangePasswordCommand : public BaseCommand
{
    Q_OBJECT
    
public:
    explicit ChangePasswordCommand(const QString& userId, const QString& oldPassword, const QString& newPassword)
        : BaseCommand("CHANGE_PASSWORD")
        , m_userId(userId)
        , m_oldPassword(oldPassword)
        , m_newPassword(newPassword)
    {
    }
    
    QVariantMap getPayload() const override {
        QVariantMap payload;
        payload["userId"] = m_userId;
        payload["oldPassword"] = m_oldPassword;
        payload["newPassword"] = m_newPassword;
        return payload;
    }
    
    QString userId() const { return m_userId; }
    QString oldPassword() const { return m_oldPassword; }
    QString newPassword() const { return m_newPassword; }
    
private:
    QString m_userId;
    QString m_oldPassword;
    QString m_newPassword;
};

/**
 * @brief 授权命令
 */
class GrantPermissionCommand : public BaseCommand
{
    Q_OBJECT
    
public:
    explicit GrantPermissionCommand(const QString& userId, const QString& permission)
        : BaseCommand("GRANT_PERMISSION")
        , m_userId(userId)
        , m_permission(permission)
    {
    }
    
    QVariantMap getPayload() const override {
        QVariantMap payload;
        payload["userId"] = m_userId;
        payload["permission"] = m_permission;
        return payload;
    }
    
    QString userId() const { return m_userId; }
    QString permission() const { return m_permission; }
    
private:
    QString m_userId;
    QString m_permission;
};

/**
 * @brief 撤销权限命令
 */
class RevokePermissionCommand : public BaseCommand
{
    Q_OBJECT
    
public:
    explicit RevokePermissionCommand(const QString& userId, const QString& permission)
        : BaseCommand("REVOKE_PERMISSION")
        , m_userId(userId)
        , m_permission(permission)
    {
    }
    
    QVariantMap getPayload() const override {
        QVariantMap payload;
        payload["userId"] = m_userId;
        payload["permission"] = m_permission;
        return payload;
    }
    
    QString userId() const { return m_userId; }
    QString permission() const { return m_permission; }
    
private:
    QString m_userId;
    QString m_permission;
};

} // namespace RCS

