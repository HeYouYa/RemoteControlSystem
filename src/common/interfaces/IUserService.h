#pragma once

#include <QObject>
#include <QString>
#include <QVariantMap>
#include <QDateTime>
#include <memory>
#include "IService.h"
#include "../types/CoreTypes.h"

namespace RCS {

/**
 * @brief 用户权限
 */
enum class Permission {
    None = 0,
    Read = 1,
    Write = 2,
    Execute = 4,
    Admin = 8,
    All = Read | Write | Execute | Admin
};
Q_DECLARE_FLAGS(Permissions, Permission)

/**
 * @brief 用户信息
 */
struct UserInfo {
    QString userId;              // 用户ID
    QString username;            // 用户名
    QString displayName;         // 显示名称
    QString email;               // 邮箱
    UserRole role;               // 用户角色
    Permissions permissions;     // 权限
    QVariantMap profile;         // 用户配置文件
    QDateTime createdTime;       // 创建时间
    QDateTime lastLoginTime;     // 最后登录时间
    bool isActive = true;        // 是否激活
    
    UserInfo() = default;
};

/**
 * @brief 登录结果
 */
struct LoginResult {
    bool success = false;        // 登录是否成功
    QString token;               // 访问令牌
    QString refreshToken;        // 刷新令牌
    UserInfo userInfo;           // 用户信息
    QString errorMessage;        // 错误信息
    QDateTime expiryTime;        // 令牌过期时间
    
    LoginResult() = default;
    LoginResult(bool success, const QString& error = QString()) 
        : success(success), errorMessage(error) {}
};

/**
 * @brief 用户操作结果
 */
struct UserOperationResult {
    bool success = false;        // 操作是否成功
    QString message;             // 结果消息
    QVariantMap data;            // 返回数据
    int errorCode = 0;           // 错误代码
    
    UserOperationResult() = default;
    UserOperationResult(bool success, const QString& message = QString()) 
        : success(success), message(message) {}
};

/**
 * @brief 用户活动记录
 */
struct UserActivity {
    QString activityId;          // 活动ID
    QString userId;              // 用户ID
    QString activityType;        // 活动类型
    QString description;         // 活动描述
    QVariantMap details;         // 活动详情
    QDateTime timestamp;         // 时间戳
    QString ipAddress;           // IP地址
    QString userAgent;           // 用户代理
    
    UserActivity() : timestamp(QDateTime::currentDateTime()) {}
};

/**
 * @brief 用户服务接口
 */
class IUserService : public IService {
    Q_OBJECT
    
public:
    explicit IUserService(QObject* parent = nullptr) : IService(parent) {}
    virtual ~IUserService() = default;
    
    /**
     * @brief 用户登录
     * @param username 用户名
     * @param password 密码
     * @return 登录结果
     */
    virtual LoginResult login(const QString& username, const QString& password) = 0;
    
    /**
     * @brief 用户登出
     * @param token 访问令牌
     * @return 操作结果
     */
    virtual UserOperationResult logout(const QString& token) = 0;
    
    /**
     * @brief 刷新令牌
     * @param refreshToken 刷新令牌
     * @return 登录结果
     */
    virtual LoginResult refreshToken(const QString& refreshToken) = 0;
    
    /**
     * @brief 验证令牌
     * @param token 访问令牌
     * @return 是否有效
     */
    virtual bool validateToken(const QString& token) const = 0;
    
    /**
     * @brief 获取当前用户信息
     * @param token 访问令牌
     * @return 用户信息
     */
    virtual UserInfo getCurrentUser(const QString& token) const = 0;
    
    /**
     * @brief 创建用户
     * @param userInfo 用户信息
     * @param password 密码
     * @return 操作结果
     */
    virtual UserOperationResult createUser(const UserInfo& userInfo, const QString& password) = 0;
    
