#pragma once

#include "SecurityPolicy.h"
#include <QObject>
#include <QString>
#include <QMutex>
#include <QTimer>
#include <QLoggingCategory>
#include <functional>

Q_DECLARE_LOGGING_CATEGORY(accessControl)

namespace RCS {

/**
 * @brief 访问控制结果
 */
enum class AccessResult {
    Granted = 0,        // 允许访问
    Denied,             // 拒绝访问
    RequireAuth,        // 需要认证
    SessionExpired,     // 会话过期
    PermissionDenied,   // 权限不足
    UserLocked,         // 用户被锁定
    UserInactive        // 用户未激活
};

/**
 * @brief 访问请求
 */
struct AccessRequest {
    QString userId;             // 用户ID
    QString sessionId;          // 会话ID
    QString resource;           // 请求的资源
    QString action;             // 请求的操作
    Permission permission;      // 需要的权限
    QString clientIP;           // 客户端IP
    QDateTime timestamp;        // 请求时间
    QVariantMap context;        // 请求上下文
    
    AccessRequest() : timestamp(QDateTime::currentDateTime()) {}
    
    QString toString() const;
};

/**
 * @brief 访问控制器
 */
class AccessController : public QObject {
    Q_OBJECT
    
public:
    explicit AccessController(QObject* parent = nullptr);
    virtual ~AccessController();
    
    /**
     * @brief 初始化访问控制器
     * @param policy 安全策略配置
     * @return 初始化是否成功
     */
    bool initialize(const SecurityPolicyConfig& policy = SecurityPolicyConfig());
    
    /**
     * @brief 关闭访问控制器
     */
    void shutdown();
    
    /**
     * @brief 设置安全策略
     * @param policy 安全策略配置
     */
    void setSecurityPolicy(const SecurityPolicyConfig& policy);
    
    /**
     * @brief 获取安全策略
     * @return 安全策略配置
     */
    SecurityPolicyConfig getSecurityPolicy() const { return m_policy; }
    
    /**
     * @brief 检查访问权限
     * @param request 访问请求
     * @return 访问结果
     */
    AccessResult checkAccess(const AccessRequest& request);
    
    /**
     * @brief 检查用户权限
     * @param userId 用户ID
     * @param permission 权限
     * @return 是否有权限
     */
    bool checkPermission(const QString& userId, Permission permission);
    
    /**
     * @brief 检查会话有效性
     * @param sessionId 会话ID
     * @return 会话是否有效
     */
    bool isSessionValid(const QString& sessionId);
    
    /**
     * @brief 检查用户状态
     * @param userId 用户ID
     * @return 用户是否可用
     */
    bool isUserAvailable(const QString& userId);
    
    /**
     * @brief 添加用户
     * @param userInfo 用户信息
     * @return 添加是否成功
     */
    bool addUser(const UserInfo& userInfo);
    
    /**
     * @brief 更新用户
     * @param userInfo 用户信息
     * @return 更新是否成功
     */
    bool updateUser(const UserInfo& userInfo);
    
    /**
     * @brief 删除用户
     * @param userId 用户ID
     * @return 删除是否成功
     */
    bool removeUser(const QString& userId);
    
    /**
     * @brief 获取用户信息
     * @param userId 用户ID
     * @return 用户信息
     */
    UserInfo getUserInfo(const QString& userId) const;
    
    /**
     * @brief 获取所有用户
     * @return 用户列表
     */
    QList<UserInfo> getAllUsers() const;
    
    /**
     * @brief 创建会话
     * @param userId 用户ID
     * @param clientIP 客户端IP
     * @param userAgent 用户代理
     * @return 会话信息
     */
    SessionInfo createSession(const QString& userId, const QString& clientIP = QString(), 
                             const QString& userAgent = QString());
    
    /**
     * @brief 销毁会话
     * @param sessionId 会话ID
     * @return 销毁是否成功
     */
    bool destroySession(const QString& sessionId);
    
    /**
     * @brief 获取会话信息
     * @param sessionId 会话ID
     * @return 会话信息
     */
    SessionInfo getSessionInfo(const QString& sessionId) const;
    
    /**
     * @brief 获取用户的所有会话
     * @param userId 用户ID
     * @return 会话列表
     */
    QList<SessionInfo> getUserSessions(const QString& userId) const;
    
