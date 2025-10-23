# Phase 4 - 架构重构实施计划与进度追踪

**AI 助手**：Claude Sonnet 4.5 (Anthropic)  
**开始时间**：2025-10-21 15:40  
**当前阶段**：Phase 4 - 串口功能架构重构  

---

## 📋 实施计划总览

本次重构的核心目标：**让串口功能正确集成到核心架构中**

### 🎯 重构原则
1. ✅ 所有服务通过 `ServiceContainer` 管理
2. ✅ 所有状态通过 `StateStore` 管理
3. ✅ 所有命令通过 `CommandBus` 处理
4. ✅ 所有事件通过 `EventBus` 发布
5. ✅ 所有查询通过 `QueryBus` 处理

---

## 🚀 第一阶段：核心架构集成（Day 1-3）

### ✅ Day 1 任务（2025-10-21）

#### 1.1 注册 CommunicationService 到核心架构 ✅
**状态**：✅ 已完成  
**文件**：`src/application/ApplicationBootstrap.cpp`  
**变更**：
- ✅ 在 `configureBaseServices()` 中创建 `CommunicationService`
- ✅ 注册到 `ServiceContainer`
- ⚠️ 依赖注入（待完善）

```cpp
// ApplicationBootstrap.cpp (行 308-357)
bool ApplicationBootstrap::configureBaseServices()
{
    // 1. 创建 CommunicationService
    auto commService = std::make_shared<CommunicationService>(this);
    
    // 2. 注入核心架构依赖（待实现）
    // commService->setEventBus(eventBus.get());
    // commService->setStateStore(stateStore.get());
    
    // 3. 初始化服务
    commService->initialize();
    
    // 4. 注册到容器
    m_container->registerService<ICommunicationService>(commService);
}
```

---

#### 1.2 为 CommunicationService 添加依赖注入接口 ⏳
**状态**：⏳ 进行中  
**文件**：`src/services/communication/CommunicationService.h/cpp`  

**需要添加的接口**：
```cpp
class CommunicationService : public IService, public ICommunicationService
{
public:
    // ✅ 新增：依赖注入方法
    void setEventBus(IEventBus* eventBus);
    void setStateStore(IStateStore* stateStore);
    void setCommandBus(ICommandBus* commandBus);
    
private:
    IEventBus* m_eventBus = nullptr;
    IStateStore* m_stateStore = nullptr;
    ICommandBus* m_commandBus = nullptr;
};
```

**修改点**：
1. 在连接状态改变时，通过 `EventBus` 发布事件
2. 在连接创建/销毁时，更新 `StateStore`
3. 移除直接的 `emit` 信号，改用 `EventBus`

---

#### 1.3 创建串口命令、事件、查询 ⏳

**已完成**：
- ✅ `src/commands/SerialCommands.h` - 串口命令定义
- ✅ `src/commands/SerialCommands.cpp` - 串口命令实现
- ✅ `src/events/SerialEvents.h` - 串口事件定义
- ✅ `src/events/SerialEvents.cpp` - 串口事件实现

**待完成**：
- ❌ `src/queries/SerialQueries.h` - 串口查询定义
- ❌ `src/queries/SerialQueries.cpp` - 串口查询实现

**需要创建的查询**：
```cpp
// GetAvailableSerialPortsQuery - 获取可用串口列表
// GetSerialConnectionStatusQuery - 获取串口连接状态
// GetSerialStatisticsQuery - 获取串口统计信息
```

---

#### 1.4 更新 .pro 文件 ❌
**状态**：❌ 待完成  
**文件**：`RemoteControlSystem_V2.pro`  

**需要添加的文件**：
```qmake
SOURCES += \
    src/commands/SerialCommands.cpp \
    src/events/SerialEvents.cpp \
    src/queries/SerialQueries.cpp \  # 待创建
    src/handlers/SerialCommandHandler.cpp \  # 待创建
    src/handlers/SerialEventHandler.cpp \  # 待创建
    src/handlers/SerialQueryHandler.cpp  # 待创建

HEADERS += \
    src/commands/SerialCommands.h \
    src/events/SerialEvents.h \
    src/queries/SerialQueries.h \  # 待创建
    src/handlers/SerialCommandHandler.h \  # 待创建
    src/handlers/SerialEventHandler.h \  # 待创建
    src/handlers/SerialQueryHandler.h  # 待创建
```

---

### ⏳ Day 2 任务（2025-10-22 计划）

