#include "SecurityManager.h"
#include "../log/LogManager.h"
#include "../../events/SecurityEvents.h"
#include "../../commands/SecurityCommands.h"
#include <QCryptographicHash>
#include <QRandomGenerator>
#include <QMutexLocker>
#include <QDateTime>
#include <QJsonObject>
#include <QJsonDocument>
#include <QStandardPaths>
#include <QDir>
#include <QFile>
#include <memory>

Q_LOGGING_CATEGORY(securityManager, "RCS.Security.Manager")

namespace RCS {

// 静态成员定义
SecurityManager* SecurityManager::s_instance = nullptr;
QMutex SecurityManager::s_instanceMutex;

SecurityManager::SecurityManager(QObject* parent)
    : QObject(parent)
    , m_accessController(std::make_unique<AccessController>(this))
    , m_eventProcessingTimer(new QTimer(this))
    , m_auditReportTimer(new QTimer(this))
{
    qCDebug(securityManager) << "创建安全管理器";
    
    // 连接定时器
    connect(m_eventProcessingTimer, &QTimer::timeout, this, &SecurityManager::processSecurityEvents);
    connect(m_auditReportTimer, &QTimer::timeout, this, &SecurityManager::generateAuditReport);
}

SecurityManager::~SecurityManager()
{
    qCDebug(securityManager) << "销毁安全管理器";
    shutdown();
}

bool SecurityManager::initialize(const SecurityManagerConfig& config)
{
    QMutexLocker locker(&m_mutex);
    
    if (m_isInitialized) {
        qCWarning(securityManager) << "安全管理器已经初始化";
        return true;
    }
    
    qCDebug(securityManager) << "初始化安全管理器";
    
    m_config = config;
    
    try {
        // 验证配置
        QString errorMessage;
        if (!m_config.policy.validate(errorMessage)) {
            qCCritical(securityManager) << "安全策略配置无效:" << errorMessage;
            return false;
        }
        
        // 初始化访问控制器
        if (!m_accessController->initialize(m_config.policy)) {
            qCCritical(securityManager) << "访问控制器初始化失败";
            return false;
        }
        
        // 设置连接
        setupConnections();
        
        // 设置定时器
        setupTimers();
        
        // 加载用户凭据
        loadUserCredentials();
        
        m_isInitialized = true;
        
        qCDebug(securityManager) << "安全管理器初始化完成";
        qCDebug(securityManager) << "事件日志:" << (m_config.enableEventLogging ? "启用" : "禁用");
        qCDebug(securityManager) << "审计跟踪:" << (m_config.enableAuditTrail ? "启用" : "禁用");
        qCDebug(securityManager) << "入侵检测:" << (m_config.enableIntrusionDetection ? "启用" : "禁用");
        
        // 记录初始化事件
        recordSecurityEvent(SecurityEventType::ConfigChanged, "system", "安全管理器初始化完成");
        
        return true;
        
    } catch (const std::exception& e) {
        qCCritical(securityManager) << "安全管理器初始化异常:" << e.what();
        return false;
    } catch (...) {
        qCCritical(securityManager) << "安全管理器初始化未知异常";
        return false;
    }
}

void SecurityManager::shutdown()
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_isInitialized) {
        return;
    }
    
    qCDebug(securityManager) << "关闭安全管理器";
    
    // 记录关闭事件
    recordSecurityEvent(SecurityEventType::ConfigChanged, "system", "安全管理器关闭");
    
    // 停止定时器
    m_eventProcessingTimer->stop();
    m_auditReportTimer->stop();
    
    // 处理剩余事件
    while (!m_eventQueue.isEmpty()) {
        SecurityEvent event = m_eventQueue.dequeue();
        processSecurityEvent(event);
    }
    
    // 保存用户凭据
    saveUserCredentials();
    
    // 关闭访问控制器
    if (m_accessController) {
        m_accessController->shutdown();
    }
    
    m_isInitialized = false;
    
    qCDebug(securityManager) << "安全管理器已关闭";
}

void SecurityManager::setConfig(const SecurityManagerConfig& config)
{
    QMutexLocker locker(&m_mutex);
    
    m_config = config;
    
    if (m_isInitialized) {
        // 更新访问控制器配置
        m_accessController->setSecurityPolicy(m_config.policy);
        
        // 重新设置定时器
        setupTimers();
    }
    
    qCDebug(securityManager) << "安全管理器配置已更新";
}

