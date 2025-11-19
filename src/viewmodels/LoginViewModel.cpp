#include "LoginViewModel.h"
#include "../services/user/UserService.h"
#include "../application/security/PermissionManager.h"
#include <QSettings>
#include <QDebug>

namespace RCS {

LoginViewModel::LoginViewModel(QObject* parent)
    : QObject(parent)
    , m_userService(nullptr)
    , m_permissionManager(nullptr)
    , m_isLoggedIn(false)
    , m_isLoggingIn(false)
    , m_rememberMe(false)
{
    qInfo() << "LoginViewModel 构造函数被调用";
}

LoginViewModel::~LoginViewModel()
{
}

void LoginViewModel::setUserService(UserService* userService)
{
    m_userService = userService;
    
    if (m_userService) {
        // 连接UserService信号
        connect(m_userService, &UserService::userLoggedIn, this, [this](const UserInfo& userInfo) {
            qInfo() << "收到用户登录信号:" << userInfo.username;
        });
        
        connect(m_userService, &UserService::userLoggedOut, this, [this](const QString& userId) {
            qInfo() << "收到用户登出信号:" << userId;
        });
    }
}

void LoginViewModel::setPermissionManager(PermissionManager* permissionManager)
{
    m_permissionManager = permissionManager;
}

void LoginViewModel::setRememberMe(bool remember)
{
    if (m_rememberMe != remember) {
        m_rememberMe = remember;
        emit rememberMeChanged();
    }
}

void LoginViewModel::login(const QString& username, const QString& password)
{
    qInfo() << "LoginViewModel::login 被调用，用户名:" << username;
    
    if (!m_userService) {
        setErrorMessage("用户服务未初始化");
        emit loginFailed(m_errorMessage);
        return;
    }
    
    if (username.trimmed().isEmpty() || password.isEmpty()) {
        setErrorMessage("用户名和密码不能为空");
        emit loginFailed(m_errorMessage);
        return;
    }
    
    // 设置登录中状态
    m_isLoggingIn = true;
    emit loggingInStateChanged();
    
    clearError();
    
    // 调用UserService登录
    LoginResult result = m_userService->login(username, password);
    
    // 恢复状态
    m_isLoggingIn = false;
    emit loggingInStateChanged();
    
    if (result.success) {
        // 登录成功
        qInfo() << "LoginViewModel: 登录成功，准备发出loginSucceeded信号";
        setCurrentUser(result.userInfo, result.token);
        
        // 设置PermissionManager的当前用户
        if (m_permissionManager) {
            m_permissionManager->setCurrentUser(result.userInfo);
            qInfo() << "LoginViewModel: 已设置PermissionManager当前用户:" << result.userInfo.username;
        }
        
        // 如果选择了记住我,保存登录信息
        if (m_rememberMe) {
            saveLoginInfo(username, result.token);
        } else {
            clearLoginInfo();
        }
        
        qInfo() << "LoginViewModel: 发出loginSucceeded信号";
        emit loginSucceeded();
    } else {
        // 登录失败
        setErrorMessage(result.errorMessage);
        emit loginFailed(result.errorMessage);
        qWarning() << "登录失败:" << result.errorMessage;
    }
}

void LoginViewModel::logout()
{
    if (!m_userService || !m_isLoggedIn) {
        return;
    }
    
    // 调用UserService登出
    UserOperationResult result = m_userService->logout(m_currentToken);
    
    if (result.success) {
        clearCurrentUser();
        clearLoginInfo();
        
        qInfo() << "登出成功";
        emit logoutSucceeded();
    } else {
        setErrorMessage(result.message);
        qWarning() << "登出失败:" << result.message;
    }
}

bool LoginViewModel::checkAutoLogin()
{
    if (!m_userService) {
        return false;
    }
    
    QString username, token;
    if (!loadLoginInfo(username, token)) {
        return false;
    }
    
    // 验证Token是否有效
    if (!m_userService->validateToken(token)) {
        clearLoginInfo();
        return false;
    }
    
    // 获取用户信息
    UserInfo userInfo = m_userService->getCurrentUser(token);
    if (userInfo.userId.isEmpty()) {
        clearLoginInfo();
        return false;
    }
    
    // 设置当前用户
    setCurrentUser(userInfo, token);
    m_rememberMe = true;
    emit rememberMeChanged();
    
    qInfo() << "自动登录成功:" << username;
    return true;
}

void LoginViewModel::clearError()
{
    if (!m_errorMessage.isEmpty()) {
        m_errorMessage.clear();
        emit errorMessageChanged();
    }
}

void LoginViewModel::setErrorMessage(const QString& message)
{
    if (m_errorMessage != message) {
        m_errorMessage = message;
        emit errorMessageChanged();
    }
}

void LoginViewModel::setLoginState(bool loggedIn)
{
    if (m_isLoggedIn != loggedIn) {
        m_isLoggedIn = loggedIn;
        emit loginStateChanged();
    }
}

void LoginViewModel::setCurrentUser(const UserInfo& userInfo, const QString& token)
{
    m_currentUserInfo = userInfo;
    m_currentToken = token;
    m_currentUsername = userInfo.username;
    m_currentDisplayName = userInfo.displayName.isEmpty() ? userInfo.username : userInfo.displayName;
    m_currentRole = roleToString(userInfo.role);
    
    setLoginState(true);
    emit currentUserChanged();
}

void LoginViewModel::clearCurrentUser()
{
    m_currentUserInfo = UserInfo();
    m_currentToken.clear();
    m_currentUsername.clear();
    m_currentDisplayName.clear();
    m_currentRole.clear();
    
    setLoginState(false);
    emit currentUserChanged();
}

void LoginViewModel::saveLoginInfo(const QString& username, const QString& token)
{
    QSettings settings("RCS", "RemoteControlSystem");
    settings.setValue("login/rememberMe", true);
    settings.setValue("login/username", username);
    settings.setValue("login/token", token);
    settings.sync();
}

bool LoginViewModel::loadLoginInfo(QString& outUsername, QString& outToken)
{
    QSettings settings("RCS", "RemoteControlSystem");
    
    if (!settings.value("login/rememberMe", false).toBool()) {
        return false;
    }
    
    outUsername = settings.value("login/username").toString();
    outToken = settings.value("login/token").toString();
    
    return !outUsername.isEmpty() && !outToken.isEmpty();
}

void LoginViewModel::clearLoginInfo()
{
    QSettings settings("RCS", "RemoteControlSystem");
    settings.remove("login/rememberMe");
    settings.remove("login/username");
    settings.remove("login/token");
    settings.sync();
}

QString LoginViewModel::roleToString(UserRole role) const
{
    switch (role) {
        case UserRole::Operator:
            return "operator";
        case UserRole::Engineer:
            return "engineer";
        case UserRole::Developer:
            return "developer";
        default:
            return "unknown";
    }
}

} // namespace RCS

