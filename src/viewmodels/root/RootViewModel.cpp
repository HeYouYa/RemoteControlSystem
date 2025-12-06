#include "RootViewModel.h"
#include <QDebug>

namespace RCS {

RootViewModel::RootViewModel(QObject* parent)
    : BaseViewModel(parent)
    , m_currentView("login")
    , m_isLoggedIn(false)
    , m_currentUserRole(UserRole::Operator)
{
    qDebug() << "[RootViewModel] 构造函数";
}

RootViewModel::~RootViewModel()
{
    qDebug() << "[RootViewModel] 析构函数";
}

void RootViewModel::initialize()
{
    qDebug() << "[RootViewModel] 初始化";
    
    // 设置初始状态
    setCurrentView("login");
    setLoginState(false, "", UserRole::Operator);
    
    BaseViewModel::initialize();
}

void RootViewModel::cleanup()
{
    qDebug() << "[RootViewModel] 清理";
    
    BaseViewModel::cleanup();
}

void RootViewModel::handleRoleViewModelsReady(const QString& username, UserRole role)
{
    qDebug() << "[RootViewModel] 角色 ViewModel 已准备就绪，用户:" << username << ", 角色:" << static_cast<int>(role);
    
    // 设置登录状态
    setLoginState(true, username, role);
    
    // 根据角色导航到对应界面
    QString viewName = getViewNameForRole(role);
    setCurrentView(viewName);
    
    qDebug() << "[RootViewModel] 导航到视图:" << viewName;
}

void RootViewModel::handleUserLoggedOut()
{
    qDebug() << "[RootViewModel] 用户已登出";
    
    // 先导航回登录界面，再重置登录状态
    // 这样可以避免在切换界面前触发权限检查导致的"权限不足"界面闪现
    setCurrentView("login");
    
    // 然后重置登录状态
    setLoginState(false, "", UserRole::Operator);
}

void RootViewModel::navigateToLogin()
{
    qDebug() << "[RootViewModel] 导航到登录界面";
    setCurrentView("login");
}

void RootViewModel::navigateToOperation()
{
    qDebug() << "[RootViewModel] 导航到操作员界面";
    setCurrentView("operation");
}

void RootViewModel::navigateToDeveloper()
{
    qDebug() << "[RootViewModel] 导航到开发者界面";
    setCurrentView("developer");
}

void RootViewModel::navigateToAdmin()
{
    qDebug() << "[RootViewModel] 导航到管理员界面";
    setCurrentView("admin");
}

void RootViewModel::setCurrentView(const QString& view)
{
    if (m_currentView != view) {
        m_currentView = view;
        emit currentViewChanged();
        qDebug() << "[RootViewModel] 当前视图已更改为:" << view;
    }
}

void RootViewModel::setLoginState(bool loggedIn, const QString& username, UserRole role)
{
    bool stateChanged = false;
    
    if (m_isLoggedIn != loggedIn) {
        m_isLoggedIn = loggedIn;
        emit loginStateChanged();
        stateChanged = true;
    }
    
    if (m_currentUsername != username) {
        m_currentUsername = username;
        emit currentUsernameChanged();
        stateChanged = true;
    }
    
    if (m_currentUserRole != role) {
        m_currentUserRole = role;
        emit currentUserRoleChanged();
        stateChanged = true;
    }
    
    if (stateChanged) {
        qDebug() << "[RootViewModel] 登录状态已更新 - 已登录:" << loggedIn 
                 << ", 用户名:" << username 
                 << ", 角色:" << static_cast<int>(role);
    }
}

QString RootViewModel::getViewNameForRole(UserRole role) const
{
    switch (role) {
        case UserRole::Operator:
            return "operation";
        case UserRole::Engineer:
            return "engineer";         
        case UserRole::Developer:
            return "developer";            
        default:
            qWarning() << "[RootViewModel] 未知用户角色:" << static_cast<int>(role);
            return "operation";
    }
}

} // namespace RCS