    /**
     * @brief 清理过期会话
     * @return 清理的会话数量
     */
    int cleanupExpiredSessions();
    
    /**
     * @brief 锁定用户
     * @param userId 用户ID
     * @param reason 锁定原因
     * @return 锁定是否成功
     */
    bool lockUser(const QString& userId, const QString& reason = QString());
    
    /**
     * @brief 解锁用户
     * @param userId 用户ID
     * @return 解锁是否成功
     */
    bool unlockUser(const QString& userId);
    
    /**
     * @brief 记录登录失败
     * @param userId 用户ID
     * @return 是否应该锁定用户
     */
    bool recordLoginFailure(const QString& userId);
    
    /**
     * @brief 重置登录失败次数
     * @param userId 用户ID
     */
    void resetLoginFailures(const QString& userId);
    
    /**
     * @brief 设置用户权限验证回调
     * @param callback 回调函数
     */
    void setPermissionCallback(std::function<bool(const QString&, Permission)> callback);
    
    /**
     * @brief 设置会话验证回调
     * @param callback 回调函数
     */
    void setSessionCallback(std::function<bool(const QString&)> callback);

signals:
    /**
     * @brief 访问被拒绝信号
     * @param request 访问请求
     * @param result 拒绝原因
     */
    void accessDenied(const AccessRequest& request, AccessResult result);
    
    /**
     * @brief 访问被允许信号
     * @param request 访问请求
     */
    void accessGranted(const AccessRequest& request);
    
    /**
     * @brief 用户被锁定信号
     * @param userId 用户ID
     * @param reason 锁定原因
     */
    void userLocked(const QString& userId, const QString& reason);
    
    /**
     * @brief 用户被解锁信号
     * @param userId 用户ID
     */
    void userUnlocked(const QString& userId);
    
    /**
     * @brief 会话创建信号
     * @param sessionInfo 会话信息
     */
    void sessionCreated(const SessionInfo& sessionInfo);
    
    /**
     * @brief 会话销毁信号
     * @param sessionId 会话ID
     */
    void sessionDestroyed(const QString& sessionId);
    
    /**
     * @brief 会话过期信号
     * @param sessionId 会话ID
     */
    void sessionExpired(const QString& sessionId);

private slots:
    void cleanupExpiredSessionsTimer();

private:
    // 初始化方法
    void setupDefaultUsers();
    void setupCleanupTimer();
    
    // 辅助方法
    AccessResult validateRequest(const AccessRequest& request);
    bool checkUserPermission(const UserInfo& userInfo, Permission permission);
    bool shouldLockUser(const UserInfo& userInfo);
    void updateUserLastLogin(const QString& userId);
    
    // 配置和状态
    SecurityPolicyConfig m_policy;
    bool m_isInitialized = false;
    
    // 用户和会话管理
    QMap<QString, UserInfo> m_users;
    QMap<QString, SessionInfo> m_sessions;
    
    // 回调函数
    std::function<bool(const QString&, Permission)> m_permissionCallback;
    std::function<bool(const QString&)> m_sessionCallback;
    
    // 定时器
    QTimer* m_cleanupTimer = nullptr;
    
    // 线程安全
    mutable QMutex m_mutex;
};

/**
 * @brief 访问控制工具类
 */
class AccessControlUtils {
public:
    /**
     * @brief 将访问结果转换为字符串
     */
    static QString accessResultToString(AccessResult result);
    
    /**
     * @brief 检查IP地址是否在白名单中
     */
    static bool isIPWhitelisted(const QString& ip, const QStringList& whitelist);
    
    /**
     * @brief 检查IP地址是否在黑名单中
     */
    static bool isIPBlacklisted(const QString& ip, const QStringList& blacklist);
    
    /**
     * @brief 生成访问令牌
     */
    static QString generateAccessToken(const QString& userId, const QString& sessionId);
    
    /**
     * @brief 验证访问令牌
     */
    static bool validateAccessToken(const QString& token, QString& userId, QString& sessionId);
};

} // namespace RCS

Q_DECLARE_METATYPE(RCS::AccessResult)
Q_DECLARE_METATYPE(RCS::AccessRequest)
