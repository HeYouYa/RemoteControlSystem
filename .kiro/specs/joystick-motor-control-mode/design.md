# Design Document: 手柄状态初始化与电机控制模式改进

## Overview

本设计文档描述两个功能的技术实现方案：

1. **手柄状态初始化修复**：确保 `JoysticksViewModel` 在初始化时正确反映手柄连接状态，无论用户从哪个界面进入。

2. **电机控制模式改进**：
   - 更新控制模式术语（位置→点动，速度→长动）
   - 在操作界面添加临时控制模式切换功能

## Architecture

### 组件关系图

```mermaid
graph TB
    subgraph UI Layer
        GS[GeneralSettings.qml]
        MS[ManualSettings.qml]
        PDP[ParameterDisplayPanel.qml]
    end
    
    subgraph ViewModel Layer
        JVM[JoysticksViewModel]
        MVM[MotorsViewModel]
        MMVM[ManualModeViewModel]
        DCVM[DeviceConfigViewModel]
    end
    
    subgraph Service Layer
        JS[JoystickService]
        MS2[MotorService]
    end
    
    GS --> JVM
    MS --> DCVM
    PDP --> MVM
    PDP --> MMVM
    
    JVM --> JS
    MVM --> MS2
    MMVM --> MVM
    MMVM --> JVM
```

### 数据流

```mermaid
sequenceDiagram
    participant UI as QML UI
    participant JVM as JoysticksViewModel
    participant JS as JoystickService
    
    Note over UI,JS: 手柄状态初始化流程
    JVM->>JS: getAvailableJoysticks()
    JS-->>JVM: QList<JoystickInfo>
    JVM->>JVM: updateJoystickList()
    JVM->>JVM: 更新 m_deviceStates[]
    JVM-->>UI: deviceStatesChanged()
    UI->>JVM: getDeviceState(index)
    JVM-->>UI: 返回 m_deviceStates[index]
```

## Components and Interfaces

### 1. GeneralSettings.qml 修改（主要修复）

**问题根因**：`GeneralSettings.qml` 中的手柄状态显示使用静态 `property bool isConnected`，没有监听 `joysticksViewModel` 的状态变化信号。

**对比**：
- `OperationView.qml` 连接了 `onJoystickStatesChanged`、`onConnectedCountChanged` 等信号
- `GeneralSettings.qml` 没有连接任何信号，状态只在组件创建时计算一次

**修复方案**：在 `GeneralSettings.qml` 中添加 `Connections` 监听状态变化：

```qml
// GeneralSettings.qml - 添加状态变化监听
Connections {
    target: joysticksViewModel
    enabled: joysticksViewModel !== null
    
    function onDeviceStatesChanged() {
        // 强制刷新手柄状态显示
        leftJoystickConnected = joysticksViewModel.getDeviceState(0) && 
                                joysticksViewModel.getDeviceState(0).isConnected
        rightJoystickConnected = joysticksViewModel.getDeviceState(1) && 
                                 joysticksViewModel.getDeviceState(1).isConnected
    }
    function onJoystickStatesChanged() {
        leftJoystickConnected = joysticksViewModel.getDeviceState(0) && 
                                joysticksViewModel.getDeviceState(0).isConnected
        rightJoystickConnected = joysticksViewModel.getDeviceState(1) && 
                                 joysticksViewModel.getDeviceState(1).isConnected
    }
}

// 将静态属性改为可响应的属性
property bool leftJoystickConnected: false
property bool rightJoystickConnected: false

// 初始化时加载状态
Component.onCompleted: {
    loadCurrentConfig()
    // 初始化手柄状态
    if (joysticksViewModel) {
        leftJoystickConnected = joysticksViewModel.getDeviceState(0) && 
                                joysticksViewModel.getDeviceState(0).isConnected
        rightJoystickConnected = joysticksViewModel.getDeviceState(1) && 
                                 joysticksViewModel.getDeviceState(1).isConnected
    }
}
```