    /**
     * @brief 更新用户信息
     * @param userId 用户ID
     * @param userInfo 新的用户信息
     * @return 操作结果
     */
    virtual UserOperationResult updateUser(const QString& userId, const UserInfo& userInfo) = 0;
    
    /**
     * @brief 删除用户
     * @param userId 用户ID
     * @return 操作结果
     */
    virtual UserOperationResult deleteUser(const QString& userId) = 0;
    
    /**
     * @brief 修改密码
     * @param userId 用户ID
     * @param oldPassword 旧密码
     * @param newPassword 新密码
     * @return 操作结果
     */
    virtual UserOperationResult changePassword(const QString& userId, const QString& oldPassword, const QString& newPassword) = 0;
    
    /**
     * @brief 重置密码
     * @param userId 用户ID
     * @param newPassword 新密码
     * @return 操作结果
     */
    virtual UserOperationResult resetPassword(const QString& userId, const QString& newPassword) = 0;
    
    /**
     * @brief 获取用户信息
     * @param userId 用户ID
     * @return 用户信息
     */
    virtual UserInfo getUserInfo(const QString& userId) const = 0;
    
    /**
     * @brief 获取所有用户列表
     * @return 用户信息列表
     */
    virtual QList<UserInfo> getAllUsers() const = 0;
    
    /**
     * @brief 按角色获取用户列表
     * @param role 用户角色
     * @return 用户信息列表
     */
    virtual QList<UserInfo> getUsersByRole(UserRole role) const = 0;
    
    /**
     * @brief 检查权限
     * @param userId 用户ID
     * @param permission 权限
     * @return 是否有权限
     */
    virtual bool hasPermission(const QString& userId, Permission permission) const = 0;
    
    /**
     * @brief 设置用户权限
     * @param userId 用户ID
     * @param permissions 权限
     * @return 操作结果
     */
    virtual UserOperationResult setPermissions(const QString& userId, Permissions permissions) = 0;
    
    /**
     * @brief 激活/停用用户
     * @param userId 用户ID
     * @param active 是否激活
     * @return 操作结果
     */
    virtual UserOperationResult setUserActive(const QString& userId, bool active) = 0;
    
    /**
     * @brief 记录用户活动
     * @param activity 用户活动
     * @return 操作结果
     */
    virtual UserOperationResult logActivity(const UserActivity& activity) = 0;
    
    /**
     * @brief 获取用户活动记录
     * @param userId 用户ID
     * @param limit 记录数量限制
     * @return 活动记录列表
     */
    virtual QList<UserActivity> getUserActivities(const QString& userId, int limit = 100) const = 0;
    
    /**
     * @brief 清理过期令牌
     * @return 清理的令牌数量
     */
    virtual int cleanupExpiredTokens() = 0;

signals:
    /**
     * @brief 用户登录信号
     * @param userInfo 用户信息
     */
    void userLoggedIn(const UserInfo& userInfo);
    
    /**
     * @brief 用户登出信号
     * @param userId 用户ID
     */
    void userLoggedOut(const QString& userId);
    
    /**
     * @brief 用户信息变化信号
     * @param userInfo 用户信息
     */
    void userInfoChanged(const UserInfo& userInfo);
    
    /**
     * @brief 用户权限变化信号
     * @param userId 用户ID
     * @param permissions 新权限
     */
    void userPermissionsChanged(const QString& userId, Permissions permissions);
    
    /**
     * @brief 用户活动信号
     * @param activity 用户活动
     */
    void userActivity(const UserActivity& activity);
};

} // namespace RCS

Q_DECLARE_OPERATORS_FOR_FLAGS(RCS::Permissions)
Q_DECLARE_METATYPE(RCS::Permission)
Q_DECLARE_METATYPE(RCS::Permissions)
Q_DECLARE_METATYPE(RCS::UserInfo)
Q_DECLARE_METATYPE(RCS::LoginResult)
Q_DECLARE_METATYPE(RCS::UserOperationResult)
Q_DECLARE_METATYPE(RCS::UserActivity)

