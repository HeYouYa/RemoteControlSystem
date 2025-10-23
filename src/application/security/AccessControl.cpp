#include "AccessControl.h"
#include <QCryptographicHash>
#include <QNetworkInterface>
#include <QMutexLocker>
#include <QJsonObject>
#include <QJsonDocument>

Q_LOGGING_CATEGORY(accessControl, "RCS.Security.AccessControl")

namespace RCS {

// AccessRequest 实现
QString AccessRequest::toString() const
{
    return QString("AccessRequest[User: %1, Session: %2, Resource: %3, Action: %4, Permission: %5, IP: %6]")
           .arg(userId)
           .arg(sessionId)
           .arg(resource)
           .arg(action)
           .arg(SecurityPolicyUtils::permissionToString(permission))
           .arg(clientIP);
}

// AccessController 实现
AccessController::AccessController(QObject* parent)
    : QObject(parent)
    , m_cleanupTimer(new QTimer(this))
{
    qCDebug(accessControl) << "创建访问控制器";
    
    // 连接定时器
    connect(m_cleanupTimer, &QTimer::timeout, this, &AccessController::cleanupExpiredSessionsTimer);
}

AccessController::~AccessController()
{
    qCDebug(accessControl) << "销毁访问控制器";
    shutdown();
}

bool AccessController::initialize(const SecurityPolicyConfig& policy)
{
    QMutexLocker locker(&m_mutex);
    
    if (m_isInitialized) {
        qCWarning(accessControl) << "访问控制器已经初始化";
        return true;
    }
    
    qCDebug(accessControl) << "初始化访问控制器";
    
    m_policy = policy;
    
    try {
        // 验证策略配置
        QString errorMessage;
        if (!m_policy.validate(errorMessage)) {
            qCCritical(accessControl) << "安全策略配置无效:" << errorMessage;
            return false;
        }
        
        // 设置默认用户
        setupDefaultUsers();
        
        // 设置清理定时器
        setupCleanupTimer();
        
        m_isInitialized = true;
        
        qCDebug(accessControl) << "访问控制器初始化完成";
        qCDebug(accessControl) << "基于角色的访问控制:" << (m_policy.enableRoleBasedAccess ? "启用" : "禁用");
        qCDebug(accessControl) << "权限检查:" << (m_policy.enablePermissionCheck ? "启用" : "禁用");
        qCDebug(accessControl) << "资源保护:" << (m_policy.enableResourceProtection ? "启用" : "禁用");
        
        return true;
        
    } catch (const std::exception& e) {
        qCCritical(accessControl) << "访问控制器初始化异常:" << e.what();
        return false;
    } catch (...) {
        qCCritical(accessControl) << "访问控制器初始化未知异常";
        return false;
    }
}

void AccessController::shutdown()
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_isInitialized) {
        return;
    }
    
    qCDebug(accessControl) << "关闭访问控制器";
    
    // 停止定时器
    m_cleanupTimer->stop();
    
    // 清理会话
    m_sessions.clear();
    
    // 清理用户
    m_users.clear();
    
    m_isInitialized = false;
    
    qCDebug(accessControl) << "访问控制器已关闭";
}

void AccessController::setSecurityPolicy(const SecurityPolicyConfig& policy)
{
    QMutexLocker locker(&m_mutex);
    
    m_policy = policy;
    
    if (m_isInitialized) {
        setupCleanupTimer();
    }
    
    qCDebug(accessControl) << "安全策略已更新";
}

AccessResult AccessController::checkAccess(const AccessRequest& request)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_isInitialized) {
        qCWarning(accessControl) << "访问控制器未初始化";
        return AccessResult::Denied;
    }
    
    qCDebug(accessControl) << "检查访问权限:" << request.toString();
    
    // 验证请求
    AccessResult result = validateRequest(request);
    
    if (result == AccessResult::Granted) {
        qCDebug(accessControl) << "访问权限检查通过:" << request.userId;
        emit accessGranted(request);
    } else {
        qCWarning(accessControl) << "访问权限检查失败:" << request.userId 
                                << "原因:" << AccessControlUtils::accessResultToString(result);
        emit accessDenied(request, result);
    }
    
    return result;
}

bool AccessController::checkPermission(const QString& userId, Permission permission)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_policy.enablePermissionCheck) {
        return true;
    }
    
    // 使用回调函数
    if (m_permissionCallback) {
        return m_permissionCallback(userId, permission);
    }
    
    // 检查用户权限
    if (m_users.contains(userId)) {
        const UserInfo& userInfo = m_users[userId];
        return checkUserPermission(userInfo, permission);
    }
    
    return false;
}

