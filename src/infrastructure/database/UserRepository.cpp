#include "UserRepository.h"
#include <QSqlQuery>
#include <QSqlError>
#include <QSqlRecord>
#include <QVariant>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUuid>
#include <QFile>
#include <QDebug>
#include <QMutexLocker>
#include <QCryptographicHash>
#include <QRandomGenerator>

namespace RCS {

UserRepository::UserRepository(QObject* parent)
    : QObject(parent)
    , m_initialized(false)
{
    // 生成唯一的连接名称
    m_connectionName = QString("UserDB_%1").arg(QUuid::createUuid().toString());
}

UserRepository::~UserRepository()
{
    close();
}

bool UserRepository::initialize(const QString& dbPath)
{
    QMutexLocker locker(&m_mutex);
    
    if (m_initialized) {
        qWarning() << "UserRepository已经初始化";
        return true;
    }
    
    // 创建数据库连接
    m_db = QSqlDatabase::addDatabase("QSQLITE", m_connectionName);
    m_db.setDatabaseName(dbPath);
    
    if (!m_db.open()) {
        qCritical() << "无法打开用户数据库:" << m_db.lastError().text();
        return false;
    }
    
    qInfo() << "用户数据库已打开:" << dbPath;
    
    // 检查是否需要创建表
    QSqlQuery query(m_db);
    query.exec("SELECT name FROM sqlite_master WHERE type='table' AND name='users'");
    
    if (!query.next()) {
        qInfo() << "检测到新数据库,创建表结构...";
        if (!createTables()) {
            qCritical() << "表创建失败";
            m_db.close();
            return false;
        }
        
        // 创建默认管理员用户
        if (!createDefaultAdminUser()) {
            qWarning() << "创建默认管理员用户失败";
        }
    }
    
    m_initialized = true;
    qInfo() << "UserRepository初始化成功";
    return true;
}

void UserRepository::close()
{
    QMutexLocker locker(&m_mutex);
    
    if (m_db.isOpen()) {
        m_db.close();
        qInfo() << "用户数据库已关闭";
    }
    
    QSqlDatabase::removeDatabase(m_connectionName);
    m_initialized = false;
}

bool UserRepository::createTables()
{
    QSqlQuery query(m_db);
    
    // 创建用户表
    QString createUsersTable = R"(
        CREATE TABLE users (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            username TEXT UNIQUE NOT NULL,
            password_hash TEXT NOT NULL,
            salt TEXT NOT NULL,
            display_name TEXT,
            email TEXT,
            role INTEGER NOT NULL DEFAULT 0,
            permissions INTEGER DEFAULT 1,
            is_active INTEGER DEFAULT 1,
            created_at TEXT NOT NULL DEFAULT (datetime('now')),
            last_login_at TEXT,
            metadata TEXT
        )
    )";
    
    if (!query.exec(createUsersTable)) {
        qCritical() << "创建users表失败:" << query.lastError().text();
        return false;
    }
    
