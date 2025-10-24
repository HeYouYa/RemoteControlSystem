#ifndef RCS_USER_COMMANDS_H
#define RCS_USER_COMMANDS_H

#include "../common/base/BaseCommand.h"
#include "../common/interfaces/IUserService.h"
#include <QString>
#include <QVariantMap>

namespace RCS {

/**
 * @brief 创建用户命令
 */
class CreateUserCommand : public BaseCommand
{
    Q_OBJECT
    
public:
    explicit CreateUserCommand(const UserInfo& userInfo, const QString& password, QObject* parent = nullptr)
        : BaseCommand("CreateUser", parent)
        , m_userInfo(userInfo)
        , m_password(password)
    {
    }
    
    QVariantMap getData() const override
    {
        QVariantMap data;
        data["username"] = m_userInfo.username;
        data["displayName"] = m_userInfo.displayName;
        data["email"] = m_userInfo.email;
        data["role"] = static_cast<int>(m_userInfo.role);
        data["permissions"] = static_cast<int>(m_userInfo.permissions);
        return data;
    }
    
    const UserInfo& getUserInfo() const { return m_userInfo; }
    const QString& getPassword() const { return m_password; }
    
private:
    UserInfo m_userInfo;
    QString m_password;
};

/**
 * @brief 更新用户命令
 */
class UpdateUserCommand : public BaseCommand
{
    Q_OBJECT
    
public:
    explicit UpdateUserCommand(const QString& userId, const UserInfo& userInfo, QObject* parent = nullptr)
        : BaseCommand("UpdateUser", parent)
        , m_userId(userId)
        , m_userInfo(userInfo)
    {
    }
    
    QVariantMap getData() const override
    {
        QVariantMap data;
        data["userId"] = m_userId;
        data["username"] = m_userInfo.username;
        data["displayName"] = m_userInfo.displayName;
        data["role"] = static_cast<int>(m_userInfo.role);
        return data;
    }
    
    const QString& getUserId() const { return m_userId; }
    const UserInfo& getUserInfo() const { return m_userInfo; }
    
private:
    QString m_userId;
    UserInfo m_userInfo;
};

/**
 * @brief 删除用户命令
 */
class DeleteUserCommand : public BaseCommand
{
    Q_OBJECT
    
public:
    explicit DeleteUserCommand(const QString& userId, QObject* parent = nullptr)
        : BaseCommand("DeleteUser", parent)
        , m_userId(userId)
    {
    }
    
    QVariantMap getData() const override
    {
        QVariantMap data;
        data["userId"] = m_userId;
        return data;
    }
    
    const QString& getUserId() const { return m_userId; }
    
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
    explicit ChangePasswordCommand(const QString& userId, const QString& oldPassword, const QString& newPassword, QObject* parent = nullptr)
        : BaseCommand("ChangePassword", parent)
        , m_userId(userId)
        , m_oldPassword(oldPassword)
        , m_newPassword(newPassword)
    {
    }
    
    QVariantMap getData() const override
    {
        QVariantMap data;
        data["userId"] = m_userId;
        return data;
    }
    
    const QString& getUserId() const { return m_userId; }
    const QString& getOldPassword() const { return m_oldPassword; }
    const QString& getNewPassword() const { return m_newPassword; }
    
private:
    QString m_userId;
    QString m_oldPassword;
    QString m_newPassword;
};

/**
 * @brief 重置密码命令
 */
class ResetPasswordCommand : public BaseCommand
{
    Q_OBJECT
    
public:
    explicit ResetPasswordCommand(const QString& userId, const QString& newPassword, QObject* parent = nullptr)
        : BaseCommand("ResetPassword", parent)
        , m_userId(userId)
        , m_newPassword(newPassword)
    {
    }
    
    QVariantMap getData() const override
    {
        QVariantMap data;
        data["userId"] = m_userId;
        return data;
    }
    
    const QString& getUserId() const { return m_userId; }
    const QString& getNewPassword() const { return m_newPassword; }
    
private:
    QString m_userId;
    QString m_newPassword;
};

/**
 * @brief 设置用户激活状态命令
 */
class SetUserActiveCommand : public BaseCommand
{
    Q_OBJECT
    
public:
    explicit SetUserActiveCommand(const QString& userId, bool active, QObject* parent = nullptr)
        : BaseCommand("SetUserActive", parent)
        , m_userId(userId)
        , m_active(active)
    {
    }
    
    QVariantMap getData() const override
    {
        QVariantMap data;
        data["userId"] = m_userId;
        data["active"] = m_active;
        return data;
    }
    
    const QString& getUserId() const { return m_userId; }
    bool isActive() const { return m_active; }
    
private:
    QString m_userId;
    bool m_active;
};

/**
 * @brief 设置用户权限命令
 */
class SetUserPermissionsCommand : public BaseCommand
{
    Q_OBJECT
    
public:
    explicit SetUserPermissionsCommand(const QString& userId, Permissions permissions, QObject* parent = nullptr)
        : BaseCommand("SetUserPermissions", parent)
        , m_userId(userId)
        , m_permissions(permissions)
    {
    }
    
    QVariantMap getData() const override
    {
        QVariantMap data;
        data["userId"] = m_userId;
        data["permissions"] = static_cast<int>(m_permissions);
        return data;
    }
    
    const QString& getUserId() const { return m_userId; }
    Permissions getPermissions() const { return m_permissions; }
    
private:
    QString m_userId;
    Permissions m_permissions;
};

/**
 * @brief 登录命令
 */
class LoginCommand : public BaseCommand
{
    Q_OBJECT
    
public:
    explicit LoginCommand(const QString& username, const QString& password, QObject* parent = nullptr)
        : BaseCommand("Login", parent)
        , m_username(username)
        , m_password(password)
    {
    }
    
    QVariantMap getData() const override
    {
        QVariantMap data;
        data["username"] = m_username;
        return data;
    }
    
    const QString& getUsername() const { return m_username; }
    const QString& getPassword() const { return m_password; }
    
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
    explicit LogoutCommand(const QString& token, QObject* parent = nullptr)
        : BaseCommand("Logout", parent)
        , m_token(token)
    {
    }
    
    QVariantMap getData() const override
    {
        QVariantMap data;
        return data;
    }
    
    const QString& getToken() const { return m_token; }
    
private:
    QString m_token;
};

} // namespace RCS

#endif // RCS_USER_COMMANDS_H