bool AccessController::isSessionValid(const QString& sessionId)
{
    QMutexLocker locker(&m_mutex);
    
    // 使用回调函数
    if (m_sessionCallback) {
        return m_sessionCallback(sessionId);
    }
    
    // 检查会话
    if (m_sessions.contains(sessionId)) {
        const SessionInfo& sessionInfo = m_sessions[sessionId];
        return sessionInfo.isValid && !sessionInfo.isExpired();
    }
    
    return false;
}

bool AccessController::isUserAvailable(const QString& userId)
{
    QMutexLocker locker(&m_mutex);
    
    if (m_users.contains(userId)) {
        const UserInfo& userInfo = m_users[userId];
        return userInfo.isActive && !userInfo.isLocked;
    }
    
    return false;
}

bool AccessController::addUser(const UserInfo& userInfo)
{
    QMutexLocker locker(&m_mutex);
    
    if (m_users.contains(userInfo.userId)) {
        qCWarning(accessControl) << "用户已存在:" << userInfo.userId;
        return false;
    }
    
    m_users[userInfo.userId] = userInfo;
    
    qCDebug(accessControl) << "添加用户:" << userInfo.toString();
    return true;
}

bool AccessController::updateUser(const UserInfo& userInfo)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_users.contains(userInfo.userId)) {
        qCWarning(accessControl) << "用户不存在:" << userInfo.userId;
        return false;
    }
    
    m_users[userInfo.userId] = userInfo;
    
    qCDebug(accessControl) << "更新用户:" << userInfo.toString();
    return true;
}

bool AccessController::removeUser(const QString& userId)
{
    QStringList sessionsToRemove;
    
    {
        QMutexLocker locker(&m_mutex);
        
        if (!m_users.contains(userId)) {
            qCWarning(accessControl) << "用户不存在:" << userId;
            return false;
        }
        
        // 销毁用户的所有会话
        for (auto it = m_sessions.begin(); it != m_sessions.end(); ++it) {
            if (it.value().userId == userId) {
                sessionsToRemove.append(it.key());
            }
        }
        
        for (const QString& sessionId : sessionsToRemove) {
            m_sessions.remove(sessionId);
        }
        
        m_users.remove(userId);
        
        qCDebug(accessControl) << "删除用户:" << userId;
    }  // 释放锁
    
    // 在锁外发射信号
    for (const QString& sessionId : sessionsToRemove) {
        emit sessionDestroyed(sessionId);
    }
    
    return true;
}

UserInfo AccessController::getUserInfo(const QString& userId) const
{
    QMutexLocker locker(&m_mutex);
    
    return m_users.value(userId);
}

QList<UserInfo> AccessController::getAllUsers() const
{
    QMutexLocker locker(&m_mutex);
    
    return m_users.values();
}

SessionInfo AccessController::createSession(const QString& userId, const QString& clientIP, const QString& userAgent)
{
    QMutexLocker locker(&m_mutex);
    
    SessionInfo sessionInfo;
    sessionInfo.sessionId = SecurityPolicyUtils::generateSessionId();
    sessionInfo.userId = userId;
    sessionInfo.clientIP = clientIP;
    sessionInfo.userAgent = userAgent;
    sessionInfo.expiryTime = QDateTime::currentDateTime().addSecs(m_policy.sessionTimeoutMinutes * 60);
    
    // 检查并发会话限制
    QList<SessionInfo> userSessions;
    for (auto it = m_sessions.begin(); it != m_sessions.end(); ++it) {
        if (it.value().userId == userId && it.value().isValid && !it.value().isExpired()) {
            userSessions.append(it.value());
        }
    }
    
    // 如果超过最大并发会话数，销毁最旧的会话
    while (userSessions.size() >= m_policy.maxConcurrentSessions) {
        // 找到最旧的会话
        SessionInfo oldestSession = userSessions.first();
        for (const SessionInfo& session : userSessions) {
            if (session.startTime < oldestSession.startTime) {
                oldestSession = session;
            }
        }
        
        m_sessions.remove(oldestSession.sessionId);
        userSessions.removeOne(oldestSession);
        emit sessionDestroyed(oldestSession.sessionId);
        
        qCDebug(accessControl) << "销毁旧会话以满足并发限制:" << oldestSession.sessionId;
    }
    
    m_sessions[sessionInfo.sessionId] = sessionInfo;
    
    // 更新用户最后登录时间
    updateUserLastLogin(userId);
    
    qCDebug(accessControl) << "创建会话:" << sessionInfo.toString();
    emit sessionCreated(sessionInfo);
    
    return sessionInfo;
}