    // 创建用户会话表
    QString createSessionsTable = R"(
        CREATE TABLE user_sessions (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            user_id INTEGER NOT NULL,
            session_token TEXT UNIQUE NOT NULL,
            created_at TEXT NOT NULL DEFAULT (datetime('now')),
            expires_at TEXT NOT NULL,
            FOREIGN KEY (user_id) REFERENCES users(id)
        )
    )";
    
    if (!query.exec(createSessionsTable)) {
        qCritical() << "创建user_sessions表失败:" << query.lastError().text();
        return false;
    }
    
    // 创建登录日志表
    QString createLoginLogsTable = R"(
        CREATE TABLE login_logs (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            user_id INTEGER NOT NULL,
            login_time TEXT NOT NULL DEFAULT (datetime('now')),
            ip_address TEXT,
            user_agent TEXT,
            success INTEGER NOT NULL,
            FOREIGN KEY (user_id) REFERENCES users(id)
        )
    )";
    
    if (!query.exec(createLoginLogsTable)) {
        qCritical() << "创建login_logs表失败:" << query.lastError().text();
        return false;
    }
    
    // 创建用户活动表
    QString createActivitiesTable = R"(
        CREATE TABLE user_activities (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            activity_id TEXT UNIQUE NOT NULL,
            user_id TEXT NOT NULL,
            activity_type TEXT NOT NULL,
            description TEXT,
            details TEXT,
            timestamp TEXT NOT NULL DEFAULT (datetime('now')),
            ip_address TEXT,
            user_agent TEXT,
            FOREIGN KEY (user_id) REFERENCES users(id)
        )
    )";
    
    if (!query.exec(createActivitiesTable)) {
        qCritical() << "创建user_activities表失败:" << query.lastError().text();
        return false;
    }
    
    // 创建权限表
    QString createPermissionsTable = R"(
        CREATE TABLE permissions (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            name TEXT UNIQUE NOT NULL,
            description TEXT,
            created_at TEXT NOT NULL DEFAULT (datetime('now'))
        )
    )";
    
    if (!query.exec(createPermissionsTable)) {
        qCritical() << "创建permissions表失败:" << query.lastError().text();
        return false;
    }
    
    qInfo() << "数据库表创建成功";
    return true;
}

QString UserRepository::generateSalt() const
{
    // 生成16字节随机盐值
    QByteArray salt;
    for (int i = 0; i < 16; ++i) {
        salt.append(static_cast<char>(QRandomGenerator::global()->generate()));
    }
    return salt.toHex();
}

bool UserRepository::createDefaultAdminUser()
{
    QSqlQuery query(m_db);
    
    // 创建默认管理员用户 (admin/admin123)
    // 使用与UserService相同的密码哈希算法
    QString salt = generateSalt();
    QString password = "admin123";
    QString passwordHash = QCryptographicHash::hash((password + salt).toUtf8(), QCryptographicHash::Sha256).toHex();
    
    query.prepare(R"(
        INSERT INTO users (username, password_hash, salt, display_name, role, permissions, is_active)
        VALUES (?, ?, ?, ?, ?, ?, ?)
    )");
    
    query.addBindValue("admin");
    query.addBindValue(passwordHash);
    query.addBindValue(salt);
    query.addBindValue("Administrator");
    query.addBindValue(2); // Developer role
    query.addBindValue(15); // All permissions (1+2+4+8)
    query.addBindValue(1); // Active
    
    if (!query.exec()) {
        qCritical() << "创建默认管理员用户失败:" << query.lastError().text();
        return false;
    }
    
    qInfo() << "默认管理员用户创建成功 (admin/admin123)";
    return true;
}

// ==================== 用户CRUD操作 ====================

bool UserRepository::createUser(const UserInfo& userInfo, const QString& passwordHash, const QString& salt)
{
    QMutexLocker locker(&m_mutex);
    
    QSqlQuery query(m_db);
    query.prepare(
        "INSERT INTO users ("
        "  user_id, username, password_hash, salt, display_name, email, "
        "  role, permissions, is_active, created_at, profile"
        ") VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"
    );
    
    query.addBindValue(userInfo.userId);
    query.addBindValue(userInfo.username);
    query.addBindValue(passwordHash);
    query.addBindValue(salt);
    query.addBindValue(userInfo.displayName);
    query.addBindValue(userInfo.email);
    query.addBindValue(static_cast<int>(userInfo.role));
    query.addBindValue(static_cast<int>(userInfo.permissions));
    query.addBindValue(userInfo.isActive ? 1 : 0);
    query.addBindValue(userInfo.createdTime.toString(Qt::ISODate));
    
    // 转换metadata为JSON
    QJsonDocument doc = QJsonDocument::fromVariant(userInfo.metadata);
    query.addBindValue(doc.toJson(QJsonDocument::Compact));
    
    if (!query.exec()) {
        qWarning() << "创建用户失败:" << query.lastError().text();
        return false;
    }
    
    qInfo() << "用户创建成功:" << userInfo.username;
    return true;
}

