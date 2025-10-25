#ifndef RCS_USER_MANAGEMENT_VIEWMODEL_H
#define RCS_USER_MANAGEMENT_VIEWMODEL_H

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>
#include "../common/interfaces/IUserService.h"
#include "../common/types/CoreTypes.h"

namespace RCS {

// 前向声明
class UserService;
class PermissionManager;

/**
 * @brief 用户管理界面ViewModel
 * 
 * 负责用户管理界面的业务逻辑:
 * - 用户列表展示
 * - 用户CRUD操作
 * - 用户状态管理
 * - 登录日志查看
 * - 用户统计信息
 */
class UserManagementViewModel : public QObject
{
    Q_OBJECT
    
    // QML属性
    Q_PROPERTY(QVariantList users READ users NOTIFY usersChanged)
    Q_PROPERTY(QVariantList filteredUsers READ filteredUsers NOTIFY filteredUsersChanged)
    Q_PROPERTY(QVariantList activities READ activities NOTIFY activitiesChanged)
    Q_PROPERTY(int totalUsers READ totalUsers NOTIFY statisticsChanged)
    Q_PROPERTY(int activeUsers READ activeUsers NOTIFY statisticsChanged)
    Q_PROPERTY(int inactiveUsers READ inactiveUsers NOTIFY statisticsChanged)
    Q_PROPERTY(QString filterRole READ filterRole WRITE setFilterRole NOTIFY filterRoleChanged)
    Q_PROPERTY(QString selectedUserId READ selectedUserId WRITE setSelectedUserId NOTIFY selectedUserIdChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)
    Q_PROPERTY(bool isLoading READ isLoading NOTIFY loadingStateChanged)
    Q_PROPERTY(bool canCreateUser READ canCreateUser NOTIFY permissionsChanged)
    Q_PROPERTY(bool canDeleteUser READ canDeleteUser NOTIFY permissionsChanged)
    Q_PROPERTY(bool canEditUser READ canEditUser NOTIFY permissionsChanged)
    
public:
    explicit UserManagementViewModel(QObject* parent = nullptr);
    ~UserManagementViewModel();
    
    /**
     * @brief 设置依赖
     */
    void setUserService(UserService* userService);
    void setPermissionManager(PermissionManager* permissionManager);
    
    // 属性访问器
    QVariantList users() const { return m_users; }
    QVariantList filteredUsers() const { return m_filteredUsers; }
    QVariantList activities() const { return m_activities; }
    int totalUsers() const { return m_totalUsers; }
    int activeUsers() const { return m_activeUsers; }
    int inactiveUsers() const { return m_inactiveUsers; }
    QString filterRole() const { return m_filterRole; }
    QString selectedUserId() const { return m_selectedUserId; }
    QString errorMessage() const { return m_errorMessage; }
    bool isLoading() const { return m_isLoading; }
    bool canCreateUser() const;
    bool canDeleteUser() const;
    bool canEditUser() const;
    
    void setFilterRole(const QString& role);
    void setSelectedUserId(const QString& userId);
    
public slots:
    /**
     * @brief 加载用户列表
     */
    void loadUsers();
    
    /**
     * @brief 刷新用户列表
     */
    void refreshUsers();
    
    /**
     * @brief 创建用户
     * @param userInfo 用户信息(QVariantMap)
     *        必需字段: username, password, displayName, role
     *        可选字段: email, permissions
     */
    void createUser(const QVariantMap& userInfo);
    
    /**
     * @brief 更新用户
     * @param userId 用户ID
     * @param userInfo 新的用户信息
     */
    void updateUser(const QString& userId, const QVariantMap& userInfo);
    
    /**
     * @brief 删除用户
     * @param userId 用户ID
     */
    void deleteUser(const QString& userId);
    
    /**
     * @brief 设置用户激活状态
     * @param userId 用户ID
     * @param active 是否激活
     */
    void setUserActive(const QString& userId, bool active);
    
    /**
     * @brief 重置用户密码
     * @param userId 用户ID
     * @param newPassword 新密码
     */
    void resetPassword(const QString& userId, const QString& newPassword);
    
    /**
     * @brief 设置用户权限
     * @param userId 用户ID
     * @param permissions 权限值
     */
    void setUserPermissions(const QString& userId, int permissions);
    
    /**
     * @brief 加载用户活动日志
     * @param userId 用户ID,空字符串表示加载所有用户的活动
     * @param limit 记录数量限制
     */
    void loadActivities(const QString& userId = QString(), int limit = 100);
    
    /**
     * @brief 获取指定用户的信息
     * @param userId 用户ID
     * @return 用户信息的QVariantMap
     */
    Q_INVOKABLE QVariantMap getUserInfo(const QString& userId);
    
    /**
     * @brief 获取角色列表
     * @return 角色列表
     */
    Q_INVOKABLE QVariantList getRoleList();
    
    /**
     * @brief 获取权限列表
     * @return 权限列表
     */
    Q_INVOKABLE QVariantList getPermissionList();
    