bool AccessController::destroySession(const QString& sessionId)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_sessions.contains(sessionId)) {
        qCWarning(accessControl) << "会话不存在:" << sessionId;
        return false;
    }
    
    m_sessions.remove(sessionId);
    
    qCDebug(accessControl) << "销毁会话:" << sessionId;
    emit sessionDestroyed(sessionId);
    
    return true;
}

SessionInfo AccessController::getSessionInfo(const QString& sessionId) const
{
    QMutexLocker locker(&m_mutex);
    
    return m_sessions.value(sessionId);
}

QList<SessionInfo> AccessController::getUserSessions(const QString& userId) const
{
    QMutexLocker locker(&m_mutex);
    
    QList<SessionInfo> userSessions;
    for (auto it = m_sessions.begin(); it != m_sessions.end(); ++it) {
        if (it.value().userId == userId) {
            userSessions.append(it.value());
        }
    }
    
    return userSessions;
}

int AccessController::cleanupExpiredSessions()
{
    QMutexLocker locker(&m_mutex);
    
    QStringList expiredSessions;
    
    for (auto it = m_sessions.begin(); it != m_sessions.end(); ++it) {
        if (it.value().isExpired()) {
            expiredSessions.append(it.key());
        }
    }
    
    for (const QString& sessionId : expiredSessions) {
        m_sessions.remove(sessionId);
        emit sessionExpired(sessionId);
    }
    
    if (!expiredSessions.isEmpty()) {
        qCDebug(accessControl) << "清理过期会话数量:" << expiredSessions.size();
    }
    
    return expiredSessions.size();
}

bool AccessController::lockUser(const QString& userId, const QString& reason)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_users.contains(userId)) {
        qCWarning(accessControl) << "用户不存在:" << userId;
        return false;
    }
    
    UserInfo& userInfo = m_users[userId];
    userInfo.isLocked = true;
    
    // 销毁用户的所有会话
    QStringList sessionsToRemove;
    for (auto it = m_sessions.begin(); it != m_sessions.end(); ++it) {
        if (it.value().userId == userId) {
            sessionsToRemove.append(it.key());
        }
    }
    
    for (const QString& sessionId : sessionsToRemove) {
        m_sessions.remove(sessionId);
        emit sessionDestroyed(sessionId);
    }
    
    qCWarning(accessControl) << "锁定用户:" << userId << "原因:" << reason;
    emit userLocked(userId, reason);
    
    return true;
}

bool AccessController::unlockUser(const QString& userId)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_users.contains(userId)) {
        qCWarning(accessControl) << "用户不存在:" << userId;
        return false;
    }
    
    UserInfo& userInfo = m_users[userId];
    userInfo.isLocked = false;
    userInfo.failedLoginAttempts = 0;
    
    qCDebug(accessControl) << "解锁用户:" << userId;
    emit userUnlocked(userId);
    
    return true;
}

bool AccessController::recordLoginFailure(const QString& userId)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_users.contains(userId)) {
        return false;
    }
    
    UserInfo& userInfo = m_users[userId];
    userInfo.failedLoginAttempts++;
    
    qCDebug(accessControl) << "记录登录失败:" << userId << "失败次数:" << userInfo.failedLoginAttempts;
    
    // 检查是否应该锁定用户
    if (shouldLockUser(userInfo)) {
        lockUser(userId, "登录失败次数过多");
        return true;
    }
    
    return false;
}

void AccessController::resetLoginFailures(const QString& userId)
{
    QMutexLocker locker(&m_mutex);
    
    if (m_users.contains(userId)) {
        UserInfo& userInfo = m_users[userId];
        userInfo.failedLoginAttempts = 0;
        
        qCDebug(accessControl) << "重置登录失败次数:" << userId;
    }
}

void AccessController::setPermissionCallback(std::function<bool(const QString&, Permission)> callback)
{
    QMutexLocker locker(&m_mutex);
    m_permissionCallback = callback;
}

void AccessController::setSessionCallback(std::function<bool(const QString&)> callback)
{
    QMutexLocker locker(&m_mutex);
    m_sessionCallback = callback;
}