bool UserRepository::updateUser(const UserInfo& userInfo)
{
    QMutexLocker locker(&m_mutex);
    
    QSqlQuery query(m_db);
    query.prepare(
        "UPDATE users SET "
        "  username = ?, display_name = ?, email = ?, "
        "  role = ?, permissions = ?, is_active = ?, profile = ? "
        "WHERE user_id = ?"
    );
    
    query.addBindValue(userInfo.username);
    query.addBindValue(userInfo.displayName);
    query.addBindValue(userInfo.email);
    query.addBindValue(static_cast<int>(userInfo.role));
    query.addBindValue(static_cast<int>(userInfo.permissions));
    query.addBindValue(userInfo.isActive ? 1 : 0);
    
    QJsonDocument doc = QJsonDocument::fromVariant(userInfo.metadata);
    query.addBindValue(doc.toJson(QJsonDocument::Compact));
    query.addBindValue(userInfo.userId);
    
    if (!query.exec()) {
        qWarning() << "更新用户失败:" << query.lastError().text();
        return false;
    }
    
    qInfo() << "用户更新成功:" << userInfo.userId;
    return true;
}

bool UserRepository::deleteUser(const QString& userId)
{
    QMutexLocker locker(&m_mutex);
    
    QSqlQuery query(m_db);
    query.prepare("DELETE FROM users WHERE user_id = ?");
    query.addBindValue(userId);
    
    if (!query.exec()) {
        qWarning() << "删除用户失败:" << query.lastError().text();
        return false;
    }
    
    qInfo() << "用户删除成功:" << userId;
    return true;
}

UserInfo UserRepository::getUserById(const QString& userId) const
{
    QMutexLocker locker(&m_mutex);
    
    QSqlQuery query(m_db);
    query.prepare("SELECT * FROM users WHERE user_id = ?");
    query.addBindValue(userId);
    
    if (query.exec() && query.next()) {
        return buildUserInfoFromQuery(query);
    }
    
    return UserInfo();
}

UserInfo UserRepository::getUserByUsername(const QString& username) const
{
    QMutexLocker locker(&m_mutex);
    
    QSqlQuery query(m_db);
    query.prepare("SELECT * FROM users WHERE username = ?");
    query.addBindValue(username);
    
    if (query.exec() && query.next()) {
        return buildUserInfoFromQuery(query);
    }
    
    return UserInfo();
}

QList<UserInfo> UserRepository::getAllUsers() const
{
    QMutexLocker locker(&m_mutex);
    
    QList<UserInfo> users;
    QSqlQuery query(m_db);
    
    if (query.exec("SELECT * FROM users ORDER BY created_at DESC")) {
        while (query.next()) {
            users.append(buildUserInfoFromQuery(query));
        }
    }
    
    return users;
}

QList<UserInfo> UserRepository::getUsersByRole(UserRole role) const
{
    QMutexLocker locker(&m_mutex);
    
    QList<UserInfo> users;
    QSqlQuery query(m_db);
    query.prepare("SELECT * FROM users WHERE role = ? ORDER BY created_at DESC");
    query.addBindValue(static_cast<int>(role));
    
    if (query.exec()) {
        while (query.next()) {
            users.append(buildUserInfoFromQuery(query));
        }
    }
    
    return users;
}

bool UserRepository::usernameExists(const QString& username) const
{
    QMutexLocker locker(&m_mutex);
    
    QSqlQuery query(m_db);
    query.prepare("SELECT COUNT(*) FROM users WHERE username = ?");
    query.addBindValue(username);
    
    if (query.exec() && query.next()) {
        return query.value(0).toInt() > 0;
    }
    
    return false;
}