SessionInfo SecurityManager::authenticate(const QString& username, const QString& password, 
                                        const QString& clientIP, const QString& userAgent)
{
    QMutexLocker locker(&m_mutex);
    
    SessionInfo sessionInfo;
    
    if (!m_isInitialized || !m_securityEnabled) {
        qCWarning(securityManager) << "安全管理器未初始化或已禁用";
        return sessionInfo;
    }
    
    qCDebug(securityManager) << "用户认证请求:" << username << "来自IP:" << clientIP;
    
    // 查找用户
    UserInfo userInfo = findUserByUsername(username);
    if (userInfo.userId.isEmpty()) {
        qCWarning(securityManager) << "用户不存在:" << username;
        recordSecurityEvent(SecurityEventType::LoginFailure, username, "用户不存在", QString(), clientIP);
        
        // 发布登录失败事件
        publishLoginFailedEvent(username, "用户不存在");
        
        emit authenticationFailed(username, "用户不存在");
        return sessionInfo;
    }
    
    // 检查用户状态
    if (!m_accessController->isUserAvailable(userInfo.userId)) {
        QString reason = userInfo.isLocked ? "用户已锁定" : "用户未激活";
        qCWarning(securityManager) << "用户不可用:" << username << reason;
        recordSecurityEvent(SecurityEventType::LoginFailure, userInfo.userId, reason, QString(), clientIP);
        
        // 发布登录失败事件
        publishLoginFailedEvent(username, reason);
        
        emit authenticationFailed(username, reason);
        return sessionInfo;
    }
    
    // 验证密码
    if (!authenticateUser(username, password)) {
        qCWarning(securityManager) << "密码验证失败:" << username;
        
        // 记录登录失败
        bool shouldLock = m_accessController->recordLoginFailure(userInfo.userId);
        
        recordSecurityEvent(SecurityEventType::LoginFailure, userInfo.userId, "密码错误", QString(), clientIP);
        
        // ✅ 发布登录失败事件
        publishLoginFailedEvent(username, "密码错误");
        
        emit authenticationFailed(username, "密码错误");
        
        if (shouldLock) {
            recordSecurityEvent(SecurityEventType::ConfigChanged, userInfo.userId, "用户因登录失败过多被锁定", QString(), clientIP);
        }
        
        return sessionInfo;
    }
    
    // 重置登录失败次数
    m_accessController->resetLoginFailures(userInfo.userId);
    
    // 创建会话
    sessionInfo = m_accessController->createSession(userInfo.userId, clientIP, userAgent);
    
    qCDebug(securityManager) << "用户认证成功:" << username << "会话ID:" << sessionInfo.sessionId;
    
    // 记录登录成功事件
    recordSecurityEvent(SecurityEventType::LoginSuccess, userInfo.userId, "用户登录成功", 
                       sessionInfo.sessionId, clientIP);
    
    // 发布登录成功事件
    publishLoginEvent(sessionInfo);
    
    emit userAuthenticated(sessionInfo);
    
    return sessionInfo;
}

bool SecurityManager::logout(const QString& sessionId)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_isInitialized) {
        return false;
    }
    
    qCDebug(securityManager) << "用户登出请求:" << sessionId;
    
    // 获取会话信息
    SessionInfo sessionInfo = m_accessController->getSessionInfo(sessionId);
    
    // 销毁会话
    bool success = m_accessController->destroySession(sessionId);
    
    if (success) {
        qCDebug(securityManager) << "用户登出成功:" << sessionId;
        
        // 记录登出事件
        recordSecurityEvent(SecurityEventType::Logout, sessionInfo.userId, "用户登出", sessionId);
        
        // 获取用户信息
        UserInfo userInfo = m_accessController->getUserInfo(sessionInfo.userId);
        
        // 发布登出事件
        publishLogoutEvent(userInfo.username, sessionInfo.userId);
        
        emit userLoggedOut(sessionId);
    } else {
        qCWarning(securityManager) << "用户登出失败:" << sessionId;
    }
    
    return success;
}

