#include "LoginViewModel.h"
#include "../../services/user/UserService.h"
#include <QSettings>
#include <QDebug>
#include <QLoggingCategory>

Q_LOGGING_CATEGORY(loginViewModelLog, "RCS.LoginViewModel")

namespace RCS {

LoginViewModel::LoginViewModel(QObject* parent)
    : BaseViewModel(parent)
    , m_userService(nullptr)
    , m_isLoggingIn(false)
    , m_rememberMe(false)
{
    qCInfo(loginViewModelLog) << "LoginViewModel 构造函数被调用";
}

LoginViewModel::~LoginViewModel()
{
    qCInfo(loginViewModelLog) << "LoginViewModel 析构函数被调用";
}

void LoginViewModel::setUserService(UserService* userService)
{
    m_userService = userService;
    qCInfo(loginViewModelLog) << "UserService 已注入";
}

void LoginViewModel::setRememberMe(bool remember)
{
    if (m_rememberMe != remember) {
        m_rememberMe = remember;
        emit rememberMeChanged();
    }
}

void LoginViewModel::login(const QString& username, const QString& password, int roleIndex)
{
    qCInfo(loginViewModelLog) << "login 被调用，用户名:" << username << "角色索引:" << roleIndex;
    
    // 验证依赖
    if (!m_userService) {
        emitFailure("用户服务未初始化");
        emit loginFailed("用户服务未初始化");
        return;
    }
    
    // 验证输入
    if (!validateInput(username, password)) {
        emit loginFailed(errorMessage());
        return;
    }
    
    // 设置登录中状态
    m_isLoggingIn = true;
    emit loggingInStateChanged();
    
    setLoadingState(true);
    clearError();
    
    // 调用UserService登录（不发布事件版本）
    LoginResult result = m_userService->loginWithoutEvent(username, password);
    
    // 恢复状态
    m_isLoggingIn = false;
    emit loggingInStateChanged();
    
    setLoadingState(false);
    
    if (result.success) {
        // 登录成功，检查权限
        qCInfo(loginViewModelLog) << "密码验证成功，用户:" << result.userInfo.username 
                                  << "实际角色:" << static_cast<int>(result.userInfo.role)
                                  << "请求角色:" << roleIndex;
        
        // 验证用户选择的角色是否不超过其实际权限
        // 用户实际角色: 0=Operator, 1=Engineer, 2=Developer
        // 选择的角色索引: 0=操作人员, 1=工程师, 2=开发人员
        int actualRole = static_cast<int>(result.userInfo.role);
        
        if (roleIndex > actualRole) {
            // 用户选择的角色超过了其实际权限
            QString errorMsg;
            QString actualRoleName;
            QString requestedRoleName;
            
            switch (actualRole) {
                case 0: actualRoleName = "操作人员"; break;
                case 1: actualRoleName = "工程师"; break;
                case 2: actualRoleName = "开发人员"; break;
                default: actualRoleName = "未知"; break;
            }
            
            switch (roleIndex) {
                case 0: requestedRoleName = "操作人员"; break;
                case 1: requestedRoleName = "工程师"; break;
                case 2: requestedRoleName = "开发人员"; break;
                default: requestedRoleName = "未知"; break;
            }
            
            errorMsg = QString("权限不足：您的账户权限为「%1」，无法以「%2」模式登录")
                       .arg(actualRoleName)
                       .arg(requestedRoleName);
            
            qCWarning(loginViewModelLog) << "权限验证失败:" << errorMsg;
            setErrorMessage(errorMsg);
            emit loginFailed(errorMsg);
            return;
        }
        
        // 权限验证通过
        qCInfo(loginViewModelLog) << "权限验证通过";
        
        // 保存用户信息供ApplicationBootstrap使用
        m_currentUserInfo = result.userInfo;
        
        // 使用用户选择的角色（已验证不超过实际权限）
        // 0=操作人员(Operator), 1=工程师(Engineer), 2=开发人员(Developer)
        m_currentUserInfo.role = static_cast<UserRole>(roleIndex);
        qCInfo(loginViewModelLog) << "设置登录角色:" << roleIndex;
        
        // 如果选择了记住我，保存登录信息（仅保存用户名）
        if (m_rememberMe) {
            saveLoginInfo(username);
        } else {
            clearLoginInfo();
        }
        
        // 现在发布登录事件（使用选择的角色）
        m_userService->publishLoginEvent(m_currentUserInfo);
        
        // 发出登录成功信号
        emitSuccess("登录成功");
        emit loginSucceeded();
        
    } else {
        // 登录失败
        qCWarning(loginViewModelLog) << "登录失败:" << result.errorMessage;
        setErrorMessage(result.errorMessage);
        emit loginFailed(result.errorMessage);
    }
}

void LoginViewModel::logout()
{
    qCInfo(loginViewModelLog) << "logout 被调用";
    
    // 验证依赖
    if (!m_userService) {
        qCWarning(loginViewModelLog) << "用户服务未初始化";
        return;
    }
    
    // 调用 UserService 登出（使用当前用户ID）
    if (!m_currentUserInfo.userId.isEmpty()) {
        m_userService->logout(m_currentUserInfo.userId);
    }
    
    // 清除当前用户信息
    m_currentUserInfo = UserInfo();
    
    qCInfo(loginViewModelLog) << "登出成功";
}

void LoginViewModel::loadSavedUsername()
{
    QSettings settings("RCS", "RemoteControlSystem");
    
    if (settings.value("login/rememberMe", false).toBool()) {
        QString username = settings.value("login/username").toString();
        if (!username.isEmpty()) {
            m_savedUsername = username;
            m_rememberMe = true;
            emit savedUsernameChanged();
            emit rememberMeChanged();
            qCInfo(loginViewModelLog) << "已加载保存的用户名:" << username;
        }
    }
}

void LoginViewModel::initialize()
{
    qCInfo(loginViewModelLog) << "初始化 LoginViewModel";
    
    // 调用基类初始化
    BaseViewModel::initialize();
    
    // 加载保存的用户名
    loadSavedUsername();
}

void LoginViewModel::cleanup()
{
    qCInfo(loginViewModelLog) << "清理 LoginViewModel";
    
    // 调用基类清理
    BaseViewModel::cleanup();
    
    // 清除状态
    m_isLoggingIn = false;
    m_currentUserInfo = UserInfo();
}

bool LoginViewModel::validateInput(const QString& username, const QString& password)
{
    if (username.trimmed().isEmpty()) {
        setErrorMessage("用户名不能为空");
        return false;
    }
    
    if (password.isEmpty()) {
        setErrorMessage("密码不能为空");
        return false;
    }
    
    return true;
}

void LoginViewModel::saveLoginInfo(const QString& username)
{
    QSettings settings("RCS", "RemoteControlSystem");
    settings.setValue("login/rememberMe", true);
    settings.setValue("login/username", username);
    settings.sync();
    
    qCInfo(loginViewModelLog) << "已保存登录信息";
}

void LoginViewModel::clearLoginInfo()
{
    QSettings settings("RCS", "RemoteControlSystem");
    settings.remove("login/rememberMe");
    settings.remove("login/username");
    settings.sync();
    
    qCInfo(loginViewModelLog) << "已清除登录信息";
}

} // namespace RCS
