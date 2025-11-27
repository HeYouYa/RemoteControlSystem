# BaseService 迁移实施指南

## 概述

本文档说明如何将现有服务类迁移到 BaseService 基类。

## 迁移步骤

### 通用迁移步骤

#### 1. 修改类声明
```cpp
// 之前
class MotorService : public QObject {
    Q_OBJECT
    
// 之后
class MotorService : public BaseService {
    Q_OBJECT
```

#### 2. 修改构造函数
```cpp
// 之前
MotorService::MotorService(QObject* parent)
    : QObject(parent)
    , m_isInitialized(false)
    , m_eventBus(nullptr)
    , m_logService(nullptr)
    , m_errorManager(nullptr)
    , m_configManager(nullptr)
{
}

// 之后
MotorService::MotorService(QObject* parent)
    : BaseService("MotorService", parent)
    , m_communicationService(nullptr)
    // 移除 m_isInitialized, m_eventBus, m_logService, m_errorManager, m_configManager
{
}
```

#### 3. 移除重复的方法声明
```cpp
// 移除这些方法（BaseService 已提供）
// bool initialize();
// void shutdown();
// bool isInitialized() const;
// void setEventBus(IEventBus* eventBus);
// void setLogService(LogService* logService);  // 改为 setLogManager
// void setErrorManager(ErrorManager* errorManager);
// void setConfigurationManager(ConfigurationManager* configManager);
```

#### 4. 移除重复的成员变量
```cpp
// 移除这些成员变量（BaseService 已提供）
// bool m_isInitialized;
// IEventBus* m_eventBus;
// LogService* m_logService;  // 改为使用 LogManager
// ErrorManager* m_errorManager;
// ConfigurationManager* m_configManager;
```

#### 5. 实现模板方法
```cpp
protected:
    // 实现 BaseService 的虚函数
    bool doInitialize() override;
    bool doStart() override;      // 可选
    void doStop() override;       // 可选
    void doShutdown() override;
```

#### 6. 重构 initialize() 和 shutdown()
```cpp
// 之前的 initialize() 改为 doInitialize()
bool MotorService::doInitialize() {
    // 检查依赖（通过 BaseService 访问）
    if (!eventBus() || !logManager() || !errorManager()) {
        return false;  // BaseService 会自动报告错误
    }
    
    // 创建对象，但不启动
    m_timeoutCheckTimer = new QTimer(this);
    m_timeoutCheckTimer->setInterval(TIMEOUT_CHECK_INTERVAL);
    connect(m_timeoutCheckTimer, &QTimer::timeout, this, &MotorService::onTimeoutCheck);
    
    logInfo("电机服务初始化完成");
    return true;
}

// 之前的 shutdown() 改为 doShutdown()
void MotorService::doShutdown() {
    // 清理资源
    if (m_timeoutCheckTimer) {
        delete m_timeoutCheckTimer;
        m_timeoutCheckTimer = nullptr;
    }
    
    m_motors.clear();
    logInfo("电机服务已关闭");
}
```

#### 7. 添加 start() 和 stop()（如果需要）
```cpp
// 登录后启动
bool MotorService::doStart() {
    // 注册回调
    m_motorDataCallbackId = m_communicationService->registerMotorDataCallback(...);
    
    // 启动定时器
    m_timeoutCheckTimer->start();
    
    logInfo("电机服务已启动");
    return true;
}

// 登出时停止
void MotorService::doStop() {
    // 停止定时器
    if (m_timeoutCheckTimer) {
        m_timeoutCheckTimer->stop();
    }
    
    // 取消回调
    if (m_communicationService && !m_motorDataCallbackId.isEmpty()) {
        m_communicationService->unregisterDeviceDataCallback(m_motorDataCallbackId);
    }
    
    logInfo("电机服务已停止");
}
```

#### 8. 更新日志调用
```cpp
// 之前（使用 LogService）
if (m_logService) {
    m_logService->writeLog(...);
}

// 之后（使用 BaseService 的辅助方法）
logInfo("信息日志");
logWarning("警告日志");
logError("错误日志");
logDebug("调试日志");
```

