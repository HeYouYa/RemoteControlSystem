# Requirements Document

## Introduction

本需求文档描述两个相关功能的改进：

1. **手柄状态初始化问题修复**：解决直接登录参数界面时手柄状态显示为"未连接"的问题，确保无论用户从哪个界面进入，手柄连接状态都能正确显示。

2. **电机控制模式改进**：将电机控制模式的术语从"位置控制/速度控制"改为更直观的"点动/长动"，并在操作界面提供临时切换控制模式的功能。

## Glossary

- **System**: 远程控制系统 (Remote Control System)
- **JoysticksViewModel**: 手柄视图模型，管理手柄状态和映射配置
- **MotorsViewModel**: 电机视图模型，管理电机状态和控制
- **GeneralSettings**: 通用设置界面，包含手柄配置
- **ParameterDisplayPanel**: 操作界面中的参数显示面板，显示电机/油缸状态
- **点动模式 (Jog Mode)**: 按一下按钮，电机运动对应的控制值角度后停止（对应原"位置控制"，下位机处理具体运动逻辑）
- **长动模式 (Continuous Mode)**: 按住按钮，电机以指定速度持续运动，松开停止（对应原"速度控制"）
- **力矩模式 (Torque Mode)**: 电机以指定力矩运行
- **临时控制模式**: 在操作界面临时切换的控制模式，不保存到配置文件，退出登录后重置

## Requirements

### Requirement 1: 手柄状态初始化

**User Story:** As a user, I want to see the correct joystick connection status regardless of which page I navigate to first, so that I can always know the actual hardware state.

**问题根因分析：**
- `GeneralSettings.qml` 中的手柄状态显示使用静态 `property bool isConnected`
- 该属性只在组件创建时计算一次，**没有连接 `joysticksViewModel` 的状态变化信号**
- `OperationView.qml` 连接了 `onJoystickStatesChanged`、`onConnectedCountChanged` 等信号，所以能正确响应状态变化
- 直接进入参数界面时，`JoysticksViewModel` 可能还在初始化，状态更新后 UI 不会刷新
- 先进入操作界面时，`OperationView` 的信号连接会触发状态刷新，然后再进入参数界面时状态已经是最新的

**修复方案：**
- 在 `GeneralSettings.qml` 中添加 `Connections` 监听 `joysticksViewModel` 的状态变化信号
- 将静态属性改为响应式属性，在信号回调中更新

#### Acceptance Criteria

1. WHEN the System initializes the JoysticksViewModel THEN the System SHALL query the JoystickService for current connection status and update m_deviceStates array immediately
2. WHEN a user navigates directly to GeneralSettings THEN the System SHALL display the actual joystick connection status based on m_deviceStates array
3. WHEN a user navigates to OperationView first and then to GeneralSettings THEN the System SHALL display the same joystick connection status as shown in OperationView
4. WHEN the JoysticksViewModel initializes THEN the System SHALL emit deviceStatesChanged signal to notify all bound UI components
5. WHEN JoystickService reports joystick connection changes THEN the System SHALL update m_deviceStates array and emit corresponding signals

### Requirement 2: 电机控制模式术语更新

**User Story:** As a user, I want the motor control mode names to be more intuitive (点动/长动), so that I can better understand what each mode does.

#### Acceptance Criteria

1. WHEN displaying motor control mode in ManualSettings THEN the System SHALL show "点动" for position control (mode 0), "长动" for speed control (mode 1), and "力矩" for torque control (mode 2)
2. WHEN a user selects "点动" mode THEN the System SHALL set control_mode to 0 in the configuration
3. WHEN a user selects "长动" mode THEN the System SHALL set control_mode to 1 in the configuration
4. WHEN a user selects "力矩" mode THEN the System SHALL set control_mode to 2 in the configuration

### Requirement 3: 操作界面临时控制模式切换

**User Story:** As an operator, I want to temporarily switch the motor control mode in the operation view without saving to configuration, so that I can quickly adapt to different operation scenarios.

#### Acceptance Criteria

1. WHEN displaying motor status in ParameterDisplayPanel THEN the System SHALL show a control mode toggle button next to the curve/value toggle button
2. WHEN the ParameterDisplayPanel initializes for a motor THEN the System SHALL display the control mode from the device configuration as the default
3. WHEN a user clicks the control mode toggle button THEN the System SHALL cycle through available modes (点动 → 长动 → 力矩 → 点动)
4. WHEN a user switches control mode via the toggle button THEN the System SHALL apply the mode change immediately to motor control commands
5. WHEN a user switches control mode via the toggle button THEN the System SHALL NOT persist the change to the configuration file
6. WHEN the user selects a different motor THEN the System SHALL preserve the temporary control mode for that motor (not reset)
7. WHEN the user logs out THEN the System SHALL reset all temporary control mode changes to configured defaults

### Requirement 4: 控制模式状态管理

**User Story:** As a developer, I want a clear separation between configured control mode and temporary control mode, so that the system behavior is predictable and maintainable.

#### Acceptance Criteria

1. WHEN MotorsViewModel provides motor state THEN the System SHALL include both configuredControlMode and currentControlMode properties
2. WHEN ManualModeViewModel sends motor control commands THEN the System SHALL use the currentControlMode (temporary) rather than configuredControlMode
3. WHEN the System initializes motor state THEN the System SHALL set currentControlMode equal to configuredControlMode
4. WHEN a user changes temporary control mode THEN the System SHALL update only currentControlMode while preserving configuredControlMode