**修改手柄状态显示部分**：

```qml
// 左手柄状态 - 使用响应式属性
Text { 
    text: root.leftJoystickConnected ? "已连接" : "未连接"
    font.pixelSize: SettingsStyle.labelSize
    color: root.leftJoystickConnected ? SettingsStyle.successColor : SettingsStyle.textMuted
}

// 右手柄状态 - 使用响应式属性
Text { 
    text: root.rightJoystickConnected ? "已连接" : "未连接"
    font.pixelSize: SettingsStyle.labelSize
    color: root.rightJoystickConnected ? SettingsStyle.successColor : SettingsStyle.textMuted
}
```

### 2. MotorsViewModel 扩展

**新增属性**：为每个电机状态添加 `currentControlMode`（临时控制模式）。

```cpp
// MotorsViewModel.h
class MotorsViewModel : public BaseMultiDeviceViewModel
{
    Q_OBJECT
    
public:
    // 获取电机的临时控制模式
    Q_INVOKABLE int getCurrentControlMode(int motorId) const;
    
    // 设置电机的临时控制模式（不保存到配置）
    Q_INVOKABLE void setCurrentControlMode(int motorId, int mode);
    
    // 重置所有临时控制模式为配置默认值
    Q_INVOKABLE void resetAllControlModes();
    
signals:
    void controlModeChanged(int motorId, int mode);
    
private:
    // 临时控制模式缓存 (motorId -> mode)
    QMap<int, int> m_temporaryControlModes;
};
```

### 3. ParameterDisplayPanel.qml 修改

**新增控制模式切换按钮**：

```qml
// 在标题栏的曲线/数值切换按钮旁边添加
Button {
    visible: controlType === "motor"
    Layout.preferredWidth: 80
    Layout.preferredHeight: 32
    
    property int currentMode: motorsVM ? motorsVM.getCurrentControlMode(parseInt(controlId)) : 0
    
    background: Rectangle {
        color: "transparent"
        border.color: "#ffffff"
        border.width: 2
        radius: 16
    }
    
    contentItem: Text {
        text: getModeText(currentMode)
        color: "#ffffff"
        font.pixelSize: 11
        font.bold: true
        horizontalAlignment: Text.AlignHCenter
    }
    
    onClicked: {
        // 循环切换: 0(点动) -> 1(长动) -> 2(力矩) -> 0
        var nextMode = (currentMode + 1) % 3
        if (motorsVM) {
            motorsVM.setCurrentControlMode(parseInt(controlId), nextMode)
        }
    }
    
    function getModeText(mode) {
        switch (mode) {
            case 0: return "点动"
            case 1: return "长动"
            case 2: return "力矩"
            default: return "点动"
        }
    }
}
```

### 4. ManualSettings.qml 术语更新

**修改控制模式下拉框显示文字**（配置值不变）：

```qml
// 控制模式 ComboBox - 只修改显示文字，配置值保持 0/1/2
StyledComboBox {
    id: controlModeCombo
    Layout.preferredWidth: parent.width * 0.10
    Layout.preferredHeight: parent.inputHeight
    model: ["点动", "长动", "力矩"]  // 原: ["速度", "位置", "力矩"]
    currentIndex: motorRow.rowData.control_mode || 0
    // 选择后仍然保存 0/1/2 到配置，只是显示文字变了
}
```

**同时修改 `getControlModeText()` 辅助函数**：

```qml
function getControlModeText(mode) {
    switch (mode) {
        case 0: return "点动"   // 原: "速度"
        case 1: return "长动"   // 原: "位置"
        case 2: return "力矩"
        default: return "点动"
    }
}
```

## Data Models

### 电机状态扩展

```cpp
// 电机状态 QVariantMap 结构
{
    "motorId": int,
    "name": QString,
    "isConnected": bool,
    "isRunning": bool,
    "speed": double,
    "position": double,
    "torque": double,
    "voltage": double,
    "errorCode": int,
    "configuredControlMode": int,  // 配置文件中的控制模式
    "currentControlMode": int      // 当前临时控制模式（新增）
}
```

