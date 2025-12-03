#ifndef RCS_USER_SERVICE_H
#define RCS_USER_SERVICE_H

#include "../../common/base/BaseService.h"
#include "../../common/types/CoreTypes.h"
#include "../../common/types/UserTypes.h"
#include <QObject>
#include <QMap>
#include <QMutex>
#include <QTimer>
#include <QDateTime>
#include <memory>

namespace RCS {

// 前向声明
class UserRepository;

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
class UserService : public BaseService
{
    Q_OBJECT
    
public:
    explicit UserService(QObject* parent = nullptr);
    ~UserService();
    
    /**
     * @brief 设置用户仓储依赖（UserService 特有）
     */
    void setUserRepository(UserRepository* repository);
    
    // ==================== 认证相关 ====================
    
    /**
     * @brief 用户登录
     * @param username 用户名
     * @param password 密码
     * @return 登录结果
     */
    LoginResult login(const QString& username, const QString& password);
    
    /**
     * @brief 用户登录（不发布事件）
     * 用于LoginViewModel需要先设置角色再发布事件的场景
     * @param username 用户名
     * @param password 密码
     * @return 登录结果
     */
    LoginResult loginWithoutEvent(const QString& username, const QString& password);
    
    /**
     * @brief 发布登录事件
     * 用于LoginViewModel设置角色后手动发布事件
     * @param userInfo 用户信息（包含正确的角色）
     */
    void publishLoginEvent(const UserInfo& userInfo);
    
    /**
     * @brief 用户登出
     * @param userId 用户ID
     * @return 操作结果
     */
    UserOperationResult logout(const QString& userId);
    
    // ==================== 用户管理 ====================
    
    /**
     * @brief 创建用户
     * @param userInfo 用户信息
     * @param password 密码
     * @return 操作结果
     */
    UserOperationResult createUser(const UserInfo& userInfo, const QString& password);
    
    /**
     * @brief 更新用户信息
     * @param userId 用户ID
     * @param userInfo 新的用户信息
     * @return 操作结果
     */
    UserOperationResult updateUser(const QString& userId, const UserInfo& userInfo);
    
    /**
     * @brief 删除用户
     * @param userId 用户ID
     * @return 操作结果
     */
    UserOperationResult deleteUser(const QString& userId);
    
    /**
     * @brief 修改密码
     * @param userId 用户ID
     * @param oldPassword 旧密码
     * @param newPassword 新密码
     * @return 操作结果
     */
    UserOperationResult changePassword(const QString& userId, const QString& oldPassword, const QString& newPassword);
    
    /**
     * @brief 重置密码
     * @param userId 用户ID
     * @param newPassword 新密码
     * @return 操作结果
     */
    UserOperationResult resetPassword(const QString& userId, const QString& newPassword);
    
    /**
     * @brief 获取用户信息
     * @param userId 用户ID
     * @return 用户信息
     */
    UserInfo getUserInfo(const QString& userId) const;
    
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
    
    // ==================== 权限管理 ====================
    
    /**
     * @brief 检查权限
     * @param userId 用户ID
     * @param permission 权限
     * @return 是否有权限
     */
    bool hasPermission(const QString& userId, Permission permission) const;
    
    /**
     * @brief 设置用户权限
     * @param userId 用户ID
     * @param permissions 权限
     * @return 操作结果
     */
    UserOperationResult setPermissions(const QString& userId, Permissions permissions);
    
    /**
     * @brief 激活/停用用户
     * @param userId 用户ID
     * @param active 是否激活
     * @return 操作结果
     */
    UserOperationResult setUserActive(const QString& userId, bool active);
    
    // ==================== 活动日志 ====================
    
    /**
     * @brief 记录用户活动
     * @param activity 用户活动
     * @return 操作结果
     */
    UserOperationResult logActivity(const UserActivity& activity);
    
    /**
     * @brief 获取用户活动记录
     * @param userId 用户ID
     * @param limit 记录数量限制
     * @return 活动记录列表
     */
    QList<UserActivity> getUserActivities(const QString& userId, int limit = 100) const;
    
    // ==================== 维护操作 ====================
    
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
    
    /**
     * @brief 重新加载用户配置
     * @return 是否成功
     */
    bool reloadUserConfigs();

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

protected:
    // ========== 实现 BaseService 的虚函数 ==========
    
    /**
     * @brief 初始化服务
     * 创建定时器、注册事件监听
     */
    bool doInitialize() override;
    
    /**
     * @brief 启动服务（可选）
     * 用户服务在初始化后即可使用
     */
    bool doStart() override { return true; }
    
    /**
     * @brief 停止服务
     * 清理所有活动会话
     */
    void doStop() override;
    
    /**
     * @brief 关闭服务
     * 停止定时器、关闭数据库连接
     */
    void doShutdown() override;
    
private:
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
     */
    void logLoginActivity(const QString& userId, bool success);
    
    /**
     * @brief 发布用户事件
     */
    void publishUserLoggedIn(const UserInfo& userInfo);
    void publishUserLoggedOut(const QString& userId);
    void publishUserInfoChanged(const UserInfo& userInfo);
    void publishUserPermissionsChanged(const QString& userId, Permissions permissions);
    
    /**
     * @brief 定期清理过期会话(定时器回调)
     */
    void onCleanupTimer();
    
    // ==================== 成员变量 ====================
    UserRepository* m_repository;                   // 数据仓储
    QTimer* m_cleanupTimer;                         // 清理定时器
    mutable QMutex m_mutex;                         // 线程安全锁
    
    // 配置参数
    int m_cleanupIntervalMinutes;                   // 清理间隔(分钟)
    int m_passwordHistoryCount;                     // 密码历史检查数量
    int m_minPasswordLength;                        // 最小密码长度
    int m_maxPasswordLength;                        // 最大密码长度
};

} // namespace RCS

#endif // RCS_USER_SERVICE_H

