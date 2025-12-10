# Design Document: Camera Settings UI

## Overview

相机参数设置界面（CameraSettings）是参数设置模块的一个子界面，用于配置和管理系统中的两个相机设备。界面采用左右分栏布局，每个相机独立一个设置面板，包含设备信息显示、连接设置、视频流参数、云台控制参数和AI跟踪模块设置。

该界面与现有的 GeneralSettings 和 ManualSettings 保持一致的视觉风格，复用 SettingsCard、ActionButton、StyledComboBox 等组件。

## Architecture

### 组件层次结构

```
SettingsPage (主框架)
├── NavigationPanel (导航栏)
│   ├── 通用设置 (index: 0)
│   ├── 相机设置 (index: 1)  ← 新增
│   └── 手动模式设置 (index: 2)
└── ContentArea (内容区)
    └── StackLayout
        ├── GeneralSettings
        ├── CameraSettings  ← 新增
        └── ManualSettings
```

### 数据流

```mermaid
graph TD
    A[CameraSettings.qml] --> B[deviceConfigViewModel]
    A --> C[camerasViewModel]
    B --> D[DeviceConfigService]
    C --> E[CameraService]
    D --> F[device_config.json]
    E --> G[Camera Hardware]
```

## Components and Interfaces

### CameraSettings.qml

主界面组件，负责整体布局和协调两个相机面板。

**属性：**
- `hasUnsavedChanges: bool` - 是否有未保存的更改
- `camera1Config: var` - 相机1配置数据
- `camera2Config: var` - 相机2配置数据

**信号：**
- `configSaved()` - 配置保存完成
- `configApplied()` - 配置应用完成

**方法：**
- `loadCurrentConfig()` - 加载当前配置
- `saveConfig()` - 保存配置
- `applyConfig()` - 应用配置
- `resetToDefault()` - 重置配置

### CameraPanel.qml

单个相机的设置面板组件，可复用于两个相机。

**属性：**
- `cameraIndex: int` - 相机索引 (0 或 1)
- `cameraConfig: var` - 相机配置对象
- `cameraState: var` - 相机状态对象（来自 camerasViewModel）

**信号：**
- `configChanged()` - 配置发生变化

### ViewModel 接口

#### deviceConfigViewModel

```javascript
// 获取相机配置
Q_INVOKABLE QVariantMap getCameraConfig(int cameraIndex);

// 设置相机配置
Q_INVOKABLE void setCameraConfig(int cameraIndex, QVariantMap config);

// 保存配置到文件
Q_INVOKABLE bool saveConfig();

// 重新加载配置
Q_INVOKABLE void reloadConfig();
```

#### camerasViewModel

```javascript
// 获取相机状态
Q_INVOKABLE QVariantMap getCameraState(int cameraId);

// 相机状态列表
Q_PROPERTY(QVariantList cameraStates READ cameraStates NOTIFY cameraStatesChanged)
```

## Data Models

### 相机配置数据结构 (device_config.json)

```json
{
  "cameras": [
    {
      "id": "cam01",
      "name": "相机1",
      "camera_id": 1,
      "ip": "192.168.144.26",
      "port": 37260,
      "retry_interval_ms": 300,
      "rtsp_url": "rtsp://192.168.144.26:8554/main.264",
      "codec": "h264",
      "resolution": "1920x1080",
      "frameRate": 25,
      "recording_path": "./video/cam01",
      "panSpeed": 50,
      "tiltSpeed": 50,
      "flip_vertical": false,
      "motion_mode": 0,
      "ai_tracking": {
        "enabled": false,
        "type": "hardware",
        "ip": "192.168.144.60",
        "port": 37260
      }
    }
  ]
}
```

### 相机状态数据结构

```javascript
{
  cameraId: 1,
  isConnected: true,
  cameraFirmwareVer: "1.2.3",
  gimbalFirmwareVer: "2.0.1",
  hardwareId: "A8MINI-001",
  mountingDirection: "正向",
  zoomMax: 30.0,
  zoomCurrent: 1.0
}
```