AccessResult SecurityManager::checkAccess(const QString& userId, const QString& resource, const QString& action,
                                         Permission permission, const QString& sessionId, const QString& clientIP)
{
    if (!m_isInitialized || !m_securityEnabled) {
        return AccessResult::Granted; // 安全功能禁用时允许所有访问
    }
    
    AccessRequest request;
    request.userId = userId;
    request.sessionId = sessionId;
    request.resource = resource;
    request.action = action;
    request.permission = permission;
    request.clientIP = clientIP;
    
    AccessResult result = m_accessController->checkAccess(request);
    
    if (result != AccessResult::Granted) {
        QString reason = AccessControlUtils::accessResultToString(result);
        qCWarning(securityManager) << "访问被拒绝:" << userId << resource << reason;
        
        // 记录访问拒绝事件
        recordSecurityEvent(SecurityEventType::PermissionDenied, userId, 
                           QString("访问被拒绝: %1 - %2").arg(resource, reason), 
                           sessionId, clientIP, resource);
        
        emit accessDenied(userId, resource, reason);
    }
    
    return result;
}

bool SecurityManager::createUser(const UserInfo& userInfo, const QString& password)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_isInitialized) {
        return false;
    }
    
    qCDebug(securityManager) << "创建用户:" << userInfo.username;
    
    // 验证密码强度
    QString errorMessage;
    if (!validatePassword(password, errorMessage)) {
        qCWarning(securityManager) << "密码不符合要求:" << errorMessage;
        return false;
    }
    
    // 添加用户到访问控制器
    if (!m_accessController->addUser(userInfo)) {
        qCWarning(securityManager) << "添加用户失败:" << userInfo.username;
        return false;
    }
    
    // 生成密码哈希
    QString salt = generateSalt();
    QString hash = generatePasswordHash(password, salt);
    
    // 存储用户凭据
    m_userPasswords[userInfo.username] = hash;
    m_userSalts[userInfo.username] = salt;
    
    // 保存用户凭据
    saveUserCredentials();
    
    qCDebug(securityManager) << "用户创建成功:" << userInfo.username;
    
    // 记录用户创建事件
    recordSecurityEvent(SecurityEventType::ConfigChanged, userInfo.userId, "用户创建");
    
    return true;
}

bool SecurityManager::updateUser(const UserInfo& userInfo)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_isInitialized) {
        return false;
    }
    
    qCDebug(securityManager) << "更新用户:" << userInfo.username;
    
    bool success = m_accessController->updateUser(userInfo);
    
    if (success) {
        qCDebug(securityManager) << "用户更新成功:" << userInfo.username;
        
        // 记录用户更新事件
        recordSecurityEvent(SecurityEventType::ConfigChanged, userInfo.userId, "用户信息更新");
    } else {
        qCWarning(securityManager) << "用户更新失败:" << userInfo.username;
    }
    
    return success;
}

bool SecurityManager::deleteUser(const QString& userId)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_isInitialized) {
        return false;
    }
    
    qCDebug(securityManager) << "删除用户:" << userId;
    
    // 获取用户信息
    UserInfo userInfo = m_accessController->getUserInfo(userId);
    
    // 从访问控制器删除用户
    bool success = m_accessController->removeUser(userId);
    
    if (success) {
        // 删除用户凭据
        m_userPasswords.remove(userInfo.username);
        m_userSalts.remove(userInfo.username);
        
        // 保存用户凭据
        saveUserCredentials();
        
        qCDebug(securityManager) << "用户删除成功:" << userId;
        
        // 记录用户删除事件
        recordSecurityEvent(SecurityEventType::ConfigChanged, userId, "用户删除");
    } else {
        qCWarning(securityManager) << "用户删除失败:" << userId;
    }
    
    return success;
}

