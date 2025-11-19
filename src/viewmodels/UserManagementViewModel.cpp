#include "UserManagementViewModel.h"
#include "../services/user/UserService.h"
#include "../application/security/PermissionManager.h"
#include <QDebug>

namespace RCS {

UserManagementViewModel::UserManagementViewModel(QObject* parent)
    : QObject(parent)
    , m_userService(nullptr)
    , m_permissionManager(nullptr)
    , m_totalUsers(0)
    , m_activeUsers(0)
    , m_inactiveUsers(0)
    , m_isLoading(false)
{
}

UserManagementViewModel::~UserManagementViewModel()
{
}

void UserManagementViewModel::setUserService(UserService* userService)
{
    m_userService = userService;
    
    if (m_userService) {
        // 连接UserService信号
        connect(m_userService, &UserService::userInfoChanged, this, [this](const UserInfo&) {
            refreshUsers();
        });
    }
}

void UserManagementViewModel::setPermissionManager(PermissionManager* permissionManager)
{
    m_permissionManager = permissionManager;
    
    if (m_permissionManager) {
        // 连接权限变化信号
        connect(m_permissionManager, &PermissionManager::permissionsChanged, 
                this, &UserManagementViewModel::permissionsChanged);
    }
}

void UserManagementViewModel::setFilterRole(const QString& role)
{
    if (m_filterRole != role) {
        m_filterRole = role;
        emit filterRoleChanged();
        loadUsers(); // 重新加载过滤后的用户
    }
}

void UserManagementViewModel::setSelectedUserId(const QString& userId)
{
    if (m_selectedUserId != userId) {
        m_selectedUserId = userId;
        emit selectedUserIdChanged();
        
        // 加载该用户的活动日志
        if (!userId.isEmpty()) {
            loadActivities(userId);
        }
    }
}

bool UserManagementViewModel::canCreateUser() const
{
    if (!m_permissionManager) {
        return false;
    }
    return m_permissionManager->canPerformAction("user.create");
}

bool UserManagementViewModel::canDeleteUser() const
{
    if (!m_permissionManager) {
        return false;
    }
    return m_permissionManager->canPerformAction("user.delete");
}

bool UserManagementViewModel::canEditUser() const
{
    if (!m_permissionManager) {
        return false;
    }
    return m_permissionManager->canPerformAction("user.update");
}

void UserManagementViewModel::loadUsers()
{
    if (!m_userService) {
        setErrorMessage("用户服务未初始化");
        return;
    }
    
    setLoadingState(true);
    clearError();
    
    QList<UserInfo> userList;
    
    // 根据过滤条件加载
    if (m_filterRole.isEmpty() || m_filterRole == "全部") {
        userList = m_userService->getAllUsers();
    } else {
        UserRole role = stringToRole(m_filterRole);
        userList = m_userService->getUsersByRole(role);
    }
    
    // 转换为QVariantList
    m_users.clear();
    for (const UserInfo& userInfo : userList) {
        m_users.append(userInfoToVariant(userInfo));
    }
    
    // 更新统计信息
    updateStatistics();
    
    // 应用过滤器
    applyFilters();
    
    setLoadingState(false);
    emit usersChanged();
    
    qInfo() << "用户列表加载完成,共" << userList.size() << "个用户";
}

void UserManagementViewModel::refreshUsers()
{
    loadUsers();
}

void UserManagementViewModel::createUser(const QVariantMap& userInfo)
{
    if (!m_userService) {
        setErrorMessage("用户服务未初始化");
        emit operationFailed(m_errorMessage);
        return;
    }
    
    if (!canCreateUser()) {
        setErrorMessage("权限不足,无法创建用户");
        emit operationFailed(m_errorMessage);
        return;
    }
    
    clearError();
    
    // 构建UserInfo
    UserInfo newUserInfo = variantToUserInfo(userInfo);
    QString password = userInfo.value("password").toString();
    
    if (password.isEmpty()) {
        setErrorMessage("密码不能为空");
        emit operationFailed(m_errorMessage);
        return;
    }
    
    // 调用UserService创建用户
    UserOperationResult result = m_userService->createUser(newUserInfo, password);
    
    if (result.success) {
        QString userId = result.data.value("userId").toString();
        emit userCreated(userId);
        emit operationSucceeded(result.message);
        refreshUsers();
        qInfo() << "用户创建成功:" << newUserInfo.username;
    } else {
        setErrorMessage(result.message);
        emit operationFailed(result.message);
        qWarning() << "用户创建失败:" << result.message;
    }
}

void UserManagementViewModel::updateUser(const QString& userId, const QVariantMap& userInfo)
{
    if (!m_userService) {
        setErrorMessage("用户服务未初始化");
        emit operationFailed(m_errorMessage);
        return;
    }
    
    if (!canEditUser()) {
        setErrorMessage("权限不足,无法编辑用户");
        emit operationFailed(m_errorMessage);
        return;
    }
    
    clearError();
    
    // 构建UserInfo
    UserInfo updatedInfo = variantToUserInfo(userInfo);
    
    // 调用UserService更新用户
    UserOperationResult result = m_userService->updateUser(userId, updatedInfo);
    
    if (result.success) {
        emit userUpdated(userId);
        emit operationSucceeded(result.message);
        refreshUsers();
        qInfo() << "用户更新成功:" << userId;
    } else {
        setErrorMessage(result.message);
        emit operationFailed(result.message);
        qWarning() << "用户更新失败:" << result.message;
    }
}

void UserManagementViewModel::deleteUser(const QString& userId)
{
    if (!m_userService) {
        setErrorMessage("用户服务未初始化");
        emit operationFailed(m_errorMessage);
        return;
    }
    
    if (!canDeleteUser()) {
        setErrorMessage("权限不足,无法删除用户");
        emit operationFailed(m_errorMessage);
        return;
    }
    
    clearError();
    
    // 调用UserService删除用户
    UserOperationResult result = m_userService->deleteUser(userId);
    
    if (result.success) {
        emit userDeleted(userId);
        emit operationSucceeded(result.message);
        refreshUsers();
        qInfo() << "用户删除成功:" << userId;
    } else {
        setErrorMessage(result.message);
        emit operationFailed(result.message);
        qWarning() << "用户删除失败:" << result.message;
    }
}

void UserManagementViewModel::setUserActive(const QString& userId, bool active)
{
    if (!m_userService) {
        setErrorMessage("用户服务未初始化");
        emit operationFailed(m_errorMessage);
        return;
    }
    
    clearError();
    
    UserOperationResult result = m_userService->setUserActive(userId, active);
    
    if (result.success) {
        emit operationSucceeded(result.message);
        refreshUsers();
        qInfo() << "用户状态更新成功:" << userId << (active ? "激活" : "停用");
    } else {
        setErrorMessage(result.message);
        emit operationFailed(result.message);
    }
}

void UserManagementViewModel::resetPassword(const QString& userId, const QString& newPassword)
{
    if (!m_userService) {
        setErrorMessage("用户服务未初始化");
        emit operationFailed(m_errorMessage);
        return;
    }
    
    if (!m_permissionManager || !m_permissionManager->canPerformAction("user.resetPassword")) {
        setErrorMessage("权限不足,无法重置密码");
        emit operationFailed(m_errorMessage);
        return;
    }
    
    clearError();
    
    UserOperationResult result = m_userService->resetPassword(userId, newPassword);
    
    if (result.success) {
        emit operationSucceeded(result.message);
        qInfo() << "密码重置成功:" << userId;
    } else {
        setErrorMessage(result.message);
        emit operationFailed(result.message);
    }
}

void UserManagementViewModel::setUserPermissions(const QString& userId, int permissions)
{
    if (!m_userService) {
        setErrorMessage("用户服务未初始化");
        emit operationFailed(m_errorMessage);
        return;
    }
    
    clearError();
    
    UserOperationResult result = m_userService->setPermissions(userId, static_cast<Permissions>(permissions));
    
    if (result.success) {
        emit operationSucceeded(result.message);
        refreshUsers();
        qInfo() << "用户权限更新成功:" << userId;
    } else {
        setErrorMessage(result.message);
        emit operationFailed(result.message);
    }
}

void UserManagementViewModel::loadActivities(const QString& userId, int limit)
{
    if (!m_userService) {
        setErrorMessage("用户服务未初始化");
        return;
    }
    
    setLoadingState(true);
    
    QList<UserActivity> activityList = m_userService->getUserActivities(userId, limit);
    
    // 转换为QVariantList，只包含登录相关的活动
    m_activities.clear();
    for (const UserActivity& activity : activityList) {
        // 只显示登录相关的活动
        if (activity.activityType == "login_success" || activity.activityType == "login_failed") {
            m_activities.append(activityToVariant(activity));
        }
    }
    
    setLoadingState(false);
    emit activitiesChanged();
    
    qInfo() << "活动日志加载完成,共" << m_activities.size() << "条（总活动" << activityList.size() << "条）";
}

QVariantMap UserManagementViewModel::getUserInfo(const QString& userId)
{
    if (!m_userService) {
        return QVariantMap();
    }
    
    UserInfo userInfo = m_userService->getUserInfo(userId);
    return userInfoToVariant(userInfo);
}

QVariantList UserManagementViewModel::getRoleList()
{
    QVariantList roles;
    
    QVariantMap operatorRole;
    operatorRole["value"] = static_cast<int>(UserRole::Operator);
    operatorRole["name"] = "操作人员";
    operatorRole["description"] = "基础操作权限";
    roles.append(operatorRole);
    
    QVariantMap engineerRole;
    engineerRole["value"] = static_cast<int>(UserRole::Engineer);
    engineerRole["name"] = "工程师";
    engineerRole["description"] = "中级权限,可配置设备";
    roles.append(engineerRole);
    
    QVariantMap developerRole;
    developerRole["value"] = static_cast<int>(UserRole::Developer);
    developerRole["name"] = "开发人员";
    developerRole["description"] = "完全权限,可管理用户和系统";
    roles.append(developerRole);
    
    return roles;
}

QVariantList UserManagementViewModel::getPermissionList()
{
    QVariantList permissions;
    
    QVariantMap read;
    read["value"] = static_cast<int>(Permission::Read);
    read["name"] = "只读";
    read["description"] = "查看信息";
    permissions.append(read);
    
    QVariantMap write;
    write["value"] = static_cast<int>(Permission::Write);
    write["name"] = "写入";
    write["description"] = "修改配置";
    permissions.append(write);
    
    QVariantMap execute;
    execute["value"] = static_cast<int>(Permission::Execute);
    execute["name"] = "执行";
    execute["description"] = "控制设备";
    permissions.append(execute);
    
    QVariantMap admin;
    admin["value"] = static_cast<int>(Permission::Admin);
    admin["name"] = "管理";
    admin["description"] = "系统管理";
    permissions.append(admin);
    
    return permissions;
}

void UserManagementViewModel::clearError()
{
    if (!m_errorMessage.isEmpty()) {
        m_errorMessage.clear();
        emit errorMessageChanged();
    }
}

void UserManagementViewModel::setSearchText(const QString& searchText)
{
    if (m_searchText != searchText) {
        m_searchText = searchText;
        applyFilters();
    }
}

void UserManagementViewModel::setRoleFilter(const QString& roleFilter)
{
    if (m_roleFilter != roleFilter) {
        m_roleFilter = roleFilter;
        applyFilters();
    }
}

void UserManagementViewModel::setStatusFilter(const QString& statusFilter)
{
    if (m_statusFilter != statusFilter) {
        m_statusFilter = statusFilter;
        applyFilters();
    }
}

void UserManagementViewModel::toggleUserStatus(const QString& userId)
{
    if (!m_userService) {
        setError("用户服务未初始化");
        return;
    }
    
    // 查找用户
    UserInfo userInfo;
    for (const auto& user : m_users) {
        QVariantMap userMap = user.toMap();
        if (userMap["userId"].toString() == userId) {
            userInfo = variantToUserInfo(userMap);
            break;
        }
    }
    
    if (userInfo.userId.isEmpty()) {
        setError("用户不存在");
        return;
    }
    
    // 切换状态
    userInfo.isActive = !userInfo.isActive;
    
    // 更新用户
    UserOperationResult result = m_userService->updateUser(userInfo.userId, userInfo);
    if (result.success) {
        refreshUsers();
        emit userStatusChanged();
    } else {
        setError(result.message);
    }
}

void UserManagementViewModel::createUser(const QString& username, const QString& displayName, 
                                       const QString& password, int role, bool isActive)
{
    qDebug() << "[UserManagementViewModel] 开始创建用户:" << username;
    
    if (!m_userService) {
        setError("用户服务未初始化");
        return;
    }
    
    if (username.isEmpty() || password.isEmpty()) {
        setError("用户名和密码不能为空");
        return;
    }
    
    qDebug() << "[UserManagementViewModel] 准备UserInfo";
    UserInfo userInfo;
    userInfo.username = username;
    userInfo.displayName = displayName;
    userInfo.role = static_cast<UserRole>(role);
    userInfo.isActive = isActive;
    userInfo.createdTime = QDateTime::currentDateTime();
    
    qDebug() << "[UserManagementViewModel] 调用UserService::createUser";
    UserOperationResult result = m_userService->createUser(userInfo, password);
    qDebug() << "[UserManagementViewModel] UserService返回，成功=" << result.success;
    
    if (result.success) {
        qDebug() << "[UserManagementViewModel] 准备刷新用户列表";
        refreshUsers();
        qDebug() << "[UserManagementViewModel] 用户列表刷新完成，发送信号";
        emit userCreated(userInfo.userId);
        qDebug() << "[UserManagementViewModel] 信号已发送";
    } else {
        qDebug() << "[UserManagementViewModel] 创建失败:" << result.message;
        setError(result.message);
    }
    
    qDebug() << "[UserManagementViewModel] createUser函数结束";
}

void UserManagementViewModel::updateUser(const QString& userId, const QString& username, 
                                        const QString& displayName, const QString& password, 
                                        int role, bool isActive)
{
    if (!m_userService) {
        setError("用户服务未初始化");
        return;
    }
    
    if (username.isEmpty()) {
        setError("用户名不能为空");
        return;
    }
    
    UserInfo userInfo;
    userInfo.userId = userId;
    userInfo.username = username;
    userInfo.displayName = displayName;
    userInfo.role = static_cast<UserRole>(role);
    userInfo.isActive = isActive;
    
    UserOperationResult result;
    if (!password.isEmpty()) {
        // 如果提供了新密码，则重置密码
        result = m_userService->resetPassword(userId, password);
        if (result.success) {
            // 密码重置成功后，更新用户信息
            result = m_userService->updateUser(userId, userInfo);
        }
    } else {
        // 只更新用户信息
        result = m_userService->updateUser(userId, userInfo);
    }
    
    if (result.success) {
        refreshUsers();
        emit userUpdated(userId);
    } else {
        setError(result.message);
    }
}

void UserManagementViewModel::applyFilters()
{
    m_filteredUsers.clear();
    
    // 如果没有用户数据，直接返回
    if (m_users.isEmpty()) {
        emit filteredUsersChanged();
        return;
    }
    
    for (const auto& user : m_users) {
        QVariantMap userMap = user.toMap();
        bool include = true;
        
        // 搜索文本过滤
        if (!m_searchText.isEmpty()) {
            QString username = userMap["username"].toString();
            QString displayName = userMap["displayName"].toString();
            if (!username.contains(m_searchText, Qt::CaseInsensitive) && 
                !displayName.contains(m_searchText, Qt::CaseInsensitive)) {
                include = false;
            }
        }
        
        // 角色过滤
        if (!m_roleFilter.isEmpty() && m_roleFilter != "全部") {
            QString roleText = userMap["roleString"].toString();
            if (roleText != m_roleFilter) {
                include = false;
            }
        }
        
        // 状态过滤
        if (!m_statusFilter.isEmpty() && m_statusFilter != "全部") {
            bool isActive = userMap["isActive"].toBool();
            QString statusText = isActive ? "活跃" : "禁用";
            if (statusText != m_statusFilter) {
                include = false;
            }
        }
        
        if (include) {
            m_filteredUsers.append(user);
        }
    }
    
    emit filteredUsersChanged();
}

void UserManagementViewModel::setError(const QString& message)
{
    m_errorMessage = message;
    emit errorMessageChanged();
}

QVariantMap UserManagementViewModel::userInfoToVariant(const UserInfo& userInfo) const
{
    QVariantMap variant;
    
    variant["userId"] = userInfo.userId;
    variant["username"] = userInfo.username;
    variant["displayName"] = userInfo.displayName;
    variant["email"] = userInfo.email;
    variant["role"] = static_cast<int>(userInfo.role);
    variant["roleString"] = roleToString(userInfo.role);
    variant["permissions"] = static_cast<int>(userInfo.permissions);
    variant["isActive"] = userInfo.isActive;
    variant["createdTime"] = userInfo.createdTime.toString("yyyy-MM-dd HH:mm:ss");
    
    if (userInfo.lastLoginTime.isValid()) {
        variant["lastLoginTime"] = userInfo.lastLoginTime.toString("yyyy-MM-dd HH:mm:ss");
    } else {
        variant["lastLoginTime"] = "从未登录";
    }
    
    variant["metadata"] = userInfo.metadata;
    
    return variant;
}

UserInfo UserManagementViewModel::variantToUserInfo(const QVariantMap& variant) const
{
    UserInfo userInfo;
    userInfo.userId = variant.value("userId").toString();
    userInfo.username = variant.value("username").toString();
    userInfo.displayName = variant.value("displayName").toString();
    userInfo.email = variant.value("email").toString();
    userInfo.role = static_cast<UserRole>(variant.value("role").toInt());
    userInfo.permissions = static_cast<Permissions>(variant.value("permissions", 
                          static_cast<int>(Permission::Read | Permission::Execute)).toInt());
    userInfo.isActive = variant.value("isActive", true).toBool();
    userInfo.metadata = variant.value("metadata").toMap();
    
    return userInfo;
}

QVariantMap UserManagementViewModel::activityToVariant(const UserActivity& activity) const
{
    QVariantMap variant;
    variant["activityId"] = activity.activityId;
    variant["userId"] = activity.userId;
    variant["activityType"] = activity.activityType;
    variant["description"] = activity.description;
    variant["timestamp"] = activity.timestamp.toString("yyyy-MM-dd HH:mm:ss");
    variant["ipAddress"] = activity.ipAddress;
    variant["userAgent"] = activity.userAgent;
    variant["details"] = activity.details;
    
    // 为QML界面添加需要的字段
    // 通过userId查找用户名
    QString username = activity.userId;
    if (m_userService) {
        UserInfo userInfo = m_userService->getUserInfo(activity.userId);
        if (!userInfo.userId.isEmpty()) {
            username = userInfo.username;
        }
    }
    variant["username"] = username;
    variant["success"] = (activity.activityType == "login_success");
    variant["errorMessage"] = activity.description.contains("失败") ? activity.description : "";
    
    return variant;
}

void UserManagementViewModel::setErrorMessage(const QString& message)
{
    if (m_errorMessage != message) {
        m_errorMessage = message;
        emit errorMessageChanged();
    }
}

void UserManagementViewModel::setLoadingState(bool loading)
{
    if (m_isLoading != loading) {
        m_isLoading = loading;
        emit loadingStateChanged();
    }
}

void UserManagementViewModel::updateStatistics()
{
    if (!m_userService) {
        return;
    }
    
    QVariantMap stats = m_userService->getUserStatistics();
    
    int totalUsers = stats.value("totalUsers", 0).toInt();
    int activeUsers = stats.value("activeUsers", 0).toInt();
    int inactiveUsers = stats.value("inactiveUsers", 0).toInt();
    
    bool changed = false;
    
    if (m_totalUsers != totalUsers) {
        m_totalUsers = totalUsers;
        changed = true;
    }
    
    if (m_activeUsers != activeUsers) {
        m_activeUsers = activeUsers;
        changed = true;
    }
    
    if (m_inactiveUsers != inactiveUsers) {
        m_inactiveUsers = inactiveUsers;
        changed = true;
    }
    
    if (changed) {
        emit statisticsChanged();
    }
}

QString UserManagementViewModel::roleToString(UserRole role) const
{
    switch (role) {
        case UserRole::Operator:
            return "操作人员";
        case UserRole::Engineer:
            return "工程师";
        case UserRole::Developer:
            return "开发人员";
        default:
            return "未知";
    }
}

UserRole UserManagementViewModel::stringToRole(const QString& roleStr) const
{
    if (roleStr == "操作人员" || roleStr == "Operator") {
        return UserRole::Operator;
    } else if (roleStr == "工程师" || roleStr == "Engineer") {
        return UserRole::Engineer;
    } else if (roleStr == "开发人员" || roleStr == "Developer") {
        return UserRole::Developer;
    }
    return UserRole::Operator;
}

} // namespace RCS

