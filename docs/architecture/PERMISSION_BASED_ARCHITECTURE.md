# 基于权限的应用架构设计

## 📋 目录
1. [核心问题](#核心问题)
2. [架构设计原则](#架构设计原则)
3. [服务生命周期管理](#服务生命周期管理)
4. [ViewModel生命周期管理](#viewmodel生命周期管理)
5. [权限控制流程](#权限控制流程)
6. [ApplicationBootstrap重新设计](#applicationbootstrap重新设计)
7. [完整示例](#完整示例)

---

## 🎯 核心问题

### 当前需求分析

```
应用启动
    ↓
登录界面
    ├─ 管理员登录 → 开发人员界面 → 可以使用测试功能、启动服务
    └─ 操作人员登录 → 操作界面 → 可以控制电机、气缸等
    
问题：
1. 未登录前，哪些服务应该启动？哪些不应该启动？
2. 登录后，如何根据权限启动相应的服务？
3. ViewModel 应该何时创建？如何根据权限控制访问？
4. 服务的生命周期如何管理？
```

---

## 🏗️ 架构设计原则

### 1. 分层服务管理

```
┌─────────────────────────────────────────────────────────┐
│                    核心服务层                            │
│  (应用启动时立即启动，不需要权限)                         │
│  - EventBus (事件总线)                                   │
│  - ServiceContainer (服务容器)                           │
│  - ConfigurationManager (配置管理)                       │
│  - LogManager (日志管理)                                 │
│  - ErrorManager (错误管理)                               │
│  - SecurityManager (安全管理)                            │
│  - PermissionManager (权限管理)                          │
│  - UserService (用户服务)                                │
└─────────────────────────────────────────────────────────┘
                         ↓
┌─────────────────────────────────────────────────────────┐
│                  业务服务层                              │
│  (登录后根据权限启动)                                    │
│                                                          │
│  开发人员权限 (Developer):                               │
│  - CommunicationService (通信服务 - 完全控制)            │
│  - MotorService (电机服务 - 测试模式)                    │
│  - CylinderService (气缸服务 - 测试模式)                 │
│  - CameraService (相机服务 - 测试模式)                   │
│  - JoystickService (手柄服务 - 测试模式)                 │
│                                                          │
│  操作人员权限 (Operator):                                │
│  - MotorService (电机服务 - 操作模式)                    │
│  - CylinderService (气缸服务 - 操作模式)                 │
│  - CameraService (相机服务 - 操作模式)                   │
│  - JoystickService (手柄服务 - 操作模式)                 │
└─────────────────────────────────────────────────────────┘
```

### 2. ViewModel 延迟创建

```
应用启动 → 只创建 LoginViewModel
           ↓
       登录成功
           ↓
    根据用户角色创建对应的 ViewModel
           ↓
    ┌──────────────────────────────┐
    │  开发人员 (Developer)         │
    │  - DeveloperViewModel        │
    │    ├─ MotorTestViewModel     │
    │    ├─ CylinderTestViewModel  │
    │    ├─ CameraTestViewModel    │
    │    ├─ SerialTestViewModel    │
    │    └─ UdpTestViewModel       │
    │  - DeviceConfigTestViewModel │
    │  - UserManagementViewModel   │
    │  - LogViewModel              │
    └──────────────────────────────┘
    
    ┌──────────────────────────────┐
    │  操作人员 (Operator)          │
    │  - OperationViewModel        │
    │    ├─ AutoModeViewModel      │
    │    ├─ ManualModeViewModel    │
    │    └─ ThreeDViewModel        │
    │  - SystemStateViewModel      │
    │  - JoystickViewModel         │
    └──────────────────────────────┘
```

---

## ⚙️ 服务生命周期管理

### 服务状态机

```cpp
enum class ServiceLifecycleState {
    NotCreated,      // 未创建
    Created,         // 已创建但未初始化
    Initialized,     // 已初始化但未启动
    Running,         // 运行中
    Paused,          // 暂停
    Stopped,         // 已停止
    Error            // 错误状态
};
```

### 服务管理器设计

```cpp
// src/application/ServiceLifecycleManager.h
#pragma once

#include <QObject>
#include <QMap>
#include <memory>
#include "../common/types/CoreTypes.h"

namespace RCS {

class IService;

/**
 * @brief 服务生命周期管理器
 * 
 * 负责管理服务的创建、初始化、启动、停止和销毁
 */
class ServiceLifecycleManager : public QObject {
    Q_OBJECT
    
public:
    explicit ServiceLifecycleManager(QObject* parent = nullptr);
    
    /**
     * @brief 注册核心服务（应用启动时立即创建）
     */
    void registerCoreServices();
    
    /**
     * @brief 启动核心服务
     */
    bool startCoreServices();
    
    /**
     * @brief 根据用户角色启动业务服务
     * @param role 用户角色
     * @param permissions 用户权限
     */
    bool startBusinessServices(UserRole role, Permissions permissions);
    
    /**
     * @brief 停止业务服务
     */
    void stopBusinessServices();
    
    /**
     * @brief 停止所有服务
     */
    void stopAllServices();
    
    /**
     * @brief 获取服务
     */
    template<typename T>
    std::shared_ptr<T> getService() const;
    
    /**
     * @brief 检查服务是否正在运行
     */
    bool isServiceRunning(const QString& serviceName) const;
    
signals:
    void serviceStarted(const QString& serviceName);
    void serviceStopped(const QString& serviceName);
    void serviceError(const QString& serviceName, const QString& error);
    
private:
    struct ServiceInfo {
        std::shared_ptr<IService> service;
        ServiceLifecycleState state;
        bool requiresPermission;
        UserRole minimumRole;
        Permissions requiredPermissions;
    };
    
    QMap<QString, ServiceInfo> m_services;
    
    // 创建具体服务
    void createCommunicationService();
    void createMotorService();
    void createCylinderService();
    void createCameraService();
    void createJoystickService();
    
    // 检查权限
    bool checkServicePermission(const ServiceInfo& info, 
                               UserRole role, 
                               Permissions permissions) const;
};

} // namespace RCS
```

### 服务启动策略

```cpp
// ApplicationBootstrap.cpp 中的实现

bool ApplicationBootstrap::initialize() {
    // ========== 阶段 1: 创建核心组件 ==========
    m_container = std::make_unique<ServiceContainer>();
    m_coreArchitecture = std::make_unique<CoreArchitecture>();
    
    // ========== 阶段 2: 创建核心服务（无需权限）==========
    if (!createCoreServices()) {
        return false;
    }
    
    // ========== 阶段 3: 启动核心服务 ==========
    if (!startCoreServices()) {
        return false;
    }
    
    // 注意：业务服务不在这里启动，而是在登录成功后启动
    
    m_isInitialized = true;
    return true;
}

bool ApplicationBootstrap::createCoreServices() {
    // 1. 配置管理器
    m_configManager = std::make_unique<ConfigurationManager>();
    m_container->registerService(m_configManager);
    
    // 2. 日志管理器
    m_logManager = new LogManager(this);
    m_container->registerService(m_logManager);
    
    // 3. 错误管理器
    m_errorManager = new ErrorManager(this);
    m_container->registerService(m_errorManager);
    
    // 4. 安全管理器
    m_securityManager = new SecurityManager(this);
    m_container->registerService(m_securityManager);
    
    // 5. 权限管理器
    m_permissionManager = std::make_unique<PermissionManager>();
    m_container->registerService(m_permissionManager);
    
    // 6. 用户服务（用于登录）
    m_userService = std::make_unique<UserService>();
    m_container->registerService(m_userService);
    
    // 7. 日志服务
    m_logService = std::make_unique<LogService>();
    m_container->registerService(m_logService);
    
    return true;
}

bool ApplicationBootstrap::startCoreServices() {
    // 初始化核心服务
    if (!m_configManager->initialize()) return false;
    if (!m_logManager->initialize()) return false;
    if (!m_errorManager->initialize()) return false;
    if (!m_securityManager->initialize()) return false;
    if (!m_permissionManager->initialize()) return false;
    if (!m_userService->initialize()) return false;
    if (!m_logService->initialize()) return false;
    
    return true;
}

// 登录成功后调用
bool ApplicationBootstrap::startBusinessServicesForRole(UserRole role, Permissions permissions) {
    qCInfo(bootstrapLog) << "为角色启动业务服务:" << roleToString(role);
    
    // 创建服务生命周期管理器（如果还没有）
    if (!m_serviceLifecycleManager) {
        m_serviceLifecycleManager = std::make_unique<ServiceLifecycleManager>();
    }
    
    // 根据角色启动服务
    return m_serviceLifecycleManager->startBusinessServices(role, permissions);
}

// 登出时调用
void ApplicationBootstrap::stopBusinessServices() {
    qCInfo(bootstrapLog) << "停止业务服务";
    
    if (m_serviceLifecycleManager) {
        m_serviceLifecycleManager->stopBusinessServices();
    }
    
    // 清理业务相关的 ViewModel
    cleanupBusinessViewModels();
}
```

---

## 📱 ViewModel生命周期管理

### ViewModel 工厂模式

```cpp
// src/viewmodels/ViewModelFactory.h
#pragma once

#include <QObject>
#include <QQmlApplicationEngine>
#include <memory>
#include "../common/types/CoreTypes.h"

namespace RCS {

class ServiceContainer;
class DeveloperViewModel;
class OperationViewModel;

/**
 * @brief ViewModel 工厂
 * 
 * 负责根据用户角色创建对应的 ViewModel
 */
class ViewModelFactory : public QObject {
    Q_OBJECT
    
public:
    explicit ViewModelFactory(ServiceContainer* container, QObject* parent = nullptr);
    
    /**
     * @brief 为开发人员角色创建 ViewModels
     */
    DeveloperViewModel* createDeveloperViewModels(QQmlApplicationEngine* engine);
    
    /**
     * @brief 为操作人员角色创建 ViewModels
     */
    OperationViewModel* createOperatorViewModels(QQmlApplicationEngine* engine);
    
    /**
     * @brief 为工程师角色创建 ViewModels
     */
    QObject* createEngineerViewModels(QQmlApplicationEngine* engine);
    
    /**
     * @brief 清理 ViewModels
     */
    void cleanupViewModels();
    
private:
    ServiceContainer* m_container;
    
    // 创建测试 ViewModels
    void createTestViewModels(QQmlApplicationEngine* engine);
    
    // 创建业务 ViewModels
    void createBusinessViewModels(QQmlApplicationEngine* engine);
    
    // 创建操作 ViewModels
    void createOperationViewModels(QQmlApplicationEngine* engine);
};

} // namespace RCS
```

### ViewModel 注册策略

```cpp
void ApplicationBootstrap::configureQmlEngine(QQmlApplicationEngine* engine) {
    auto rootContext = engine->rootContext();
    
    // ========== 阶段 1: 注册核心 ViewModel（总是创建）==========
    
    // 1. 登录 ViewModel
    m_loginViewModel = new LoginViewModel(engine);
    m_container->injectDependencies(m_loginViewModel);
    rootContext->setContextProperty("loginViewModel", m_loginViewModel);
    
    // 2. 系统状态 ViewModel（只读，所有角色都可以看）
    auto systemStateViewModel = new SystemStateViewModel(engine);
    m_container->injectDependencies(systemStateViewModel);
    rootContext->setContextProperty("systemStateViewModel", systemStateViewModel);
    
    // ========== 阶段 2: 监听登录成功事件 ==========
    connect(m_loginViewModel, &LoginViewModel::loginSucceeded,
            this, &ApplicationBootstrap::onUserLoggedIn);
    
    connect(m_loginViewModel, &LoginViewModel::logoutSucceeded,
            this, &ApplicationBootstrap::onUserLoggedOut);
    
    // ========== 阶段 3: 业务 ViewModel 延迟创建 ==========
    // 不在这里创建，而是在 onUserLoggedIn() 中根据角色创建
}

void ApplicationBootstrap::onUserLoggedIn() {
    auto userInfo = m_loginViewModel->getCurrentUserInfo();
    auto role = userInfo.role;
    auto permissions = userInfo.permissions;
    
    qCInfo(bootstrapLog) << "用户登录成功:" << userInfo.username 
                         << "角色:" << roleToString(role);
    
    // 1. 启动业务服务
    if (!startBusinessServicesForRole(role, permissions)) {
        qCCritical(bootstrapLog) << "启动业务服务失败";
        return;
    }
    
    // 2. 创建对应的 ViewModel
    createViewModelsForRole(role, permissions);
    
    // 3. 通知 QML 切换界面
    emit roleViewModelsReady(role);
}

void ApplicationBootstrap::createViewModelsForRole(UserRole role, Permissions permissions) {
    if (!m_viewModelFactory) {
        m_viewModelFactory = std::make_unique<ViewModelFactory>(m_container.get());
    }
    
    // 获取 QML 引擎
    auto engine = qobject_cast<QQmlApplicationEngine*>(
        qApp->property("qmlEngine").value<QObject*>()
    );
    
    if (!engine) {
        qCCritical(bootstrapLog) << "无法获取 QML 引擎";
        return;
    }
    
    auto rootContext = engine->rootContext();
    
    switch (role) {
        case UserRole::Developer: {
            // 创建开发人员 ViewModels
            auto developerViewModel = m_viewModelFactory->createDeveloperViewModels(engine);
            rootContext->setContextProperty("developerViewModel", developerViewModel);
            
            // 创建用户管理 ViewModel（仅开发人员）
            auto userMgmtViewModel = new UserManagementViewModel(engine);
            m_container->injectDependencies(userMgmtViewModel);
            rootContext->setContextProperty("userManagementViewModel", userMgmtViewModel);
            
            // 创建日志 ViewModel（仅开发人员）
            auto logViewModel = new LogViewModel(engine);
            m_container->injectDependencies(logViewModel);
            rootContext->setContextProperty("logViewModel", logViewModel);
            
            break;
        }
        
        case UserRole::Engineer:
        case UserRole::Operator: {
            // 创建操作人员 ViewModels
            auto operationViewModel = m_viewModelFactory->createOperatorViewModels(engine);
            rootContext->setContextProperty("operationViewModel", operationViewModel);
            
            break;
        }
    }
}

void ApplicationBootstrap::onUserLoggedOut() {
    qCInfo(bootstrapLog) << "用户登出";
    
    // 1. 停止业务服务
    stopBusinessServices();
    
    // 2. 清理业务 ViewModel
    cleanupBusinessViewModels();
    
    // 3. 通知 QML 返回登录界面
    emit userLoggedOut();
}

void ApplicationBootstrap::cleanupBusinessViewModels() {
    if (m_viewModelFactory) {
        m_viewModelFactory->cleanupViewModels();
    }
    
    // 清理 QML 上下文中的 ViewModel
    // 注意：这里需要小心处理，避免 QML 访问已删除的对象
}
```

---

## 🔐 权限控制流程

### 完整的权限检查流程

```
用户操作 (QML)
    ↓
ViewModel 方法调用
    ↓
检查权限 (PermissionManager)
    ├─ 有权限 → 调用 Service
    │              ↓
    │          Service 再次检查权限
    │              ↓
    │          执行业务逻辑
    │              ↓
    │          返回结果
    │
    └─ 无权限 → 发出 permissionDenied 信号
                    ↓
                QML 显示错误提示
```

### 权限检查实现

```cpp
// MotorTestViewModel.cpp
void MotorTestViewModel::startMotor() {
    // 1. 检查权限
    if (!m_permissionManager->hasPermission(Permission::Execute)) {
        emit error("无权限执行此操作");
        m_permissionManager->permissionDenied("startMotor", "需要执行权限");
        return;
    }
    
    // 2. 检查服务是否可用
    if (!m_motorService) {
        emit error("电机服务未启动");
        return;
    }
    
    // 3. 调用服务
    auto result = m_motorService->startMotor(m_currentMotorId);
    
    if (!result.success) {
        emit error(result.errorMessage);
    }
}

// MotorService.cpp
DeviceOperationResult MotorService::startMotor(const QString& motorId) {
    // 1. 服务层再次检查权限（双重保险）
    if (!m_permissionManager->hasPermission(Permission::Execute)) {
        return DeviceOperationResult(false, "无权限执行此操作");
    }
    
    // 2. 检查服务状态
    if (m_state != ServiceLifecycleState::Running) {
        return DeviceOperationResult(false, "服务未运行");
    }
    
    // 3. 执行业务逻辑
    // ...
}
```

### 服务权限配置

```cpp
// ApplicationBootstrap.cpp
void ApplicationBootstrap::configureServicePermissions() {
    auto permMgr = m_permissionManager.get();
    
    // ========== 开发人员权限 ==========
    // 可以访问所有测试功能
    permMgr->registerActionRole("motor.test", UserRole::Developer);
    permMgr->registerActionRole("cylinder.test", UserRole::Developer);
    permMgr->registerActionRole("camera.test", UserRole::Developer);
    permMgr->registerActionRole("serial.test", UserRole::Developer);
    permMgr->registerActionRole("udp.test", UserRole::Developer);
    permMgr->registerActionRole("user.manage", UserRole::Developer);
    permMgr->registerActionRole("config.modify", UserRole::Developer);
    
    // ========== 工程师权限 ==========
    // 可以访问部分测试功能和操作功能
    permMgr->registerActionRole("motor.operate", UserRole::Engineer);
    permMgr->registerActionRole("cylinder.operate", UserRole::Engineer);
    permMgr->registerActionRole("camera.operate", UserRole::Engineer);
    permMgr->registerActionRole("config.view", UserRole::Engineer);
    
    // ========== 操作人员权限 ==========
    // 只能访问操作功能
    permMgr->registerActionRole("motor.operate", UserRole::Operator);
    permMgr->registerActionRole("cylinder.operate", UserRole::Operator);
    permMgr->registerActionRole("camera.operate", UserRole::Operator);
}
```

---

## 🚀 ApplicationBootstrap重新设计

### 完整的启动流程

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
    
signals:
    /**
     * @brief 角色 ViewModels 准备就绪
     */
    void roleViewModelsReady(UserRole role);
    
    /**
     * @brief 用户登出
     */
    void userLoggedOut();
    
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

### 启动时序图

```
main.cpp
    │
    ├─ 创建 ApplicationBootstrap
    │
    ├─ bootstrap.initialize()
    │   ├─ 创建 ServiceContainer
    │   ├─ 创建 CoreArchitecture (EventBus)
    │   ├─ 创建核心服务
    │   │   ├─ ConfigurationManager
    │   │   ├─ LogManager
    │   │   ├─ ErrorManager
    │   │   ├─ SecurityManager
    │   │   ├─ PermissionManager
    │   │   ├─ UserService
    │   │   └─ LogService
    │   └─ 启动核心服务
    │
    ├─ bootstrap.configureQmlEngine(engine)
    │   ├─ 创建 LoginViewModel
    │   ├─ 注册到 QML
    │   └─ 监听登录事件
    │
    ├─ engine.load("main.qml")
    │   └─ 显示登录界面
    │
    └─ app.exec()
        │
        ├─ 用户输入用户名密码
        │
        ├─ loginViewModel.login()
        │   ├─ UserService.login()
        │   └─ 登录成功 → emit loginSucceeded()
        │
        ├─ ApplicationBootstrap::onUserLoggedIn()
        │   ├─ 获取用户角色和权限
        │   ├─ startBusinessServicesForRole()
        │   │   ├─ 创建 ServiceLifecycleManager
        │   │   └─ 启动业务服务
        │   │       ├─ CommunicationService
        │   │       ├─ MotorService
        │   │       ├─ CylinderService
        │   │       ├─ CameraService
        │   │       └─ JoystickService
        │   ├─ createViewModelsForRole()
        │   │   ├─ 创建 ViewModelFactory
        │   │   └─ 根据角色创建 ViewModel
        │   │       ├─ Developer → DeveloperViewModel
        │   │       └─ Operator → OperationViewModel
        │   └─ emit roleViewModelsReady(role)
        │
        ├─ QML 监听 roleViewModelsReady
        │   └─ 切换到对应界面
        │       ├─ Developer → DeveloperView.qml
        │       └─ Operator → OperationView.qml
        │
        └─ 用户操作...
            │
            ├─ 用户点击登出
            │
            ├─ loginViewModel.logout()
            │   └─ emit logoutSucceeded()
            │
            ├─ ApplicationBootstrap::onUserLoggedOut()
            │   ├─ stopBusinessServices()
            │   ├─ cleanupBusinessViewModels()
            │   └─ emit userLoggedOut()
            │
            └─ QML 监听 userLoggedOut
                └─ 返回登录界面
```

---

## 💡 完整示例

### 1. main.qml

```qml
// qml/main.qml
import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Window 2.15

ApplicationWindow {
    id: root
    visible: true
    width: 1920
    height: 1080
    title: "远程控制系统 V2"
    
    // ========== 状态管理 ==========
    property bool isLoggedIn: loginViewModel.isLoggedIn
    property int currentRole: -1  // UserRole 枚举值
    
    // ========== 主界面切换 ==========
    StackView {
        id: mainStack
        anchors.fill: parent
        initialItem: loginPage
        
        // 登录页面
        Component {
            id: loginPage
            LoginView {
                onLoginSucceeded: {
                    // 登录成功，等待 roleViewModelsReady 信号
                }
            }
        }
        
        // 开发人员界面
        Component {
            id: developerPage
            DeveloperView {
                onLogoutRequested: {
                    loginViewModel.logout()
                }
            }
        }
        
        // 操作人员界面
        Component {
            id: operatorPage
            OperationView {
                onLogoutRequested: {
                    loginViewModel.logout()
                }
            }
        }
    }
    
    // ========== 监听 ApplicationBootstrap 信号 ==========
    Connections {
        target: applicationBootstrap  // C++ 中注册的全局对象
        
        // 角色 ViewModels 准备就绪
        function onRoleViewModelsReady(role) {
            console.log("角色 ViewModels 准备就绪:", role)
            currentRole = role
            
            // 根据角色切换界面
            if (role === 2) {  // UserRole::Developer
                mainStack.replace(developerPage)
            } else if (role === 0) {  // UserRole::Operator
                mainStack.replace(operatorPage)
            }
        }
        
        // 用户登出
        function onUserLoggedOut() {
            console.log("用户已登出")
            currentRole = -1
            mainStack.replace(loginPage)
        }
    }
    
    // ========== 退出确认对话框 ==========
    Dialog {
        id: exitDialog
        title: "退出确认"
        standardButtons: Dialog.Yes | Dialog.No
        
        Label {
            text: "确定要退出系统吗？"
        }
        
        onAccepted: {
            if (isLoggedIn) {
                loginViewModel.logout()
            }
            Qt.quit()
        }
    }
    
    // ========== 窗口关闭事件 ==========
    onClosing: {
        close.accepted = false
        exitDialog.open()
    }
}
```

### 2. LoginView.qml

```qml
// qml/views/LoginView.qml
import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

Item {
    id: root
    
    signal loginSucceeded()
    
    ColumnLayout {
        anchors.centerIn: parent
        spacing: 20
        
        Label {
            text: "远程控制系统 V2"
            font.pixelSize: 32
            Layout.alignment: Qt.AlignHCenter
        }
        
        TextField {
            id: usernameField
            placeholderText: "用户名"
            Layout.preferredWidth: 300
        }
        
        TextField {
            id: passwordField
            placeholderText: "密码"
            echoMode: TextInput.Password
            Layout.preferredWidth: 300
            
            onAccepted: loginButton.clicked()
        }
        
        CheckBox {
            id: rememberMeCheckbox
            text: "记住我"
            checked: loginViewModel.rememberMe
            onCheckedChanged: loginViewModel.rememberMe = checked
        }
        
        Button {
            id: loginButton
            text: "登录"
            Layout.preferredWidth: 300
            enabled: usernameField.text.length > 0 && passwordField.text.length > 0
            
            onClicked: {
                loginViewModel.login(usernameField.text, passwordField.text)
            }
        }
        
        Label {
            text: loginViewModel.errorMessage
            color: "red"
            visible: loginViewModel.errorMessage.length > 0
            Layout.preferredWidth: 300
            wrapMode: Text.WordWrap
        }
        
        BusyIndicator {
            running: loginViewModel.isLoggingIn
            Layout.alignment: Qt.AlignHCenter
        }
    }
    
    // ========== 监听登录成功 ==========
    Connections {
        target: loginViewModel
        
        function onLoginSucceeded() {
            console.log("登录成功，用户:", loginViewModel.currentUsername)
            console.log("角色:", loginViewModel.currentRole)
            root.loginSucceeded()
            // 不需要在这里切换界面，等待 roleViewModelsReady 信号
        }
        
        function onLoginFailed(errorMessage) {
            console.error("登录失败:", errorMessage)
        }
    }
    
    // ========== 自动登录检查 ==========
    Component.onCompleted: {
        if (loginViewModel.checkAutoLogin()) {
            console.log("自动登录成功")
        }
    }
}
```

### 3. DeveloperView.qml

```qml
// qml/views/DeveloperView.qml
import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

Item {
    id: root
    
    signal logoutRequested()
    
    RowLayout {
        anchors.fill: parent
        spacing: 0
        
        // ========== 左侧导航栏 ==========
        Rectangle {
            Layout.preferredWidth: 200
            Layout.fillHeight: true
            color: "#2c3e50"
            
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 10
                spacing: 5
                
                Label {
                    text: "开发人员界面"
                    color: "white"
                    font.pixelSize: 18
                    font.bold: true
                }
                
                Label {
                    text: "用户: " + loginViewModel.currentDisplayName
                    color: "#ecf0f1"
                    font.pixelSize: 12
                }
                
                Rectangle {
                    Layout.fillWidth: true
                    height: 1
                    color: "#34495e"
                }
                
                // 导航按钮
                NavigationButton {
                    text: "电机测试"
                    onClicked: {
                        developerViewModel.navigateToMotorTest()
                        contentStack.replace(motorTestPage)
                    }
                }
                
                NavigationButton {
                    text: "气缸测试"
                    onClicked: {
                        developerViewModel.navigateToCylinderTest()
                        contentStack.replace(cylinderTestPage)
                    }
                }
                
                NavigationButton {
                    text: "相机测试"
                    onClicked: {
                        developerViewModel.navigateToCameraTest()
                        contentStack.replace(cameraTestPage)
                    }
                }
                
                NavigationButton {
                    text: "串口测试"
                    onClicked: {
                        developerViewModel.navigateToSerialTest()
                        contentStack.replace(serialTestPage)
                    }
                }
                
                NavigationButton {
                    text: "UDP测试"
                    onClicked: {
                        developerViewModel.navigateToUdpTest()
                        contentStack.replace(udpTestPage)
                    }
                }
                
                Rectangle {
                    Layout.fillWidth: true
                    height: 1
                    color: "#34495e"
                }
                
                NavigationButton {
                    text: "用户管理"
                    onClicked: {
                        contentStack.replace(userManagementPage)
                    }
                }
                
                NavigationButton {
                    text: "日志查看"
                    onClicked: {
                        contentStack.replace(logViewPage)
                    }
                }
                
                Item {
                    Layout.fillHeight: true
                }
                
                Button {
                    text: "登出"
                    Layout.fillWidth: true
                    onClicked: root.logoutRequested()
                }
            }
        }
        
        // ========== 右侧内容区域 ==========
        StackView {
            id: contentStack
            Layout.fillWidth: true
            Layout.fillHeight: true
            
            initialItem: Item {
                Label {
                    anchors.centerIn: parent
                    text: "请从左侧选择功能模块"
                    font.pixelSize: 24
                    color: "#7f8c8d"
                }
            }
            
            // 页面组件
            Component {
                id: motorTestPage
                MotorTestView {
                    viewModel: developerViewModel.motorTestViewModel
                }
            }
            
            Component {
                id: cylinderTestPage
                CylinderTestView {
                    viewModel: developerViewModel.cylinderTestViewModel
                }
            }
            
            Component {
                id: cameraTestPage
                CameraTestView {
                    viewModel: developerViewModel.cameraTestViewModel
                }
            }
            
            Component {
                id: serialTestPage
                SerialTestView {
                    viewModel: developerViewModel.serialTestViewModel
                }
            }
            
            Component {
                id: udpTestPage
                UdpTestView {
                    viewModel: developerViewModel.udpTestViewModel
                }
            }
            
            Component {
                id: userManagementPage
                UserManagementView {}
            }
            
            Component {
                id: logViewPage
                LogView {}
            }
        }
    }
    
    // ========== 导航按钮组件 ==========
    component NavigationButton: Button {
        Layout.fillWidth: true
        flat: true
        
        contentItem: Label {
            text: parent.text
            color: "white"
            horizontalAlignment: Text.AlignLeft
            verticalAlignment: Text.AlignVCenter
            leftPadding: 10
        }
        
        background: Rectangle {
            color: parent.hovered ? "#34495e" : "transparent"
            radius: 4
        }
    }
}
```

### 4. MotorTestView.qml

```qml
// qml/views/testing/MotorTestView.qml
import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

Item {
    id: root
    
    // 从 DeveloperViewModel 传入
    required property var viewModel
    
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 20
        
        Label {
            text: "电机测试"
            font.pixelSize: 24
            font.bold: true
        }
        
        // ========== 电机选择 ==========
        GroupBox {
            title: "电机选择"
            Layout.fillWidth: true
            
            ComboBox {
                id: motorSelector
                model: viewModel.availableMotors
                currentIndex: viewModel.currentMotorIndex
                onCurrentIndexChanged: viewModel.currentMotorIndex = currentIndex
            }
        }
        
        // ========== 电机状态 ==========
        GroupBox {
            title: "电机状态"
            Layout.fillWidth: true
            
            GridLayout {
                columns: 2
                rowSpacing: 10
                columnSpacing: 20
                
                Label { text: "状态:" }
                Label { 
                    text: viewModel.motorStatus
                    color: viewModel.isConnected ? "green" : "red"
                }
                
                Label { text: "速度:" }
                Label { text: viewModel.currentSpeed + " RPM" }
                
                Label { text: "位置:" }
                Label { text: viewModel.currentPosition + "°" }
                
                Label { text: "温度:" }
                Label { 
                    text: viewModel.temperature + "°C"
                    color: viewModel.temperature > 60 ? "red" : "black"
                }
            }
        }
        
        // ========== 电机控制 ==========
        GroupBox {
            title: "电机控制"
            Layout.fillWidth: true
            
            ColumnLayout {
                spacing: 10
                
                RowLayout {
                    Label { text: "目标速度:" }
                    SpinBox {
                        from: -3000
                        to: 3000
                        value: viewModel.targetSpeed
                        onValueChanged: viewModel.targetSpeed = value
                    }
                    Label { text: "RPM" }
                }
                
                RowLayout {
                    spacing: 10
                    
                    Button {
                        text: "启动"
                        enabled: viewModel.canStart
                        onClicked: viewModel.startMotor()
                    }
                    
                    Button {
                        text: "停止"
                        enabled: viewModel.canStop
                        onClicked: viewModel.stopMotor()
                    }
                    
                    Button {
                        text: "回零"
                        enabled: viewModel.canHome
                        onClicked: viewModel.homeMotor()
                    }
                }
            }
        }
        
        Item {
            Layout.fillHeight: true
        }
    }
    
    // ========== 错误提示 ==========
    Connections {
        target: viewModel
        
        function onError(message) {
            errorDialog.text = message
            errorDialog.open()
        }
    }
    
    Dialog {
        id: errorDialog
        title: "错误"
        property string text: ""
        standardButtons: Dialog.Ok
        
        Label {
            text: errorDialog.text
        }
    }
}
```

---

## 📊 总结

### 关键设计要点

1. **分层服务管理**
   - 核心服务：应用启动时创建，无需权限
   - 业务服务：登录后根据权限创建

2. **延迟创建 ViewModel**
   - 登录前：只创建 LoginViewModel
   - 登录后：根据角色创建对应的 ViewModel

3. **权限双重检查**
   - ViewModel 层检查权限
   - Service 层再次检查权限

4. **生命周期管理**
   - ServiceLifecycleManager 管理服务生命周期
   - ViewModelFactory 管理 ViewModel 创建
   - ApplicationBootstrap 协调整体流程

5. **事件驱动**
   - 监听登录成功事件启动业务服务
   - 监听登出事件清理业务资源

### 优势

✅ 安全性高：未登录无法访问业务功能  
✅ 资源高效：按需创建和销毁  
✅ 权限清晰：基于角色的访问控制  
✅ 易于扩展：新增角色只需添加对应的 ViewModel 创建逻辑  
✅ 职责分离：Bootstrap 只负责协调，具体创建由工厂类完成

---

**版本：** 1.0  
**创建日期：** 2025-11-27  
**最后更新：** 2025-11-27

