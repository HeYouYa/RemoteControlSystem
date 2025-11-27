# 错误处理总结 - 你的想法是对的！

## 核心观点

**在 ErrorManager 中统一记录日志，不需要为每个设备创建 ErrorHandler**

## 实现方案

### 1. ErrorManager 负责

- ✅ 记录所有错误到日志
- ✅ 统计错误信息
- ✅ 发送信号给 UI
- ✅ 查找处理器（如果有）

### 2. ErrorHandler 只在需要特殊处理时才创建（可选）

- 关键错误处理（如紧急停止）
- 安全错误处理
- 其他特殊逻辑

## 代码示例

### 报告错误

```cpp
// 串口错误
REPORT_ERROR_WITH_DATA(
    ErrorCodes::COMM_SERIAL_PORT_ERROR,
    "Failed to open serial port",
    "SerialConnectionInstance::connect",
    data
);

// 相机错误
REPORT_ERROR_WITH_DATA(
    ErrorCodes::CAMERA_NOT_CONNECTED,
    "Failed to open camera",
    "CameraService::openCamera",
    data
);
```

### 日志输出

```
[COMM_SERIAL_PORT_ERROR] 2025-11-26 06:34:24 | Failed to open serial port | Context: SerialConnectionInstance::connect
[CAMERA_NOT_CONNECTED] 2025-11-26 06:34:25 | Failed to open camera | Context: CameraService::openCamera
```

## 优点

| 方面 | ErrorHandler 中记录 | ErrorManager 中记录 |
|------|-------------------|-------------------|
| 代码重复 | ❌ 高 | ✅ 无 |
| 维护成本 | ❌ 高 | ✅ 低 |
| 配置复杂度 | ❌ 高 | ✅ 低 |
| 性能 | ❌ 低 | ✅ 高 |

## 已实现

- ✅ ErrorManager::logError() - 统一记录日志
- ✅ ErrorManager::updateErrorStatistics() - 统计错误
- ✅ 错误级别自动映射到日志级别
- ✅ 支持附加数据

## 参考文件

- `src/application/error/ErrorManager.h/cpp` - 已添加日志记录功能
- `docs/ERROR_HANDLING_SIMPLIFIED.md` - 简化方案说明
- `docs/examples/ErrorManagerUsageExample.cpp` - 使用示例