bool UserRepository::userExists(const QString& userId) const
{
    QMutexLocker locker(&m_mutex);
    
    QSqlQuery query(m_db);
    query.prepare("SELECT COUNT(*) FROM users WHERE user_id = ?");
    query.addBindValue(userId);
    
    if (query.exec() && query.next()) {
        return query.value(0).toInt() > 0;
    }
    
    return false;
}

// ==================== 密码管理 ====================

bool UserRepository::getPasswordInfo(const QString& username, QString& outPasswordHash, QString& outSalt) const
{
    QMutexLocker locker(&m_mutex);
    
    QSqlQuery query(m_db);
    query.prepare("SELECT password_hash, salt FROM users WHERE username = ?");
    query.addBindValue(username);
    
    if (query.exec() && query.next()) {
        outPasswordHash = query.value(0).toString();
        outSalt = query.value(1).toString();
        return true;
    }
    
    return false;
}

bool UserRepository::updatePassword(const QString& userId, const QString& newPasswordHash, const QString& newSalt)
{
    QMutexLocker locker(&m_mutex);
    
    QSqlQuery query(m_db);
    query.prepare("UPDATE users SET password_hash = ?, salt = ? WHERE user_id = ?");
    query.addBindValue(newPasswordHash);
    query.addBindValue(newSalt);
    query.addBindValue(userId);
    
    if (!query.exec()) {
        qWarning() << "更新密码失败:" << query.lastError().text();
        return false;
    }
    
    qInfo() << "密码更新成功:" << userId;
    return true;
}

bool UserRepository::savePasswordHistory(const QString& userId, const QString& passwordHash, const QString& salt)
{
    QMutexLocker locker(&m_mutex);
    
    QSqlQuery query(m_db);
    query.prepare(
        "INSERT INTO password_history (user_id, password_hash, salt, changed_at) "
        "VALUES (?, ?, ?, ?)"
    );
    query.addBindValue(userId);
    query.addBindValue(passwordHash);
    query.addBindValue(salt);
    query.addBindValue(QDateTime::currentDateTime().toString(Qt::ISODate));
    
    return query.exec();
}

bool UserRepository::isPasswordInHistory(const QString& userId, const QString& passwordHash, int checkCount) const
{
    QMutexLocker locker(&m_mutex);
    
    QSqlQuery query(m_db);
    query.prepare(
        "SELECT password_hash FROM password_history "
        "WHERE user_id = ? ORDER BY changed_at DESC LIMIT ?"
    );
    query.addBindValue(userId);
    query.addBindValue(checkCount);
    
    if (query.exec()) {
        while (query.next()) {
            if (query.value(0).toString() == passwordHash) {
                return true;
            }
        }
    }
    
    return false;
}

// ==================== 用户状态管理 ====================

bool UserRepository::setUserActive(const QString& userId, bool active)
{
    QMutexLocker locker(&m_mutex);
    
    QSqlQuery query(m_db);
    query.prepare("UPDATE users SET is_active = ? WHERE user_id = ?");
    query.addBindValue(active ? 1 : 0);
    query.addBindValue(userId);
    
    if (!query.exec()) {
        qWarning() << "设置用户状态失败:" << query.lastError().text();
        return false;
    }
    
    qInfo() << "用户状态更新:" << userId << (active ? "激活" : "停用");
    return true;
}

bool UserRepository::updatePermissions(const QString& userId, int permissions)
{
    QMutexLocker locker(&m_mutex);
    
    QSqlQuery query(m_db);
    query.prepare("UPDATE users SET permissions = ? WHERE user_id = ?");
    query.addBindValue(permissions);
    query.addBindValue(userId);
    
    return query.exec();
}

