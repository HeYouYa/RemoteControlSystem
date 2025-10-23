# 远程控制系统 V2 - 软件架构分析与设计原则

## 🏗️ 整体架构概览

我们的软件采用了**分层六边形架构**（Layered Hexagonal Architecture），结合了**CQRS**（命令查询责任分离）和**事件驱动**的设计模式。

```
┌─────────────────────────────────────────────────────────────────────────────────┐
│                           Presentation Layer                                   │
│                              表现层                                              │
│  ┌─────────────┐ ┌─────────────┐ ┌─────────────┐ ┌─────────────┐              │
│  │ Login View  │ │Operation View│ │Settings View│ │  3D View    │              │
│  │   登录界面   │ │   操作界面   │ │   设置界面   │ │  3D显示界面  │              │
│  └─────────────┘ └─────────────┘ └─────────────┘ └─────────────┘              │
├─────────────────────────────────────────────────────────────────────────────────┤
│                          ViewModel Layer                                       │
│                            视图模型层                                            │
│  ┌─────────────────────────────────────────────────────────────────────────┐  │
│  │                         ViewModels                                      │  │
│  │  - 状态订阅和属性绑定                                                      │  │
│  │  - 命令分发和用户交互                                                      │  │
│  │  - UI逻辑和数据转换                                                       │  │
│  └─────────────────────────────────────────────────────────────────────────┘  │
├─────────────────────────────────────────────────────────────────────────────────┤
│                          Application Layer                                     │
│                             应用层                                              │
│  ┌─────────────────────────────────────────────────────────────────────────┐  │
│  │                      Core Architecture                                  │  │
│  │  ┌─────────────┐ ┌─────────────┐ ┌─────────────┐ ┌─────────────┐      │  │
│  │  │ State Store │ │ Command Bus │ │ Event Bus   │ │ Query Bus   │      │  │
│  │  │   状态管理   │ │   命令总线   │ │   事件总线   │ │   查询总线   │      │  │
│  │  └─────────────┘ └─────────────┘ └─────────────┘ └─────────────┘      │  │
│  └─────────────────────────────────────────────────────────────────────────┘  │
│  ┌─────────────┐ ┌─────────────┐ ┌─────────────┐ ┌─────────────┐              │
│  │Config Mgr   │ │Error Mgr    │ │Log Mgr      │ │Security Mgr │              │
│  │配置管理      │ │错误管理      │ │日志管理      │ │安全管理      │              │
│  └─────────────┘ └─────────────┘ └─────────────┘ └─────────────┘              │
├─────────────────────────────────────────────────────────────────────────────────┤
│                           Domain Layer                                         │
│                             领域层                                              │
│  ┌─────────────┐ ┌─────────────┐ ┌─────────────┐ ┌─────────────┐              │
│  │Device Svc   │ │Input Svc    │ │Display Svc  │ │Comm Svc     │              │
│  │设备服务      │ │输入服务      │ │显示服务      │ │通信服务      │              │
│  └─────────────┘ └─────────────┘ └─────────────┘ └─────────────┘              │
│  ┌─────────────┐ ┌─────────────┐ ┌─────────────┐                              │
│  │User Svc     │ │Data Svc     │ │System Svc   │                              │
│  │用户服务      │ │数据服务      │ │系统服务      │                              │
│  └─────────────┘ └─────────────┘ └─────────────┘                              │
├─────────────────────────────────────────────────────────────────────────────────┤
│                        Infrastructure Layer                                    │
│                           基础设施层                                             │
│  ┌─────────────┐ ┌─────────────┐ ┌─────────────┐ ┌─────────────┐              │
│  │Serial Port  │ │Network      │ │Database     │ │File System  │              │
│  │串口通信      │ │网络通信      │ │数据库        │ │文件系统      │              │
│  └─────────────┘ └─────────────┘ └─────────────┘ └─────────────┘              │
│  ┌─────────────┐ ┌─────────────┐ ┌─────────────┐                              │
│  │Hardware     │ │Threading    │ │Logging      │                              │
│  │硬件抽象      │ │线程管理      │ │日志系统      │                              │
│  └─────────────┘ └─────────────┘ └─────────────┘                              │
└─────────────────────────────────────────────────────────────────────────────────┘
```

## 🎯 核心架构的作用与职责

### 1. **ServiceContainer（服务容器）**
**作用**：依赖注入和服务生命周期管理
- 🔧 **服务注册**：统一注册所有服务实例
- 🔍 **服务发现**：按类型或名称获取服务
- 🔄 **生命周期管理**：管理单例和瞬态服务
- 🧩 **依赖解析**：自动解析服务间依赖关系

```cpp
// 使用示例
auto commService = container->getService<ICommunicationService>();
```

### 2. **StateStore（状态存储）**
**作用**：集中式状态管理（类似Redux）
- 📊 **全局状态**：管理应用程序的全局状态
- 🔄 **状态变更**：通过Action分发状态变更
- 📈 **状态订阅**：组件可订阅状态变化
- 🕐 **状态历史**：支持状态回滚和时间旅行调试

```cpp
// 使用示例
stateStore->dispatch("UPDATE_SERIAL_CONNECTION", {{"status", "connected"}});
```

### 3. **CommandBus（命令总线）**
**作用**：CQRS模式中的命令处理
- 📨 **命令分发**：将命令路由到对应处理器
- 🔄 **异步处理**：支持异步命令执行
- 🔁 **重试机制**：命令执行失败时的重试
- 📋 **命令队列**：命令排队和批处理

```cpp
// 使用示例
auto command = std::make_shared<ConnectSerialCommand>("ttyUSB0", 115200);
commandBus->execute(command);
```

