# ApplicationBootstrap 重新设计

## 📋 设计目标

基于权限的服务和ViewModel生命周期管理，实现：

1. **核心服务**在应用启动时创建和启动
2. **业务服务**在登录成功后根据权限创建和启动
3. **ViewModel**在登录成功后根据角色创建
4. **登出时**清理业务服务和ViewModel

---

## 🏗️ 重新设计的 ApplicationBootstrap.h

```cpp
// src/application/ApplicationBootstrap.h
#pragma once

#include <QObject>
#include <QQmlApplicationEngine>
#include <memory>
#include "../core/container/ServiceContainer.h"
#include "../common/types/CoreTypes.h"

namespace RCS {

// 前向声明
class IEventBus;
class CoreArchitecture;
class ConfigurationManager;
class LogManager;
class ErrorManager;
class SecurityManager;
class PermissionManager;
class UserService;
class LogService;
class ServiceLifecycleManager;
class ViewModelFactory;
class LoginViewModel;

/**
 * @brief 应用程序启动器（重新设计）
 * 
 * 职责：
 * 1. 创建和启动核心服务（无需权限）
 * 2. 监听登录事件
 * 3. 根据用户角色启动业务服务
 * 4. 根据用户角色创建 ViewModel
 * 5. 管理服务和 ViewModel 的生命周期
 */
class ApplicationBootstrap : public QObject {
    Q_OBJECT
    
public:
    explicit ApplicationBootstrap(QObject* parent = nullptr);
    virtual ~ApplicationBootstrap();
    
    /**
     * @brief 初始化应用程序（只启动核心服务）
     */
    bool initialize();
    
    /**
     * @brief 配置 QML 引擎（只创建登录 ViewModel）
     */
    void configureQmlEngine(QQmlApplicationEngine* engine);
    
    /**
     * @brief 关闭应用程序
     */
    void shutdown();
    
    // Getter
    ServiceContainer* getServiceContainer() { return m_container.get(); }
    CoreArchitecture* getCoreArchitecture() { return m_coreArchitecture.get(); }
    bool isInitialized() const { return m_isInitialized; }
    
signals:
    /**
     * @brief 角色 ViewModels 准备就绪
     */
    void roleViewModelsReady(UserRole role);
    
    /**
     * @brief 用户登出
     */
    void userLoggedOut();
    
    /**
     * @brief 初始化完成
     */
    void initialized();
    
    /**
     * @brief 错误信号
     */
    void error(const QString& error);
    
private slots:
    /**
     * @brief 用户登录成功处理
     */
    void onUserLoggedIn();
    
    /**
     * @brief 用户登出处理
     */
    void onUserLoggedOut();
    
private:
    // ========== 核心组件 ==========
    std::unique_ptr<ServiceContainer> m_container;
    std::unique_ptr<CoreArchitecture> m_coreArchitecture;
    
    // ========== 核心服务（应用启动时创建）==========
    std::unique_ptr<ConfigurationManager> m_configManager;
    LogManager* m_logManager{nullptr};
    ErrorManager* m_errorManager{nullptr};
    SecurityManager* m_securityManager{nullptr};
    std::unique_ptr<PermissionManager> m_permissionManager;
    std::unique_ptr<UserService> m_userService;
    std::unique_ptr<LogService> m_logService;
    
    // ========== 生命周期管理器 ==========
    std::unique_ptr<ServiceLifecycleManager> m_serviceLifecycleManager;
    std::unique_ptr<ViewModelFactory> m_viewModelFactory;
    
    // ========== 核心 ViewModel（应用启动时创建）==========
    LoginViewModel* m_loginViewModel{nullptr};
    
    // ========== QML 引擎引用 ==========
    QQmlApplicationEngine* m_qmlEngine{nullptr};
    
    // ========== 初始化状态 ==========
    bool m_isInitialized{false};
    
    // ========== 初始化方法 ==========
    void setupApplicationProperties();
    void configureLogging();
    void registerMetaTypes();
    void registerQmlTypes();
    void printSystemInfo();
    
    bool createCoreServices();
    bool startCoreServices();
    void configureServicePermissions();
    
    // ========== 登录后的初始化 ==========
    bool startBusinessServicesForRole(UserRole role, Permissions permissions);
    void createViewModelsForRole(UserRole role, Permissions permissions);
    
    // ========== 登出后的清理 ==========
    void stopBusinessServices();
    void cleanupBusinessViewModels();
};

} // namespace RCS
```