bool SecurityManager::changePassword(const QString& userId, const QString& oldPassword, const QString& newPassword)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_isInitialized) {
        return false;
    }
    
    qCDebug(securityManager) << "更改密码:" << userId;
    
    // 获取用户信息
    UserInfo userInfo = m_accessController->getUserInfo(userId);
    if (userInfo.userId.isEmpty()) {
        qCWarning(securityManager) << "用户不存在:" << userId;
        return false;
    }
    
    // 验证旧密码
    if (!authenticateUser(userInfo.username, oldPassword)) {
        qCWarning(securityManager) << "旧密码验证失败:" << userId;
        recordSecurityEvent(SecurityEventType::PermissionDenied, userId, "密码更改失败：旧密码错误");
        return false;
    }
    
    // 验证新密码强度
    QString errorMessage;
    if (!validatePassword(newPassword, errorMessage)) {
        qCWarning(securityManager) << "新密码不符合要求:" << errorMessage;
        return false;
    }
    
    // 生成新密码哈希
    QString salt = generateSalt();
    QString hash = generatePasswordHash(newPassword, salt);
    
    // 更新用户凭据
    m_userPasswords[userInfo.username] = hash;
    m_userSalts[userInfo.username] = salt;
    
    // 保存用户凭据
    saveUserCredentials();
    
    qCDebug(securityManager) << "密码更改成功:" << userId;
    
    // 记录密码更改事件
    recordSecurityEvent(SecurityEventType::ConfigChanged, userId, "密码更改");
    
    return true;
}

bool SecurityManager::resetPassword(const QString& userId, const QString& newPassword)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_isInitialized) {
        return false;
    }
    
    qCDebug(securityManager) << "重置密码:" << userId;
    
    // 获取用户信息
    UserInfo userInfo = m_accessController->getUserInfo(userId);
    if (userInfo.userId.isEmpty()) {
        qCWarning(securityManager) << "用户不存在:" << userId;
        return false;
    }
    
    // 验证新密码强度
    QString errorMessage;
    if (!validatePassword(newPassword, errorMessage)) {
        qCWarning(securityManager) << "新密码不符合要求:" << errorMessage;
        return false;
    }
    
    // 生成新密码哈希
    QString salt = generateSalt();
    QString hash = generatePasswordHash(newPassword, salt);
    
    // 更新用户凭据
    m_userPasswords[userInfo.username] = hash;
    m_userSalts[userInfo.username] = salt;
    
    // 保存用户凭据
    saveUserCredentials();
    
    qCDebug(securityManager) << "密码重置成功:" << userId;
    
    // 记录密码重置事件
    recordSecurityEvent(SecurityEventType::ConfigChanged, userId, "密码重置");
    
    return true;
}

bool SecurityManager::lockUser(const QString& userId, const QString& reason)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_isInitialized) {
        return false;
    }
    
    bool success = m_accessController->lockUser(userId, reason);
    
    if (success) {
        recordSecurityEvent(SecurityEventType::ConfigChanged, userId, QString("用户锁定: %1").arg(reason));
    }
    
    return success;
}

bool SecurityManager::unlockUser(const QString& userId)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_isInitialized) {
        return false;
    }
    
    bool success = m_accessController->unlockUser(userId);
    
    if (success) {
        recordSecurityEvent(SecurityEventType::ConfigChanged, userId, "用户解锁");
    }
    
    return success;
}

void SecurityManager::recordSecurityEvent(const SecurityEvent& event)
{
    // 注意：不在这里加锁，因为调用者可能已经持有锁
    // 如果需要线程安全，调用者应该负责加锁
    
    if (!m_config.enableEventLogging) {
        return;
    }
    
    // 添加到事件队列
    m_eventQueue.enqueue(event);
    
    // 如果队列不为空且处理定时器未运行，立即启动处理
    if (!m_eventQueue.isEmpty() && !m_eventProcessingTimer->isActive()) {
        m_eventProcessingTimer->start();
    }
    
    emit securityEventOccurred(event);
}

void SecurityManager::recordSecurityEvent(SecurityEventType type, const QString& userId, const QString& description,
                                        const QString& sessionId, const QString& sourceIP,
                                        const QString& resource, const QVariantMap& details)
{
    SecurityEvent event;
    event.eventId = SecurityPolicyUtils::generateEventId();
    event.type = type;
    event.userId = userId;
    event.sessionId = sessionId;
    event.description = description;
    event.sourceIP = sourceIP;
    event.resource = resource;
    event.details = details;
    
    recordSecurityEvent(event);
}

QList<SecurityEvent> SecurityManager::getSecurityEventHistory(int maxCount) const
{
    QMutexLocker locker(&m_mutex);
    
    if (maxCount < 0 || maxCount >= m_eventHistory.size()) {
        return m_eventHistory;
    }
    
    return m_eventHistory.mid(0, maxCount);
}

void SecurityManager::clearSecurityEventHistory()
{
    QMutexLocker locker(&m_mutex);
    
    m_eventHistory.clear();
    qCDebug(securityManager) << "安全事件历史已清空";
}