void AccessController::cleanupExpiredSessionsTimer()
{
    cleanupExpiredSessions();
}

void AccessController::setupDefaultUsers()
{
    // 创建默认管理员用户
    UserInfo adminUser;
    adminUser.userId = "admin";
    adminUser.username = "admin";
    adminUser.displayName = "系统管理员";
    adminUser.email = "admin@rcs.local";
    adminUser.role = UserRole::Administrator;
    adminUser.permissions = SecurityPolicyUtils::getDefaultPermissions(UserRole::Administrator);
    adminUser.isActive = true;
    adminUser.isLocked = false;
    
    m_users[adminUser.userId] = adminUser;
    
    qCDebug(accessControl) << "创建默认管理员用户:" << adminUser.toString();
}

void AccessController::setupCleanupTimer()
{
    // 每分钟清理一次过期会话
    m_cleanupTimer->setInterval(60000);
    m_cleanupTimer->start();
    
    qCDebug(accessControl) << "会话清理定时器已启动";
}

AccessResult AccessController::validateRequest(const AccessRequest& request)
{
    // 检查用户是否存在且可用
    if (!isUserAvailable(request.userId)) {
        if (m_users.contains(request.userId)) {
            const UserInfo& userInfo = m_users[request.userId];
            if (userInfo.isLocked) {
                return AccessResult::UserLocked;
            } else if (!userInfo.isActive) {
                return AccessResult::UserInactive;
            }
        }
        return AccessResult::RequireAuth;
    }
    
    // 检查会话有效性
    if (!request.sessionId.isEmpty() && !isSessionValid(request.sessionId)) {
        return AccessResult::SessionExpired;
    }
    
    // 检查权限
    if (m_policy.enablePermissionCheck && !checkPermission(request.userId, request.permission)) {
        return AccessResult::PermissionDenied;
    }
    
    return AccessResult::Granted;
}

bool AccessController::checkUserPermission(const UserInfo& userInfo, Permission permission)
{
    if (!m_policy.enableRoleBasedAccess) {
        return true;
    }
    
    QString permissionStr = SecurityPolicyUtils::permissionToString(permission);
    return userInfo.permissions.contains(permissionStr);
}

bool AccessController::shouldLockUser(const UserInfo& userInfo)
{
    return m_policy.enableBruteForceProtection && 
           userInfo.failedLoginAttempts >= m_policy.maxLoginAttempts;
}

void AccessController::updateUserLastLogin(const QString& userId)
{
    if (m_users.contains(userId)) {
        UserInfo& userInfo = m_users[userId];
        userInfo.lastLoginTime = QDateTime::currentDateTime();
    }
}

// AccessControlUtils 实现
QString AccessControlUtils::accessResultToString(AccessResult result)
{
    switch (result) {
    case AccessResult::Granted:
        return "Granted";
    case AccessResult::Denied:
        return "Denied";
    case AccessResult::RequireAuth:
        return "RequireAuth";
    case AccessResult::SessionExpired:
        return "SessionExpired";
    case AccessResult::PermissionDenied:
        return "PermissionDenied";
    case AccessResult::UserLocked:
        return "UserLocked";
    case AccessResult::UserInactive:
        return "UserInactive";
    }
    return "Unknown";
}

bool AccessControlUtils::isIPWhitelisted(const QString& ip, const QStringList& whitelist)
{
    if (whitelist.isEmpty()) {
        return true; // 空白名单表示允许所有IP
    }
    
    return whitelist.contains(ip);
}

bool AccessControlUtils::isIPBlacklisted(const QString& ip, const QStringList& blacklist)
{
    return blacklist.contains(ip);
}

QString AccessControlUtils::generateAccessToken(const QString& userId, const QString& sessionId)
{
    QString data = QString("%1:%2:%3").arg(userId, sessionId, QString::number(QDateTime::currentMSecsSinceEpoch()));
    QByteArray hash = QCryptographicHash::hash(data.toUtf8(), QCryptographicHash::Sha256);
    return hash.toHex();
}

bool AccessControlUtils::validateAccessToken(const QString& token, QString& userId, QString& sessionId)
{
    // 简化的令牌验证实现
    // 实际项目中应该使用更安全的JWT或类似机制
    Q_UNUSED(token)
    Q_UNUSED(userId)
    Q_UNUSED(sessionId)
    
    return false; // 暂未实现
}

} // namespace RCS
