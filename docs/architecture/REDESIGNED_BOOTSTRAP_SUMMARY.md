# ApplicationBootstrap 重新设计 - 总结

## 🎯 核心设计思想

### 问题回答

**Q1: ViewModel 和 Service 在哪管理？**
- **Service**: 在 `ServiceLifecycleManager` 中管理
- **ViewModel**: 在 `ViewModelFactory` 中管理
- **协调者**: `ApplicationBootstrap` 负责协调整体流程

**Q2: 应用启动器里该如何设计？**

```
ApplicationBootstrap 职责分离：

1. initialize() 阶段
   ├─ 创建核心服务（EventBus, UserService, LogManager等）
   ├─ 启动核心服务
   └─ 配置权限规则

2. configureQmlEngine() 阶段
   ├─ 创建 LoginViewModel
   ├─ 注册到 QML
   └─ 监听登录事件

3. onUserLoggedIn() 阶段（登录成功后）
   ├─ 启动业务服务（通过 ServiceLifecycleManager）
   ├─ 创建 ViewModel（通过 ViewModelFactory）
   └─ 通知 QML 切换界面

4. onUserLoggedOut() 阶段（登出后）
   ├─ 停止业务服务
   ├─ 清理 ViewModel
   └─ 通知 QML 返回登录界面
```

**Q3: DeveloperViewModel 在哪注入？**
- 在 `ApplicationBootstrap::onUserLoggedIn()` 中
- 通过 `ViewModelFactory::createDeveloperViewModels()` 创建
- 注册到 QML 上下文：`rootContext->setContextProperty("developerViewModel", ...)`

**Q4: 什么时候创建和注入？**

| 组件类型 | 创建时机 | 注入时机 |
|---------|---------|---------|
| 核心服务 | `initialize()` | `initialize()` |
| 业务服务 | `onUserLoggedIn()` | `onUserLoggedIn()` |
| LoginViewModel | `configureQmlEngine()` | `configureQmlEngine()` |
| 业务 ViewModel | `onUserLoggedIn()` | `onUserLoggedIn()` |

---

## 📁 新增文件结构

```
src/
├── application/
│   ├── ApplicationBootstrap.h/cpp         ← 重新设计
│   ├── ServiceLifecycleManager.h/cpp      ← 新增
│   └── ServiceLifecycleState.h            ← 新增
│
└── viewmodels/
    ├── ViewModelFactory.h/cpp             ← 新增
    ├── DeveloperViewModel.h/cpp           ← 新增
    └── OperationViewModel.h/cpp           ← 新增
```

---

## 🔄 完整启动流程

### 时序图

```
main.cpp
    │
    ├─ new ApplicationBootstrap()
    │   └─ 创建 ServiceContainer, CoreArchitecture
    │
    ├─ bootstrap.initialize()
    │   ├─ 创建核心服务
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
        ├─ 【用户登录】
        │   ├─ loginViewModel.login(username, password)
        │   ├─ UserService.login() → 验证成功
        │   └─ emit loginSucceeded()
        │
        ├─ ApplicationBootstrap::onUserLoggedIn()
        │   │
        │   ├─ 【启动业务服务】
        │   │   ├─ new ServiceLifecycleManager()
        │   │   └─ startBusinessServices(role, permissions)
        │   │       ├─ 创建 CommunicationService
        │   │       ├─ 创建 MotorService
        │   │       ├─ 创建 CylinderService
        │   │       ├─ 创建 CameraService
        │   │       ├─ 创建 JoystickService
        │   │       └─ 根据权限启动服务
        │   │
        │   ├─ 【创建 ViewModel】
        │   │   ├─ new ViewModelFactory()
        │   │   └─ createViewModelsForRole(role)
        │   │       │
        │   │       ├─ 如果是 Developer:
        │   │       │   ├─ createDeveloperViewModels()
        │   │       │   │   ├─ new DeveloperViewModel()
        │   │       │   │   ├─ new MotorTestViewModel()
        │   │       │   │   ├─ new CylinderTestViewModel()
        │   │       │   │   ├─ new CameraTestViewModel()
        │   │       │   │   ├─ new SerialTestViewModel()
        │   │       │   │   └─ new UdpTestViewModel()
        │   │       │   ├─ createUserManagementViewModel()
        │   │       │   └─ createLogViewModel()
        │   │       │
        │   │       └─ 如果是 Operator:
        │   │           ├─ createOperatorViewModels()
        │   │           │   ├─ new OperationViewModel()
        │   │           │   ├─ new AutoModeViewModel()
        │   │           │   ├─ new ManualModeViewModel()
        │   │           │   └─ new ThreeDViewModel()
        │   │           └─ createSystemStateViewModel()
        │   │
        │   └─ emit roleViewModelsReady(role)
        │
        ├─ QML 监听 roleViewModelsReady
        │   └─ 切换到对应界面
        │       ├─ Developer → DeveloperView.qml
        │       └─ Operator → OperationView.qml
        │
        ├─ 【用户使用系统】
        │   └─ ...
        │
        ├─ 【用户登出】
        │   ├─ loginViewModel.logout()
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

## 💡 关键代码片段

### 1. ApplicationBootstrap 核心方法

```cpp
// 初始化（只启动核心服务）
bool ApplicationBootstrap::initialize() {
    createCoreServices();    // 创建核心服务
    startCoreServices();     // 启动核心服务
    configureServicePermissions();  // 配置权限
    // 不启动业务服务！
}