bool UserRepository::updateLastLoginTime(const QString& userId)
{
    QMutexLocker locker(&m_mutex);
    
    QSqlQuery query(m_db);
    query.prepare("UPDATE users SET last_login_at = ? WHERE user_id = ?");
    query.addBindValue(QDateTime::currentDateTime().toString(Qt::ISODate));
    query.addBindValue(userId);
    
    return query.exec();
}

// ==================== 活动日志 ====================

bool UserRepository::saveActivity(const UserActivity& activity)
{
    QMutexLocker locker(&m_mutex);
    
    QSqlQuery query(m_db);
    query.prepare(
        "INSERT INTO user_activities ("
        "  activity_id, user_id, activity_type, description, details, "
        "  timestamp, ip_address, user_agent"
        ") VALUES (?, ?, ?, ?, ?, ?, ?, ?)"
    );
    
    query.addBindValue(activity.activityId);
    query.addBindValue(activity.userId);
    query.addBindValue(activity.activityType);
    query.addBindValue(activity.description);
    
    QJsonDocument doc = QJsonDocument::fromVariant(activity.details);
    query.addBindValue(doc.toJson(QJsonDocument::Compact));
    query.addBindValue(activity.timestamp.toString(Qt::ISODate));
    query.addBindValue(activity.ipAddress);
    query.addBindValue(activity.userAgent);
    
    return query.exec();
}

QList<UserActivity> UserRepository::getActivities(const QString& userId, int limit) const
{
    QMutexLocker locker(&m_mutex);
    
    QList<UserActivity> activities;
    QSqlQuery query(m_db);
    
    if (userId.isEmpty()) {
        query.prepare("SELECT * FROM user_activities ORDER BY timestamp DESC LIMIT ?");
        query.addBindValue(limit);
    } else {
        query.prepare("SELECT * FROM user_activities WHERE user_id = ? ORDER BY timestamp DESC LIMIT ?");
        query.addBindValue(userId);
        query.addBindValue(limit);
    }
    
    if (query.exec()) {
        while (query.next()) {
            activities.append(buildUserActivityFromQuery(query));
        }
    }
    
    return activities;
}

QList<UserActivity> UserRepository::getActivitiesByType(const QString& activityType, int limit) const
{
    QMutexLocker locker(&m_mutex);
    
    QList<UserActivity> activities;
    QSqlQuery query(m_db);
    query.prepare("SELECT * FROM user_activities WHERE activity_type = ? ORDER BY timestamp DESC LIMIT ?");
    query.addBindValue(activityType);
    query.addBindValue(limit);
    
    if (query.exec()) {
        while (query.next()) {
            activities.append(buildUserActivityFromQuery(query));
        }
    }
    
    return activities;
}

QList<UserActivity> UserRepository::getActivitiesByTimeRange(
    const QDateTime& startTime, 
    const QDateTime& endTime,
    const QString& userId) const
{
    QMutexLocker locker(&m_mutex);
    
    QList<UserActivity> activities;
    QSqlQuery query(m_db);
    
    if (userId.isEmpty()) {
        query.prepare(
            "SELECT * FROM user_activities "
            "WHERE timestamp BETWEEN ? AND ? "
            "ORDER BY timestamp DESC"
        );
        query.addBindValue(startTime.toString(Qt::ISODate));
        query.addBindValue(endTime.toString(Qt::ISODate));
    } else {
        query.prepare(
            "SELECT * FROM user_activities "
            "WHERE user_id = ? AND timestamp BETWEEN ? AND ? "
            "ORDER BY timestamp DESC"
        );
        query.addBindValue(userId);
        query.addBindValue(startTime.toString(Qt::ISODate));
        query.addBindValue(endTime.toString(Qt::ISODate));
    }
    
    if (query.exec()) {
        while (query.next()) {
            activities.append(buildUserActivityFromQuery(query));
        }
    }
    
    return activities;
}

