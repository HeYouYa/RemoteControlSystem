#ifndef RCS_PERMISSION_MANAGER_H
#define RCS_PERMISSION_MANAGER_H

#include <QObject>
#include <QString>
#include <QMap>
#include <QMutex>
#include "../../common/interfaces/IUserService.h"
#include "../../common/types/CoreTypes.h"

namespace RCS {

// 前向声明
class UserService;

/**
 * @brief 权限管理器
 * 
 * 负责系统级权限管理:
 * - 权限验证
 * - 角色权限映射
 * - 资源访问控制
 * - 操作权限检查
 */
class PermissionManager : public QObject
{
    Q_OBJECT
    
public:
    explicit PermissionManager(QObject* parent = nullptr);
    ~PermissionManager();
    
    /**
     * @brief 初始化
     */
    bool initialize();
    
    /**
     * @brief 设置UserService依赖
     */
    void setUserService(UserService* userService);
    
    /**
     * @brief 设置当前用户
     * @param userInfo 用户信息
     */
    void setCurrentUser(const UserInfo& userInfo);
    
    /**
     * @brief 清除当前用户
     */
    void clearCurrentUser();
    
    /**
     * @brief 获取当前用户
     */
    UserInfo getCurrentUser() const { return m_currentUser; }
    
    /**
     * @brief 检查当前用户是否有指定权限
     * @param permission 权限
     * @return 有权限返回true
     */
    bool hasPermission(Permission permission) const;
    
    /**
     * @brief 检查指定用户是否有权限
     * @param userId 用户ID
     * @param permission 权限
     * @return 有权限返回true
     */
    bool checkUserPermission(const QString& userId, Permission permission) const;
    
    /**
     * @brief 检查当前用户是否可以执行指定操作
     * @param action 操作名称
     * @return 可以执行返回true
     */
    bool canPerformAction(const QString& action) const;
    
    /**
     * @brief 检查指定用户是否可以执行指定操作
     * @param userId 用户ID
     * @param action 操作名称
     * @return 可以执行返回true
     */
    bool canUserPerformAction(const QString& userId, const QString& action) const;
    
    /**
     * @brief 根据角色获取默认权限
     * @param role 用户角色
     * @return 权限集合
     */
    Permissions getPermissionsByRole(UserRole role) const;
    
    /**
     * @brief 检查当前用户是否是管理员
     */
    bool isAdmin() const;
    
    /**
     * @brief 检查当前用户是否是工程师或更高级别
     */
    bool isEngineerOrAbove() const;
    
    /**
     * @brief 检查当前用户是否已登录
     */
    bool isLoggedIn() const { return !m_currentUser.userId.isEmpty(); }
    
    /**
     * @brief 获取当前用户的角色
     */
    UserRole getCurrentRole() const { return m_currentUser.role; }
    
    /**
     * @brief 获取当前用户的权限
     */
    Permissions getCurrentPermissions() const { 
        return m_currentUser.permissions;
    }
    
    /**
     * @brief 注册操作所需权限
     * @param action 操作名称
     * @param permission 所需权限
     */
    void registerActionPermission(const QString& action, Permission permission);
    
    /**
     * @brief 注册操作所需角色
     * @param action 操作名称
     * @param role 所需角色
     */
    void registerActionRole(const QString& action, UserRole role);
    
signals:
    /**
     * @brief 当前用户变化信号
     */
    void currentUserChanged(const UserInfo& userInfo);
    
    /**
     * @brief 权限变化信号
     */
    void permissionsChanged();
    
    /**
     * @brief 权限被拒绝信号
     */
    void permissionDenied(const QString& action, const QString& reason);
    
private:
    /**
     * @brief 初始化默认权限映射
     */
    void initializeDefaultPermissions();
    
    UserService* m_userService;                                 // 用户服务
    UserInfo m_currentUser;                                     // 当前用户
    QMap<QString, Permission> m_actionPermissions;              // 操作-权限映射
    QMap<QString, UserRole> m_actionRoles;                      // 操作-角色映射
    mutable QMutex m_mutex;                                     // 线程安全锁
    bool m_initialized;                                         // 是否已初始化
};

} // namespace RCS

#endif // RCS_PERMISSION_MANAGER_H

