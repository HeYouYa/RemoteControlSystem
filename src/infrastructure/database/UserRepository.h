#ifndef RCS_USER_REPOSITORY_H
#define RCS_USER_REPOSITORY_H

#include <QObject>
#include <QString>
#include <QList>
#include <QDateTime>
#include <QVariantMap>
#include <QSqlDatabase>
#include <QMutex>
#include "../../common/interfaces/IUserService.h"

namespace RCS {

/**
 * @brief 用户数据仓储
 * 
 * 负责用户数据的持久化存储,使用独立的users.db数据库。
 * 线程安全,所有数据库操作使用互斥锁保护。
 */
class UserRepository : public QObject
{
    Q_OBJECT
    
public:
    explicit UserRepository(QObject* parent = nullptr);
    ~UserRepository();
    
    /**
     * @brief 初始化数据库
     * @param dbPath 数据库文件路径,默认为"./users.db"
     * @return 成功返回true
     */
    bool initialize(const QString& dbPath = "./users.db");
    
    /**
     * @brief 关闭数据库
     */
    void close();
    
    // ==================== 用户CRUD操作 ====================
    
    /**
     * @brief 创建用户
     * @param userInfo 用户信息
     * @param passwordHash 密码哈希值
     * @param salt 密码盐值
     * @return 成功返回true
     */
    bool createUser(const UserInfo& userInfo, const QString& passwordHash, const QString& salt);
    
    /**
     * @brief 更新用户信息
     * @param userInfo 新的用户信息
     * @return 成功返回true
     */
    bool updateUser(const UserInfo& userInfo);
    
    /**
     * @brief 删除用户
     * @param userId 用户ID
     * @return 成功返回true
     */
    bool deleteUser(const QString& userId);
    
    /**
     * @brief 通过用户ID获取用户信息
     * @param userId 用户ID
     * @return 用户信息,未找到返回空的UserInfo
     */
    UserInfo getUserById(const QString& userId) const;
    
    /**
     * @brief 通过用户名获取用户信息
     * @param username 用户名
     * @return 用户信息,未找到返回空的UserInfo
     */
    UserInfo getUserByUsername(const QString& username) const;
    
    /**
     * @brief 获取所有用户列表
     * @return 用户信息列表
     */
    QList<UserInfo> getAllUsers() const;
    
    /**
     * @brief 按角色获取用户列表
     * @param role 用户角色
     * @return 用户信息列表
     */
    QList<UserInfo> getUsersByRole(UserRole role) const;
    
    /**
     * @brief 检查用户名是否存在
     * @param username 用户名
     * @return 存在返回true
     */
    bool usernameExists(const QString& username) const;
    
    /**
     * @brief 检查用户ID是否存在
     * @param userId 用户ID
     * @return 存在返回true
     */
    bool userExists(const QString& userId) const;
    
    // ==================== 密码管理 ====================
    
    /**
     * @brief 获取用户的密码哈希和盐值
     * @param username 用户名
     * @param outPasswordHash 输出参数:密码哈希
     * @param outSalt 输出参数:盐值
     * @return 成功返回true
     */
    bool getPasswordInfo(const QString& username, QString& outPasswordHash, QString& outSalt) const;
    
    /**
     * @brief 更新用户密码
     * @param userId 用户ID
     * @param newPasswordHash 新密码哈希
     * @param newSalt 新盐值
     * @return 成功返回true
     */
    bool updatePassword(const QString& userId, const QString& newPasswordHash, const QString& newSalt);
    
    /**
     * @brief 保存密码历史记录
     * @param userId 用户ID
     * @param passwordHash 密码哈希
     * @param salt 盐值
     * @return 成功返回true
     */
    bool savePasswordHistory(const QString& userId, const QString& passwordHash, const QString& salt);
    
    /**
     * @brief 检查密码是否在历史记录中
     * @param userId 用户ID
     * @param passwordHash 密码哈希
     * @param checkCount 检查最近N个历史密码,默认5个
     * @return 在历史记录中返回true
     */
    bool isPasswordInHistory(const QString& userId, const QString& passwordHash, int checkCount = 5) const;
    
    // ==================== 用户状态管理 ====================
    
    /**
     * @brief 设置用户激活状态
     * @param userId 用户ID
     * @param active 是否激活
     * @return 成功返回true
     */
    bool setUserActive(const QString& userId, bool active);
    
    /**
     * @brief 更新用户权限
     * @param userId 用户ID
     * @param permissions 权限标志
     * @return 成功返回true
     */
    bool updatePermissions(const QString& userId, int permissions);
    
