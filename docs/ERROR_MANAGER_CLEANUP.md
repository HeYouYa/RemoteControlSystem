# ErrorManager 清理总结

## 清理目标

移除 ErrorManager 中不必要的复杂功能，保留核心功能：
- ✅ 记录错误日志
- ✅ 统计错误信息
- ✅ 保存错误历史
- ✅ 发送错误信号

## 移除的功能

### 1. ❌ 熔断器（Circuit Breaker）
- 移除原因：目前不需要，增加复杂度
- 移除内容：
  - `enableCircuitBreaker` 配置
  - `circuitBreakerThreshold` 配置
  - `circuitBreakerTimeout` 配置
  - `m_circuitBreakerOpen` 状态
  - `m_circuitBreakerFailureCount` 计数器
  - `m_circuitBreakerOpenTime` 时间戳
  - `m_circuitBreakerTimer` 定时器
  - `setCircuitBreakerEnabled()` 方法
  - `isCircuitBreakerEnabled()` 方法
  - `isCircuitBreakerOpen()` 方法
  - `resetCircuitBreaker()` 方法
  - `updateCircuitBreaker()` 方法
  - `openCircuitBreaker()` 方法
  - `closeCircuitBreaker()` 方法
  - `checkCircuitBreaker()` 槽函数
  - `circuitBreakerStateChanged()` 信号

### 2. ❌ 自动恢复（Auto Recovery）
- 移除原因：目前不需要，各服务自己处理重连
- 移除内容：
  - `enableAutoRecovery` 配置
  - `setAutoRecoveryEnabled()` 方法
  - `isAutoRecoveryEnabled()` 方法
  - `handleError()` 方法
  - `processError()` 方法
  - `findHandlers()` 方法

### 3. ❌ 错误处理器（Error Handler）
- 移除原因：目前不需要，后续需要再添加
- 移除内容：
  - `m_handlers` 处理器列表
  - `registerHandler()` 方法
  - `unregisterHandler()` 方法
  - `getHandler()` 方法
  - `getAllHandlers()` 方法
  - `setupDefaultHandlers()` 方法
  - 移除 `#include "ErrorHandler.h"` 依赖

### 4. ❌ 错误队列（Error Queue）
- 移除原因：直接处理错误，不需要队列
- 移除内容：
  - `errorProcessingInterval` 配置
  - `m_errorQueue` 队列
  - `m_processingTimer` 定时器
  - `processErrorQueue()` 槽函数
  - `setupTimers()` 方法

### 5. ❌ 事件总线依赖（Event Bus）
- 移除原因：简化依赖，直接使用信号
- 移除内容：
  - `m_eventBus` 成员
  - `setEventBus()` 方法
  - `publishErrorEvent()` 方法
  - `publishRecoveryEvent()` 方法
  - 移除 `#include "../../core/event/EventBus.h"` 依赖
  - 移除 `#include "../../events/ErrorEvents.h"` 依赖
  - 移除 `#include "../../commands/ErrorCommands.h"` 依赖

### 6. ❌ 其他移除的信号
- `errorHandled()` 信号
- `errorRecovered()` 信号

### 7. ❌ 其他移除的方法
- `setConfig()` 方法
- `getConfig()` 方法

## 保留的功能

### 核心配置
```cpp
struct ErrorManagerConfig {
    bool enableErrorLogging = true;         // 启用错误日志
    int maxErrorHistory = 100;              // 最大错误历史记录数
};
```

### 核心方法
```cpp
// 初始化
bool initialize(const ErrorManagerConfig& config = ErrorManagerConfig());
void shutdown();

// 报告错误
void reportError(const ErrorCode& errorCode, const QString& message, ...);
void reportError(const ErrorInfo& errorInfo);

// 错误历史
QList<ErrorInfo> getErrorHistory(int maxCount = -1) const;
void clearErrorHistory();

// 错误统计
ErrorStatistics getStatistics() const;
void resetStatistics();

// 单例
static ErrorManager* instance();
```

### 核心信号
```cpp
// 错误发生信号（用于QML）
void errorOccurred(const QVariantMap& errorData);

// 错误报告信号（用于C++）
void errorReported(const ErrorInfo& errorInfo);
```

### 私有辅助方法
```cpp
void logError(const ErrorInfo& errorInfo);
void updateErrorStatistics(const ErrorInfo& errorInfo);
void addToHistory(const ErrorInfo& errorInfo);
void trimHistory();
```

## 代码对比

### 头文件大小
- **清理前**: ~250 行
- **清理后**: ~130 行
- **减少**: ~48%

### 实现文件大小
- **清理前**: ~580 行
- **清理后**: ~240 行
- **减少**: ~59%

### 依赖项
- **清理前**: 9 个 include
- **清理后**: 2 个 include
- **减少**: ~78%

## 使用示例

### 初始化
```cpp
auto errorManager = ErrorManager::instance();

ErrorManagerConfig config;
config.enableErrorLogging = true;
config.maxErrorHistory = 100;

errorManager->initialize(config);
```

### 报告错误
```cpp
// 基础用法
REPORT_ERROR(ErrorCodes::COMM_SERIAL_PORT_ERROR, "Failed to open serial port");

// 带上下文
REPORT_ERROR_WITH_CONTEXT(
    ErrorCodes::CAMERA_NOT_CONNECTED,
    "Camera initialization failed",
    "CameraService::openCamera"
);

// 带附加数据
QVariantMap data;
data["portName"] = "/dev/ttyUSB0";
data["baudRate"] = 115200;

REPORT_ERROR_WITH_DATA(
    ErrorCodes::COMM_SERIAL_PORT_ERROR,
    "Failed to open serial port",
    "SerialConnectionInstance::connect",
    data
);
```

### 监听错误
```cpp
// C++ 中监听
connect(ErrorManager::instance(), &ErrorManager::errorReported,
    this, &MainWindow::onErrorReported);

// QML 中监听
Connections {
    target: ErrorManager
    function onErrorOccurred(errorData) {
        console.log("Error:", errorData.message)
    }
}
```

### 查看统计
```cpp
auto stats = ErrorManager::instance()->getStatistics();
qDebug() << "总错误数:" << stats.totalErrors;
qDebug() << "通信错误数:" << stats.errorsByCategory[ErrorCategory::Communication];
```

## 文件清理

### 备份文件
- `src/application/error/ErrorManager_Old.cpp` - 原实现文件（已备份）

### 可以删除的文件（如果不需要 ErrorHandler）
- `src/application/error/ErrorHandler.h`
- `src/application/error/ErrorHandler.cpp`

## 优点

1. **简洁**: 代码量减少 50%+
2. **易维护**: 依赖减少 78%
3. **高效**: 移除不必要的队列和定时器
4. **清晰**: 职责明确，只负责记录和统计
5. **灵活**: 后续需要时可以再添加功能

## 后续计划

如果需要以下功能，可以后续添加：

1. **ErrorHandler**: 如果需要特殊处理逻辑（如紧急停止）
2. **熔断器**: 如果需要防止错误风暴
3. **自动恢复**: 如果需要统一的恢复策略
4. **事件总线**: 如果需要与其他模块解耦

## 总结

清理后的 ErrorManager 更加简洁、高效，专注于核心功能：
- ✅ 记录错误日志
- ✅ 统计错误信息
- ✅ 保存错误历史
- ✅ 发送错误信号

这符合 YAGNI（You Aren't Gonna Need It）原则：不要过度设计，只实现当前需要的功能。