int UserRepository::cleanupOldActivities(int daysToKeep)
{
    QMutexLocker locker(&m_mutex);
    
    QDateTime cutoffDate = QDateTime::currentDateTime().addDays(-daysToKeep);
    
    QSqlQuery query(m_db);
    query.prepare("DELETE FROM user_activities WHERE timestamp < ?");
    query.addBindValue(cutoffDate.toString(Qt::ISODate));
    
    if (query.exec()) {
        return query.numRowsAffected();
    }
    
    return 0;
}

// ==================== 会话管理 ====================

bool UserRepository::createSession(
    const QString& sessionId,
    const QString& userId,
    const QString& token,
    const QString& refreshToken,
    const QDateTime& expiresAt,
    const QString& ipAddress,
    const QString& userAgent)
{
    QMutexLocker locker(&m_mutex);
    
    QSqlQuery query(m_db);
    query.prepare(
        "INSERT INTO user_sessions ("
        "  session_token, user_id, created_at, expires_at"
        ") VALUES (?, ?, ?, ?)"
    );
    
    QDateTime now = QDateTime::currentDateTime();
    query.addBindValue(token);
    query.addBindValue(userId);
    query.addBindValue(now);
    query.addBindValue(expiresAt);
    
    if (!query.exec()) {
        qWarning() << "创建会话失败:" << query.lastError().text();
        return false;
    }
    
    qDebug() << "会话创建成功:" << sessionId;
    return true;
}

QString UserRepository::validateToken(const QString& token) const
{
    QMutexLocker locker(&m_mutex);
    
    QSqlQuery query(m_db);
    query.prepare(
        "SELECT user_id FROM user_sessions "
        "WHERE session_token = ? AND expires_at > ?"
    );
    query.addBindValue(token);
    query.addBindValue(QDateTime::currentDateTime().toString(Qt::ISODate));
    
    if (query.exec() && query.next()) {
        return query.value(0).toString();
    }
    
    return QString();
}

bool UserRepository::updateSessionActivity(const QString& token)
{
    QMutexLocker locker(&m_mutex);
    
    QSqlQuery query(m_db);
    query.prepare("UPDATE sessions SET last_activity = ? WHERE token = ?");
    query.addBindValue(QDateTime::currentDateTime().toString(Qt::ISODate));
    query.addBindValue(token);
    
    return query.exec();
}

bool UserRepository::invalidateSession(const QString& token)
{
    QMutexLocker locker(&m_mutex);
    
    QSqlQuery query(m_db);
    query.prepare("UPDATE sessions SET is_valid = 0 WHERE token = ?");
    query.addBindValue(token);
    
    return query.exec();
}

int UserRepository::invalidateUserSessions(const QString& userId)
{
    QMutexLocker locker(&m_mutex);
    
    QSqlQuery query(m_db);
    query.prepare("UPDATE sessions SET is_valid = 0 WHERE user_id = ?");
    query.addBindValue(userId);
    
    if (query.exec()) {
        return query.numRowsAffected();
    }
    
    return 0;
}

int UserRepository::cleanupExpiredSessions()
{
    QMutexLocker locker(&m_mutex);
    
    QSqlQuery query(m_db);
    query.prepare("DELETE FROM sessions WHERE expires_at < ? OR is_valid = 0");
    query.addBindValue(QDateTime::currentDateTime().toString(Qt::ISODate));
    
    if (query.exec()) {
        return query.numRowsAffected();
    }
    
    return 0;
}

int UserRepository::getActiveSessionCount(const QString& userId) const
{
    QMutexLocker locker(&m_mutex);
    
    QSqlQuery query(m_db);
    query.prepare(
        "SELECT COUNT(*) FROM sessions "
        "WHERE user_id = ? AND is_valid = 1 AND expires_at > ?"
    );
    query.addBindValue(userId);
    query.addBindValue(QDateTime::currentDateTime().toString(Qt::ISODate));
    
    if (query.exec() && query.next()) {
        return query.value(0).toInt();
    }
    
    return 0;
}

