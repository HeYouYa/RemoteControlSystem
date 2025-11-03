#include "UserService.h"
#include "../../infrastructure/database/UserRepository.h"
#include "../../events/UserEvents.h"
#include "../log/LogService.h"
#include <QCryptographicHash>
#include <QUuid>
#include <QDateTime>
#include <QRandomGenerator>
#include <QMutexLocker>
#include <QDebug>
#include "../../core/state/StateStore.h"

namespace RCS {

UserService::UserService(QObject* parent)
    : IUserService(parent)
    , m_repository(nullptr)
    , m_eventBus(nullptr)
    , m_logService(nullptr)
    , m_cleanupTimer(nullptr)
    , m_initialized(false)
    , m_tokenExpiryHours(24)
    , m_refreshTokenExpiryDays(30)
    , m_cleanupIntervalMinutes(60)
    , m_passwordHistoryCount(5)
    , m_minPasswordLength(6)
    , m_maxPasswordLength(32)
{
}

UserService::~UserService()
{
    shutdown();
}

void UserService::setEventBus(IEventBus* eventBus)
{
    m_eventBus = eventBus;
}

void UserService::setUserRepository(UserRepository* repository)
{
    m_repository = repository;
}

void UserService::setLogService(LogService* logService)
{
    m_logService = logService;
    qDebug() << "UserService: LogService已注入";
}

bool UserService::initialize()
{
    QMutexLocker locker(&m_mutex);
    
    if (m_initialized) {
        qWarning() << "UserService已经初始化";
        return true;
    }
    
    if (!m_repository) {
        qCritical() << "UserRepository未设置";
        return false;
    }
    
    // 创建清理定时器
    m_cleanupTimer = new QTimer(this);
    connect(m_cleanupTimer, &QTimer::timeout, this, &UserService::onCleanupTimer);
    m_cleanupTimer->start(m_cleanupIntervalMinutes * 60 * 1000); // 转换为毫秒
    
    m_initialized = true;
    qInfo() << "UserService初始化成功";
    // 发布状态
    if (m_stateStore) {
        QVariantMap s; s["initialized"] = true; s["lastUpdate"] = QDateTime::currentDateTime();
        m_stateStore->updateDeviceState("user_policy", s);
    }
    return true;
}

QVariantMap UserService::getStatus() const
{
    QMutexLocker locker(&m_mutex);
    
    QVariantMap status;
    status["initialized"] = m_initialized;
    status["name"] = "UserService";
    status["version"] = "1.0.0";
    
    if (m_repository) {
        QVariantMap stats = m_repository->getUserStatistics();
        status["userStatistics"] = stats;
    }
    
    return status;
}

bool UserService::reloadUserConfigs()
{
    QMutexLocker locker(&m_mutex);
    if (!m_initialized) return false;
    qDebug() << "[UserService] reloadUserConfigs";
    if (m_stateStore) {
        // 从应用配置中拉取策略（若存在则覆盖本地策略）
        QVariantMap appState = m_stateStore->getState();
        QVariantMap appCfg = appState.value("application").toMap();
        QVariantMap userPolicy = appCfg.value("userPolicy").toMap();

        auto getInt = [](const QVariantMap& m, const char* key, int defVal){ return m.value(key, defVal).toInt(); };

        int tokenHours = getInt(userPolicy, "tokenExpiryHours", m_tokenExpiryHours);
        int refreshDays = getInt(userPolicy, "refreshTokenExpiryDays", m_refreshTokenExpiryDays);
        int cleanupMins = getInt(userPolicy, "cleanupIntervalMinutes", m_cleanupIntervalMinutes);
        int pwdHist = getInt(userPolicy, "passwordHistoryCount", m_passwordHistoryCount);
        int pwdMin = getInt(userPolicy, "minPasswordLength", m_minPasswordLength);
        int pwdMax = getInt(userPolicy, "maxPasswordLength", m_maxPasswordLength);

        m_tokenExpiryHours = tokenHours;
        m_refreshTokenExpiryDays = refreshDays;
        m_cleanupIntervalMinutes = cleanupMins;
        m_passwordHistoryCount = pwdHist;
        m_minPasswordLength = pwdMin;
        m_maxPasswordLength = pwdMax;

        // 同步到状态存储，便于UI查看
        QVariantMap s;
        s["initialized"] = m_initialized;
        s["lastUpdate"] = QDateTime::currentDateTime();
        s["tokenExpiryHours"] = m_tokenExpiryHours;
        s["refreshTokenExpiryDays"] = m_refreshTokenExpiryDays;
        s["cleanupIntervalMinutes"] = m_cleanupIntervalMinutes;
        s["passwordHistoryCount"] = m_passwordHistoryCount;
        s["minPasswordLength"] = m_minPasswordLength;
        s["maxPasswordLength"] = m_maxPasswordLength;
        m_stateStore->updateDeviceState("user_policy", s);
    }
    return true;
}

void UserService::requestStatePublish()
{
    publishState();
}

void UserService::publishState()
{
    if (!m_stateStore) return;
    QVariantMap s; s["initialized"] = m_initialized; s["lastUpdate"] = QDateTime::currentDateTime();
    m_stateStore->updateDeviceState("user_policy", s);
}

void UserService::shutdown()
{
    QMutexLocker locker(&m_mutex);
    
    if (m_cleanupTimer) {
        m_cleanupTimer->stop();
        delete m_cleanupTimer;
        m_cleanupTimer = nullptr;
    }
    
    if (m_repository) {
        m_repository->close();
    }
    
    m_initialized = false;
    qInfo() << "UserService已关闭";
    if (m_stateStore) {
        QVariantMap s; s["initialized"] = false; s["lastUpdate"] = QDateTime::currentDateTime();
        m_stateStore->updateDeviceState("user_policy", s);
    }
}

// ==================== 认证相关 ====================

LoginResult UserService::login(const QString& username, const QString& password)
{
    QMutexLocker locker(&m_mutex);
    
    LoginResult result;
    
    // 验证输入
    if (username.trimmed().isEmpty() || password.isEmpty()) {
        result.success = false;
        result.errorMessage = "用户名或密码不能为空";
        // 登录失败时不记录activity，因为没有有效的userId
        return result;
    }
    
    // 获取用户信息
    UserInfo userInfo = m_repository->getUserByUsername(username);
    if (userInfo.userId.isEmpty()) {
        result.success = false;
        result.errorMessage = "用户名或密码错误";
        // 用户不存在时不记录activity
        return result;
    }
    
    // 检查用户是否激活
    if (!userInfo.isActive) {
        result.success = false;
        result.errorMessage = "用户已被停用,请联系管理员";
        logLoginActivity(userInfo.userId, false);
        return result;
    }
    
    // 验证密码
    QString storedHash, salt;
    if (!m_repository->getPasswordInfo(username, storedHash, salt)) {
        result.success = false;
        result.errorMessage = "系统错误,无法验证密码";
        logLoginActivity(userInfo.userId, false);
        return result;
    }
    
    if (!verifyPassword(password, storedHash, salt)) {
        result.success = false;
        result.errorMessage = "用户名或密码错误";
        logLoginActivity(userInfo.userId, false);
        
        // 记录安全日志：登录失败
        if (m_logService) {
            m_logService->logSecurity("auth_failure", LogLevel::Warning, userInfo.userId,
                                     QString("用户 %1 登录失败：密码错误").arg(username));
        }
        
        return result;
    }
    
    // 生成Token
    QString token = generateToken(userInfo.userId);
    QString refreshToken = generateRefreshToken(userInfo.userId);
    QDateTime expiryTime = QDateTime::currentDateTime().addSecs(m_tokenExpiryHours * 3600);
    
    // 创建会话
    QString sessionId = generateUuid();
    if (!m_repository->createSession(sessionId, userInfo.userId, token, refreshToken, expiryTime)) {
        result.success = false;
        result.errorMessage = "创建会话失败";
        logLoginActivity(userInfo.userId, false);
        
        // 记录安全日志：会话创建失败
        if (m_logService) {
            m_logService->logSecurity("session_creation_failed", LogLevel::Critical, userInfo.userId,
                                     QString("用户 %1 创建会话失败").arg(username));
        }
        
        return result;
    }
    
    // 更新最后登录时间
    m_repository->updateLastLoginTime(userInfo.userId);
    
    // 记录登录活动
    logLoginActivity(userInfo.userId, true);
    
    // 记录安全日志：登录成功
    if (m_logService) {
        m_logService->logSecurity("auth_success", LogLevel::Info, userInfo.userId,
                                 QString("用户 %1 登录成功").arg(username));
    }
    
    // 构建成功结果
    result.success = true;
    result.token = token;
    result.refreshToken = refreshToken;
    result.userInfo = userInfo;
    result.expiryTime = expiryTime;
    
    // 发布事件
    publishUserLoggedIn(userInfo);
    
    qInfo() << "用户登录成功:" << username;
    return result;
}

UserOperationResult UserService::logout(const QString& token)
{
    QMutexLocker locker(&m_mutex);
    
    UserOperationResult result;
    
    // 验证Token并获取用户ID
    QString userId = m_repository->validateToken(token);
    if (userId.isEmpty()) {
        result.success = false;
        result.message = "无效的Token";
        return result;
    }
    
    // 获取用户信息
    UserInfo userInfo = m_repository->getUserById(userId);
    
    // 使会话失效
    if (!m_repository->invalidateSession(token)) {
        result.success = false;
        result.message = "登出失败";
        return result;
    }
    
    // 记录登出活动
    UserActivity activity;
    activity.activityId = generateUuid();
    activity.userId = userId;
    activity.activityType = "logout";
    activity.description = "用户登出";
    activity.timestamp = QDateTime::currentDateTime();
    m_repository->saveActivity(activity);
    
    // 记录安全日志：用户登出
    if (m_logService) {
        m_logService->logSecurity("logout", LogLevel::Info, userId,
                                 QString("用户 %1 登出").arg(userInfo.username));
    }
    
    // 发布事件
    publishUserLoggedOut(userId);
    
    result.success = true;
    result.message = "登出成功";
    
    qInfo() << "用户登出:" << userId;
    return result;
}

LoginResult UserService::refreshToken(const QString& refreshToken)
{
    QMutexLocker locker(&m_mutex);
    
    LoginResult result;
    // TODO: 实现刷新Token逻辑
    result.success = false;
    result.errorMessage = "功能暂未实现";
    return result;
}

bool UserService::validateToken(const QString& token) const
{
    QMutexLocker locker(&m_mutex);
    
    QString userId = m_repository->validateToken(token);
    if (!userId.isEmpty()) {
        // 更新会话活动时间
        const_cast<UserRepository*>(m_repository)->updateSessionActivity(token);
        return true;
    }
    
    return false;
}

UserInfo UserService::getCurrentUser(const QString& token) const
{
    QMutexLocker locker(&m_mutex);
    
    QString userId = m_repository->validateToken(token);
    if (userId.isEmpty()) {
        return UserInfo();
    }
    
    return m_repository->getUserById(userId);
}

// ==================== 用户管理 ====================

UserOperationResult UserService::createUser(const UserInfo& userInfo, const QString& password)
{
    QMutexLocker locker(&m_mutex);
    
    UserOperationResult result;
    
    // 验证用户信息
    QString errorMessage;
    if (!validateUserInfo(userInfo, errorMessage)) {
        result.success = false;
        result.message = errorMessage;
        return result;
    }
    
    // 验证密码强度
    if (!validatePasswordStrength(password, errorMessage)) {
        result.success = false;
        result.message = errorMessage;
        return result;
    }
    
    // 检查用户名是否已存在
    if (m_repository->usernameExists(userInfo.username)) {
        result.success = false;
        result.message = "用户名已存在";
        return result;
    }
    
    // 生成密码哈希
    QString salt = generateSalt();
    QString passwordHash = hashPassword(password, salt);
    
    // 创建用户
    UserInfo newUserInfo = userInfo;
    if (newUserInfo.userId.isEmpty()) {
        newUserInfo.userId = generateUuid();
    }
    if (newUserInfo.createdTime.isNull()) {
        newUserInfo.createdTime = QDateTime::currentDateTime();
    }
    
    if (!m_repository->createUser(newUserInfo, passwordHash, salt)) {
        result.success = false;
        result.message = "创建用户失败";
        
        // 记录操作日志：创建失败
        if (m_logService) {
            m_logService->logOperation("system", "user_create", newUserInfo.username, 
                                      "failure", "创建用户失败");
        }
        
        return result;
    }
    
    // 保存密码历史
    m_repository->savePasswordHistory(newUserInfo.userId, passwordHash, salt);
    
    // 记录活动
    UserActivity activity;
    activity.activityId = generateUuid();
    activity.userId = newUserInfo.userId;
    activity.activityType = "create_user";
    activity.description = QString("创建用户: %1").arg(newUserInfo.username);
    activity.timestamp = QDateTime::currentDateTime();
    m_repository->saveActivity(activity);
    
    // 记录操作日志：创建成功
    if (m_logService) {
        m_logService->logOperation(newUserInfo.userId, "user_create", newUserInfo.username,
                                  "success", QString("创建用户成功: %1, 角色: %2")
                                  .arg(newUserInfo.username)
                                  .arg(static_cast<int>(newUserInfo.role)));
    }
    
    // 发布事件
    publishUserInfoChanged(newUserInfo);
    
    result.success = true;
    result.message = "用户创建成功";
    result.data["userId"] = newUserInfo.userId;
    
    qInfo() << "用户创建成功:" << newUserInfo.username;
    return result;
}

UserOperationResult UserService::updateUser(const QString& userId, const UserInfo& userInfo)
{
    QMutexLocker locker(&m_mutex);
    
    UserOperationResult result;
    
    // 检查用户是否存在
    if (!m_repository->userExists(userId)) {
        result.success = false;
        result.message = "用户不存在";
        return result;
    }
    
    // 验证用户信息
    QString errorMessage;
    if (!validateUserInfo(userInfo, errorMessage)) {
        result.success = false;
        result.message = errorMessage;
        return result;
    }
    
    // 更新用户信息
    UserInfo updatedInfo = userInfo;
    updatedInfo.userId = userId; // 确保ID不变
    
    // 获取旧的用户信息用于对比
    UserInfo oldInfo = m_repository->getUserById(userId);
    
    if (!m_repository->updateUser(updatedInfo)) {
        result.success = false;
        result.message = "更新用户失败";
        
        // 记录操作日志：更新失败
        if (m_logService) {
            m_logService->logOperation("system", "user_update", userId,
                                      "failure", "更新用户失败");
        }
        
        return result;
    }
    
    // 记录活动
    UserActivity activity;
    activity.activityId = generateUuid();
    activity.userId = userId;
    activity.activityType = "update_user";
    activity.description = QString("更新用户信息: %1").arg(userInfo.username);
    activity.timestamp = QDateTime::currentDateTime();
    m_repository->saveActivity(activity);
    
    // 记录操作日志：更新成功
    if (m_logService) {
        m_logService->logOperation(userId, "user_update", userInfo.username,
                                  "success", QString("更新用户成功: %1").arg(userInfo.username));
        
        // 如果修改了角色或权限，记录安全日志
        if (oldInfo.role != updatedInfo.role || oldInfo.permissions != updatedInfo.permissions) {
            m_logService->logSecurity("user_permission_changed", LogLevel::Warning, userId,
                                     QString("用户 %1 的权限被修改，角色: %2->%3")
                                     .arg(userInfo.username)
                                     .arg(static_cast<int>(oldInfo.role))
                                     .arg(static_cast<int>(updatedInfo.role)));
        }
    }
    
    // 发布事件
    publishUserInfoChanged(updatedInfo);
    
    result.success = true;
    result.message = "用户更新成功";
    
    qInfo() << "用户更新成功:" << userId;
    return result;
}

UserOperationResult UserService::deleteUser(const QString& userId)
{
    QMutexLocker locker(&m_mutex);
    
    UserOperationResult result;
    
    // 检查用户是否存在
    if (!m_repository->userExists(userId)) {
        result.success = false;
        result.message = "用户不存在";
        return result;
    }
    
    // 获取用户信息用于记录
    UserInfo userInfo = m_repository->getUserById(userId);
    QString username = userInfo.username;
    
    // 删除用户(会级联删除会话和活动记录)
    if (!m_repository->deleteUser(userId)) {
        result.success = false;
        result.message = "删除用户失败";
        
        // 记录操作日志：删除失败
        if (m_logService) {
            m_logService->logOperation(userId, "user_delete", username, 
                                      "failure", "删除用户失败");
        }
        
        return result;
    }
    
    // 记录操作日志：删除成功
    if (m_logService) {
        m_logService->logOperation(userId, "user_delete", username,
                                  "success", QString("删除用户成功: %1").arg(username));
    }
    
    // 记录安全日志：敏感操作
    if (m_logService) {
        m_logService->logSecurity("user_deleted", LogLevel::Warning, userId,
                                 QString("用户 %1 被删除").arg(username));
    }
    
    result.success = true;
    result.message = "用户删除成功";
    
    qInfo() << "用户删除成功:" << username;
    return result;
}

UserOperationResult UserService::changePassword(const QString& userId, const QString& oldPassword, const QString& newPassword)
{
    QMutexLocker locker(&m_mutex);
    
    UserOperationResult result;
    
    // 获取用户信息
    UserInfo userInfo = m_repository->getUserById(userId);
    if (userInfo.userId.isEmpty()) {
        result.success = false;
        result.message = "用户不存在";
        return result;
    }
    
    // 验证旧密码
    QString storedHash, salt;
    if (!m_repository->getPasswordInfo(userInfo.username, storedHash, salt)) {
        result.success = false;
        result.message = "系统错误";
        return result;
    }
    
    if (!verifyPassword(oldPassword, storedHash, salt)) {
        result.success = false;
        result.message = "原密码错误";
        
        // 记录安全日志：密码验证失败
        if (m_logService) {
            m_logService->logSecurity("password_verify_failed", LogLevel::Warning, userId,
                                     QString("用户 %1 修改密码时原密码错误").arg(userInfo.username));
        }
        
        return result;
    }
    
    // 验证新密码强度
    QString errorMessage;
    if (!validatePasswordStrength(newPassword, errorMessage)) {
        result.success = false;
        result.message = errorMessage;
        return result;
    }
    
    // 生成新密码哈希
    QString newSalt = generateSalt();
    QString newHash = hashPassword(newPassword, newSalt);
    
    // 检查是否与历史密码重复
    if (m_repository->isPasswordInHistory(userId, newHash, m_passwordHistoryCount)) {
        result.success = false;
        result.message = QString("新密码不能与最近%1次使用的密码相同").arg(m_passwordHistoryCount);
        return result;
    }
    
    // 保存旧密码到历史
    m_repository->savePasswordHistory(userId, storedHash, salt);
    
    // 更新密码
    if (!m_repository->updatePassword(userId, newHash, newSalt)) {
        result.success = false;
        result.message = "密码更新失败";
        return result;
    }
    
    // 使用户所有会话失效(强制重新登录)
    m_repository->invalidateUserSessions(userId);
    
    // 记录活动
    UserActivity activity;
    activity.activityId = generateUuid();
    activity.userId = userId;
    activity.activityType = "change_password";
    activity.description = "用户修改密码";
    activity.timestamp = QDateTime::currentDateTime();
    m_repository->saveActivity(activity);
    
    // 记录安全日志：密码修改成功
    if (m_logService) {
        m_logService->logSecurity("password_changed", LogLevel::Info, userId,
                                 QString("用户 %1 修改密码成功").arg(userInfo.username));
    }
    
    result.success = true;
    result.message = "密码修改成功,请重新登录";
    
    qInfo() << "用户修改密码:" << userId;
    return result;
}

UserOperationResult UserService::resetPassword(const QString& userId, const QString& newPassword)
{
    QMutexLocker locker(&m_mutex);
    
    UserOperationResult result;
    
    // 检查用户是否存在
    if (!m_repository->userExists(userId)) {
        result.success = false;
        result.message = "用户不存在";
        return result;
    }
    
    // 验证新密码强度
    QString errorMessage;
    if (!validatePasswordStrength(newPassword, errorMessage)) {
        result.success = false;
        result.message = errorMessage;
        return result;
    }
    
    // 生成新密码哈希
    QString newSalt = generateSalt();
    QString newHash = hashPassword(newPassword, newSalt);
    
    // 获取目标用户信息
    UserInfo targetUser = m_repository->getUserById(userId);
    
    // 更新密码
    if (!m_repository->updatePassword(userId, newHash, newSalt)) {
        result.success = false;
        result.message = "密码重置失败";
        
        // 记录安全日志：重置失败
        if (m_logService) {
            m_logService->logSecurity("password_reset_failed", LogLevel::Critical, userId,
                                     QString("管理员重置用户 %1 密码失败").arg(targetUser.username));
        }
        
        return result;
    }
    
    // 使用户所有会话失效
    m_repository->invalidateUserSessions(userId);
    
    // 记录活动
    UserActivity activity;
    activity.activityId = generateUuid();
    activity.userId = userId;
    activity.activityType = "reset_password";
    activity.description = "管理员重置密码";
    activity.timestamp = QDateTime::currentDateTime();
    m_repository->saveActivity(activity);
    
    // 记录安全日志：管理员重置密码（高危操作）
    if (m_logService) {
        m_logService->logSecurity("password_reset", LogLevel::Warning, "system",
                                 QString("管理员重置用户 %1 的密码").arg(targetUser.username));
    }
    
    result.success = true;
    result.message = "密码重置成功";
    
    qInfo() << "密码重置:" << userId;
    return result;
}

UserInfo UserService::getUserInfo(const QString& userId) const
{
    QMutexLocker locker(&m_mutex);
    return m_repository->getUserById(userId);
}

QList<UserInfo> UserService::getAllUsers() const
{
    QMutexLocker locker(&m_mutex);
    return m_repository->getAllUsers();
}

QList<UserInfo> UserService::getUsersByRole(UserRole role) const
{
    QMutexLocker locker(&m_mutex);
    return m_repository->getUsersByRole(role);
}

// ==================== 权限管理 ====================

bool UserService::hasPermission(const QString& userId, Permission permission) const
{
    QMutexLocker locker(&m_mutex);
    
    UserInfo userInfo = m_repository->getUserById(userId);
    if (userInfo.userId.isEmpty() || !userInfo.isActive) {
        return false;
    }
    
    return userInfo.permissions & permission;
}

UserOperationResult UserService::setPermissions(const QString& userId, Permissions permissions)
{
    QMutexLocker locker(&m_mutex);
    
    UserOperationResult result;
    
    if (!m_repository->userExists(userId)) {
        result.success = false;
        result.message = "用户不存在";
        return result;
    }
    
    if (!m_repository->updatePermissions(userId, static_cast<int>(permissions))) {
        result.success = false;
        result.message = "权限更新失败";
        return result;
    }
    
    // 记录活动
    UserActivity activity;
    activity.activityId = generateUuid();
    activity.userId = userId;
    activity.activityType = "update_permissions";
    activity.description = "更新用户权限";
    activity.timestamp = QDateTime::currentDateTime();
    m_repository->saveActivity(activity);
    
    // 发布事件
    publishUserPermissionsChanged(userId, permissions);
    
    result.success = true;
    result.message = "权限更新成功";
    
    qInfo() << "用户权限更新:" << userId;
    return result;
}

UserOperationResult UserService::setUserActive(const QString& userId, bool active)
{
    QMutexLocker locker(&m_mutex);
    
    UserOperationResult result;
    
    if (!m_repository->userExists(userId)) {
        result.success = false;
        result.message = "用户不存在";
        return result;
    }
    
    // 获取用户信息
    UserInfo userInfo = m_repository->getUserById(userId);
    
    if (!m_repository->setUserActive(userId, active)) {
        result.success = false;
        result.message = "状态更新失败";
        
        // 记录操作日志：状态修改失败
        if (m_logService) {
            m_logService->logOperation("system", "user_status_change", userId,
                                      "failure", "状态更新失败");
        }
        
        return result;
    }
    
    // 如果停用用户,使其所有会话失效
    if (!active) {
        m_repository->invalidateUserSessions(userId);
    }
    
    // 记录活动
    UserActivity activity;
    activity.activityId = generateUuid();
    activity.userId = userId;
    activity.activityType = active ? "activate_user" : "deactivate_user";
    activity.description = active ? "激活用户" : "停用用户";
    activity.timestamp = QDateTime::currentDateTime();
    m_repository->saveActivity(activity);
    
    // 记录操作日志 + 安全日志
    if (m_logService) {
        m_logService->logOperation("system", "user_status_change", userInfo.username,
                                  "success", active ? "启用用户" : "禁用用户");
        
        m_logService->logSecurity(active ? "user_enabled" : "user_disabled",
                                 LogLevel::Warning, userId,
                                 QString("用户 %1 被%2").arg(userInfo.username, active ? "启用" : "禁用"));
    }
    
    result.success = true;
    result.message = active ? "用户已激活" : "用户已停用";
    
    qInfo() << "用户状态更新:" << userId << (active ? "激活" : "停用");
    return result;
}

// ==================== 活动日志 ====================

UserOperationResult UserService::logActivity(const UserActivity& activity)
{
    QMutexLocker locker(&m_mutex);
    
    UserOperationResult result;
    
    UserActivity newActivity = activity;
    if (newActivity.activityId.isEmpty()) {
        newActivity.activityId = generateUuid();
    }
    if (newActivity.timestamp.isNull()) {
        newActivity.timestamp = QDateTime::currentDateTime();
    }
    
    if (!m_repository->saveActivity(newActivity)) {
        result.success = false;
        result.message = "记录活动失败";
        return result;
    }
    
    // 发布事件
    emit userActivity(newActivity);
    
    result.success = true;
    result.message = "活动已记录";
    return result;
}

QList<UserActivity> UserService::getUserActivities(const QString& userId, int limit) const
{
    QMutexLocker locker(&m_mutex);
    return m_repository->getActivities(userId, limit);
}

// ==================== 维护操作 ====================

int UserService::cleanupExpiredTokens()
{
    QMutexLocker locker(&m_mutex);
    int count = m_repository->cleanupExpiredSessions();
    qInfo() << "清理过期会话:" << count << "个";
    return count;
}

int UserService::cleanupOldActivities(int daysToKeep)
{
    QMutexLocker locker(&m_mutex);
    int count = m_repository->cleanupOldActivities(daysToKeep);
    qInfo() << "清理旧活动日志:" << count << "条";
    return count;
}

QVariantMap UserService::getUserStatistics() const
{
    QMutexLocker locker(&m_mutex);
    return m_repository->getUserStatistics();
}

QVariantMap UserService::getActivityStatistics(int days) const
{
    QMutexLocker locker(&m_mutex);
    return m_repository->getActivityStatistics(days);
}

// ==================== 私有方法 ====================

QString UserService::generateToken(const QString& userId)
{
    // 使用用户ID + 当前时间戳 + 随机数生成Token
    QString data = QString("%1_%2_%3")
        .arg(userId)
        .arg(QDateTime::currentMSecsSinceEpoch())
        .arg(QRandomGenerator::global()->generate());
    
    QByteArray hash = QCryptographicHash::hash(data.toUtf8(), QCryptographicHash::Sha256);
    return hash.toHex();
}

QString UserService::generateRefreshToken(const QString& userId)
{
    // 生成刷新Token(与访问Token类似但使用不同的数据)
    QString data = QString("REFRESH_%1_%2_%3")
        .arg(userId)
        .arg(QDateTime::currentMSecsSinceEpoch())
        .arg(QRandomGenerator::global()->generate64());
    
    QByteArray hash = QCryptographicHash::hash(data.toUtf8(), QCryptographicHash::Sha256);
    return hash.toHex();
}

QString UserService::hashPassword(const QString& password, const QString& salt) const
{
    QString data = password + salt;
    QByteArray hash = QCryptographicHash::hash(data.toUtf8(), QCryptographicHash::Sha256);
    return hash.toHex();
}

bool UserService::verifyPassword(const QString& password, const QString& passwordHash, const QString& salt) const
{
    QString computed = hashPassword(password, salt);
    return computed == passwordHash;
}

QString UserService::generateSalt() const
{
    // 生成16字节随机盐值
    QByteArray salt;
    for (int i = 0; i < 16; ++i) {
        salt.append(static_cast<char>(QRandomGenerator::global()->generate()));
    }
    return salt.toHex();
}

QString UserService::generateUuid() const
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

bool UserService::validatePasswordStrength(const QString& password, QString& errorMessage) const
{
    if (password.length() < m_minPasswordLength) {
        errorMessage = QString("密码长度不能少于%1位").arg(m_minPasswordLength);
        return false;
    }
    
    if (password.length() > m_maxPasswordLength) {
        errorMessage = QString("密码长度不能超过%1位").arg(m_maxPasswordLength);
        return false;
    }
    
    // 可以添加更多密码复杂度检查
    // 例如: 必须包含大小写字母、数字、特殊字符等
    
    return true;
}

bool UserService::validateUserInfo(const UserInfo& userInfo, QString& errorMessage) const
{
    if (userInfo.username.trimmed().isEmpty()) {
        errorMessage = "用户名不能为空";
        return false;
    }
    
    if (userInfo.username.length() < 3 || userInfo.username.length() > 32) {
        errorMessage = "用户名长度应在3-32个字符之间";
        return false;
    }
    
    // 用户名只能包含字母、数字、下划线
    QRegExp usernameRegex("^[a-zA-Z0-9_]+$");
    if (!usernameRegex.exactMatch(userInfo.username)) {
        errorMessage = "用户名只能包含字母、数字和下划线";
        return false;
    }
    
    // 验证邮箱格式(如果提供)
    if (!userInfo.email.isEmpty()) {
        QRegExp emailRegex("^[\\w.-]+@[\\w.-]+\\.\\w+$");
        if (!emailRegex.exactMatch(userInfo.email)) {
            errorMessage = "邮箱格式不正确";
            return false;
        }
    }
    
    return true;
}

void UserService::logLoginActivity(const QString& userId, bool success, const QString& ipAddress)
{
    UserActivity activity;
    activity.activityId = generateUuid();
    activity.userId = userId;
    activity.activityType = success ? "login_success" : "login_failed";
    activity.description = success ? "登录成功" : "登录失败";
    activity.timestamp = QDateTime::currentDateTime();
    activity.ipAddress = ipAddress;
    
    m_repository->saveActivity(activity);
}

void UserService::publishUserLoggedIn(const UserInfo& userInfo)
{
    if (m_eventBus) {
        // TODO: 创建UserLoggedInEvent并发布
        emit userLoggedIn(userInfo);
    }
}

void UserService::publishUserLoggedOut(const QString& userId)
{
    if (m_eventBus) {
        // TODO: 创建UserLoggedOutEvent并发布
        emit userLoggedOut(userId);
    }
}

void UserService::publishUserInfoChanged(const UserInfo& userInfo)
{
    if (m_eventBus) {
        // TODO: 创建UserInfoChangedEvent并发布
        emit userInfoChanged(userInfo);
    }
}

void UserService::publishUserPermissionsChanged(const QString& userId, Permissions permissions)
{
    if (m_eventBus) {
        // TODO: 创建UserPermissionsChangedEvent并发布
        emit userPermissionsChanged(userId, permissions);
    }
}

void UserService::onCleanupTimer()
{
    // 定期清理过期会话
    int count = cleanupExpiredTokens();
    if (count > 0) {
        qDebug() << "定时清理: 清除" << count << "个过期会话";
    }
}

} // namespace RCS

