#pragma once

#include <QObject>
#include <QQmlApplicationEngine>
#include <memory>
#include "../core/container/ServiceContainer.h"

namespace RCS {

// 前向声明
class IEventBus;

class CoreArchitecture;
class ConfigurationManager;
class LogManager;
class ErrorManager;
class SecurityManager;
class MotorService;
class UserService;
class UserRepository;
class PermissionManager;
class LoginViewModel;
class UserManagementViewModel;
class LogService;
class LogRepository;

/**
 * @brief 应用程序启动器
 * 
 * 负责应用程序的初始化、服务配置和依赖注入
 */
class ApplicationBootstrap : public QObject {
    Q_OBJECT
    
public:
    explicit ApplicationBootstrap(QObject* parent = nullptr);
    virtual ~ApplicationBootstrap();
    
    /**
     * @brief 初始化应用程序
     * @return 初始化是否成功
     */
    bool initialize();
    
    /**
     * @brief 关闭应用程序
     */
    void shutdown();
    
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
     * @brief 配置QML引擎
     * @param engine QML应用引擎
     */
    void configureQmlEngine(QQmlApplicationEngine* engine);
    
    /**
     * @brief 获取服务容器
     * @return 服务容器实例
     */
    ServiceContainer* getServiceContainer() { return m_container.get(); }
    
    /**
     * @brief 获取核心架构
     * @return 核心架构实例
     */
    CoreArchitecture* getCoreArchitecture() { return m_coreArchitecture.get(); }
    
    /**
     * @brief 检查是否已初始化
     * @return 如果已初始化返回true
     */
    bool isInitialized() const { return m_isInitialized; }
    
    /**
     * @brief 获取配置管理器
     * @return 配置管理器实例
     */
    ConfigurationManager* getConfigurationManager() const { return m_configManager.get(); }
    
    /**
     * @brief 获取日志管理器
     * @return 日志管理器实例
     */
    LogManager* getLogManager() const { return m_logManager; }
    
    /**
     * @brief 获取错误管理器
     * @return 错误管理器实例
     */
    ErrorManager* getErrorManager() const { return m_errorManager; }
    
    /**
     * @brief 获取安全管理器
     * @return 安全管理器实例
     */
    SecurityManager* getSecurityManager() const { return m_securityManager; }

signals:
    /**
     * @brief 应用程序初始化完成信号
     */
    void initialized();
    
    /**
     * @brief 应用程序关闭信号
     */
    void shutdownSignal();
    
    /**
     * @brief 应用程序错误信号
     * @param error 错误信息
     */
    void error(const QString& error);

private:   
    // 核心组件
    std::unique_ptr<ServiceContainer> m_container;
    std::unique_ptr<CoreArchitecture> m_coreArchitecture;
    
    // 应用层管理器
    std::unique_ptr<ConfigurationManager> m_configManager;
    LogManager* m_logManager;
    ErrorManager* m_errorManager;
    SecurityManager* m_securityManager;
    
    // 用户管理组件
    std::unique_ptr<UserService> m_userService;
    std::unique_ptr<UserRepository> m_userRepository;
    std::unique_ptr<PermissionManager> m_permissionManager;
    
    // 日志管理组件
    std::unique_ptr<LogService> m_logService;
    std::unique_ptr<LogRepository> m_logRepository;
    
    // 初始化状态
    bool m_isInitialized = false;
    
    /**
     * @brief 注册Qt元类型
     */
    void registerMetaTypes();
    
    /**
     * @brief 配置核心架构
     */
    bool configureCoreArchitecture();
    
    /**
     * @brief 配置应用层管理器
     */
    bool configureApplicationManagers();
    
    /**
     * @brief 配置基础服务
     */
    bool configureBaseServices();
    
    /**
     * @brief 注册QML类型
     */
    void registerQmlTypes();
    
    /**
     * @brief 设置QML上下文属性
     * @param engine QML应用引擎
     */
    void setupQmlContext(QQmlApplicationEngine* engine);
    
    /**
     * @brief 验证初始化结果
     * @return 验证是否通过
     */
    bool validateInitialization();
    
    /**
     * @brief 设置登录/登出事件处理器
     * @param eventBus 事件总线
     */
    void setupLoginEventHandlers(IEventBus* eventBus);
};

} // namespace RCS
