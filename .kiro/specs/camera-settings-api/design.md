# Design Document: Camera Settings API

## Overview

本设计文档描述相机设置API的技术实现方案。该API扩展现有的配置热更新机制，使其能够向设备发送参数命令，同时提供变焦控制和设备重启功能。

**核心设计原则：**
- 复用现有的 `ConfigurationManager` + `CONFIG_RELOADED` 事件机制
- 扩展 `CameraService::reloadCameraConfigs()` 支持向设备发送参数命令
- 新增私有方法处理具体的设备通信
- 扩展 `CameraCodec` 支持新的协议命令载荷构建

## Architecture

```
┌─────────────────────────────────────────────────────────────────────────┐
│                              QML Layer                                   │
│  ┌─────────────────────────────────────────────────────────────────┐   │
│  │  CameraSettingsPage.qml                                          │   │
│  │  - 读取配置文件显示参数                                           │   │
│  │  - 调用 ConfigurationManager 保存/应用配置                        │   │
│  │  - 调用 CamerasViewModel 控制变焦/重启                            │   │
│  └─────────────────────────────────────────────────────────────────┘   │
└─────────────────────────────────────────────────────────────────────────┘
                                    │
                                    ▼
┌─────────────────────────────────────────────────────────────────────────┐
│                           ViewModel Layer                                │
│  ┌─────────────────────────────────────────────────────────────────┐   │
│  │  CamerasViewModel                                                │   │
│  │  + zoomIn(cameraId)                                              │   │
│  │  + zoomOut(cameraId)                                             │   │
│  │  + zoomStop(cameraId)                                            │   │
│  │  + rebootCamera(cameraId)                                        │   │
│  │  + rebootGimbal(cameraId)                                        │   │
│  │  + refreshDeviceInfo(cameraId)                                   │   │
│  └─────────────────────────────────────────────────────────────────┘   │
└─────────────────────────────────────────────────────────────────────────┘
                                    │
                                    ▼
┌─────────────────────────────────────────────────────────────────────────┐
│                           Service Layer                                  │
│  ┌─────────────────────────────────────────────────────────────────┐   │
│  │  CameraService                                                   │   │
│  │  + setManualZoom(cameraId, direction)                            │   │
│  │  + rebootCamera(cameraId)                                        │   │
│  │  + rebootGimbal(cameraId)                                        │   │
│  │  + requestDeviceInfo(cameraId)  [已实现]                         │   │
│  │  + reloadCameraConfigs()        [扩展]                           │   │
│  │  - setGimbalMotionMode(cameraId, mode)                           │   │
│  │  - setEncodingParams(cameraId, codec, resolution, frameRate)     │   │
│  └─────────────────────────────────────────────────────────────────┘   │
│                                    │                                     │
│                                    ▼                                     │
│  ┌─────────────────────────────────────────────────────────────────┐   │
│  │  CameraCodec                                                     │   │
│  │  + buildSystemParamsPayload(motionMode)                          │   │
│  │  + buildEncodingParamsPayload(codec, resolution, frameRate)      │   │
│  │  + buildRebootPayload(rebootCamera, rebootGimbal)                │   │
│  └─────────────────────────────────────────────────────────────────┘   │
└─────────────────────────────────────────────────────────────────────────┘
                                    │
                                    ▼
┌─────────────────────────────────────────────────────────────────────────┐
│                        Communication Layer                               │
│  ┌─────────────────────────────────────────────────────────────────┐   │
│  │  CommunicationService                                            │   │
│  │  - UDP 命令发送                                                   │   │
│  │  - UDP 响应接收                                                   │   │
│  └─────────────────────────────────────────────────────────────────┘   │
└─────────────────────────────────────────────────────────────────────────┘
```

## Components and Interfaces

### 1. CameraService 扩展

#### 1.1 公开方法

```cpp
// 变焦控制
bool setManualZoom(quint8 cameraId, int direction);

// 设备重启
bool rebootCamera(quint8 cameraId);
bool rebootGimbal(quint8 cameraId);

// 设备信息请求 (已实现)
void requestDeviceInfo(quint8 cameraId);
```

#### 1.2 私有方法

```cpp
// 云台运动模式设置
bool setGimbalMotionMode(quint8 cameraId, int mode);

// 视频编码参数设置
bool setEncodingParams(quint8 cameraId, const QString& codec, 
                       const QString& resolution, int frameRate);
```

#### 1.3 reloadCameraConfigs() 扩展

在现有的参数变更检测逻辑中增加：

```cpp
// 检测 motionMode 变化
if (old.motionMode != params.motionMode) {
    diffs << QString("motionMode: %1 -> %2").arg(old.motionMode).arg(params.motionMode);
    setGimbalMotionMode(camId, params.motionMode);
}

// 检测编码参数变化
if (old.codec != params.codec || old.resolution != params.resolution || 
    old.frameRate != params.frameRate) {
    diffs << QString("encoding: %1/%2/%3 -> %4/%5/%6")
        .arg(old.codec, old.resolution).arg(old.frameRate)
        .arg(params.codec, params.resolution).arg(params.frameRate);
    setEncodingParams(camId, params.codec, params.resolution, params.frameRate);
}
```

### 2. CamerasViewModel 扩展

```cpp
// 变焦控制
Q_INVOKABLE void zoomIn(int cameraId);
Q_INVOKABLE void zoomOut(int cameraId);
Q_INVOKABLE void zoomStop(int cameraId);

// 设备重启
Q_INVOKABLE void rebootCamera(int cameraId);
Q_INVOKABLE void rebootGimbal(int cameraId);

// 设备信息刷新
Q_INVOKABLE void refreshDeviceInfo(int cameraId);
```

