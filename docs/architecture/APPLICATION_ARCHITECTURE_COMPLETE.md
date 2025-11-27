# 远程控制系统 V2 - 完整架构分析

## 📋 目录
1. [整体架构](#整体架构)
2. [启动流程](#启动流程)
3. [服务管理](#服务管理)
4. [ViewModel管理](#viewmodel管理)
5. [QML交互](#qml交互)
6. [DeveloperViewModel集成](#developerviewmodel集成)

---

## 🏗️ 整体架构

### 分层架构图

```
┌─────────────────────────────────────────────────────────────┐
│                    Presentation Layer (表示层)                │
│  ┌──────────────────────────────────────────────────────┐   │
│  │  QML Views (main.qml, DeveloperView.qml, etc.)      │   │
│  └────────────────────┬─────────────────────────────────┘   │
│                       │ 属性绑定 / 信号槽                      │
│  ┌────────────────────▼─────────────────────────────────┐   │
│  │  ViewModels (MotorTestViewModel, etc.)              │   │
│  └──────────────────────────────────────────────────────┘   │
└─────────────────────────────────────────────────────────────┘
                         │
                         │ 调用服务
                         ▼
┌─────────────────────────────────────────────────────────────┐
│                   Application Layer (应用层)                 │
│  ┌──────────────────────────────────────────────────────┐   │
│  │  ApplicationBootstrap (启动器)                       │   │
│  │  - 创建和配置所有组件                                  │   │
│  │  - 注册服务到容器                                      │   │
│  │  - 注册ViewModel到QML                                 │   │
│  └──────────────────────────────────────────────────────┘   │
│  ┌──────────────────────────────────────────────────────┐   │
│  │  Application Managers (应用管理器)                    │   │
│  │  - ConfigurationManager (配置管理)                    │   │
│  │  - LogManager (日志管理)                              │   │
│  │  - ErrorManager (错误管理)                            │   │
│  │  - SecurityManager (安全管理)                         │   │
│  └──────────────────────────────────────────────────────┘   │
└─────────────────────────────────────────────────────────────┘
                         │
                         │ 使用服务
                         ▼
┌─────────────────────────────────────────────────────────────┐
│                    Domain Layer (领域层)                     │
│  ┌──────────────────────────────────────────────────────┐   │
│  │  Domain Services (领域服务)                           │   │
│  │  - MotorService (电机服务)                            │   │
│  │  - CylinderService (气缸服务)                         │   │
│  │  - CameraService (相机服务)                           │   │
│  │  - CommunicationService (通信服务)                    │   │
│  │  - UserService (用户服务)                             │   │
│  └──────────────────────────────────────────────────────┘   │
└─────────────────────────────────────────────────────────────┘
                         │
                         │ 使用基础设施
                         ▼
┌─────────────────────────────────────────────────────────────┐
│                Infrastructure Layer (基础设施层)              │
│  ┌──────────────────────────────────────────────────────┐   │
│  │  Infrastructure Components (基础设施组件)             │   │
│  │  - SerialPortManager (串口管理)                       │   │
│  │  - UdpManager (UDP管理)                               │   │
│  │  - UserRepository (用户仓储)                          │   │
│  │  - LogRepository (日志仓储)                           │   │
│  └──────────────────────────────────────────────────────┘   │
└─────────────────────────────────────────────────────────────┘
                         │
                         │ 依赖
                         ▼
┌─────────────────────────────────────────────────────────────┐
│                      Core Layer (核心层)                     │
│  ┌──────────────────────────────────────────────────────┐   │
│  │  CoreArchitecture (核心架构)                          │   │
│  │  - EventBus (事件总线)                                │   │
│  │  - ServiceContainer (服务容器)                        │   │
│  └──────────────────────────────────────────────────────┘   │
└─────────────────────────────────────────────────────────────┘
```

---

##[object Object]## 完整启动时序图

```
main.cpp                ApplicationBootstrap              ServiceContainer         QML Engine
   │                           │                                │                      │
   │  1. new                   │                                │                      │
   ├──────────────────────────>│                                │                      │
   │                           │                                │                      │
   │  2. initialize()          │                                │                      │
   ├──────────────────────────>│                                │                      │
   │                           │                                │                      │
   │                           │  2.1 创建 ServiceContainer     │                      │
   │                           ├───────────────────────────────>│                      │
   │                           │                                │                      │
   │                           │  2.2 创建 CoreArchitecture     │                      │
   │                           │  (包含 EventBus)               │                      │
   │                           │                                │                      │
   │                           │  2.3 创建 Application Managers │                      │
   │                           │  - ConfigurationManager        │                      │
   │                           │  - LogManager                  │                      │
   │                           │  - ErrorManager                │                      │
   │                           │  - SecurityManager             │                      │
   │                           │                                │                      │
   │                           │  2.4 创建 Domain Services      │                      │
   │                           │  - CommunicationService        │                      │
   │                           │  - MotorService                │                      │
   │                           │  - CylinderService             │                      │
   │                           │  - CameraService               │                      │
   │                           │  - UserService                 │                      │
   │                           │                                │                      │
   │                           │  2.5 注册服务到容器            │                      │
   │                           ├───────────────────────────────>│                      │
   │                           │                                │                      │
   │                           │  2.6 自动依赖注入              │                      │
   │                           ├───────────────────────────────>│                      │
   │                           │                                │                      │
   │  3. configureQmlEngine()  │                                │                      │
   ├──────────────────────────>│                                │                      │
   │                           │                                │                      │
   │                           │  3.1 创建 ViewModels           │                      │
   │                           │  - SerialTestViewModel         │                      │
   │                           │  - MotorTestViewModel          │                      │
   │                           │  - CylinderTestViewModel       │                      │
   │                           │  - CameraTestViewModel         │                      │
   │                           │  - LoginViewModel              │                      │
   │                           │  - UserManagementViewModel     │                      │
   │                           │  - LogViewModel                │                      │
   │                           │  - JoystickViewModel           │                      │
   │                           │  - ThreeDViewModel             │                      │
   │                           │  - OperationViewModel          │                      │
   │                           │  - AutoModeViewModel           │                      │
   │                           │  - SystemStateViewModel        │                      │
   │                           │                                │                      │
   │                           │  3.2 注入依赖到 ViewModels     │                      │
   │                           ├───────────────────────────────>│                      │
   │                           │                                │                      │
   │                           │  3.3 注册 ViewModels 到 QML    │                      │
   │                           ├────────────────────────────────┼─────────────────────>│
   │                           │  setContextProperty()          │                      │
   │                           │                                │                      │
   │  4. engine.load()         │                                │                      │
   ├──────────────────────────────────────────────────────────────────────────────────>│
   │                           │                                │                      │
   │  5. app.exec()            │                                │                      │
   │  (进入事件循环)            │                                │                      │
```

### 详细启动步骤

#### 第一阶段：main.cpp
```cpp
int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    
    // 1. 创建启动器
    RCS::ApplicationBootstrap bootstrap;
    
    // 2. 初始化应用程序
    if (!bootstrap.initialize()) {
        return -1;
    }
    
    // 3. 创建QML引擎
    QQmlApplicationEngine engine;
    
    // 4. 配置QML引擎
    bootstrap.configureQmlEngine(&engine);
    
    // 5. 加载QML
    engine.load(QStringLiteral("qrc:/qml/main.qml"));
    
    // 6. 运行事件循环
    return app.exec();
}
```

#### 第二阶段：ApplicationBootstrap::initialize()
```cpp
bool ApplicationBootstrap::initialize() {
    // 1. 设置应用程序属性
    setupApplicationProperties();
    
    // 2. 配置日志系统
    configureLogging();
    
    // 3. 注册Qt元类型
    registerMetaTypes();
    
    // 4. 注册QML类型
    registerQmlTypes();
    
    // 5. 打印系统信息
    printSystemInfo();
    
    // 6. 配置应用层管理器
    if (!configureApplicationManagers()) {
        return false;
    }
    
    // 7. 配置核心架构
    if (!configureCoreArchitecture()) {
        return false;
    }
    
    // 8. 配置基础服务
    if (!configureBaseServices()) {
        return false;
    }
    
    // 9. 验证初始化结果
    if (!validateInitialization()) {
        return false;
    }
    
    m_isInitialized = true;
    return true;
}
```

---

## 🔧 服务管理

### 服务创建和注册流程

#### 1. 在 ApplicationBootstrap 中创建服务

```cpp
bool ApplicationBootstrap::configureBaseServices() {
    // 创建服务实例
    auto motorService = std::make_shared<MotorService>(this);
    
    // 注册到服务容器
    m_container->registerService(motorService);
    
    // 自动依赖注入（注入 EventBus, ErrorManager 等）
    m_container->injectDependencies(motorService);
    
    // 初始化服务
    if (!motorService->initialize()) {
        return false;
    }
    
    // 加载配置
    motorService->reloadMotorConfigs();
    
    return true;
}
```

#### 2. 服务容器管理

```cpp
// ServiceContainer 负责：
// 1. 存储服务实例
// 2. 提供服务查找
// 3. 自动依赖注入

// 注册服务
m_container->registerService<MotorService>(motorService);

// 获取服务
auto motorService = m_container->getService<MotorService>();

// 自动注入依赖
m_container->injectDependencies(motorService);
```

#### 3. 服务生命周期

```
创建 → 注册到容器 → 依赖注入 → 初始化 → 运行 → 关闭
  ↑                                              ↓
  └──────────── ApplicationBootstrap ────────────┘
```

---

## 📱 ViewModel管理

### ViewModel 创建和注册流程

#### 1. 在 ApplicationBootstrap::setupQmlContext() 中创建

```cpp
void ApplicationBootstrap::setupQmlContext(QQmlApplicationEngine* engine) {
    auto rootContext = engine->rootContext();
    
    // ========== 创建 ViewModel ==========
    
    // 1. 创建 MotorTestViewModel
    auto motorTestViewModel = new MotorTestViewModel(engine);
    
    // 2. 自动依赖注入（注入 EventBus, MotorService 等）
    m_container->injectDependencies(
        std::shared_ptr<MotorTestViewModel>(motorTestViewModel, [](MotorTestViewModel*){})
    );
    
    // 3. 初始化 ViewModel
    motorTestViewModel->initialize();
    
    // 4. 注册到 QML 上下文（全局可访问）
    rootContext->setContextProperty("motorTestViewModel", motorTestViewModel);
    
    // ========== 创建其他 ViewModel ==========
    // SerialTestViewModel, CylinderTestViewModel, CameraTestViewModel...
}
```

#### 2. ViewModel 分类

```
ViewModels/
├── 测试类 ViewModel (Testing)
│   ├── MotorTestViewModel      - 电机测试
│   ├── CylinderTestViewModel   - 气缸测试
│   ├── CameraTestViewModel     - 相机测试
│   ├── SerialTestViewModel     - 串口测试
│   └── UdpTestViewModel        - UDP测试
│
├── 业务类 ViewModel (Business)
│   ├── LoginViewModel          - 登录
│   ├── UserManagementViewModel - 用户管理
│   ├── LogViewModel            - 日志查看
│   └── DeviceConfigTestViewModel - 设备配置
│
├── 操作类 ViewModel (Operation)
│   ├── OperationViewModel      - 操作界面门面
│   ├── AutoModeViewModel       - 自动模式
│   ├── ManualModeViewModel     - 手动模式
│   └── ThreeDViewModel         - 3D视图
│
└── 系统类 ViewModel (System)
    ├── SystemStateViewModel    - 系统状态
    └── JoystickViewModel       - 手柄输入
```

#### 3. ViewModel 依赖注入

```cpp
// ViewModel 依赖的服务会自动注入

class MotorTestViewModel : public BaseViewModel {
    // 依赖的服务
    MotorService* m_motorService;      // 自动注入
    IEventBus* m_eventBus;             // 自动注入
    ErrorManager* m_errorManager;      // 自动注入
};

// ApplicationBootstrap 中自动注入
m_container->injectDependencies(motorTestViewModel);
```

---

## 🎨 QML交互

### ViewModel 与 QML 的交互方式

#### 1. 属性绑定（Property Binding）

```qml
// MotorTestView.qml
Item {
    // 使用全局的 motorTestViewModel
    Label {
        // 单向绑定：ViewModel → QML
        text: "速度: " + motorTestViewModel.currentSpeed
    }
    
    SpinBox {
        // 双向绑定：QML ↔ ViewModel
        value: motorTestViewModel.targetSpeed
        onValueChanged: motorTestViewModel.targetSpeed = value
    }
}
```

#### 2. 方法调用（Method Invocation）

```qml
// MotorTestView.qml
Button {
    text: "启动电机"
    onClicked: {
        // 调用 ViewModel 的方法
        motorTestViewModel.startMotor()
    }
}
```

#### 3. 信号槽（Signal/Slot）

```cpp
// MotorTestViewModel.h
class MotorTestViewModel : public BaseViewModel {
    Q_OBJECT
    
signals:
    void motorStarted();
    void errorOccurred(const QString& error);
};
```

```qml
// MotorTestView.qml
Connections {
    target: motorTestViewModel
    
    onMotorStarted: {
        console.log("电机已启动")
    }
    
    onErrorOccurred: {
        errorDialog.show(error)
    }
}
```

---

## 🎯 DeveloperViewModel 集成

### 方案：创建 DeveloperViewModel 作为界面管理器

#### 1. 创建 DeveloperViewModel

```cpp
// src/viewmodels/ui/DeveloperViewModel.h
#pragma once

#include "../base/BaseViewModel.h"

namespace RCS {

class MotorTestViewModel;
class CylinderTestViewModel;
class CameraTestViewModel;
class SerialTestViewModel;
class UdpTestViewModel;

class DeveloperViewModel : public BaseViewModel {
    Q_OBJECT
    
    // 测试 ViewModel 访问器
    Q_PROPERTY(MotorTestViewModel* motorTestViewModel 
               READ motorTestViewModel CONSTANT)
    Q_PROPERTY(CylinderTestViewModel* cylinderTestViewModel 
               READ cylinderTestViewModel CONSTANT)
    Q_PROPERTY(CameraTestViewModel* cameraTestViewModel 
               READ cameraTestViewModel CONSTANT)
    Q_PROPERTY(SerialTestViewModel* serialTestViewModel 
               READ serialTestViewModel CONSTANT)
    Q_PROPERTY(UdpTestViewModel* udpTestViewModel 
               READ udpTestViewModel CONSTANT)
    
    // 导航状态
    Q_PROPERTY(QString currentModule 
               READ currentModule 
               NOTIFY currentModuleChanged)
    
public:
    explicit DeveloperViewModel(QObject* parent = nullptr);
    
    // Getter
    MotorTestViewModel* motorTestViewModel() const { return m_motorTestViewModel; }
    CylinderTestViewModel* cylinderTestViewModel() const { return m_cylinderTestViewModel; }
    CameraTestViewModel* cameraTestViewModel() const { return m_cameraTestViewModel; }
    SerialTestViewModel* serialTestViewModel() const { return m_serialTestViewModel; }
    UdpTestViewModel* udpTestViewModel() const { return m_udpTestViewModel; }
    QString currentModule() const { return m_currentModule; }
    
    // Setter（由 ApplicationBootstrap 调用）
    void setMotorTestViewModel(MotorTestViewModel* vm);
    void setCylinderTestViewModel(CylinderTestViewModel* vm);
    void setCameraTestViewModel(CameraTestViewModel* vm);
    void setSerialTestViewModel(SerialTestViewModel* vm);
    void setUdpTestViewModel(UdpTestViewModel* vm);
    
    // 导航方法
    Q_INVOKABLE void navigateToMotorTest();
    Q_INVOKABLE void navigateToCylinderTest();
    Q_INVOKABLE void navigateToCameraTest();
    Q_INVOKABLE void navigateToSerialTest();
    Q_INVOKABLE void navigateToUdpTest();
    Q_INVOKABLE void navigateToHome();
    
signals:
    void currentModuleChanged();
    void navigationRequested(const QString& module);
    
private:
    MotorTestViewModel* m_motorTestViewModel{nullptr};
    CylinderTestViewModel* m_cylinderTestViewModel{nullptr};
    CameraTestViewModel* m_cameraTestViewModel{nullptr};
    SerialTestViewModel* m_serialTestViewModel{nullptr};
    UdpTestViewModel* m_udpTestViewModel{nullptr};
    QString m_currentModule{"home"};
};

} // namespace RCS
```

#### 2. 在 ApplicationBootstrap 中注册

```cpp
void ApplicationBootstrap::setupQmlContext(QQmlApplicationEngine* engine) {
    auto rootContext = engine->rootContext();
    
    // ========== 创建测试 ViewModels ==========
    
    // 创建 MotorTestViewModel
    auto motorTestViewModel = new MotorTestViewModel(engine);
    m_container->injectDependencies(...);
    motorTestViewModel->initialize();
    
    // 创建 CylinderTestViewModel
    auto cylinderTestViewModel = new CylinderTestViewModel(engine);
    m_container->injectDependencies(...);
    
    // 创建 CameraTestViewModel
    auto cameraTestViewModel = new CameraTestViewModel(engine);
    m_container->injectDependencies(...);
    cameraTestViewModel->initialize();
    
    // 创建 SerialTestViewModel
    auto serialTestViewModel = new SerialTestViewModel(engine);
    m_container->injectDependencies(...);
    
    // 创建 UdpTestViewModel
    auto udpTestViewModel = new UdpTestViewModel(engine);
    // ... 设置依赖
    
    // ========== 创建 DeveloperViewModel ==========
    
    auto developerViewModel = new DeveloperViewModel(engine);
    
    // 注入所有测试 ViewModel
    developerViewModel->setMotorTestViewModel(motorTestViewModel);
    developerViewModel->setCylinderTestViewModel(cylinderTestViewModel);
    developerViewModel->setCameraTestViewModel(cameraTestViewModel);
    developerViewModel->setSerialTestViewModel(serialTestViewModel);
    developerViewModel->setUdpTestViewModel(udpTestViewModel);
    
    // 注册 DeveloperViewModel 到 QML（统一入口）
    rootContext->setContextProperty("developerViewModel", developerViewModel);
    
    // 注意：不再直接注册各个测试 ViewModel 到全局
    // 而是通过 developerViewModel 访问
}
```

#### 3. 在 QML 中使用

```qml
// DeveloperView.qml
Rectangle {
    GridLayout {
        // 电机测试按钮
        Rectangle {
            MouseArea {
                onClicked: {
                    // 通过 DeveloperViewModel 导航
                    developerViewModel.navigateToMotorTest()
                    stackView.push("MotorTestView.qml")
                }
            }
        }
        
        // 气缸测试按钮
        Rectangle {
            MouseArea {
                onClicked: {
                    developerViewModel.navigateToCylinderTest()
                    stackView.push("CylinderTestView.qml")
                }
            }
        }
    }
}

// MotorTestView.qml
Item {
    // 从 developerViewModel 获取测试 ViewModel
    property var viewModel: developerViewModel.motorTestViewModel
    
    Label {
        text: "速度: " + viewModel.currentSpeed
    }
    
    Button {
        text: "启动"
        onClicked: viewModel.startMotor()
    }
    
    Button {
        text: "返回"
        onClicked: {
            developerViewModel.navigateToHome()
            stackView.pop()
        }
    }
}
```

---

## 📊 完整的组件创建时序

### 时间线

```
应用启动
    │
    ├─ main.cpp
    │   └─ 创建 ApplicationBootstrap
    │
    ├─ ApplicationBootstrap::initialize()
    │   │
    │   ├─ 1. 创建 ServiceContainer
    │   │
    │   ├─ 2. 创建 CoreArchitecture
    │   │   └─ 创建 EventBus
    │   │
    │   ├─ 3. 创建 Application Managers
    │   │   ├─ ConfigurationManager
    │   │   ├─ LogManager
    │   │   ├─ ErrorManager
    │   │   └─ SecurityManager
    │   │
    │   ├─ 4. 创建 Domain Services
    │   │   ├─ CommunicationService
    │   │   ├─ MotorService
    │   │   ├─ CylinderService
    │   │   ├─ CameraService
    │   │   ├─ UserService
    │   │   └─ JoystickService
    │   │
    │   └─ 5. 注册服务到容器 + 依赖注入
    │
    ├─ ApplicationBootstrap::configureQmlEngine()
    │   │
    │   ├─ 1. 创建测试 ViewModels
    │   │   ├─ MotorTestViewModel
    │   │   ├─ CylinderTestViewModel
    │   │   ├─ CameraTestViewModel
    │   │   ├─ SerialTestViewModel
    │   │   └─ UdpTestViewModel
    │   │
    │   ├─ 2. 创建业务 ViewModels
    │   │   ├─ LoginViewModel
    │   │   ├─ UserManagementViewModel
    │   │   ├─ LogViewModel
    │   │   └─ DeviceConfigTestViewModel
    │   │
    │   ├─ 3. 创建操作 ViewModels
    │   │   ├─ OperationViewModel
    │   │   ├─ AutoModeViewModel
    │   │   └─ ThreeDViewModel
    │   │
    │   ├─ 4. 创建系统 ViewModels
    │   │   ├─ SystemStateViewModel
    │   │   └─ JoystickViewModel
    │   │
    │   ├─ 5. 创建 DeveloperViewModel (新增)
    │   │   └─ 注入所有测试 ViewModels
    │   │
    │   └─ 6. 注册 ViewModels 到 QML
    │       └─ setContextProperty()
    │
    └─ QML 加载
        └─ main.qml → DeveloperView.qml → MotorTestView.qml
```

---

## 🎯 关键问题解答

### Q1: ViewModel 和 Service 在哪管理？

**答案：在 ApplicationBootstrap 中统一管理**

- **Service** 在 `configureBaseServices()` 中创建和注册
- **ViewModel** 在 `setupQmlContext()` 中创建和注册

### Q2: DeveloperViewModel 在哪注入？

**答案：在 ApplicationBootstrap::setupQmlContext() 中注入**

```cpp
void ApplicationBootstrap::setupQmlContext(QQmlApplicationEngine* engine) {
    // 1. 先创建所有测试 ViewModel
    auto motorTestViewModel = new MotorTestViewModel(engine);
    // ...
    
    // 2. 创建 DeveloperViewModel
    auto developerViewModel = new DeveloperViewModel(engine);
    
    // 3. 注入测试 ViewModel 到 DeveloperViewModel
    developerViewModel->setMotorTestViewModel(motorTestViewModel);
    developerViewModel->setCylinderTestViewModel(cylinderTestViewModel);
    // ...
    
    // 4. 注册到 QML
    rootContext->setContextProperty("developerViewModel", developerViewModel);
}
```

### Q3: 什么时候创建和注入？

**答案：按照启动顺序**

1. **Service 创建时机** - `ApplicationBootstrap::initialize()` 阶段
2. **ViewModel 创建时机** - `ApplicationBootstrap::configureQmlEngine()` 阶段
3. **DeveloperViewModel 注入时机** - 在所有测试 ViewModel 创建之后

### Q4: ViewModel 在哪与 QML 交互？

**答案：通过 QML 上下文属性**

```cpp
// C++ 端注册
rootContext->setContextProperty("developerViewModel", developerViewModel);

// QML 端使用
property var viewModel: developerViewModel.motorTestViewModel
```

---

## 📁 推荐的文件组织

```
src/
├── application/
│   └── ApplicationBootstrap.cpp/h    ← 统一管理所有组件创建和注册
│
├── core/
│   ├── container/
│   │   └── ServiceContainer.cpp/h    ← 服务容器
│   └── event/
│       └── EventBus.cpp/h            ← 事件总线
│
├── services/
│   ├── device/
│   │   ├── MotorService.cpp/h        ← 领域服务
│   │   ├── CylinderService.cpp/h
│   │   └── CameraService.cpp/h
│   └── communication/
│       └── CommunicationService.cpp/h
│
└── viewmodels/
    ├── base/
    │   └── BaseViewModel.cpp/h       ← ViewModel 基类
    │
    ├── testing/                      ← 测试 ViewModels
    │   ├── MotorTestViewModel.cpp/h
    │   ├── CylinderTestViewModel.cpp/h
    │   └── CameraTestViewModel.cpp/h
    │
    ├── business/                     ← 业务 ViewModels
    │   ├── LoginViewModel.cpp/h
    │   └── UserManagementViewModel.cpp/h
    │
    └── ui/                           ← 界面 ViewModels (新增)
        └── DeveloperViewModel.cpp/h  ← 开发者界面管理器
```

---

## 🔄 数据流向

```
用户操作 (QML)
    │
    ├─ 属性绑定
    │   └─> ViewModel (读取状态)
    │
    ├─ 方法调用
    │   └─> ViewModel (执行操作)
    │           │
    │           └─> Service (业务逻辑)
    │                   │
    │                   ├─> EventBus (发布事件)
    │                   │
    │                   └─> Infrastructure (硬件操作)
    │
    └─ 信号监听
        └─< ViewModel (状态变化通知)
                │
                └─< Service (业务事件)
                        │
                        └─< EventBus (订阅事件)
```

---

## 💡 最佳实践建议

### 1. Service 管理
- ✅ 在 `configureBaseServices()` 中创建
- ✅ 注册到 `ServiceContainer`
- ✅ 使用自动依赖注入
- ✅ 调用 `initialize()` 初始化

### 2. ViewModel 管理
- ✅ 在 `setupQmlContext()` 中创建
- ✅ 注入依赖的 Service
- ✅ 注册到 QML 上下文
- ✅ 通过 DeveloperViewModel 统一管理测试 ViewModel

### 3. QML 交互
- ✅ 使用属性绑定读取状态
- ✅ 使用方法调用执行操作
- ✅ 使用信号监听状态变化
- ✅ 通过 `developerViewModel.motorTestViewModel` 访问

---

**版本：** 1.0  
**创建日期：** 2025-11-27  
**最后更新：** 2025-11-27