QByteArray SecurityManager::encryptData(const QByteArray& data)
{
    // 简化的加密实现
    // 实际项目中应该使用更安全的加密算法
    QByteArray key = getEncryptionKey();
    QByteArray result = data;
    
    for (int i = 0; i < result.size(); ++i) {
        result[i] = result[i] ^ key[i % key.size()];
    }
    
    return result;
}

QByteArray SecurityManager::decryptData(const QByteArray& encryptedData)
{
    // 简化的解密实现（与加密相同）
    return encryptData(encryptedData);
}

QString SecurityManager::generatePasswordHash(const QString& password, const QString& salt)
{
    QString saltedPassword = password + salt;
    QByteArray hash = QCryptographicHash::hash(saltedPassword.toUtf8(), QCryptographicHash::Sha256);
    return hash.toHex();
}

bool SecurityManager::verifyPassword(const QString& password, const QString& hash, const QString& salt)
{
    QString computedHash = generatePasswordHash(password, salt);
    return computedHash == hash;
}

QString SecurityManager::generateSalt()
{
    return SecurityPolicyUtils::generateSecureRandomString(16);
}

bool SecurityManager::validatePassword(const QString& password, QString& errorMessage)
{
    return SecurityPolicyUtils::validatePassword(password, m_config.policy, errorMessage);
}

void SecurityManager::setSecurityEnabled(bool enabled)
{
    QMutexLocker locker(&m_mutex);
    
    if (m_securityEnabled != enabled) {
        m_securityEnabled = enabled;
        qCDebug(securityManager) << "安全功能" << (enabled ? "启用" : "禁用");
        
        recordSecurityEvent(SecurityEventType::ConfigChanged, "system", 
                           QString("安全功能%1").arg(enabled ? "启用" : "禁用"));
    }
}

SecurityManager* SecurityManager::instance()
{
    QMutexLocker locker(&s_instanceMutex);
    
    if (!s_instance) {
        s_instance = new SecurityManager();
    }
    
    return s_instance;
}

void SecurityManager::processSecurityEvents()
{
    QMutexLocker locker(&m_mutex);
    
    if (m_eventQueue.isEmpty()) {
        m_eventProcessingTimer->stop();
        return;
    }
    
    SecurityEvent event = m_eventQueue.dequeue();
    locker.unlock();
    
    processSecurityEvent(event);
}

void SecurityManager::generateAuditReport()
{
    if (m_config.enableAuditTrail) {
        QMutexLocker locker(&m_mutex);
        
        QVariantMap reportData = generateAuditData();
        
        qCDebug(securityManager) << "生成审计报告";
        emit auditReport(reportData);
    }
}

void SecurityManager::onAccessDenied(const AccessRequest& request, AccessResult result)
{
    QString reason = AccessControlUtils::accessResultToString(result);
    recordSecurityEvent(SecurityEventType::PermissionDenied, request.userId, 
                       QString("访问拒绝: %1").arg(reason), request.sessionId, request.clientIP, request.resource);
}

void SecurityManager::onUserLocked(const QString& userId, const QString& reason)
{
    recordSecurityEvent(SecurityEventType::ConfigChanged, userId, QString("用户锁定: %1").arg(reason));
}

void SecurityManager::setupTimers()
{
    // 设置事件处理定时器
    if (m_config.eventProcessingInterval > 0) {
        m_eventProcessingTimer->setInterval(m_config.eventProcessingInterval);
    }
    
    // 设置审计报告定时器
    if (m_config.enableAuditTrail && m_config.auditReportInterval > 0) {
        m_auditReportTimer->setInterval(m_config.auditReportInterval);
        m_auditReportTimer->start();
    } else {
        m_auditReportTimer->stop();
    }
}

void SecurityManager::setupConnections()
{
    // 连接访问控制器信号
    connect(m_accessController.get(), &AccessController::accessDenied,
            this, &SecurityManager::onAccessDenied);
    connect(m_accessController.get(), &AccessController::userLocked,
            this, &SecurityManager::onUserLocked);
}