### 3. CameraCodec 扩展

```cpp
// 系统参数载荷构建
static QByteArray buildSystemParamsPayload(int motionMode);

// 编码参数载荷构建
static QByteArray buildEncodingParamsPayload(const QString& codec, 
                                              const QString& resolution, 
                                              int frameRate);

// 重启命令载荷构建
static QByteArray buildRebootPayload(bool rebootCamera, bool rebootGimbal);
```

## Data Models

### CameraParams 扩展

在 `CameraParams` 结构中增加 `motionMode` 字段（如果尚未存在）：

```cpp
struct CameraParams {
    // ... 现有字段 ...
    int motionMode = 0;  // 运动模式: 0=锁定, 1=跟随, 2=FPV
};
```

### A8Mini 协议命令格式

| 命令 | CMD ID | 载荷格式 |
|------|--------|----------|
| 设置系统参数 | 0x0C | motionMode(1B) |
| 设置编码参数 | 0x21 | codec(1B) + resolution(1B) + frameRate(1B) |
| 设备重启 | 0x80 | rebootType(1B): 0x01=相机, 0x02=云台, 0x03=全部 |
| 手动变焦 | 0x05 | zoomSpeed(2B, 小端序) |

## Correctness Properties

*A property is a characteristic or behavior that should hold true across all valid executions of a system-essentially, a formal statement about what the system should do. Properties serve as the bridge between human-readable specifications and machine-verifiable correctness guarantees.*

### Property 1: 配置变更检测正确性
*For any* 配置参数变更，如果新旧参数值不同，则 `reloadCameraConfigs()` 应该检测到变化并调用相应的设置方法。
**Validates: Requirements 1.2, 1.3, 1.4, 1.5**

### Property 2: 运动模式命令正确性
*For any* 有效的运动模式值 (0, 1, 2)，`setGimbalMotionMode()` 应该使用 `CMD_SET_SYSTEM_PARAMS (0x0C)` 构建命令并发送。
**Validates: Requirements 2.2, 2.3, 2.4, 2.6**

### Property 3: 编码参数范围限制
*For any* 帧率值，`setEncodingParams()` 应该将其限制在 1-30 范围内。
**Validates: Requirements 3.4**

### Property 4: 编码参数命令正确性
*For any* 有效的编码参数组合，`setEncodingParams()` 应该使用 `CMD_SET_ENCODING_PARAMS (0x21)` 构建命令并发送。
**Validates: Requirements 3.2, 3.3, 3.6**

### Property 5: 变焦命令正确性
*For any* 变焦方向值 (-1, 0, 1)，`setManualZoom()` 应该使用 `CMD_SET_MANUAL_ZOOM (0x05)` 构建正确的命令并发送。
**Validates: Requirements 4.2, 4.3, 4.4, 4.5**

### Property 6: 重启命令正确性
*For any* 重启类型（相机/云台），`rebootCamera()` 和 `rebootGimbal()` 应该使用 `CMD_SET_REBOOT (0x80)` 构建正确的命令并发送。
**Validates: Requirements 5.4**

### Property 7: 协议载荷格式正确性
*For any* 有效的参数输入，`CameraCodec::buildXxxPayload()` 方法应该生成符合A8Mini协议规范的载荷。
**Validates: Requirements 7.1, 7.2, 7.3, 7.4**

## Error Handling

### 1. 参数验证错误

- **无效的运动模式**：如果 `mode` 不在 0-2 范围内，记录警告日志并返回 false
- **无效的编码类型**：如果 `codec` 不是 "h264" 或 "h265"，记录警告日志并返回 false
- **无效的分辨率**：如果 `resolution` 不是支持的值，记录警告日志并返回 false
- **帧率超出范围**：自动限制到 1-30 范围内，记录调整日志

### 2. 通信错误

- **相机未连接**：检查 `connectionState`，如果不是 `Online` 则返回 false 并记录警告
- **命令发送失败**：`sendPtzCommand()` 返回 false 时记录错误日志

### 3. 配置错误

- **配置文件不存在**：`reloadCameraConfigs()` 记录警告并跳过
- **JSON解析错误**：记录错误日志并保持现有配置

## Testing Strategy

### 单元测试

1. **CameraCodec 载荷构建测试**
   - 测试 `buildSystemParamsPayload()` 生成正确的载荷格式
   - 测试 `buildEncodingParamsPayload()` 生成正确的载荷格式
   - 测试 `buildRebootPayload()` 生成正确的载荷格式

2. **参数验证测试**
   - 测试帧率范围限制
   - 测试编码类型验证
   - 测试分辨率验证

### 属性测试

使用 Qt Test 框架进行属性测试：

1. **配置变更检测属性测试**
   - 生成随机的新旧配置参数
   - 验证变更检测逻辑的正确性

2. **协议载荷格式属性测试**
   - 生成随机的有效参数
   - 验证生成的载荷符合协议规范

### 集成测试

1. **配置热更新流程测试**
   - 修改配置文件
   - 调用 `saveAndApplyConfig()`
   - 验证 `CONFIG_RELOADED` 事件触发
   - 验证 `reloadCameraConfigs()` 被调用

2. **ViewModel 到 Service 调用测试**
   - 调用 `CamerasViewModel::zoomIn()`
   - 验证 `CameraService::setManualZoom()` 被调用