    /**
     * @brief 更新最后登录时间
     * @param userId 用户ID
     * @return 成功返回true
     */
    bool updateLastLoginTime(const QString& userId);
    
    // ==================== 活动日志 ====================
    
    /**
     * @brief 保存用户活动记录
     * @param activity 用户活动
     * @return 成功返回true
     */
    bool saveActivity(const UserActivity& activity);
    
    /**
     * @brief 获取用户活动记录
     * @param userId 用户ID,空字符串表示获取所有用户的活动
     * @param limit 记录数量限制
     * @return 活动记录列表
     */
    QList<UserActivity> getActivities(const QString& userId = QString(), int limit = 100) const;
    
    /**
     * @brief 按类型获取活动记录
     * @param activityType 活动类型
     * @param limit 记录数量限制
     * @return 活动记录列表
     */
    QList<UserActivity> getActivitiesByType(const QString& activityType, int limit = 100) const;
    
    /**
     * @brief 获取时间范围内的活动记录
     * @param startTime 开始时间
     * @param endTime 结束时间
     * @param userId 用户ID,空字符串表示所有用户
     * @return 活动记录列表
     */
    QList<UserActivity> getActivitiesByTimeRange(
        const QDateTime& startTime, 
        const QDateTime& endTime,
        const QString& userId = QString()
    ) const;
    
    /**
     * @brief 清理旧的活动日志
     * @param daysToKeep 保留最近N天的日志
     * @return 删除的记录数
     */
    int cleanupOldActivities(int daysToKeep = 90);
    
    // ==================== 会话管理 ====================
    
    /**
     * @brief 创建会话
     * @param sessionId 会话ID
     * @param userId 用户ID
     * @param token 访问令牌
     * @param refreshToken 刷新令牌
     * @param expiresAt 过期时间
     * @param ipAddress IP地址
     * @param userAgent 用户代理
     * @return 成功返回true
     */
    bool createSession(
        const QString& sessionId,
        const QString& userId,
        const QString& token,
        const QString& refreshToken,
        const QDateTime& expiresAt,
        const QString& ipAddress = QString(),
        const QString& userAgent = QString()
    );
    
    /**
     * @brief 验证Token
     * @param token 访问令牌
     * @return 有效返回用户ID,无效返回空字符串
     */
    QString validateToken(const QString& token) const;
    
    /**
     * @brief 更新会话最后活动时间
     * @param token 访问令牌
     * @return 成功返回true
     */
    bool updateSessionActivity(const QString& token);
    
    /**
     * @brief 使会话失效
     * @param token 访问令牌
     * @return 成功返回true
     */
    bool invalidateSession(const QString& token);
    
    /**
     * @brief 使用户的所有会话失效
     * @param userId 用户ID
     * @return 失效的会话数
     */
    int invalidateUserSessions(const QString& userId);
    
    /**
     * @brief 清理过期会话
     * @return 清理的会话数
     */
    int cleanupExpiredSessions();
    
    /**
     * @brief 获取用户的活动会话数
     * @param userId 用户ID
     * @return 活动会话数
     */
    int getActiveSessionCount(const QString& userId) const;
    
    // ==================== 统计信息 ====================
    
    /**
     * @brief 获取用户统计信息
     * @return 统计信息的QVariantMap
     */
    QVariantMap getUserStatistics() const;
    
    /**
     * @brief 获取活动统计信息
     * @param days 最近N天
     * @return 统计信息的QVariantMap
     */
    QVariantMap getActivityStatistics(int days = 7) const;
    
private:
    /**
     * @brief 创建数据库表
     * @return 成功返回true
     */
    bool createTables();
    
    /**
     * @brief 生成盐值
     * @return 盐值字符串
     */
    QString generateSalt() const;
    
    /**
     * @brief 创建默认管理员用户
     * @return 成功返回true
     */
    bool createDefaultAdminUser();
    
    /**
     * @brief 从QSqlQuery结果构建UserInfo
     * @param query SQL查询结果
     * @return 用户信息
     */
    UserInfo buildUserInfoFromQuery(const QSqlQuery& query) const;
    
    /**
     * @brief 从QSqlQuery结果构建UserActivity
     * @param query SQL查询结果
     * @return 用户活动
     */
    UserActivity buildUserActivityFromQuery(const QSqlQuery& query) const;
    
    /**
     * @brief 生成UUID
     * @return UUID字符串
     */
    QString generateUuid() const;
    
    QSqlDatabase m_db;                          // 数据库连接
    QString m_connectionName;                   // 连接名称
    mutable QMutex m_mutex;                     // 线程安全锁
    bool m_initialized;                         // 是否已初始化
};

} // namespace RCS

#endif // RCS_USER_REPOSITORY_H