### 4. **EventBus（事件总线）**
**作用**：事件驱动架构的核心
- 📡 **事件发布**：发布领域事件
- 👂 **事件订阅**：组件订阅感兴趣的事件
- 🔄 **异步处理**：事件的异步处理
- 🌐 **解耦通信**：组件间松耦合通信

```cpp
// 使用示例
auto event = std::make_shared<SerialConnectionStateChangedEvent>(connectionId, oldState, newState);
eventBus->publish(event);
```

### 5. **QueryBus（查询总线）**
**作用**：CQRS模式中的查询处理
- 🔍 **查询分发**：将查询路由到对应处理器
- ⚡ **同步查询**：支持同步查询执行
- 🚀 **异步查询**：支持异步查询执行
- 📊 **查询优化**：查询缓存和优化

```cpp
// 使用示例
auto query = std::make_shared<GetSerialPortsQuery>();
auto result = queryBus->execute(query);
```

## 🏛️ 各层架构关系与依赖

### **核心原则：所有层都基于核心架构构建**

#### 1. **应用层管理器 → 核心架构**
```cpp
class ConfigurationManager {
    // ✅ 正确：通过ServiceContainer获取依赖
    IEventBus* eventBus = container->getService<IEventBus>();
    
    // ✅ 正确：发布配置变更事件
    eventBus->publish(std::make_shared<ConfigChangedEvent>());
};
```

#### 2. **领域服务 → 核心架构**
```cpp
class CommunicationService {
    // ✅ 正确：通过CommandBus处理连接命令
    void handleConnectCommand(ConnectSerialCommand* cmd) {
        // 执行连接逻辑
        // 发布状态变更事件
        eventBus->publish(std::make_shared<SerialConnectionStateChangedEvent>());
    }
};
```

#### 3. **基础设施层 → 核心架构**
```cpp
class SerialPortManager {
    // ✅ 正确：通过EventBus发布硬件事件
    void onDataReceived(const QByteArray& data) {
        auto event = std::make_shared<SerialDataReceivedEvent>(connectionId, data);
        eventBus->publish(event);
    }
};
```

#### 4. **ViewModel → 核心架构**
```cpp
class SerialTestViewModel {
    // ✅ 正确：通过CommandBus发送命令
    void connectToPort() {
        auto command = std::make_shared<ConnectSerialCommand>(portName, baudRate);
        commandBus->execute(command);
    }
    
    // ✅ 正确：订阅状态变化
    void subscribeToState() {
        stateStore->subscribe("serialConnection", [this](const QVariantMap& state) {
            updateUI(state);
        });
    }
};
```

## ❌ 当前问题分析

### **问题1：串口实现绕过了核心架构**
```cpp
// ❌ 错误：直接创建服务，没有使用ServiceContainer
SerialTestViewModel::SerialTestViewModel() {
    m_communicationService = new CommunicationService(this); // 错误！
}

// ✅ 正确：通过核心架构获取服务
SerialTestViewModel::SerialTestViewModel(ServiceContainer* container) {
    m_communicationService = container->getService<ICommunicationService>();
}
```

### **问题2：状态管理混乱**
```cpp
// ❌ 错误：直接管理本地状态
class SerialTestViewModel {
    bool m_isConnected; // 错误！状态分散
};

// ✅ 正确：使用StateStore管理状态
class SerialTestViewModel {
    void updateConnectionState(bool connected) {
        stateStore->dispatch("UPDATE_SERIAL_CONNECTION", {{"connected", connected}});
    }
};
```

### **问题3：事件通信不规范**
```cpp
// ❌ 错误：直接信号槽连接
connect(serialConnection, &SerialConnection::stateChanged, 
        this, &ViewModel::onStateChanged); // 紧耦合！

// ✅ 正确：通过EventBus解耦
eventBus->subscribe("SERIAL_CONNECTION_STATE_CHANGED", 
                   [this](std::shared_ptr<IEvent> event) {
                       handleStateChange(event);
                   });
```

## 🎯 正确的架构实现原则

### **1. 依赖注入原则**
- 所有服务通过 `ServiceContainer` 注册和获取
- 避免 `new` 操作符直接创建服务实例
- 使用接口而不是具体实现

### **2. 状态管理原则**
- 所有状态变更通过 `StateStore` 管理
- 使用 Action 模式分发状态变更
- 组件订阅状态而不是直接修改

### **3. 命令处理原则**
- 用户操作转换为命令对象
- 通过 `CommandBus` 分发命令
- 命令处理器执行具体业务逻辑

### **4. 事件驱动原则**
- 业务事件通过 `EventBus` 发布
- 组件订阅感兴趣的事件
- 实现松耦合的组件通信

### **5. 查询分离原则**
- 查询操作通过 `QueryBus` 处理
- 读写操作完全分离
- 支持查询优化和缓存

## 🚀 重构计划

基于以上分析，我们需要：

1. **重构 SerialTestViewModel**：使其正确使用核心架构
2. **重构 CommunicationService**：集成到 CommandBus 和 EventBus
3. **创建串口相关的 Commands、Events、Queries**
4. **实现对应的 Handlers**
5. **更新状态管理**：使用 StateStore 管理串口状态

这样才能真正发挥我们设计的核心架构的作用，实现：
- 🔧 **统一的服务管理**
- 📊 **集中的状态管理**  
- 🚀 **规范的命令处理**
- 📡 **解耦的事件通信**
- 🔍 **优化的查询处理**

您说得完全正确！我们必须基于核心架构来重新构建串口功能。