---

## 🔧 重新设计的 ApplicationBootstrap.cpp

```cpp
// src/application/ApplicationBootstrap.cpp
#include "ApplicationBootstrap.h"
#include "../core/CoreArchitecture.h"
#include "config/ConfigurationManager.h"
#include "log/LogManager.h"
#include "error/ErrorManager.h"
#include "security/SecurityManager.h"
#include "security/PermissionManager.h"
#include "../services/user/UserService.h"
#include "../services/log/LogService.h"
#include "../infrastructure/database/UserRepository.h"
#include "../infrastructure/database/LogRepository.h"
#include "../viewmodels/LoginViewModel.h"
#include "ServiceLifecycleManager.h"
#include "../viewmodels/ViewModelFactory.h"
#include <QApplication>
#include <QLoggingCategory>
#include <QQmlContext>

Q_LOGGING_CATEGORY(bootstrapLog, "RCS.Bootstrap")

namespace RCS {

ApplicationBootstrap::ApplicationBootstrap(QObject* parent)
    : QObject(parent)
{
    qCInfo(bootstrapLog) << "创建应用程序启动器";
    
    // 创建核心组件
    m_container = std::make_unique<ServiceContainer>();
    m_coreArchitecture = std::make_unique<CoreArchitecture>();
    m_configManager = std::make_unique<ConfigurationManager>();
}

ApplicationBootstrap::~ApplicationBootstrap() {
    qCInfo(bootstrapLog) << "销毁应用程序启动器";
    shutdown();
}

bool ApplicationBootstrap::initialize() {
    if (m_isInitialized) {
        qCWarning(bootstrapLog) << "应用程序已经初始化";
        return true;
    }
    
    qCInfo(bootstrapLog) << "========== 开始初始化应用程序 ==========";
    
    try {
        // ========== 阶段 1: 基础设置 ==========
        qCInfo(bootstrapLog) << "阶段 1: 基础设置";
        setupApplicationProperties();
        configureLogging();
        registerMetaTypes();
        registerQmlTypes();
        printSystemInfo();
        
        // ========== 阶段 2: 创建核心服务 ==========
        qCInfo(bootstrapLog) << "阶段 2: 创建核心服务";
        if (!createCoreServices()) {
            qCCritical(bootstrapLog) << "创建核心服务失败";
            return false;
        }
        
        // ========== 阶段 3: 启动核心服务 ==========
        qCInfo(bootstrapLog) << "阶段 3: 启动核心服务";
        if (!startCoreServices()) {
            qCCritical(bootstrapLog) << "启动核心服务失败";
            return false;
        }
        
        // ========== 阶段 4: 配置服务权限 ==========
        qCInfo(bootstrapLog) << "阶段 4: 配置服务权限";
        configureServicePermissions();
        
        // 注意：业务服务不在这里启动，而是在登录成功后启动
        
        m_isInitialized = true;
        qCInfo(bootstrapLog) << "========== 应用程序初始化完成 ==========";
        emit initialized();
        return true;
        
    } catch (const std::exception& e) {
        qCCritical(bootstrapLog) << "初始化异常:" << e.what();
        return false;
    }
}

bool ApplicationBootstrap::createCoreServices() {
    qCInfo(bootstrapLog) << "创建核心服务...";
    
    // 1. 日志管理器
    m_logManager = new LogManager(this);
    m_container->registerService(m_logManager);
    
    // 2. 错误管理器
    m_errorManager = new ErrorManager(this);
    m_container->registerService(m_errorManager);
    
    // 3. 安全管理器
    m_securityManager = new SecurityManager(this);
    m_container->registerService(m_securityManager);
    
    // 4. 权限管理器
    m_permissionManager = std::make_unique<PermissionManager>(this);
    m_container->registerService(m_permissionManager.get());
    
    // 5. 用户仓储
    auto userRepository = std::make_unique<UserRepository>();
    m_container->registerService(userRepository.get());
    
    // 6. 用户服务（用于登录）
    m_userService = std::make_unique<UserService>(this);
    m_userService->setUserRepository(userRepository.get());
    m_userService->setPermissionManager(m_permissionManager.get());
    m_container->registerService(m_userService.get());
    
    // 7. 日志仓储
    auto logRepository = std::make_unique<LogRepository>();
    m_container->registerService(logRepository.get());
    
    // 8. 日志服务
    m_logService = std::make_unique<LogService>(this);
    m_logService->setLogRepository(logRepository.get());
    m_container->registerService(m_logService.get());
    
    qCInfo(bootstrapLog) << "核心服务创建完成";
    return true;
}

bool ApplicationBootstrap::startCoreServices() {
    qCInfo(bootstrapLog) << "启动核心服务...";
    
    // 初始化核心架构（EventBus）
    if (!m_coreArchitecture->initialize()) {
        qCCritical(bootstrapLog) << "核心架构初始化失败";
        return false;
    }
    
    // 注册 EventBus 到容器
    m_container->registerService(m_coreArchitecture->getEventBus());
    
    // 初始化配置管理器
    if (!m_configManager->initialize()) {
        qCCritical(bootstrapLog) << "配置管理器初始化失败";
        return false;
    }
    
    // 初始化日志管理器
    if (!m_logManager->initialize()) {
        qCCritical(bootstrapLog) << "日志管理器初始化失败";
        return false;
    }
    
    // 初始化错误管理器
    if (!m_errorManager->initialize()) {
        qCCritical(bootstrapLog) << "错误管理器初始化失败";
        return false;
    }
    
    // 初始化安全管理器
    if (!m_securityManager->initialize()) {
        qCCritical(bootstrapLog) << "安全管理器初始化失败";
        return false;
    }
    
    // 初始化权限管理器
    if (!m_permissionManager->initialize()) {
        qCCritical(bootstrapLog) << "权限管理器初始化失败";
        return false;
    }
    
    // 初始化用户服务
    if (!m_userService->initialize()) {
        qCCritical(bootstrapLog) << "用户服务初始化失败";
        return false;
    }
    
    // 初始化日志服务
    if (!m_logService->initialize()) {
        qCCritical(bootstrapLog) << "日志服务初始化失败";
        return false;
    }
    
    qCInfo(bootstrapLog) << "核心服务启动完成";
    return true;
}

void ApplicationBootstrap::configureServicePermissions() {
    qCInfo(bootstrapLog) << "配置服务权限...";
    
    auto permMgr = m_permissionManager.get();
    
    // ========== 开发人员权限 ==========
    permMgr->registerActionRole("motor.test", UserRole::Developer);
    permMgr->registerActionRole("cylinder.test", UserRole::Developer);
    permMgr->registerActionRole("camera.test", UserRole::Developer);
    permMgr->registerActionRole("serial.test", UserRole::Developer);
    permMgr->registerActionRole("udp.test", UserRole::Developer);
    permMgr->registerActionRole("user.manage", UserRole::Developer);
    permMgr->registerActionRole("config.modify", UserRole::Developer);
    permMgr->registerActionRole("communication.control", UserRole::Developer);
    
    // ========== 工程师权限 ==========
    permMgr->registerActionRole("motor.operate", UserRole::Engineer);
    permMgr->registerActionRole("cylinder.operate", UserRole::Engineer);
    permMgr->registerActionRole("camera.operate", UserRole::Engineer);
    permMgr->registerActionRole("config.view", UserRole::Engineer);
    
    // ========== 操作人员权限 ==========
    permMgr->registerActionRole("motor.operate", UserRole::Operator);
    permMgr->registerActionRole("cylinder.operate", UserRole::Operator);
    permMgr->registerActionRole("camera.operate", UserRole::Operator);
    
    qCInfo(bootstrapLog) << "服务权限配置完成";
}

void ApplicationBootstrap::configureQmlEngine(QQmlApplicationEngine* engine) {
    qCInfo(bootstrapLog) << "========== 配置 QML 引擎 ==========";
    
    m_qmlEngine = engine;
    auto rootContext = engine->rootContext();
    
    // ========== 阶段 1: 注册核心 ViewModel（总是创建）==========
    qCInfo(bootstrapLog) << "创建核心 ViewModel";
    
    // 1. 登录 ViewModel
    m_loginViewModel = new LoginViewModel(engine);
    m_loginViewModel->setUserService(m_userService.get());
    m_loginViewModel->setPermissionManager(m_permissionManager.get());
    rootContext->setContextProperty("loginViewModel", m_loginViewModel);
    qCInfo(bootstrapLog) << "✓ LoginViewModel 已注册";
    
    // 2. 注册 ApplicationBootstrap 到 QML（用于监听信号）
    rootContext->setContextProperty("applicationBootstrap", this);
    qCInfo(bootstrapLog) << "✓ ApplicationBootstrap 已注册";
    
    // ========== 阶段 2: 监听登录事件 ==========
    qCInfo(bootstrapLog) << "设置登录事件监听";
    
    connect(m_loginViewModel, &LoginViewModel::loginSucceeded,
            this, &ApplicationBootstrap::onUserLoggedIn);
    
    connect(m_loginViewModel, &LoginViewModel::logoutSucceeded,
            this, &ApplicationBootstrap::onUserLoggedOut);
    
    qCInfo(bootstrapLog) << "========== QML 引擎配置完成 ==========";
    
    // 注意：业务 ViewModel 不在这里创建，而是在 onUserLoggedIn() 中根据角色创建
}

void ApplicationBootstrap::onUserLoggedIn() {
    auto userInfo = m_loginViewModel->getCurrentUserInfo();
    auto role = userInfo.role;
    auto permissions = userInfo.permissions;
    
    qCInfo(bootstrapLog) << "========== 用户登录成功 ==========";
    qCInfo(bootstrapLog) << "用户:" << userInfo.username;
    qCInfo(bootstrapLog) << "角色:" << static_cast<int>(role);
    qCInfo(bootstrapLog) << "权限:" << permissions;
    
    // ========== 步骤 1: 启动业务服务 ==========
    qCInfo(bootstrapLog) << "步骤 1: 启动业务服务";
    if (!startBusinessServicesForRole(role, permissions)) {
        qCCritical(bootstrapLog) << "启动业务服务失败";
        emit error("启动业务服务失败");
        return;
    }
    
    // ========== 步骤 2: 创建对应的 ViewModel ==========
    qCInfo(bootstrapLog) << "步骤 2: 创建 ViewModel";
    createViewModelsForRole(role, permissions);
    
    // ========== 步骤 3: 通知 QML 切换界面 ==========
    qCInfo(bootstrapLog) << "步骤 3: 通知 QML 切换界面";
    emit roleViewModelsReady(role);
    
    qCInfo(bootstrapLog) << "========== 登录后初始化完成 ==========";
}

bool ApplicationBootstrap::startBusinessServicesForRole(UserRole role, Permissions permissions) {
    qCInfo(bootstrapLog) << "为角色启动业务服务:" << static_cast<int>(role);
    
    // 创建服务生命周期管理器（如果还没有）
    if (!m_serviceLifecycleManager) {
        m_serviceLifecycleManager = std::make_unique<ServiceLifecycleManager>(
            m_container.get(),
            m_permissionManager.get(),
            this
        );
    }
    
    // 根据角色启动服务
    return m_serviceLifecycleManager->startBusinessServices(role, permissions);
}

void ApplicationBootstrap::createViewModelsForRole(UserRole role, Permissions permissions) {
    qCInfo(bootstrapLog) << "为角色创建 ViewModel:" << static_cast<int>(role);
    
    if (!m_viewModelFactory) {
        m_viewModelFactory = std::make_unique<ViewModelFactory>(
            m_container.get(),
            this
        );
    }
    
    if (!m_qmlEngine) {
        qCCritical(bootstrapLog) << "QML 引擎未设置";
        return;
    }
    
    auto rootContext = m_qmlEngine->rootContext();
    
    switch (role) {
        case UserRole::Developer: {
            qCInfo(bootstrapLog) << "创建开发人员 ViewModels";
            
            // 创建 DeveloperViewModel（包含所有测试 ViewModel）
            auto developerViewModel = m_viewModelFactory->createDeveloperViewModels(m_qmlEngine);
            rootContext->setContextProperty("developerViewModel", developerViewModel);
            qCInfo(bootstrapLog) << "✓ DeveloperViewModel 已注册";
            
            // 创建用户管理 ViewModel（仅开发人员）
            auto userMgmtViewModel = m_viewModelFactory->createUserManagementViewModel(m_qmlEngine);
            rootContext->setContextProperty("userManagementViewModel", userMgmtViewModel);
            qCInfo(bootstrapLog) << "✓ UserManagementViewModel 已注册";
            
            // 创建日志 ViewModel（仅开发人员）
            auto logViewModel = m_viewModelFactory->createLogViewModel(m_qmlEngine);
            rootContext->setContextProperty("logViewModel", logViewModel);
            qCInfo(bootstrapLog) << "✓ LogViewModel 已注册";
            
            // 创建系统状态 ViewModel
            auto systemStateViewModel = m_viewModelFactory->createSystemStateViewModel(m_qmlEngine);
            rootContext->setContextProperty("systemStateViewModel", systemStateViewModel);
            qCInfo(bootstrapLog) << "✓ SystemStateViewModel 已注册";
            
            break;
        }
        
        case UserRole::Engineer:
        case UserRole::Operator: {
            qCInfo(bootstrapLog) << "创建操作人员 ViewModels";
            
            // 创建 OperationViewModel（包含操作相关 ViewModel）
            auto operationViewModel = m_viewModelFactory->createOperatorViewModels(m_qmlEngine);
            rootContext->setContextProperty("operationViewModel", operationViewModel);
            qCInfo(bootstrapLog) << "✓ OperationViewModel 已注册";
            
            // 创建系统状态 ViewModel（只读）
            auto systemStateViewModel = m_viewModelFactory->createSystemStateViewModel(m_qmlEngine);
            rootContext->setContextProperty("systemStateViewModel", systemStateViewModel);
            qCInfo(bootstrapLog) << "✓ SystemStateViewModel 已注册";
            
            break;
        }
    }
    
    qCInfo(bootstrapLog) << "ViewModel 创建完成";
}

void ApplicationBootstrap::onUserLoggedOut() {
    qCInfo(bootstrapLog) << "========== 用户登出 ==========";
    
    // ========== 步骤 1: 停止业务服务 ==========
    qCInfo(bootstrapLog) << "步骤 1: 停止业务服务";
    stopBusinessServices();
    
    // ========== 步骤 2: 清理业务 ViewModel ==========
    qCInfo(bootstrapLog) << "步骤 2: 清理业务 ViewModel";
    cleanupBusinessViewModels();
    
    // ========== 步骤 3: 通知 QML 返回登录界面 ==========
    qCInfo(bootstrapLog) << "步骤 3: 通知 QML 返回登录界面";
    emit userLoggedOut();
    
    qCInfo(bootstrapLog) << "========== 登出清理完成 ==========";
}

void ApplicationBootstrap::stopBusinessServices() {
    if (m_serviceLifecycleManager) {
        m_serviceLifecycleManager->stopBusinessServices();
    }
}

void ApplicationBootstrap::cleanupBusinessViewModels() {
    if (m_viewModelFactory) {
        m_viewModelFactory->cleanupViewModels();
    }
    
    // 从 QML 上下文中移除 ViewModel
    if (m_qmlEngine) {
        auto rootContext = m_qmlEngine->rootContext();
        rootContext->setContextProperty("developerViewModel", nullptr);
        rootContext->setContextProperty("operationViewModel", nullptr);
        rootContext->setContextProperty("userManagementViewModel", nullptr);
        rootContext->setContextProperty("logViewModel", nullptr);
        rootContext->setContextProperty("systemStateViewModel", nullptr);
    }
}

void ApplicationBootstrap::shutdown() {
    if (!m_isInitialized) {
        return;
    }
    
    qCInfo(bootstrapLog) << "========== 关闭应用程序 ==========";
    
    // 停止业务服务
    stopBusinessServices();
    
    // 清理 ViewModel
    cleanupBusinessViewModels();
    
    // 停止核心服务
    if (m_logService) m_logService->stop();
    if (m_userService) m_userService->stop();
    if (m_securityManager) m_securityManager->shutdown();
    if (m_errorManager) m_errorManager->shutdown();
    if (m_logManager) m_logManager->shutdown();
    
    m_isInitialized = false;
    
    qCInfo(bootstrapLog) << "========== 应用程序已关闭 ==========";
}

// 其他辅助方法的实现...
void ApplicationBootstrap::setupApplicationProperties() {
    QApplication::setOrganizationName("YourCompany");
    QApplication::setApplicationName("RemoteControlSystem");
    QApplication::setApplicationVersion("2.0.0");
}

void ApplicationBootstrap::configureLogging() {
    // 配置日志输出
    QLoggingCategory::setFilterRules("*.debug=true\n*.info=true\n*.warning=true\n*.critical=true");
}

void ApplicationBootstrap::registerMetaTypes() {
    // 注册元类型
    qRegisterMetaType<UserRole>("UserRole");
    qRegisterMetaType<Permissions>("Permissions");
    // ... 其他类型
}

void ApplicationBootstrap::registerQmlTypes() {
    // 注册 QML 类型（如果需要）
}

void ApplicationBootstrap::printSystemInfo() {
    qCInfo(bootstrapLog) << "========== 系统信息 ==========";
    qCInfo(bootstrapLog) << "应用程序:" << QApplication::applicationName();
    qCInfo(bootstrapLog) << "版本:" << QApplication::applicationVersion();
    qCInfo(bootstrapLog) << "Qt 版本:" << qVersion();
    qCInfo(bootstrapLog) << "============================";
}

} // namespace RCS
```