    /**
     * @brief 清除错误消息
     */
    void clearError();
    
    /**
     * @brief 设置搜索文本
     * @param searchText 搜索文本
     */
    Q_INVOKABLE void setSearchText(const QString& searchText);
    
    /**
     * @brief 设置角色筛选
     * @param roleFilter 角色筛选
     */
    Q_INVOKABLE void setRoleFilter(const QString& roleFilter);
    
    /**
     * @brief 设置状态筛选
     * @param statusFilter 状态筛选
     */
    Q_INVOKABLE void setStatusFilter(const QString& statusFilter);
    
    /**
     * @brief 切换用户状态
     * @param userId 用户ID
     */
    Q_INVOKABLE void toggleUserStatus(const QString& userId);
    
    /**
     * @brief 创建用户（简化版本）
     * @param username 用户名
     * @param displayName 显示名称
     * @param password 密码
     * @param role 角色
     * @param isActive 是否激活
     */
    Q_INVOKABLE void createUser(const QString& username, const QString& displayName, 
                               const QString& password, int role, bool isActive);
    
    /**
     * @brief 更新用户（简化版本）
     * @param userId 用户ID
     * @param username 用户名
     * @param displayName 显示名称
     * @param password 密码
     * @param role 角色
     * @param isActive 是否激活
     */
    Q_INVOKABLE void updateUser(const QString& userId, const QString& username, 
                              const QString& displayName, const QString& password, 
                              int role, bool isActive);
    
signals:
    /**
     * @brief 用户列表变化信号
     */
    void usersChanged();
    
    /**
     * @brief 过滤后用户列表变化信号
     */
    void filteredUsersChanged();
    
    /**
     * @brief 活动日志变化信号
     */
    void activitiesChanged();
    
    /**
     * @brief 统计信息变化信号
     */
    void statisticsChanged();
    
    /**
     * @brief 过滤角色变化信号
     */
    void filterRoleChanged();
    
    /**
     * @brief 选中用户变化信号
     */
    void selectedUserIdChanged();
    
    /**
     * @brief 错误消息变化信号
     */
    void errorMessageChanged();
    
    /**
     * @brief 加载状态变化信号
     */
    void loadingStateChanged();
    
    /**
     * @brief 权限变化信号
     */
    void permissionsChanged();
    
    /**
     * @brief 用户状态变化信号
     */
    void userStatusChanged();
    
    /**
     * @brief 操作成功信号
     */
    void operationSucceeded(const QString& message);
    
    /**
     * @brief 操作失败信号
     */
    void operationFailed(const QString& error);
    
    /**
     * @brief 用户创建成功信号
     */
    void userCreated(const QString& userId);
    
    /**
     * @brief 用户更新成功信号
     */
    void userUpdated(const QString& userId);
    
    /**
     * @brief 用户删除成功信号
     */
    void userDeleted(const QString& userId);
    
private:
    /**
     * @brief 转换UserInfo为QVariantMap
     */
    QVariantMap userInfoToVariant(const UserInfo& userInfo) const;
    
    /**
     * @brief 转换QVariantMap为UserInfo
     */
    UserInfo variantToUserInfo(const QVariantMap& variant) const;
    
    /**
     * @brief 转换UserActivity为QVariantMap
     */
    QVariantMap activityToVariant(const UserActivity& activity) const;
    
    /**
     * @brief 设置错误消息
     */
    void setErrorMessage(const QString& message);
    
    /**
     * @brief 设置加载状态
     */
    void setLoadingState(bool loading);
    
    /**
     * @brief 更新统计信息
     */
    void updateStatistics();
    
    /**
     * @brief 角色转字符串
     */
    QString roleToString(UserRole role) const;
    
    /**
     * @brief 字符串转角色
     */
    UserRole stringToRole(const QString& roleStr) const;
    
    /**
     * @brief 应用过滤器
     */
    void applyFilters();
    
    /**
     * @brief 设置错误消息
     */
    void setError(const QString& message);
    
    UserService* m_userService;                     // 用户服务
    PermissionManager* m_permissionManager;         // 权限管理器
    
    // 数据
    QVariantList m_users;                           // 用户列表
    QVariantList m_filteredUsers;                    // 过滤后的用户列表
    QVariantList m_activities;                      // 活动日志列表
    
    // 统计信息
    int m_totalUsers;                               // 总用户数
    int m_activeUsers;                              // 激活用户数
    int m_inactiveUsers;                            // 停用用户数
    
    // UI状态
    QString m_filterRole;                           // 过滤角色
    QString m_searchText;                           // 搜索文本
    QString m_roleFilter;                           // 角色筛选
    QString m_statusFilter;                         // 状态筛选
    QString m_selectedUserId;                       // 选中的用户ID
    QString m_errorMessage;                         // 错误消息
    bool m_isLoading;                               // 是否正在加载
};

} // namespace RCS

#endif // RCS_USER_MANAGEMENT_VIEWMODEL_H

