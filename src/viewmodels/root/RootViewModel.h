#ifndef RCS_ROOT_VIEWMODEL_H
#define RCS_ROOT_VIEWMODEL_H

#include "../base/BaseViewModel.h"
#include "../../common/types/UserTypes.h"
#include <QString>

namespace RCS {

/**
 * @brief 根视图模型 - 管理应用程序的全局状态和导航
 * 
 * 职责：
 * - 管理应用程序的导航状态（当前视图）
 * - 管理全局用户状态（是否登录、当前用户信息）
 * - 作为 View 层和 ApplicationBootstrap 之间的桥梁
 * - 响应 ApplicationBootstrap 的信号并更新 View 状态
 * 
 * 架构位置：
 * - View (main.qml) <--> RootViewModel <--> ApplicationBootstrap (Service/Model)
 * 
 * 设计原则：
 * - 单一职责：只负责全局状态和导航管理
 * - 解耦：View 层不直接依赖 ApplicationBootstrap
 * - 数据绑定：通过 Q_PROPERTY 暴露状态给 QML
 */
class RootViewModel : public BaseViewModel
{
    Q_OBJECT
    
    // ========== QML 属性 ==========
    
    /**
     * @brief 当前视图名称
     * 可能的值：
     * - "login"      - 登录界面
     * - "operation"  - 操作员界面
     * - "developer"  - 开发者界面
     * - "admin"      - 管理员界面
     */
    Q_PROPERTY(QString currentView READ currentView NOTIFY currentViewChanged)
    
    /**
     * @brief 是否已登录
     */
    Q_PROPERTY(bool isLoggedIn READ isLoggedIn NOTIFY loginStateChanged)
    
    /**
     * @brief 当前用户名
     */
    Q_PROPERTY(QString currentUsername READ currentUsername NOTIFY currentUsernameChanged)
    
    /**
     * @brief 当前用户角色
     */
    Q_PROPERTY(int currentUserRole READ currentUserRole NOTIFY currentUserRoleChanged)
    
public:
    explicit RootViewModel(QObject* parent = nullptr);
    ~RootViewModel() override;
    
    // ========== 属性访问器 ==========
    QString currentView() const { return m_currentView; }
    bool isLoggedIn() const { return m_isLoggedIn; }
    QString currentUsername() const { return m_currentUsername; }
    int currentUserRole() const { return static_cast<int>(m_currentUserRole); }
    
public slots:
    /**
     * @brief 初始化 ViewModel
     */
    void initialize() override;
    
    /**
     * @brief 清理 ViewModel 资源
     */
    void cleanup() override;
    
    /**
     * @brief 处理角色 ViewModel 准备就绪
     * 
     * 此方法由 ApplicationBootstrap 调用，当用户登录成功且
     * 对应角色的 ViewModel 已创建完成时触发
     * 
     * @param username 用户名
     * @param role 用户角色
     */
    void handleRoleViewModelsReady(const QString& username, UserRole role);
    
    /**
     * @brief 处理用户登出
     * 
     * 此方法由 ApplicationBootstrap 调用，当用户登出时触发
     */
    void handleUserLoggedOut();
    
    /**
     * @brief 导航到登录界面
     */
    Q_INVOKABLE void navigateToLogin();
    
    /**
     * @brief 导航到操作员界面
     */
    Q_INVOKABLE void navigateToOperation();
    
    /**
     * @brief 导航到开发者界面
     */
    Q_INVOKABLE void navigateToDeveloper();
    
    /**
     * @brief 导航到管理员界面
     */
    Q_INVOKABLE void navigateToAdmin();
    
signals:
    /**
     * @brief 当前视图变化信号
     */
    void currentViewChanged();
    
    /**
     * @brief 登录状态变化信号
     */
    void loginStateChanged();
    
    /**
     * @brief 当前用户名变化信号
     */
    void currentUsernameChanged();
    
    /**
     * @brief 当前用户角色变化信号
     */
    void currentUserRoleChanged();
    
private:
    /**
     * @brief 设置当前视图
     */
    void setCurrentView(const QString& view);
    
    /**
     * @brief 设置登录状态
     */
    void setLoginState(bool loggedIn, const QString& username, UserRole role);
    
    /**
     * @brief 根据角色获取对应的视图名称
     */
    QString getViewNameForRole(UserRole role) const;
    
    // ========== 状态 ==========
    QString m_currentView;          // 当前视图
    bool m_isLoggedIn;              // 是否已登录
    QString m_currentUsername;      // 当前用户名
    UserRole m_currentUserRole;     // 当前用户角色
};

} // namespace RCS

#endif // RCS_ROOT_VIEWMODEL_H

