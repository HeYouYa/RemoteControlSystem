#pragma once

#include <QString>
#include <QStringList>
#include <QDateTime>
#include <QVariantMap>
#include "CoreTypes.h"

namespace RCS {

/**
 * @brief 权限类型（已简化，直接使用 UserRole 作为权限等级）
 * 权限等级：Operator(0) < Engineer(1) < Developer(2)
 * 高等级用户自动拥有低等级用户的所有权限
 */
enum Permission {
    None = -1,           // 无权限
    OperatorLevel = 0,   // 操作员级别权限
    EngineerLevel = 1,   // 工程师级别权限
    DeveloperLevel = 2   // 开发者级别权限
};
Q_DECLARE_FLAGS(Permissions, Permission)
Q_DECLARE_OPERATORS_FOR_FLAGS(Permissions)

/**
 * @brief 用户信息
 */
struct UserInfo {
    QString userId;                     // 用户ID
    QString username;                   // 用户名
    QString displayName;                // 显示名称
    QString email;                      // 邮箱
    UserRole role = UserRole::Operator; // 用户角色
    Permissions permissions;            // 权限
    QDateTime createdTime;              // 创建时间
    QDateTime lastLoginTime;            // 最后登录时间
    bool isActive = true;               // 是否激活
    bool isLocked = false;              // 是否锁定
    int failedLoginAttempts = 0;        // 失败登录次数
    QVariantMap metadata;               // 元数据
    
    UserInfo() : createdTime(QDateTime::currentDateTime()) {}
    
    // 检查是否有指定权限
    bool hasPermission(Permission permission) const {
        return permissions & permission;
    }
    
    // 转换为字符串
    QString toString() const {
        return QString("UserInfo(id=%1, username=%2, role=%3, active=%4)")
            .arg(userId, username)
            .arg(static_cast<int>(role))
            .arg(isActive);
    }
    
    // 转换为JSON
    QVariantMap toVariantMap() const {
        QVariantMap map;
        map["userId"] = userId;
        map["username"] = username;
        map["displayName"] = displayName;
        map["email"] = email;
        map["role"] = static_cast<int>(role);
        map["permissions"] = static_cast<int>(permissions);
        map["createdTime"] = createdTime;
        map["lastLoginTime"] = lastLoginTime;
        map["isActive"] = isActive;
        map["isLocked"] = isLocked;
        map["failedLoginAttempts"] = failedLoginAttempts;
        map["metadata"] = metadata;
        return map;
    }
    
    // 从JSON创建
    static UserInfo fromVariantMap(const QVariantMap& map) {
        UserInfo info;
        info.userId = map.value("userId").toString();
        info.username = map.value("username").toString();
        info.displayName = map.value("displayName").toString();
        info.email = map.value("email").toString();
        info.role = static_cast<UserRole>(map.value("role").toInt());
        info.permissions = static_cast<Permissions>(map.value("permissions").toInt());
        info.createdTime = map.value("createdTime").toDateTime();
        info.lastLoginTime = map.value("lastLoginTime").toDateTime();
        info.isActive = map.value("isActive").toBool();
        info.isLocked = map.value("isLocked").toBool();
        info.failedLoginAttempts = map.value("failedLoginAttempts").toInt();
        info.metadata = map.value("metadata").toMap();
        return info;
    }
};

/**
 * @brief 用户活动记录
 */
struct UserActivity {
    QString activityId;                 // 活动ID
    QString userId;                     // 用户ID
    QString activityType;               // 活动类型
    QString description;                // 描述
    QDateTime timestamp;                // 时间戳
    QVariantMap details;                // 详细信息
    
    UserActivity() : timestamp(QDateTime::currentDateTime()) {}
};

/**
 * @brief 登录结果
 */
struct LoginResult {
    bool success = false;               // 是否成功
    QString errorMessage;               // 错误信息
    UserInfo userInfo;                  // 用户信息
    
    LoginResult() = default;
    LoginResult(bool s, const QString& msg = QString())
        : success(s), errorMessage(msg) {}
};

/**
 * @brief 用户操作结果
 */
struct UserOperationResult {
    bool success = false;               // 是否成功
    QString message;                    // 消息
    QVariantMap data;                   // 返回数据
    
    UserOperationResult() = default;
    UserOperationResult(bool s, const QString& msg = QString())
        : success(s), message(msg) {}
};

} // namespace RCS

// Qt元类型声明必须在命名空间外
Q_DECLARE_METATYPE(RCS::Permission)
Q_DECLARE_METATYPE(RCS::Permissions)
Q_DECLARE_METATYPE(RCS::UserInfo)
Q_DECLARE_METATYPE(RCS::UserActivity)
Q_DECLARE_METATYPE(RCS::LoginResult)
Q_DECLARE_METATYPE(RCS::UserOperationResult)

