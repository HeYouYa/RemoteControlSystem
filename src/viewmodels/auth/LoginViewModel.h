#ifndef RCS_LOGIN_VIEWMODEL_H
#define RCS_LOGIN_VIEWMODEL_H

#include "../base/BaseViewModel.h"
#include "../../common/types/UserTypes.h"

namespace RCS {

// 前向声明
class UserService;

/**
 * @brief 登录界面ViewModel（重新设计版）
 * 
 * 职责：
 * - 处理登录界面的UI逻辑
 * - 验证用户输入
 * - 调用UserService进行登录
 * - 发出登录成功/失败信号
 * 
 * 不负责：
 * - 权限管理（由PermissionManager负责）
 * - 启动业务服务（由ServiceLifecycleManager负责）
 * - 创建其他ViewModel（由ViewModelFactory负责）
 * 
 * 设计原则：
 * - 单一职责：只处理登录界面逻辑
 * - 继承BaseViewModel：获得统一的错误处理和加载状态
 * - 信号驱动：登录成功后发出信号，由ApplicationBootstrap处理后续流程
 */
class LoginViewModel : public BaseViewModel
{
    Q_OBJECT
    
    // QML属性
    Q_PROPERTY(bool isLoggingIn READ isLoggingIn NOTIFY loggingInStateChanged)
    Q_PROPERTY(bool rememberMe READ rememberMe WRITE setRememberMe NOTIFY rememberMeChanged)
    Q_PROPERTY(QString savedUsername READ savedUsername NOTIFY savedUsernameChanged)
    
public:
    explicit LoginViewModel(QObject* parent = nullptr);
    ~LoginViewModel() override;
    
    /**
     * @brief 设置UserService依赖
     */
    void setUserService(UserService* userService);
    
    // 属性访问器
    bool isLoggingIn() const { return m_isLoggingIn; }
    bool rememberMe() const { return m_rememberMe; }
    QString savedUsername() const { return m_savedUsername; }
    void setRememberMe(bool remember);
    
    /**
     * @brief 获取当前用户信息（登录成功后）
     * 
     * 注意：此方法仅供ApplicationBootstrap在登录成功后获取用户信息
     * 用于启动业务服务和创建ViewModel
     */
    UserInfo getCurrentUserInfo() const { return m_currentUserInfo; }
    
public slots:
    /**
     * @brief 用户登录
     * @param username 用户名
     * @param password 密码
     * @param roleIndex 角色索引 (0=操作人员, 1=工程师, 2=开发人员)
     */
    void login(const QString& username, const QString& password, int roleIndex = 0);
    
    /**
     * @brief 用户登出
     */
    void logout();
    
    /**
     * @brief 加载保存的用户名（如果启用了记住我）
     */
    void loadSavedUsername();
    
    /**
     * @brief 初始化ViewModel
     */
    void initialize() override;
    
    /**
     * @brief 清理ViewModel资源
     */
    void cleanup() override;
    
signals:
    /**
     * @brief 登录中状态变化信号
     */
    void loggingInStateChanged();
    
    /**
     * @brief 记住我状态变化信号
     */
    void rememberMeChanged();
    
    /**
     * @brief 保存的用户名变化信号
     */
    void savedUsernameChanged();
    
    /**
     * @brief 登录成功信号
     * 
     * 注意：此信号会被ApplicationBootstrap监听，
     * Bootstrap会根据用户角色启动相应的服务和ViewModel
     */
    void loginSucceeded();
    
    /**
     * @brief 登录失败信号
     * @param errorMessage 错误消息
     */
    void loginFailed(const QString& errorMessage);
    
private:
    /**
     * @brief 验证输入
     */
    bool validateInput(const QString& username, const QString& password);
    
    /**
     * @brief 保存登录信息(用于记住我功能) - 仅保存用户名
     */
    void saveLoginInfo(const QString& username);
    
    /**
     * @brief 清除登录信息
     */
    void clearLoginInfo();
    
    UserService* m_userService;                     // 用户服务
    
    // 状态
    bool m_isLoggingIn;                             // 是否正在登录中
    bool m_rememberMe;                              // 是否记住我
    QString m_savedUsername;                        // 保存的用户名
    
    // 当前用户信息（登录成功后保存，供ApplicationBootstrap使用）
    UserInfo m_currentUserInfo;
};

} // namespace RCS

#endif // RCS_LOGIN_VIEWMODEL_H

