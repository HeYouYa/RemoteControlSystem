#ifndef RCS_USER_SERVICE_H
#define RCS_USER_SERVICE_H

#include "../../common/interfaces/IUserService.h"
#include "../../core/event/EventBus.h"
#include <QObject>
#include <QMap>
#include <QMutex>
#include <QTimer>
#include <memory>

namespace RCS {

// 前向声明
class UserRepository;
class LogService;
class IStateStore;

/**
 * @brief 用户服务
 * 
 * 负责用户管理的业务逻辑,包括:
 * - 用户认证和会话管理
 * - 用户CRUD操作
 * - 密码加密和验证
 * - 用户活动日志记录
 * - 权限管理
 */
class UserService : public IUserService
{
    Q_OBJECT
    
public:
    explicit UserService(QObject* parent = nullptr);
    ~UserService();
    
    // ==================== IService 接口 ====================
    bool initialize() override;
    bool start() override { return true; }
    void stop() override {}
    bool isRunning() const override { return m_initialized; }
    QString getName() const override { return "UserService"; }
    QString getVersion() const override { return "1.0.0"; }
    QVariantMap getStatus() const override;
    
    /**
     * @brief 关闭服务(自定义方法,非IService接口)
     */
    void shutdown();
    
    /**
     * @brief 设置依赖
     */
    void setEventBus(IEventBus* eventBus);
    void setUserRepository(UserRepository* repository);
    void setLogService(LogService* logService);
    void setStateStore(IStateStore* stateStore) { m_stateStore = stateStore; }
    
    // ==================== 认证相关 ====================
    
    LoginResult login(const QString& username, const QString& password) override;
    UserOperationResult logout(const QString& token) override;
    LoginResult refreshToken(const QString& refreshToken) override;
    bool validateToken(const QString& token) const override;
    UserInfo getCurrentUser(const QString& token) const override;
    
    // ==================== 用户管理 ====================
    
    UserOperationResult createUser(const UserInfo& userInfo, const QString& password) override;
    UserOperationResult updateUser(const QString& userId, const UserInfo& userInfo) override;
    UserOperationResult deleteUser(const QString& userId) override;
    UserOperationResult changePassword(const QString& userId, const QString& oldPassword, const QString& newPassword) override;
    UserOperationResult resetPassword(const QString& userId, const QString& newPassword) override;
    
    UserInfo getUserInfo(const QString& userId) const override;
    QList<UserInfo> getAllUsers() const override;
    QList<UserInfo> getUsersByRole(UserRole role) const override;
    
    // ==================== 权限管理 ====================
    
    bool hasPermission(const QString& userId, Permission permission) const override;
    UserOperationResult setPermissions(const QString& userId, Permissions permissions) override;
    UserOperationResult setUserActive(const QString& userId, bool active) override;
    
    // ==================== 活动日志 ====================
    
    UserOperationResult logActivity(const UserActivity& activity) override;
    QList<UserActivity> getUserActivities(const QString& userId, int limit = 100) const override;
    
    // ==================== 维护操作 ====================
    
    int cleanupExpiredTokens() override;
    
    /**
     * @brief 清理旧的活动日志
     * @param daysToKeep 保留最近N天的日志
     * @return 清理的记录数
     */
    int cleanupOldActivities(int daysToKeep = 90);
    
    /**
     * @brief 获取用户统计信息
     * @return 统计信息
     */
    QVariantMap getUserStatistics() const;
    
    /**
     * @brief 获取活动统计信息
     * @param days 最近N天
     * @return 统计信息
     */
    QVariantMap getActivityStatistics(int days = 7) const;

    // ==================== 配置热更 ====================
    bool reloadUserConfigs();
    // 供上层触发一次状态发布（只读快照）
    void requestStatePublish();
    
private:
    /**
     * @brief 生成访问令牌
     * @param userId 用户ID
     * @return Token
     */
    QString generateToken(const QString& userId);
    
    /**
     * @brief 生成刷新令牌
     * @param userId 用户ID
     * @return RefreshToken
     */
    QString generateRefreshToken(const QString& userId);
    
    /**
     * @brief 哈希密码
     * @param password 明文密码
     * @param salt 盐值
     * @return 密码哈希
     */
    QString hashPassword(const QString& password, const QString& salt) const;
    
    /**
     * @brief 验证密码
     * @param password 明文密码
     * @param passwordHash 存储的密码哈希
     * @param salt 盐值
     * @return 是否匹配
     */
    bool verifyPassword(const QString& password, const QString& passwordHash, const QString& salt) const;
    
    /**
     * @brief 生成盐值
     * @return 随机盐值
     */
    QString generateSalt() const;
    
    /**
     * @brief 生成UUID
     * @return UUID字符串
     */
    QString generateUuid() const;
    
    /**
     * @brief 验证密码强度
     * @param password 密码
     * @param errorMessage 错误信息输出
     * @return 是否符合要求
     */
    bool validatePasswordStrength(const QString& password, QString& errorMessage) const;
    
    /**
     * @brief 验证用户信息
     * @param userInfo 用户信息
     * @param errorMessage 错误信息输出
     * @return 是否有效
     */
    bool validateUserInfo(const UserInfo& userInfo, QString& errorMessage) const;
    
    /**
     * @brief 记录登录活动
     * @param userId 用户ID
     * @param success 是否成功
     * @param ipAddress IP地址
     */
    void logLoginActivity(const QString& userId, bool success, const QString& ipAddress = QString());
    
    /**
     * @brief 发布用户事件
     */
    void publishUserLoggedIn(const UserInfo& userInfo);
    void publishUserLoggedOut(const QString& userId);
    void publishUserInfoChanged(const UserInfo& userInfo);
    void publishUserPermissionsChanged(const QString& userId, Permissions permissions);

    void publishState();
    
    /**
     * @brief 定期清理过期会话(定时器回调)
     */
    void onCleanupTimer();
    
    UserRepository* m_repository;                   // 数据仓储
    IEventBus* m_eventBus;                          // 事件总线
    LogService* m_logService;                       // 日志服务
    IStateStore* m_stateStore = nullptr;            // 状态中心
    QTimer* m_cleanupTimer;                         // 清理定时器
    mutable QMutex m_mutex;                         // 线程安全锁
    bool m_initialized;                             // 是否已初始化
    
    // 配置参数
    int m_tokenExpiryHours;                         // Token过期时间(小时)
    int m_refreshTokenExpiryDays;                   // RefreshToken过期时间(天)
    int m_cleanupIntervalMinutes;                   // 清理间隔(分钟)
    int m_passwordHistoryCount;                     // 密码历史检查数量
    int m_minPasswordLength;                        // 最小密码长度
    int m_maxPasswordLength;                        // 最大密码长度
};

} // namespace RCS

#endif // RCS_USER_SERVICE_H