#### 2.1 实现 SerialCommandHandler ❌
**优先级**：🔴 最高  
**依赖**：CommunicationService 依赖注入完成

**需要处理的命令**：
- `CONNECT_SERIAL` - 连接串口
- `DISCONNECT_SERIAL` - 断开串口
- `SEND_SERIAL_DATA` - 发送数据
- `CONFIGURE_SERIAL_PORT` - 配置串口参数

#### 2.2 实现 SerialQueryHandler ❌
**优先级**：🟡 高

**需要处理的查询**：
- `GET_AVAILABLE_SERIAL_PORTS` - 获取可用端口
- `GET_SERIAL_CONNECTION_STATUS` - 获取连接状态
- `GET_SERIAL_STATISTICS` - 获取统计信息

#### 2.3 注册 Handlers 到总线 ❌
**文件**：`src/application/ApplicationBootstrap.cpp`

```cpp
// 在 configureBaseServices() 中添加
auto commandBus = m_coreArchitecture->getCommandBus();
auto queryBus = m_coreArchitecture->getQueryBus();

// 注册命令处理器
auto serialCmdHandler = new SerialCommandHandler(...);
commandBus->registerHandler("CONNECT_SERIAL", serialCmdHandler);
commandBus->registerHandler("DISCONNECT_SERIAL", serialCmdHandler);
commandBus->registerHandler("SEND_SERIAL_DATA", serialCmdHandler);

// 注册查询处理器
auto serialQueryHandler = new SerialQueryHandler(...);
queryBus->registerHandler("GET_AVAILABLE_SERIAL_PORTS", serialQueryHandler);
// ...
```

---

### ⏳ Day 3 任务（2025-10-23 计划）

#### 3.1 测试核心架构集成 ❌
**优先级**：🔴 最高

**测试项目**：
1. ✅ ServiceContainer 能否正确获取 CommunicationService
2. ✅ CommandBus 能否正确路由串口命令
3. ✅ EventBus 能否正确发布串口事件
4. ✅ StateStore 能否正确管理串口状态
5. ✅ QueryBus 能否正确处理串口查询

#### 3.2 编译测试 ❌
- [ ] 解决编译错误
- [ ] 运行应用程序
- [ ] 查看初始化日志
- [ ] 验证服务注册成功

---

## 🚀 第二阶段：重构 ViewModel（Day 4-5）

### ⏳ Day 4 任务（2025-10-24 计划）

#### 4.1 重构 SerialTestViewModel ❌
**优先级**：🔴 最高  
**文件**：`src/viewmodels/SerialTestViewModel.h/cpp`

**主要变更**：

```cpp
// ❌ 旧实现
class SerialTestViewModel : public QObject
{
public:
    SerialTestViewModel(QObject* parent = nullptr) {
        // 直接创建服务 - 错误！
        m_communicationService = new CommunicationService(this);
    }
    
private:
    ICommunicationService* m_communicationService;
    bool m_isConnected;  // 本地状态 - 错误！
};

// ✅ 新实现
class SerialTestViewModel : public QObject
{
public:
    // 通过容器注入依赖
    SerialTestViewModel(ServiceContainer* container, QObject* parent = nullptr);
    
    // 通过 CommandBus 发送命令
    Q_INVOKABLE void connectToPort() {
        auto cmd = std::make_shared<ConnectSerialCommand>(m_selectedPort, m_baudRate);
        m_commandBus->execute(cmd);
    }
    
    // 订阅 StateStore 状态变化
    void subscribeToState() {
        m_stateStore->subscribe("serialConnections", [this](const QVariantMap& state) {
            updateUIFromState(state);
        });
    }
    
private:
    ServiceContainer* m_container;
    ICommandBus* m_commandBus;      // 从容器获取
    IEventBus* m_eventBus;          // 从容器获取
    IStateStore* m_stateStore;      // 从容器获取
    ICommunicationService* m_commService;  // 从容器获取
    
    // ❌ 移除所有本地状态变量
    // bool m_isConnected;  // 删除！从 StateStore 读取
    // QString m_connectionStatus;  // 删除！从 StateStore 读取
};
```

#### 4.2 更新 ApplicationBootstrap 中的 ViewModel 创建 ❌