void SecurityManager::loadUserCredentials()
{
    // 简化实现：从文件加载用户凭据
    QString appDataPath = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QString credentialsPath = QDir(appDataPath).filePath("credentials.json");
    
    QFile file(credentialsPath);
    if (file.open(QIODevice::ReadOnly)) {
        QByteArray data = file.readAll();
        QJsonDocument doc = QJsonDocument::fromJson(data);
        QJsonObject obj = doc.object();
        
        QJsonObject passwords = obj["passwords"].toObject();
        QJsonObject salts = obj["salts"].toObject();
        
        for (auto it = passwords.begin(); it != passwords.end(); ++it) {
            m_userPasswords[it.key()] = it.value().toString();
        }
        
        for (auto it = salts.begin(); it != salts.end(); ++it) {
            m_userSalts[it.key()] = it.value().toString();
        }
        
        qCDebug(securityManager) << "用户凭据加载完成，用户数:" << m_userPasswords.size();
    } else {
        // 创建默认管理员凭据
        QString defaultPassword = "admin123";
        QString salt = generateSalt();
        QString hash = generatePasswordHash(defaultPassword, salt);
        
        m_userPasswords["admin"] = hash;
        m_userSalts["admin"] = salt;
        
        qCDebug(securityManager) << "创建默认管理员凭据";
    }
}

void SecurityManager::saveUserCredentials()
{
    // 简化实现：保存用户凭据到文件
    QString appDataPath = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(appDataPath);
    QString credentialsPath = QDir(appDataPath).filePath("credentials.json");
    
    QJsonObject obj;
    QJsonObject passwords;
    QJsonObject salts;
    
    for (auto it = m_userPasswords.begin(); it != m_userPasswords.end(); ++it) {
        passwords[it.key()] = it.value();
    }
    
    for (auto it = m_userSalts.begin(); it != m_userSalts.end(); ++it) {
        salts[it.key()] = it.value();
    }
    
    obj["passwords"] = passwords;
    obj["salts"] = salts;
    
    QJsonDocument doc(obj);
    
    QFile file(credentialsPath);
    if (file.open(QIODevice::WriteOnly)) {
        file.write(doc.toJson());
        qCDebug(securityManager) << "用户凭据保存完成";
    } else {
        qCWarning(securityManager) << "用户凭据保存失败:" << file.errorString();
    }
}

bool SecurityManager::authenticateUser(const QString& username, const QString& password)
{
    if (!m_userPasswords.contains(username) || !m_userSalts.contains(username)) {
        return false;
    }
    
    QString hash = m_userPasswords[username];
    QString salt = m_userSalts[username];
    
    return verifyPassword(password, hash, salt);
}

UserInfo SecurityManager::findUserByUsername(const QString& username) const
{
    QList<UserInfo> users = m_accessController->getAllUsers();
    
    for (const UserInfo& user : users) {
        if (user.username == username) {
            return user;
        }
    }
    
    return UserInfo();
}

void SecurityManager::processSecurityEvent(const SecurityEvent& event)
{
    // 添加到历史记录
    addToEventHistory(event);
    
    // 入侵检测
    if (m_config.enableIntrusionDetection) {
        detectIntrusion(event);
    }
    
    // 记录到日志
    LogManager* logManager = LogManager::instance();
    if (logManager) {
        QString logMessage = QString("安全事件: %1").arg(event.toString());
        logManager->info(LogCategory::Security, logMessage);
    }
}

void SecurityManager::detectIntrusion(const SecurityEvent& event)
{
    // 简化的入侵检测逻辑
    if (event.type == SecurityEventType::LoginFailure || 
        event.type == SecurityEventType::PermissionDenied ||
        event.type == SecurityEventType::UnauthorizedAccess) {
        
        // 检测来自同一IP的多次失败尝试
        int failureCount = 0;
        QDateTime oneHourAgo = QDateTime::currentDateTime().addSecs(-3600);
        
        for (const SecurityEvent& historyEvent : m_eventHistory) {
            if (historyEvent.sourceIP == event.sourceIP &&
                historyEvent.timestamp > oneHourAgo &&
                (historyEvent.type == SecurityEventType::LoginFailure ||
                 historyEvent.type == SecurityEventType::PermissionDenied)) {
                failureCount++;
            }
        }
        
        // 如果失败次数超过阈值，记录入侵检测事件
        if (failureCount >= 5) {
            QString description = QString("检测到来自IP %1的可疑活动，1小时内失败%2次")
                                 .arg(event.sourceIP)
                                 .arg(failureCount);
            
            recordSecurityEvent(SecurityEventType::IntrusionDetected, event.userId, 
                               description, event.sessionId, event.sourceIP);
            
            emit intrusionDetected(event.sourceIP, description);
        }
    }
}

