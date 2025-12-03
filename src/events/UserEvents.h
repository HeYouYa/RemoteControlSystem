#ifndef RCS_USER_EVENTS_H
#define RCS_USER_EVENTS_H

#include "../common/base/BaseEvent.h"
#include "../common/types/CoreTypes.h"
#include "../common/types/UserTypes.h"
#include <QString>
#include <QDateTime>

namespace RCS {

/**
 * @brief 用户登录事件
 * 
 * 当用户成功登录时发布此事件，ApplicationBootstrap 订阅此事件以启动业务服务。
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
 * 
 * 当用户登出时发布此事件，ApplicationBootstrap 订阅此事件以停止业务服务。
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

} // namespace RCS

#endif // RCS_USER_EVENTS_H