```cpp
// 旧方式：QML 中直接创建
// SerialTestViewModel { }

// 新方式：通过 C++ 创建并注入依赖
void ApplicationBootstrap::setupQmlContext(QQmlApplicationEngine* engine)
{
    auto serialTestVM = new SerialTestViewModel(m_container.get(), this);
    rootContext->setContextProperty("serialTestViewModel", serialTestVM);
}
```

---

### ⏳ Day 5 任务（2025-10-25 计划）

#### 5.1 更新 QML 集成 ❌
**文件**：
- `resources/qml/views/SerialTestView.qml`
- `resources/qml/main.qml`

**变更**：
```qml
// 旧方式
SerialTestViewModel {
    id: viewModel
}

// 新方式 - 使用注入的 ViewModel
Item {
    // serialTestViewModel 从 C++ 注入
    // 直接使用 serialTestViewModel
}
```

#### 5.2 UI 功能测试 ❌
- [ ] 启动应用程序
- [ ] 测试串口列表获取
- [ ] 测试串口连接
- [ ] 测试数据发送接收
- [ ] 验证状态同步

---

## 🚀 第三阶段：完善状态管理（Day 6-7）

### ⏳ Day 6 任务（2025-10-26 计划）

#### 6.1 设计 StateStore 串口状态结构 ❌

```javascript
{
    "serialConnections": {
        "SerialTest_xxx": {
            "connectionId": "SerialTest_xxx",
            "portName": "ttyUSB0",
            "baudRate": 115200,
            "state": "connected",  // disconnected, connecting, connected, error
            "bytesReceived": 1024,
            "bytesSent": 512,
            "lastActivity": "2025-10-21T15:00:00",
            "error": null
        }
    },
    "availableSerialPorts": [
        {"name": "ttyUSB0", "description": "USB Serial", "manufacturer": "1a86"}
    ]
}
```

#### 6.2 实现状态 Reducer ❌

```cpp
stateStore->registerReducer("serialConnections", 
    [](const QVariantMap& state, const QString& action, const QVariantMap& payload) {
        // 处理 ADD_SERIAL_CONNECTION
        // 处理 UPDATE_SERIAL_CONNECTION_STATE
        // 处理 REMOVE_SERIAL_CONNECTION
        return newState;
    }
);
```

---

### ⏳ Day 7 任务（2025-10-27 计划）

#### 7.1 在 Service 中集成 StateStore ❌
- [ ] CommunicationService 更新状态
- [ ] SerialConnectionInstance 更新状态
- [ ] 测试状态同步

#### 7.2 在 ViewModel 中订阅状态 ❌
- [ ] SerialTestViewModel 订阅状态
- [ ] UI 自动更新
- [ ] 测试状态绑定

---

## 🚀 第四阶段：集成测试（Day 8-10）

### Day 8-10：完整测试与优化
- [ ] 单元测试
- [ ] 集成测试
- [ ] 性能测试
- [ ] 真实硬件测试
- [ ] 文档更新

---

## 📊 进度统计

### 总体进度
- **总任务数**：30+
- **已完成**：5
- **进行中**：2
- **待完成**：23+
- **完成率**：~16%

### 本日进度（2025-10-21）
- ✅ 创建架构评估报告
- ✅ 创建实施计划文档
- ✅ 注册 CommunicationService 到 ServiceContainer
- ✅ 创建 SerialCommands.h/cpp
- ✅ 创建 SerialEvents.h/cpp
- ⏳ 添加 CommunicationService 依赖注入（进行中）
- ❌ 创建 SerialQueries.h/cpp（待完成）

---

## 🎯 下一步行动

### 立即执行（优先级🔴）
1. ⏳ 为 CommunicationService 添加依赖注入接口
2. ❌ 创建 SerialQueries.h/cpp
3. ❌ 实现 SerialCommandHandler
4. ❌ 更新 .pro 文件

### 今天剩余时间目标
- 完成 CommunicationService 依赖注入
- 创建 SerialQueries
- 开始实现 SerialCommandHandler

---

## 📝 注意事项

1. **编译测试频率**：每完成一个模块立即编译测试
2. **文档同步**：代码变更及时更新文档
3. **Git 提交**：按功能模块提交，便于回滚
4. **测试优先**：关键功能必须测试通过
5. **渐进重构**：保持应用程序可运行状态

---

## 🔄 变更日志

### 2025-10-21 15:40
- 创建本文档
- 完成 Phase 4 架构评估
- 开始核心架构集成

---

**下次更新时间**：2025-10-21 16:30（预计）  
**当前负责人**：Claude Sonnet 4.5