#### 9. 更新错误报告
```cpp
// 之前
if (m_errorManager) {
    m_errorManager->reportError(errorCode, message);
}

// 之后（使用 BaseService 的辅助方法）
reportError(errorCode, message);
```

#### 10. 更新依赖访问
```cpp
// 之前
if (m_eventBus) {
    m_eventBus->publish(...);
}

// 之后（通过 BaseService 访问）
if (eventBus()) {
    eventBus()->publish(...);
}
```

## 服务迁移清单

### 1. MotorService
**优先级**：高
**复杂度**：中等
**需要 start/stop**：是（登录后注册回调，登出时取消回调）

**关键点**：
- 移除 `m_logService`，改用 `logManager()`
- `initialize()` → `doInitialize()`：创建定时器，但不启动
- 新增 `doStart()`：注册回调，启动定时器
- 新增 `doStop()`：取消回调，停止定时器
- `shutdown()` → `doShutdown()`：清理资源

### 2. CylinderService
**优先级**：高
**复杂度**：中等
**需要 start/stop**：是（登录后注册回调，登出时取消回调）

**关键点**：
- 与 MotorService 类似
- 移除 `m_logService`，改用 `logManager()`
- 处理油缸数据回调的注册和取消

### 3. CameraService
**优先级**：高
**复杂度**：高
**需要 start/stop**：是（登录后连接UDP，登出时断开）

**关键点**：
- 移除 `m_logService`，改用 `logManager()`
- `doInitialize()`：创建解码器线程，但不启动
- `doStart()`：创建UDP连接，启动视频流
- `doStop()`：停止视频流，断开UDP连接
- `doShutdown()`：清理解码器线程

### 4. JoystickService
**优先级**：中
**复杂度**：低
**需要 start/stop**：否（手柄服务不依赖登录状态）

**关键点**：
- 移除 `m_logService`，改用 `logManager()`
- `doInitialize()`：初始化手柄硬件
- `doShutdown()`：清理手柄资源

### 5. CommunicationService
**优先级**：高
**复杂度**：高
**需要 start/stop**：是（已经实现了 start/stop）

**关键点**：
- 已经有 `start()` 和 `stop()` 方法
- 需要改为 `doStart()` 和 `doStop()`
- 移除重复的生命周期管理代码

## 注意事项

### 1. LogService vs LogManager
- **BaseService 使用 LogManager**（底层日志写入）
- **UserService 继续使用 LogService**（业务日志，需要权限检查）
- 设备服务应该使用 LogManager（通过 BaseService）

### 2. 生命周期顺序
```
程序启动: initialize()
    ↓
登录成功: start()
    ↓
登出: stop()
    ↓
程序退出: shutdown()
```

### 3. 错误处理
- 失败时返回 `false`，BaseService 会自动通过 ErrorManager 报告
- 不需要手动调用 `logError()`，ErrorManager 会自动记录

### 4. 依赖注入
- ServiceContainer 会自动注入 LogManager 和 ConfigurationManager
- 通过 `logManager()`, `errorManager()`, `configManager()`, `eventBus()` 访问

### 5. 状态管理
- 不需要手动管理 `m_isInitialized` 和 `m_isRunning`
- BaseService 自动管理状态

## 测试验证

### 1. 编译测试
```bash
qmake RemoteControlSystem_V2.pro
make
```

### 2. 功能测试
- 测试服务初始化
- 测试登录后启动
- 测试登出时停止
- 测试程序退出时关闭

### 3. 日志验证
- 检查日志文件是否正确记录
- 检查错误是否正确报告
- 检查状态变化信号是否正确发送

## 迁移顺序建议

1. **第一批**：JoystickService（最简单，不需要 start/stop）
2. **第二批**：MotorService 和 CylinderService（中等复杂度）
3. **第三批**：CameraService（最复杂）
4. **第四批**：CommunicationService（已有 start/stop，需要适配）

## 回滚方案

如果迁移过程中出现问题：
1. 保留原有代码的备份
2. 可以逐个服务回滚
3. BaseService 不影响未迁移的服务

## 总结

迁移到 BaseService 的主要好处：
- ✅ 减少 80-120 行重复代码/服务
- ✅ 统一的生命周期管理
- ✅ 统一的错误处理
- ✅ 自动依赖注入
- ✅ 更清晰的职责划分