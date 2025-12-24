# ErrorManager 设计总结

## 📌 核心职责

ErrorManager 专注于以下三个核心功能：

### 1️⃣ 运行时异常处理
- 设备通信失败
- 协议解析错误
- 硬件故障
- 系统异常

### 2️⃣ 错误恢复策略执行
- 自动重试
- 服务重启
- 降级处理
- 用户介入

### 3️⃣ 熔断器保护
- 防止错误雪崩
- 连续失败检测
- 自动熔断和恢复

## ❌ 不负责的内容

- ~~错误统计和分析~~（已移除）
- ~~业务逻辑验证~~（由 Service 层处理）
- ~~用户输入验证~~（由 ViewModel 层处理）
- ~~状态检查~~（由 Service 层处理）

## 🎯 集成方式：单例直接访问

### 为什么选择单例？

1. **ErrorManager 本身就是单例设计**
2. **简单高效，无运行时开销**
3. **无需在 Bootstrap 中手动连接**
4. **无需在每个服务中注入**
5. **提供便利宏，使用简单**

### 使用示例

```cpp
// 在服务中直接使用
void CameraService::startStream(quint8 cameraId) {
    // 1. 状态检查（不使用 ErrorManager）
    if (ctx.connectionState != ConnectionState::Connected) {
        emit streamStartFailed(cameraId, "相机未连接");
        return;
    }
    
    // 2. 执行操作（失败时使用 ErrorManager）
    if (!m_commandBus->execute(cmd)) {
        REPORT_DEVICE_ERROR("Camera", cameraId,
            ErrorCodes::CAMERA_STREAM_NOT_STARTED,
            "启动视频流失败");
        emit streamStartFailed(cameraId, "启动视频流失败");
        return;
    }
}
```

## 🔧 配置说明

```cpp
struct ErrorManagerConfig {
    bool enableAutoRecovery = true;         // 启用自动恢复
    bool enableErrorLogging = true;         // 启用错误日志
    int maxErrorHistory = 100;              // 最大错误历史记录数（调试用）
    int errorProcessingInterval = 100;      // 错误处理间隔(ms)
    bool enableCircuitBreaker = true;       // 启用熔断器
    int circuitBreakerThreshold = 10;       // 熔断器阈值（连续失败次数）
    int circuitBreakerTimeout = 30000;      // 熔断器超时(ms)
};
```

## 📝 便利宏

```cpp
// 基础宏（自动捕获文件、行号、函数名）
REPORT_ERROR(errorCode, message)

// 带上下文
REPORT_ERROR_WITH_CONTEXT(errorCode, message, context)

// 带附加数据
REPORT_ERROR_WITH_DATA(errorCode, message, context, dataMap)

// 服务层专用
REPORT_SERVICE_ERROR(errorCode, message)

// 设备层专用（自动添加设备信息）
REPORT_DEVICE_ERROR(deviceType, deviceId, errorCode, message)
```

## 🎨 架构图

```
┌─────────────────────────────────────────────────────────────┐
│                         UI Layer                            │
│  - 用户点击按钮                                              │
│  - 显示错误提示                                              │
└────────────────────┬────────────────────────────────────────┘
                     │
                     ▼
┌─────────────────────────────────────────────────────────────┐
│                      ViewModel Layer                        │
│  - 检查设备状态（不使用 ErrorManager）                        │
│  - 参数验证（不使用 ErrorManager）                            │
│  - emit operationFailed()                                   │
└────────────────────┬────────────────────────────────────────┘
                     │
                     ▼
┌─────────────────────────────────────────────────────────────┐
│                      Service Layer                          │
│  - 执行设备控制                                              │
│  - 通信失败时使用 ErrorManager                               │
│  - REPORT_DEVICE_ERROR()                                    │
└────────────────────┬────────────────────────────────────────┘
                     │
                     ▼
┌─────────────────────────────────────────────────────────────┐
│                     ErrorManager                            │
│  ┌─────────────────────────────────────────────────────┐   │
│  │ 1. 接收错误报告                                      │   │
│  │ 2. 查找错误处理器                                    │   │
│  │ 3. 执行恢复策略                                      │   │
│  │ 4. 更新熔断器状态                                    │   │
│  │ 5. 发送错误事件                                      │   │
│  │ 6. 记录错误历史                                      │   │
│  └─────────────────────────────────────────────────────┘   │
└─────────────────────────────────────────────────────────────┘
```

## 🔍 判断标准

### ✅ 使用 ErrorManager

| 场景 | 特征 | 示例 |
|------|------|------|
| 运行时异常 | 不可预期，正常流程不应发生 | 设备突然断开、通信超时 |
| 需要恢复 | 可以通过重试/重启恢复 | 网络抖动、临时资源不足 |
| 影响严重 | 可能导致系统不稳定 | 硬件故障、内存泄漏 |

### ❌ 不使用 ErrorManager

| 场景 | 特征 | 示例 |
|------|------|------|
| 业务验证 | 正常业务流程的一部分 | 参数超出范围、格式错误 |
| 状态反馈 | 只是状态的反映 | 设备未连接、资源不可用 |
| 用户操作 | 用户主动取消或输入错误 | 取消操作、权限不足 |

## 📦 初始化流程

```cpp
// ApplicationBootstrap.cpp
bool ApplicationBootstrap::initializeServices() {
    // 1. 获取 ErrorManager 单例
    m_errorManager = ErrorManager::instance();
    
    // 2. 配置
    ErrorManagerConfig config;
    config.enableAutoRecovery = true;
    config.enableErrorLogging = true;
    config.enableCircuitBreaker = true;
    config.circuitBreakerThreshold = 10;
    
    // 3. 初始化
    if (!m_errorManager->initialize(config)) {
        return false;
    }
    
    // 4. 注入依赖
    m_errorManager->setEventBus(m_eventBus);
    
    // 5. 注册错误处理器
    registerErrorHandlers();
    
    // 6. 创建服务（服务内部直接使用 ErrorManager::instance()）
    m_cameraService = new CameraService(this);
    m_cameraService->initialize();
    
    return true;
}

void ApplicationBootstrap::registerErrorHandlers() {
    auto errorManager = ErrorManager::instance();
    
    // 注册各种错误处理器
    errorManager->registerHandler(
        std::make_shared<CameraErrorHandler>(m_cameraService)
    );
    errorManager->registerHandler(
        std::make_shared<MotorErrorHandler>(m_motorService)
    );
    errorManager->registerHandler(
        std::make_shared<DeviceErrorHandler>()
    );
}
```

## 🎯 下一步工作

1. ✅ 确定集成方式：单例直接访问
2. ✅ 简化配置：移除统计功能
3. ✅ 提供便利宏：简化使用
4. ⏭️ 实现错误处理器（ErrorHandler）
5. ⏭️ 实现恢复策略（RecoveryStrategy）
6. ⏭️ 实现熔断器逻辑（Circuit Breaker）
7. ⏭️ 集成到现有服务中

## 💡 关键要点

1. **ErrorManager 是单例**，服务层直接使用 `ErrorManager::instance()`
2. **不需要信号连接**，不需要在 Bootstrap 中手动连接每个服务
3. **不需要依赖注入**，ErrorManager 作为基础设施可以例外
4. **使用便利宏**，一行代码报告错误，自动捕获上下文
5. **只处理运行时异常**，业务验证和状态检查由 Service 层处理
6. **专注核心功能**：异常处理、错误恢复、熔断保护