### 控制模式枚举

```cpp
// 控制模式值定义（配置文件中的值不变，只修改UI显示文字）
// 配置文件: control_mode = 0/1/2
// UI显示映射:
//   0 -> "点动" (原"速度")
//   1 -> "长动" (原"位置") 
//   2 -> "力矩" (不变)
//
// 注意：配置文件无需修改，只是UI层的显示文字变化
```

## Correctness Properties

*A property is a characteristic or behavior that should hold true across all valid executions of a system-essentially, a formal statement about what the system should do. Properties serve as the bridge between human-readable specifications and machine-verifiable correctness guarantees.*

### Property 1: 手柄状态初始化一致性
*For any* JoysticksViewModel instance after initialization, the m_deviceStates array SHALL contain valid state objects for all JOYSTICK_COUNT slots, with isConnected reflecting the actual JoystickService connection status.
**Validates: Requirements 1.1, 1.5**

### Property 2: 控制模式术语映射
*For any* control mode value (0, 1, 2), the display text SHALL be "点动" for 0, "长动" for 1, and "力矩" for 2.
**Validates: Requirements 2.1**

### Property 3: 控制模式循环切换
*For any* current control mode value, clicking the toggle button SHALL produce the next mode in the cycle (0→1→2→0).
**Validates: Requirements 3.3**

### Property 4: 临时控制模式不持久化
*For any* temporary control mode change via the toggle button, the configuration file SHALL remain unchanged.
**Validates: Requirements 3.5**

### Property 5: 临时控制模式与配置模式分离
*For any* motor, changing currentControlMode SHALL NOT affect configuredControlMode, and vice versa.
**Validates: Requirements 4.4**

### Property 6: 控制命令使用临时模式
*For any* motor control command sent by ManualModeViewModel, the command SHALL use currentControlMode rather than configuredControlMode.
**Validates: Requirements 4.2**

### Property 7: 初始化时模式同步
*For any* motor state after initialization, currentControlMode SHALL equal configuredControlMode.
**Validates: Requirements 4.3**

## Error Handling

### 手柄状态初始化

- 如果 `JoystickService` 未注入，记录警告日志并使用默认状态
- 如果获取手柄列表失败，保持默认"未连接"状态

### 控制模式切换

- 如果 `MotorsViewModel` 未注入，按钮禁用
- 如果电机ID无效，忽略切换请求并记录警告

## Testing Strategy

### 单元测试

1. **JoysticksViewModel 初始化测试**
   - 验证初始化后 m_deviceStates 包含正确数量的状态对象
   - 验证 deviceStatesChanged 信号被发射

2. **控制模式映射测试**
   - 验证 getModeText() 函数对所有模式值返回正确文本

3. **临时控制模式测试**
   - 验证 setCurrentControlMode() 不影响配置文件
   - 验证 resetAllControlModes() 重置所有临时模式

### 属性测试

使用 Qt Test 框架进行属性测试：

```cpp
// 测试框架: Qt Test
// 配置: 每个属性测试运行 100 次迭代

// Property 1: 手柄状态初始化一致性
void TestJoysticksViewModel::testInitializationConsistency()
{
    // **Feature: joystick-motor-control-mode, Property 1: 手柄状态初始化一致性**
    // 生成随机连接状态，验证初始化后状态一致
}

// Property 3: 控制模式循环切换
void TestMotorsViewModel::testControlModeCycle()
{
    // **Feature: joystick-motor-control-mode, Property 3: 控制模式循环切换**
    // 对任意初始模式，验证切换后的模式正确
}

// Property 5: 临时控制模式与配置模式分离
void TestMotorsViewModel::testModesSeparation()
{
    // **Feature: joystick-motor-control-mode, Property 5: 临时控制模式与配置模式分离**
    // 修改临时模式，验证配置模式不变
}
```
