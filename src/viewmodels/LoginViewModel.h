#ifndef RCS_LOGIN_VIEWMODEL_H
#define RCS_LOGIN_VIEWMODEL_H

#include <QObject>
#include <QString>
#include <QVariantMap>
#include "../common/interfaces/IUserService.h"

namespace RCS {

// 前向声明
class UserService;

/**
 * @brief 登录界面ViewModel
 * 
 * 负责登录界面的业务逻辑:
 * - 用户登录
 * - 自动登录
 * - 登录状态管理
 * - 错误提示
 */
class LoginViewModel : public QObject
{
    Q_OBJECT
    
    // QML属性
    Q_PROPERTY(bool isLoggedIn READ isLoggedIn NOTIFY loginStateChanged)
    Q_PROPERTY(QString currentUsername READ currentUsername NOTIFY currentUserChanged)
    Q_PROPERTY(QString currentDisplayName READ currentDisplayName NOTIFY currentUserChanged)
    Q_PROPERTY(QString currentRole READ currentRole NOTIFY currentUserChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)
    Q_PROPERTY(bool isLoggingIn READ isLoggingIn NOTIFY loggingInStateChanged)
    Q_PROPERTY(bool rememberMe READ rememberMe WRITE setRememberMe NOTIFY rememberMeChanged)
    
public:
    explicit LoginViewModel(QObject* parent = nullptr);
    ~LoginViewModel();
    
    /**
     * @brief 设置UserService依赖
     */
    void setUserService(UserService* userService);
    
    /**
     * @brief 设置PermissionManager依赖
     */
    void setPermissionManager(class PermissionManager* permissionManager);
    
    // 属性访问器
    bool isLoggedIn() const { return m_isLoggedIn; }
    QString currentUsername() const { return m_currentUsername; }
    QString currentDisplayName() const { return m_currentDisplayName; }
    QString currentRole() const { return m_currentRole; }
    QString errorMessage() const { return m_errorMessage; }
    bool isLoggingIn() const { return m_isLoggingIn; }
    bool rememberMe() const { return m_rememberMe; }
    void setRememberMe(bool remember);
    
    /**
     * @brief 获取当前用户的Token
     */
    QString getCurrentToken() const { return m_currentToken; }
    
    /**
     * @brief 获取当前用户的完整信息
     */
    UserInfo getCurrentUserInfo() const { return m_currentUserInfo; }
    
public slots:
    /**
     * @brief 用户登录
     * @param username 用户名
     * @param password 密码
     */
    void login(const QString& username, const QString& password);
    
    /**
     * @brief 用户登出
     */
    void logout();
    
    /**
     * @brief 检查自动登录
     * @return 是否成功自动登录
     */
    bool checkAutoLogin();
    
    /**
     * @brief 清除错误消息
     */
    void clearError();
    
signals:
    /**
     * @brief 登录状态变化信号
     */
    void loginStateChanged();
    
    /**
     * @brief 当前用户变化信号
     */
    void currentUserChanged();
    
    /**
     * @brief 错误消息变化信号
     */
    void errorMessageChanged();
    
    /**
     * @brief 登录中状态变化信号
     */
    void loggingInStateChanged();
    
    /**
     * @brief 记住我状态变化信号
     */
    void rememberMeChanged();
    
    /**
     * @brief 登录成功信号
     */
    void loginSucceeded();
    
    /**
     * @brief 登录失败信号
     */
    void loginFailed(const QString& errorMessage);
    
    /**
     * @brief 登出成功信号
     */
    void logoutSucceeded();
    
private:
    /**
     * @brief 设置错误消息
     */
    void setErrorMessage(const QString& message);
    
    /**
     * @brief 设置登录状态
     */
    void setLoginState(bool loggedIn);
    
    /**
     * @brief 设置当前用户
     */
    void setCurrentUser(const UserInfo& userInfo, const QString& token);
    
    /**
     * @brief 清除当前用户
     */
    void clearCurrentUser();
    
    /**
     * @brief 保存登录信息(用于记住我功能)
     */
    void saveLoginInfo(const QString& username, const QString& token);
    
    /**
     * @brief 加载登录信息
     */
    bool loadLoginInfo(QString& outUsername, QString& outToken);
    
    /**
     * @brief 清除登录信息
     */
    void clearLoginInfo();
    
    /**
     * @brief 角色转换为字符串
     */
    QString roleToString(UserRole role) const;
    
    UserService* m_userService;                     // 用户服务
    PermissionManager* m_permissionManager;         // 权限管理器
    
    // 状态
    bool m_isLoggedIn;                              // 是否已登录
    bool m_isLoggingIn;                             // 是否正在登录中
    bool m_rememberMe;                              // 是否记住我
    QString m_errorMessage;                         // 错误消息
    
    // 当前用户信息
    QString m_currentToken;                         // 当前Token
    QString m_currentUsername;                      // 当前用户名
    QString m_currentDisplayName;                   // 当前显示名
    QString m_currentRole;                          // 当前角色
    UserInfo m_currentUserInfo;                     // 完整用户信息
};

} // namespace RCS

#endif // RCS_LOGIN_VIEWMODEL_H