// ==================== 统计信息 ====================

QVariantMap UserRepository::getUserStatistics() const
{
    QMutexLocker locker(&m_mutex);
    
    QVariantMap stats;
    QSqlQuery query(m_db);
    
    if (query.exec("SELECT * FROM v_user_statistics") && query.next()) {
        stats["totalUsers"] = query.value("total_users").toInt();
        stats["activeUsers"] = query.value("active_users").toInt();
        stats["inactiveUsers"] = query.value("inactive_users").toInt();
        stats["operatorCount"] = query.value("operator_count").toInt();
        stats["engineerCount"] = query.value("engineer_count").toInt();
        stats["developerCount"] = query.value("developer_count").toInt();
    }
    
    return stats;
}

QVariantMap UserRepository::getActivityStatistics(int days) const
{
    QMutexLocker locker(&m_mutex);
    
    QVariantMap stats;
    QDateTime startTime = QDateTime::currentDateTime().addDays(-days);
    
    QSqlQuery query(m_db);
    query.prepare(
        "SELECT activity_type, COUNT(*) as count "
        "FROM user_activities "
        "WHERE timestamp > ? "
        "GROUP BY activity_type"
    );
    query.addBindValue(startTime.toString(Qt::ISODate));
    
    QVariantMap activityCounts;
    if (query.exec()) {
        while (query.next()) {
            activityCounts[query.value(0).toString()] = query.value(1).toInt();
        }
    }
    
    stats["activityCounts"] = activityCounts;
    stats["days"] = days;
    
    return stats;
}

// ==================== 私有辅助方法 ====================

UserInfo UserRepository::buildUserInfoFromQuery(const QSqlQuery& query) const
{
    UserInfo info;
    info.userId = query.value("id").toString();
    info.username = query.value("username").toString();
    info.displayName = query.value("display_name").toString();
    info.email = query.value("email").toString();
    
    int roleValue = query.value("role").toInt();
    info.role = static_cast<UserRole>(roleValue);
    qDebug() << "从数据库加载用户角色:" << info.username << "角色值:" << roleValue << "转换后:" << static_cast<int>(info.role);
    
    info.permissions = static_cast<Permissions>(query.value("permissions").toInt());
    info.isActive = query.value("is_active").toInt() == 1;
    info.createdTime = QDateTime::fromString(query.value("created_at").toString(), Qt::ISODate);
    
    QString lastLoginStr = query.value("last_login_at").toString();
    if (!lastLoginStr.isEmpty()) {
        info.lastLoginTime = QDateTime::fromString(lastLoginStr, Qt::ISODate);
    }
    
    // 解析JSON metadata
    QString metadataJson = query.value("metadata").toString();
    if (!metadataJson.isEmpty()) {
        QJsonDocument doc = QJsonDocument::fromJson(metadataJson.toUtf8());
        if (doc.isObject()) {
            info.metadata = doc.object().toVariantMap();
        }
    }
    
    return info;
}

UserActivity UserRepository::buildUserActivityFromQuery(const QSqlQuery& query) const
{
    UserActivity activity;
    activity.activityId = query.value("activity_id").toString();
    activity.userId = query.value("user_id").toString();
    activity.activityType = query.value("activity_type").toString();
    activity.description = query.value("description").toString();
    activity.timestamp = QDateTime::fromString(query.value("timestamp").toString(), Qt::ISODate);
    activity.ipAddress = query.value("ip_address").toString();
    activity.userAgent = query.value("user_agent").toString();
    
    // 解析JSON details
    QString detailsJson = query.value("details").toString();
    if (!detailsJson.isEmpty()) {
        QJsonDocument doc = QJsonDocument::fromJson(detailsJson.toUtf8());
        if (doc.isObject()) {
            activity.details = doc.object().toVariantMap();
        }
    }
    
    return activity;
}

QString UserRepository::generateUuid() const
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

} // namespace RCS

