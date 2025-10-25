#include "PermissionManager.h"
#include "../../services/user/UserService.h"
#include <QMutexLocker>
#include <QDebug>

namespace RCS {

PermissionManager::PermissionManager(QObject* parent)
    : QObject(parent)
    , m_userService(nullptr)
    , m_initialized(false)
{
    qDebug() << "PermissionManager构造函数开始";
}

PermissionManager::~PermissionManager()
{
}

void PermissionManager::setUserService(UserService* userService)
{
    m_userService = userService;
}

bool PermissionManager::initialize()
{
    qDebug() << "PermissionManager::initialize开始";
    QMutexLocker locker(&m_mutex);
    
    if (m_initialized) {
        qWarning() << "PermissionManager已经初始化";
        return true;
    }
    
    qDebug() << "PermissionManager开始初始化默认权限";
    // 初始化默认权限映射
    initializeDefaultPermissions();
    
    m_initialized = true;
    qInfo() << "PermissionManager初始化成功";
    return true;
}

void PermissionManager::setCurrentUser(const UserInfo& userInfo)
{
    QMutexLocker locker(&m_mutex);
    
    m_currentUser = userInfo;
    emit currentUserChanged(userInfo);
    emit permissionsChanged();
    
    qInfo() << "当前用户设置为:" << userInfo.username << "角色:" << static_cast<int>(userInfo.role);
}

void PermissionManager::clearCurrentUser()
{
    QMutexLocker locker(&m_mutex);
    
    m_currentUser = UserInfo();
    emit currentUserChanged(m_currentUser);
    emit permissionsChanged();
    
    qInfo() << "当前用户已清除";
}

bool PermissionManager::hasPermission(Permission permission) const
{
    QMutexLocker locker(&m_mutex);
    
    if (m_currentUser.userId.isEmpty()) {
        return false;
    }
    
    if (!m_currentUser.isActive) {
        return false;
    }
    
    return m_currentUser.permissions & permission;
}

bool PermissionManager::checkUserPermission(const QString& userId, Permission permission) const
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_userService) {
        return false;
    }
    
    return m_userService->hasPermission(userId, permission);
}

bool PermissionManager::canPerformAction(const QString& action) const
{
    QMutexLocker locker(&m_mutex);
    
    if (m_currentUser.userId.isEmpty()) {
        qWarning() << "未登录,无法执行操作:" << action;
        return false;
    }
    
    if (!m_currentUser.isActive) {
        qWarning() << "用户已停用,无法执行操作:" << action;
        return false;
    }
    
    // 检查操作所需权限
    if (m_actionPermissions.contains(action)) {
        Permission requiredPermission = m_actionPermissions[action];
        if (!(m_currentUser.permissions & requiredPermission)) {
            qWarning() << "权限不足,操作:" << action << "需要权限:" << static_cast<int>(requiredPermission);
            const_cast<PermissionManager*>(this)->emit permissionDenied(action, "权限不足");
            return false;
        }
    }
    
    // 检查操作所需角色
    if (m_actionRoles.contains(action)) {
        UserRole requiredRole = m_actionRoles[action];
        if (static_cast<int>(m_currentUser.role) < static_cast<int>(requiredRole)) {
            qWarning() << "角色不足,操作:" << action << "需要角色:" << static_cast<int>(requiredRole);
            const_cast<PermissionManager*>(this)->emit permissionDenied(action, "角色权限不足");
            return false;
        }
    }
    
    return true;
}

bool PermissionManager::canUserPerformAction(const QString& userId, const QString& action) const
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_userService) {
        return false;
    }
    
    UserInfo userInfo = m_userService->getUserInfo(userId);
    if (userInfo.userId.isEmpty() || !userInfo.isActive) {
        return false;
    }
    
    // 检查操作所需权限
    if (m_actionPermissions.contains(action)) {
        Permission requiredPermission = m_actionPermissions[action];
        if (!(userInfo.permissions & requiredPermission)) {
            return false;
        }
    }
    
    // 检查操作所需角色
    if (m_actionRoles.contains(action)) {
        UserRole requiredRole = m_actionRoles[action];
        if (static_cast<int>(userInfo.role) < static_cast<int>(requiredRole)) {
            return false;
        }
    }
    
    return true;
}

Permissions PermissionManager::getPermissionsByRole(UserRole role) const
{
    switch (role) {
        case UserRole::Operator:
            // 操作人员: 只读 + 执行
            return Permission::Read | Permission::Execute;
            
        case UserRole::Engineer:
            // 工程师: 读写 + 执行
            return Permission::Read | Permission::Write | Permission::Execute;
            
        case UserRole::Developer:
            // 开发人员: 全部权限
            return Permission::All;
            
        default:
            return Permission::None;
    }
}

bool PermissionManager::isAdmin() const
{
    QMutexLocker locker(&m_mutex);
    return m_currentUser.role == UserRole::Developer;
}

bool PermissionManager::isEngineerOrAbove() const
{
    QMutexLocker locker(&m_mutex);
    return static_cast<int>(m_currentUser.role) >= static_cast<int>(UserRole::Engineer);
}

void PermissionManager::registerActionPermission(const QString& action, Permission permission)
{
    QMutexLocker locker(&m_mutex);
    m_actionPermissions[action] = permission;
    qDebug() << "注册操作权限:" << action << "->" << static_cast<int>(permission);
}

void PermissionManager::registerActionRole(const QString& action, UserRole role)
{
    QMutexLocker locker(&m_mutex);
    m_actionRoles[action] = role;
    qDebug() << "注册操作角色:" << action << "->" << static_cast<int>(role);
}

void PermissionManager::initializeDefaultPermissions()
{
    qDebug() << "PermissionManager::initializeDefaultPermissions开始";
    
    // 暂时跳过复杂的权限注册，只做基本初始化
    qDebug() << "PermissionManager::initializeDefaultPermissions完成";
}

} // namespace RCS