---

## 📊 启动流程总结

### 1. 应用启动阶段（main.cpp）

```cpp
int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    
    // 1. 创建启动器
    RCS::ApplicationBootstrap bootstrap;
    
    // 2. 初始化（只启动核心服务）
    if (!bootstrap.initialize()) {
        return -1;
    }
    
    // 3. 创建 QML 引擎
    QQmlApplicationEngine engine;
    
    // 4. 配置 QML 引擎（只创建登录 ViewModel）
    bootstrap.configureQmlEngine(&engine);
    
    // 5. 加载 QML
    engine.load(QStringLiteral("qrc:/qml/main.qml"));
    
    // 6. 运行事件循环
    return app.exec();
}
```

### 2. 登录成功阶段

```
用户输入用户名密码
    ↓
loginViewModel.login()
    ↓
UserService.login() 验证成功
    ↓
emit loginSucceeded()
    ↓
ApplicationBootstrap::onUserLoggedIn()
    ├─ startBusinessServicesForRole() → 启动业务服务
    ├─ createViewModelsForRole() → 创建 ViewModel
    └─ emit roleViewModelsReady() → 通知 QML 切换界面
```

### 3. 登出阶段

```
用户点击登出
    ↓
loginViewModel.logout()
    ↓
emit logoutSucceeded()
    ↓
ApplicationBootstrap::onUserLoggedOut()
    ├─ stopBusinessServices() → 停止业务服务
    ├─ cleanupBusinessViewModels() → 清理 ViewModel
    └─ emit userLoggedOut() → 通知 QML 返回登录界面
```

---

**版本：** 1.0  
**创建日期：** 2025-11-27