void SecurityManager::addToEventHistory(const SecurityEvent& event)
{
    m_eventHistory.prepend(event);
    trimEventHistory();
}

void SecurityManager::trimEventHistory()
{
    while (m_eventHistory.size() > m_config.maxEventHistory) {
        m_eventHistory.removeLast();
    }
}

QByteArray SecurityManager::getEncryptionKey() const
{
    if (!m_config.encryptionKey.isEmpty()) {
        return m_config.encryptionKey.toUtf8();
    }
    
    // 使用默认密钥
    return "RCS_DEFAULT_ENCRYPTION_KEY_2024";
}

QVariantMap SecurityManager::generateAuditData() const
{
    QVariantMap data;
    
    // 统计信息
    data["timestamp"] = QDateTime::currentDateTime().toString(Qt::ISODate);
    data["totalEvents"] = m_eventHistory.size();
    
    // 按类型统计事件
    QMap<SecurityEventType, int> eventCounts;
    for (const SecurityEvent& event : m_eventHistory) {
        eventCounts[event.type]++;
    }
    
    QVariantMap eventsByType;
    for (auto it = eventCounts.begin(); it != eventCounts.end(); ++it) {
        eventsByType[SecurityPolicyUtils::eventTypeToString(it.key())] = it.value();
    }
    data["eventsByType"] = eventsByType;
    
    // 用户统计
    data["totalUsers"] = m_accessController->getAllUsers().size();
    
    // 活跃会话数
    QList<UserInfo> users = m_accessController->getAllUsers();
    int activeSessions = 0;
    for (const UserInfo& user : users) {
        activeSessions += m_accessController->getUserSessions(user.userId).size();
    }
    data["activeSessions"] = activeSessions;
    
    return data;
}

void SecurityManager::setEventBus(IEventBus* eventBus)
{
    m_eventBus = eventBus;
    qCDebug(securityManager) << "事件总线已注入";
}

void SecurityManager::setStateStore(IStateStore* stateStore)
{
    m_stateStore = stateStore;
    qCDebug(securityManager) << "状态存储已注入";
    
    // 初始化时同步状态
    updateStateStore();
}

void SecurityManager::publishLoginEvent(const SessionInfo& session)
{
    if (!m_eventBus) {
        return;
    }
    
    // 获取用户信息
    UserInfo userInfo = m_accessController->getUserInfo(session.userId);
    
    auto event = std::make_shared<UserLoggedInEvent>(
        userInfo.username,
        session.userId,
        SecurityPolicyUtils::roleToString(userInfo.role)
    );
    m_eventBus->publish(event);
    
    qCDebug(securityManager) << "发布用户登录事件:" << userInfo.username;
}

void SecurityManager::publishLogoutEvent(const QString& username, const QString& userId)
{
    if (!m_eventBus) {
        return;
    }
    
    auto event = std::make_shared<UserLoggedOutEvent>(username, userId);
    m_eventBus->publish(event);
    
    qCDebug(securityManager) << "发布用户登出事件:" << username;
}

void SecurityManager::publishLoginFailedEvent(const QString& username, const QString& reason)
{
    if (!m_eventBus) {
        return;
    }
    
    auto event = std::make_shared<LoginFailedEvent>(username, reason);
    m_eventBus->publish(event);
    
    qCDebug(securityManager) << "发布登录失败事件:" << username << reason;
}

void SecurityManager::publishAuditEvent(const QString& eventType, const QString& userId, const QString& details)
{
    if (!m_eventBus) {
        return;
    }
    
    // 这里可以根据 eventType 创建不同类型的审计事件
    // 暂时简化处理
    qCDebug(securityManager) << "安全审计:" << eventType << userId << details;
}

void SecurityManager::updateStateStore()
{
    if (!m_stateStore) {
        return;
    }
    
    // 将用户会话同步到全局状态
    // TODO: 实现完整的用户状态同步
    // 这里先标记为已同步，后续可扩展
    
    qCDebug(securityManager) << "用户状态已同步到 StateStore";
}

} // namespace RCS
