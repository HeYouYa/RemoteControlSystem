#ifndef RCS_USER_QUERIES_H
#define RCS_USER_QUERIES_H

#include "../common/base/BaseQuery.h"
#include "../common/types/CoreTypes.h"
#include <QString>
#include <QVariantMap>

namespace RCS {

/**
 * @brief 获取所有用户查询
 */
class GetAllUsersQuery : public BaseQuery
{
    Q_OBJECT
    
public:
    explicit GetAllUsersQuery(QObject* parent = nullptr)
        : BaseQuery("GetAllUsers", parent)
    {
    }
    
    QVariantMap getParameters() const override
    {
        return QVariantMap();
    }
};

/**
 * @brief 根据ID获取用户查询
 */
class GetUserByIdQuery : public BaseQuery
{
    Q_OBJECT
    
public:
    explicit GetUserByIdQuery(const QString& userId, QObject* parent = nullptr)
        : BaseQuery("GetUserById", parent)
        , m_userId(userId)
    {
    }
    
    QVariantMap getParameters() const override
    {
        QVariantMap params;
        params["userId"] = m_userId;
        return params;
    }
    
    const QString& getUserId() const { return m_userId; }
    
private:
    QString m_userId;
};

/**
 * @brief 根据用户名获取用户查询
 */
class GetUserByUsernameQuery : public BaseQuery
{
    Q_OBJECT
    
public:
    explicit GetUserByUsernameQuery(const QString& username, QObject* parent = nullptr)
        : BaseQuery("GetUserByUsername", parent)
        , m_username(username)
    {
    }
    
    QVariantMap getParameters() const override
    {
        QVariantMap params;
        params["username"] = m_username;
        return params;
    }
    
    const QString& getUsername() const { return m_username; }
    
private:
    QString m_username;
};

/**
 * @brief 根据角色获取用户查询
 */
class GetUsersByRoleQuery : public BaseQuery
{
    Q_OBJECT
    
public:
    explicit GetUsersByRoleQuery(UserRole role, QObject* parent = nullptr)
        : BaseQuery("GetUsersByRole", parent)
        , m_role(role)
    {
    }
    
    QVariantMap getParameters() const override
    {
        QVariantMap params;
        params["role"] = static_cast<int>(m_role);
        return params;
    }
    
    UserRole getRole() const { return m_role; }
    
private:
    UserRole m_role;
};

/**
 * @brief 获取用户活动记录查询
 */
class GetUserActivitiesQuery : public BaseQuery
{
    Q_OBJECT
    
public:
    explicit GetUserActivitiesQuery(const QString& userId, int limit = 100, QObject* parent = nullptr)
        : BaseQuery("GetUserActivities", parent)
        , m_userId(userId)
        , m_limit(limit)
    {
    }
    
    QVariantMap getParameters() const override
    {
        QVariantMap params;
        params["userId"] = m_userId;
        params["limit"] = m_limit;
        return params;
    }
    
    const QString& getUserId() const { return m_userId; }
    int getLimit() const { return m_limit; }
    
private:
    QString m_userId;
    int m_limit;
};

/**
 * @brief 获取用户统计信息查询
 */
class GetUserStatisticsQuery : public BaseQuery
{
    Q_OBJECT
    
public:
    explicit GetUserStatisticsQuery(QObject* parent = nullptr)
        : BaseQuery("GetUserStatistics", parent)
    {
    }
    
    QVariantMap getParameters() const override
    {
        return QVariantMap();
    }
};

/**
 * @brief 获取活动统计信息查询
 */
class GetActivityStatisticsQuery : public BaseQuery
{
    Q_OBJECT
    
public:
    explicit GetActivityStatisticsQuery(int days = 7, QObject* parent = nullptr)
        : BaseQuery("GetActivityStatistics", parent)
        , m_days(days)
    {
    }
    
    QVariantMap getParameters() const override
    {
        QVariantMap params;
        params["days"] = m_days;
        return params;
    }
    
    int getDays() const { return m_days; }
    
private:
    int m_days;
};

/**
 * @brief 检查权限查询
 */
class CheckPermissionQuery : public BaseQuery
{
    Q_OBJECT
    
public:
    explicit CheckPermissionQuery(const QString& userId, int permission, QObject* parent = nullptr)
        : BaseQuery("CheckPermission", parent)
        , m_userId(userId)
        , m_permission(permission)
    {
    }
    
    QVariantMap getParameters() const override
    {
        QVariantMap params;
        params["userId"] = m_userId;
        params["permission"] = m_permission;
        return params;
    }
    
    const QString& getUserId() const { return m_userId; }
    int getPermission() const { return m_permission; }
    
private:
    QString m_userId;
    int m_permission;
};

/**
 * @brief 验证Token查询
 */
class ValidateTokenQuery : public BaseQuery
{
    Q_OBJECT
    
public:
    explicit ValidateTokenQuery(const QString& token, QObject* parent = nullptr)
        : BaseQuery("ValidateToken", parent)
        , m_token(token)
    {
    }
    
    QVariantMap getParameters() const override
    {
        QVariantMap params;
        params["token"] = m_token;
        return params;
    }
    
    const QString& getToken() const { return m_token; }
    
private:
    QString m_token;
};

/**
 * @brief 获取当前用户查询
 */
class GetCurrentUserQuery : public BaseQuery
{
    Q_OBJECT
    
public:
    explicit GetCurrentUserQuery(const QString& token, QObject* parent = nullptr)
        : BaseQuery("GetCurrentUser", parent)
        , m_token(token)
    {
    }
    
    QVariantMap getParameters() const override
    {
        QVariantMap params;
        params["token"] = m_token;
        return params;
    }
    
    const QString& getToken() const { return m_token; }
    
private:
    QString m_token;
};

} // namespace RCS

#endif // RCS_USER_QUERIES_H