// 配置 QML（只创建登录 ViewModel）
void ApplicationBootstrap::configureQmlEngine(QQmlApplicationEngine* engine) {
    m_loginViewModel = new LoginViewModel(engine);
    rootContext->setContextProperty("loginViewModel", m_loginViewModel);
    
    connect(m_loginViewModel, &LoginViewModel::loginSucceeded,
            this, &ApplicationBootstrap::onUserLoggedIn);
    // 不创建业务 ViewModel！
}

// 登录成功处理
void ApplicationBootstrap::onUserLoggedIn() {
    auto userInfo = m_loginViewModel->getCurrentUserInfo();
    
    // 1. 启动业务服务
    startBusinessServicesForRole(userInfo.role, userInfo.permissions);
    
    // 2. 创建 ViewModel
    createViewModelsForRole(userInfo.role, userInfo.permissions);
    
    // 3. 通知 QML
    emit roleViewModelsReady(userInfo.role);
}

// 登出处理
void ApplicationBootstrap::onUserLoggedOut() {
    stopBusinessServices();
    cleanupBusinessViewModels();
    emit userLoggedOut();
}
```

### 2. ServiceLifecycleManager 核心方法

```cpp
bool ServiceLifecycleManager::startBusinessServices(UserRole role, Permissions permissions) {
    // 创建所有业务服务
    createCommunicationService();
    createMotorService();
    createCylinderService();
    createCameraService();
    createJoystickService();
    
    // 根据权限启动服务
    for (auto& info : m_services) {
        if (checkServicePermission(info, role, permissions)) {
            startService(info);
        }
    }
}

bool ServiceLifecycleManager::checkServicePermission(const ServiceInfo& info,
                                                     UserRole role,
                                                     Permissions permissions) {
    // 检查角色
    if (role < info.minimumRole) return false;
    
    // 检查权限
    if ((permissions & info.requiredPermissions) != info.requiredPermissions) {
        return false;
    }
    
    return true;
}
```

### 3. ViewModelFactory 核心方法

```cpp
DeveloperViewModel* ViewModelFactory::createDeveloperViewModels(QQmlApplicationEngine* engine) {
    auto developerViewModel = new DeveloperViewModel(engine);
    
    // 创建测试 ViewModels
    auto motorTestVM = new MotorTestViewModel(engine);
    m_container->injectDependencies(motorTestVM);
    developerViewModel->setMotorTestViewModel(motorTestVM);
    
    auto cylinderTestVM = new CylinderTestViewModel(engine);
    m_container->injectDependencies(cylinderTestVM);
    developerViewModel->setCylinderTestViewModel(cylinderTestVM);
    
    // ... 其他测试 ViewModel
    
    return developerViewModel;
}

OperationViewModel* ViewModelFactory::createOperatorViewModels(QQmlApplicationEngine* engine) {
    auto operationViewModel = new OperationViewModel(engine);
    
    // 创建操作 ViewModels
    auto autoModeVM = new AutoModeViewModel(engine);
    m_container->injectDependencies(autoModeVM);
    operationViewModel->setAutoModeViewModel(autoModeVM);
    
    // ... 其他操作 ViewModel
    
    return operationViewModel;
}
```

---

## ✅ 设计优势

1. **安全性**
   - ✅ 未登录无法访问业务功能
   - ✅ 基于角色的访问控制
   - ✅ 双重权限检查（ViewModel + Service）

2. **资源效率**
   - ✅ 按需创建和销毁服务
   - ✅ 按需创建和销毁 ViewModel
   - ✅ 避免不必要的资源占用

3. **职责清晰**
   - ✅ ApplicationBootstrap：协调者
   - ✅ ServiceLifecycleManager：服务生命周期管理
   - ✅ ViewModelFactory：ViewModel 创建
   - ✅ PermissionManager：权限检查

4. **易于扩展**
   - ✅ 新增角色只需添加对应的创建逻辑
   - ✅ 新增服务只需在 ServiceLifecycleManager 中注册
   - ✅ 新增 ViewModel 只需在 ViewModelFactory 中添加

5. **可测试性**
   - ✅ 各组件职责单一，易于单元测试
   - ✅ 依赖注入，易于 Mock

---

##[object Object]实施步骤

### 第一步：创建新文件

1. `src/application/ServiceLifecycleState.h`
2. `src/application/ServiceLifecycleManager.h/cpp`
3. `src/viewmodels/ViewModelFactory.h/cpp`
4. `src/viewmodels/DeveloperViewModel.h/cpp`
5. `src/viewmodels/OperationViewModel.h/cpp`

### 第二步：修改现有文件

1. 重构 `ApplicationBootstrap.h/cpp`
   - 移除业务服务的直接创建
   - 添加 `onUserLoggedIn()` 和 `onUserLoggedOut()` 槽函数
   - 添加 `ServiceLifecycleManager` 和 `ViewModelFactory` 成员

2. 修改 `main.qml`
   - 添加状态管理
   - 监听 `roleViewModelsReady` 和 `userLoggedOut` 信号
   - 根据角色切换界面

### 第三步：测试

1. 测试登录流程
2. 测试权限控制
3. 测试服务启动/停止
4. 测试 ViewModel 创建/销毁
5. 测试登出流程

---

**版本：** 1.0  
**创建日期：** 2025-11-27  
**最后更新：** 2025-11-27