## Correctness Properties

*A property is a characteristic or behavior that should hold true across all valid executions of a system-essentially, a formal statement about what the system should do. Properties serve as the bridge between human-readable specifications and machine-verifiable correctness guarantees.*

基于需求分析，以下是可测试的正确性属性：

### Property 1: IPv4 地址格式验证

*For any* 输入字符串，IPv4 验证函数应正确识别有效的 IPv4 地址格式（四个 0-255 的数字，用点分隔）。

**Validates: Requirements 4.2**

### Property 2: 端口号范围验证

*For any* 输入数字，端口验证函数应正确识别是否在有效范围 1-65535 内。

**Validates: Requirements 4.3**

### Property 3: 帧率范围验证

*For any* 输入数字，帧率验证函数应正确识别是否在有效范围 1-25 内。

**Validates: Requirements 5.4**

### Property 4: 速度范围验证

*For any* 输入数字，速度验证函数应正确识别是否在有效范围 0-100 内。

**Validates: Requirements 6.2**

### Property 5: 未保存更改标记

*For any* 配置参数修改操作，执行后 hasUnsavedChanges 标志应被设置为 true。

**Validates: Requirements 4.5**

### Property 6: AI跟踪禁用时控件状态

*For any* AI跟踪启用状态，当 enabled 为 false 时，跟踪类型、IP 和端口控件应被禁用。

**Validates: Requirements 7.5**

### Property 7: 软件跟踪时控件状态

*For any* 跟踪类型选择，当类型为"软件跟踪"时，IP 和端口控件应被禁用。

**Validates: Requirements 7.6**

### Property 8: 配置保存后持久化

*For any* 有效的相机配置，保存后重新加载应返回相同的配置值。

**Validates: Requirements 8.1**

### Property 9: 配置重置恢复

*For any* 配置修改，执行重置后配置应恢复到上次保存的状态。

**Validates: Requirements 8.3**

### Property 10: 连接状态指示灯颜色映射

*For any* 连接状态布尔值，true 应映射为绿色，false 应映射为红色。

**Validates: Requirements 3.7**

## Error Handling

### 配置加载错误

- 当配置文件不存在或格式错误时，使用默认配置值
- 显示错误提示对话框，告知用户配置加载失败

### 配置保存错误

- 当保存失败时（如权限问题），显示错误提示对话框
- 保持当前编辑状态，不清除未保存标记

### 输入验证错误

- IP 地址格式错误时，输入框边框变红，显示提示信息
- 数值超出范围时，自动限制到有效范围内

### 相机连接错误

- 当相机断开连接时，状态指示灯变红
- 设备信息区域显示"未连接"或上次已知值

## Testing Strategy

### 单元测试

使用 QML TestCase 进行组件级测试：

1. **组件渲染测试**
   - 验证 CameraSettings 组件正确加载
   - 验证两个 CameraPanel 正确显示
   - 验证所有输入控件存在

2. **输入验证测试**
   - 测试 IPv4 地址验证逻辑
   - 测试端口号范围验证
   - 测试帧率和速度范围验证

3. **状态管理测试**
   - 测试 hasUnsavedChanges 标记更新
   - 测试配置加载和保存流程

### 属性测试

使用 fast-check 进行属性测试（JavaScript 环境）：

1. **验证函数属性测试**
   - IPv4 验证函数的正确性
   - 范围验证函数的正确性

2. **状态转换属性测试**
   - AI跟踪控件启用/禁用状态
   - 配置保存/重置的一致性

### 测试框架

- QML 测试：Qt Quick Test
- JavaScript 属性测试：fast-check
- 测试配置：每个属性测试运行至少 100 次迭代

### 测试标注格式

每个属性测试必须使用以下格式标注：

```javascript
// **Feature: camera-settings-ui, Property 1: IPv4 地址格式验证**
// **Validates: Requirements 4.2**
```

