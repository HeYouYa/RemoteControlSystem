#pragma once

#include <QObject>
#include <QQmlApplicationEngine>
#include <memory>
#include "../../core/container/ServiceContainer.h"
#include "../../common/types/UserTypes.h"

namespace RCS {

// 前向声明
class IEventBus;
class CoreArchitecture;
class ConfigurationManager;
class LogManager;
class ErrorManager;
class UserService;
class UserRepository;
class PermissionManager;
class ServiceLifecycleManager;
class ViewModelFactory;
class LoginViewModel;
class RootViewModel;

/**
 * @brief 应用程序启动器
 * 
 * 职责：
 * 1. 应用程序初始化（核心服务）
 * 2. 登录前的准备工作
 * 3. 协调登录后的启动流程
 * 
 * 设计原则：
 * - 分阶段启动：核心服务 → 登录 → 业务服务
 * - 权限驱动：根据用户权限决定启动哪些服务和ViewModel
 * - 职责分离：将服务管理和ViewModel创建委托给专门的管理器
 */
class ApplicationBootstrap : public QObject {
    Q_OBJECT
    
public:
    explicit ApplicationBootstrap(QObject* parent = nullptr);
    virtual ~ApplicationBootstrap();
    
    // ========== 阶段1: 应用初始化（核心服务） ==========
    
    /**
     * @brief 初始化应用程序核心服务
     * 
     * 包括：
     * - 设置应用属性
     * - 配置日志系统
     * - 注册元类型
     * - 创建核心架构（EventBus）
     * - 创建应用层管理器（ConfigurationManager, LogManager, ErrorManager）
     * - 创建用户管理服务（UserService, PermissionManager）
     * 
     * @return 初始化是否成功
     */
    bool initialize();
    
    /**
     * @brief 配置QML引擎（登录前）
     * 
     * 包括：
     * - 注册QML类型
     * - 创建LoginViewModel
     * - 设置基础上下文属性
     * - 订阅登录事件
     * 
     * @param engine QML应用引擎
     */
    void configureQmlEngine(QQmlApplicationEngine* engine);
    
    /**
     * @brief 关闭应用程序
     */
    void shutdown();
    
    // ========== 阶段2: 用户登录后的启动流程 ==========
    
    /**
     * @brief 用户登录成功后的处理
     * 
     * 流程：
     * 1. 获取用户角色和权限
     * 2. 启动业务服务（ServiceLifecycleManager）
     * 3. 创建角色对应的ViewModel（ViewModelFactory）
     * 4. 发送信号通知QML切换界面
     * 
     * @param userInfo 用户信息
     */
    void onUserLoggedIn(const UserInfo& userInfo);
    
    /**
     * @brief 用户登出后的处理
     * 
     * 流程：
     * 1. 停止所有业务服务
     * 2. 清理所有ViewModel
     * 3. 发送信号通知QML返回登录界面
     */
    void onUserLoggedOut();
    
    // ========== 访问器 ==========
    
    ServiceContainer* getServiceContainer() { return m_container.get(); }
    CoreArchitecture* getCoreArchitecture() { return m_coreArchitecture.get(); }
    ConfigurationManager* getConfigurationManager() const { return m_configManager.get(); }
    LogManager* getLogManager() const { return m_logManager; }
    ErrorManager* getErrorManager() const { return m_errorManager; }
    PermissionManager* getPermissionManager() const { return m_permissionManager.get(); }
    
    bool isInitialized() const { return m_isInitialized; }
    bool isUserLoggedIn() const { return m_isUserLoggedIn; }
    
signals:
    /**
     * @brief 应用程序初始化完成
     */
    void initialized();
    
    /**
     * @brief 应用程序关闭
     */
    void shutdownSignal();
    
    /**
     * @brief 角色对应的ViewModels已准备就绪
     * @param role 用户角色
     */
    void roleViewModelsReady(UserRole role);
    
    /**
     * @brief 应用程序错误
     * @param error 错误信息
     */
    void error(const QString& error);
    
    /**
     * @brief 启动进度更新
     * @param current 当前进度
     * @param total 总进度
     * @param message 进度消息
     */
    void startupProgress(int current, int total, const QString& message);

private:
    // ========== 核心组件 ==========
    std::unique_ptr<ServiceContainer> m_container;
    std::unique_ptr<CoreArchitecture> m_coreArchitecture;
    
    // ========== 应用层管理器（核心服务，启动时创建） ==========
    std::unique_ptr<ConfigurationManager> m_configManager;
    LogManager* m_logManager;
    ErrorManager* m_errorManager;
    
    // ========== 用户管理组件（核心服务，启动时创建） ==========
    std::unique_ptr<UserService> m_userService;
    std::unique_ptr<UserRepository> m_userRepository;
    std::unique_ptr<PermissionManager> m_permissionManager;
    
    // ========== 生命周期管理器（登录后使用） ==========
    std::unique_ptr<ServiceLifecycleManager> m_serviceLifecycleManager;
    std::unique_ptr<ViewModelFactory> m_viewModelFactory;
    
    // ========== ViewModels（登录前创建） ==========
    LoginViewModel* m_loginViewModel;
    RootViewModel* m_rootViewModel;
    
    // ========== QML引擎引用 ==========
    QQmlApplicationEngine* m_qmlEngine;
    
    // ========== 状态标志 ==========
    bool m_isInitialized;
    bool m_isUserLoggedIn;
    
    // ========== 阶段1: 初始化辅助函数 ==========
    
    /**
     * @brief 设置应用程序属性
     */
    void setupApplicationProperties();
    
    /**
     * @brief 配置日志系统
     */
    void configureLogging();
    
    /**
     * @brief 打印系统信息
     */
    void printSystemInfo();
    
    /**
     * @brief 注册Qt元类型
     */
    void registerMetaTypes();
    
    /**
     * @brief 注册QML类型
     */
    void registerQmlTypes();
    
    /**
     * @brief 配置核心架构
     */
    bool configureCoreArchitecture();
    
    /**
     * @brief 配置应用层管理器
     */
    bool configureApplicationManagers();
    
    /**
     * @brief 配置用户管理服务
     */
    bool configureUserManagement();
    
    /**
     * @brief 验证初始化结果
     */
    bool validateInitialization();
    
    // ========== 阶段2: 登录后启动辅助函数 ==========
    
    /**
     * @brief 创建生命周期管理器
     */
    void createLifecycleManagers();
    
    /**
     * @brief 设置QML上下文属性（登录前的基础属性）
     */
    void setupBasicQmlContext(QQmlApplicationEngine* engine);
    
    /**
     * @brief 订阅登录/登出事件
     */
    void subscribeToAuthEvents();
};

} // namespace RCS

