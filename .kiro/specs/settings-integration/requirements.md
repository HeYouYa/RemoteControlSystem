# Requirements Document

## Introduction

本文档定义了参数设置集成功能的需求。该功能旨在将通用参数设置（GeneralSettings）和手动模式参数设置（ManualSettings）界面中配置的参数实际应用到系统运行时服务中，实现配置的热加载和实时生效，并重构手动模式控制逻辑以使用正确的架构依赖。

当前状态：
- 设置界面已完成，可以编辑和保存配置到 device_config.json
- 配置保存后需要重启应用才能生效
- 缺少配置热加载机制，无法在运行时动态更新服务参数
- ManualModeViewModel 依赖了测试用的 ViewModel（MotorTestViewModel、CylinderTestViewModel）和不存在的 JoystickViewModel
- ManualModeViewModel 直接依赖 JoystickService，不符合 ViewModel 层架构规范
- MotorsViewModel 缺少 getMotorParams 方法，无法获取电机参数用于控制值计算
- JoysticksViewModel 缺少 getButtonMapping 方法，无法获取单个按钮的映射配置

目标：
- 实现配置保存后自动通知相关服务更新参数
- 支持电机参数（控制模式、速度限制、位置限制等）的热加载
- 支持油缸参数的热加载
- 支持手柄映射配置的热加载
- 支持串口配置的热加载（需要重新连接）
- 重构 ManualModeViewModel，使用正确的设备 ViewModel（MotorsViewModel、CylindersViewModel、JoysticksViewModel）
- 为 MotorsViewModel 添加 getMotorParams 方法
- 为 JoysticksViewModel 添加 getButtonMapping 方法

## Glossary

- **ConfigurationManager**: 配置管理器，负责读取和保存 device_config.json 配置文件
- **DeviceConfigViewModel**: 设备配置视图模型，为设置界面提供配置访问接口
- **MotorService**: 电机服务，管理电机控制、状态和参数
- **CylinderService**: 油缸服务，管理油缸控制和状态
- **JoystickService**: 手柄服务，管理手柄输入、映射和参数
- **CommunicationService**: 通信服务，管理串口连接
- **MotorsViewModel**: 电机视图模型，提供电机状态显示和控制接口
- **CylindersViewModel**: 油缸视图模型，提供油缸状态显示和控制接口
- **JoysticksViewModel**: 手柄视图模型，提供手柄状态、事件和映射接口
- **ManualModeViewModel**: 手动模式视图模型，处理手柄输入并控制电机和油缸
- **EventBus**: 事件总线，用于发布和订阅系统事件
- **CONFIG_RELOADED**: 配置重载事件，通知服务更新配置
- **Hot Reload**: 热加载，在不重启应用的情况下动态更新配置
- **DeviceMapping**: 设备映射配置，定义手柄按钮/轴与设备（电机/油缸）的对应关系
- **MotorParams**: 电机参数结构，包含控制模式、速度限制、位置限制、力矩限制等

## Requirements

### Requirement 1

**User Story:** As a user, I want motor parameter changes to take effect immediately after saving, so that I can adjust motor behavior without restarting the application.

#### Acceptance Criteria

1. WHEN the user saves motor configuration in ManualSettings THEN the System SHALL publish a CONFIG_RELOADED event containing the motor configuration changes
2. WHEN MotorService receives a CONFIG_RELOADED event THEN the System SHALL update the motor parameters (control_mode, max_speed, min_speed, max_position, min_position, max_torque, max_temperature) for all registered motors
3. WHEN motor parameters are updated THEN the System SHALL apply the new limits immediately to subsequent motor control commands
4. WHEN motor parameter update fails THEN the System SHALL log the error and maintain the previous parameter values

### Requirement 2

**User Story:** As a user, I want cylinder parameter changes to take effect immediately after saving, so that I can adjust cylinder behavior without restarting the application.

#### Acceptance Criteria

1. WHEN the user saves cylinder configuration in ManualSettings THEN the System SHALL publish a CONFIG_RELOADED event containing the cylinder configuration changes
2. WHEN CylinderService receives a CONFIG_RELOADED event THEN the System SHALL update the cylinder parameters (max_position, min_position, has_position_sensor) for all registered cylinders
3. WHEN cylinder parameters are updated THEN the System SHALL apply the new limits immediately to subsequent cylinder control commands
4. WHEN cylinder parameter update fails THEN the System SHALL log the error and maintain the previous parameter values

### Requirement 3

**User Story:** As a user, I want joystick mapping changes to take effect immediately after saving, so that I can reconfigure button mappings without restarting the application.

#### Acceptance Criteria

1. WHEN the user saves joystick configuration in GeneralSettings THEN the System SHALL publish a CONFIG_RELOADED event containing the joystick configuration changes
2. WHEN JoystickService receives a CONFIG_RELOADED event THEN the System SHALL update the button mappings (target, action, control_axis, use_fixed) for all configured buttons
3. WHEN JoystickService receives a CONFIG_RELOADED event THEN the System SHALL update the joystick parameters (deadzone, long_press_time, require_long_press)
4. WHEN joystick mapping is updated THEN the System SHALL apply the new mappings immediately to subsequent button and axis events
5. WHEN joystick parameter update fails THEN the System SHALL log the error and maintain the previous mapping values

### Requirement 4

**User Story:** As a user, I want serial port configuration changes to take effect after saving and reconnecting, so that I can change communication settings without restarting the application.

#### Acceptance Criteria

1. WHEN the user saves serial port configuration in GeneralSettings THEN the System SHALL publish a CONFIG_RELOADED event containing the serial port configuration changes
2. WHEN CommunicationService receives a CONFIG_RELOADED event with serial port changes THEN the System SHALL store the new configuration for the next connection attempt
3. WHEN the user clicks "Apply" after changing serial port settings THEN the System SHALL disconnect the current serial connection and reconnect with the new settings
4. WHEN serial port reconnection fails THEN the System SHALL display an error message and allow the user to retry or revert settings

### Requirement 5

**User Story:** As a user, I want to see visual feedback when configuration is being applied, so that I know the system is processing my changes.

#### Acceptance Criteria

1. WHEN configuration save is initiated THEN the System SHALL display a loading indicator on the save button
2. WHEN configuration is successfully applied to all services THEN the System SHALL display a success notification
3. WHEN configuration application fails for any service THEN the System SHALL display an error notification with details about which service failed
4. WHEN configuration is being applied THEN the System SHALL disable the save and apply buttons to prevent duplicate operations

### Requirement 6

**User Story:** As a developer, I want ManualModeViewModel to be properly organized and use correct dependencies, so that it follows the project architecture and can access device control through ViewModels.

#### Acceptance Criteria

1. WHEN ManualModeViewModel is refactored THEN the System SHALL move the file from src/viewmodels/ to src/viewmodels/operation/ directory
2. WHEN ManualModeViewModel is initialized THEN the System SHALL inject MotorsViewModel for motor state display and control (setMotorSpeed, setMotorPosition, setMotorTorque, stopMotor, getMotorParams)
3. WHEN ManualModeViewModel is initialized THEN the System SHALL inject CylindersViewModel for cylinder state display and control (extendCylinder, retractCylinder, stopCylinder)
4. WHEN ManualModeViewModel is initialized THEN the System SHALL inject JoysticksViewModel for joystick input events (buttonPressed, buttonReleased, axisChanged) and button mapping retrieval (getButtonMapping)
5. WHEN ManualModeViewModel handles joystick input THEN the System SHALL use JoysticksViewModel to get button mappings and route control to the appropriate ViewModel (MotorsViewModel or CylindersViewModel)
6. WHEN ManualModeViewModel is refactored THEN the System SHALL remove dependencies on MotorTestViewModel, CylinderTestViewModel, JoystickViewModel (non-existent), and JoystickService (direct service dependency)
7. WHEN ManualModeViewModel connects to joystick events THEN the System SHALL connect to JoysticksViewModel signals (buttonPressed, buttonReleased, axisChanged) instead of JoystickViewModel

### Requirement 7

**User Story:** As a developer, I want MotorsViewModel to provide motor parameter access, so that ManualModeViewModel can retrieve current motor limits for control value calculations.

#### Acceptance Criteria

1. WHEN ManualModeViewModel needs motor parameters THEN MotorsViewModel SHALL provide a getMotorParams method that returns the motor's current configuration from MotorService
2. WHEN getMotorParams is called THEN the System SHALL return the motor's control_mode, max_speed, min_speed, max_position, min_position, max_torque, and max_temperature
3. WHEN motor configuration is updated via CONFIG_RELOADED event THEN MotorService SHALL update its internal parameters and getMotorParams SHALL return the updated values
4. WHEN getMotorParams is called with an invalid motor ID THEN the System SHALL return a default MotorParams structure with motorId set to 0

### Requirement 8

**User Story:** As a developer, I want JoysticksViewModel to provide single button mapping access, so that ManualModeViewModel can retrieve the mapping for a specific button press event.

#### Acceptance Criteria

1. WHEN ManualModeViewModel needs a button mapping THEN JoysticksViewModel SHALL provide a getButtonMapping method that returns the DeviceMapping for a specific joystick and button
2. WHEN getButtonMapping is called THEN the System SHALL return the mapping containing targetType, targetId, useFixed, action, and controlAxis
3. WHEN joystick mapping is updated via CONFIG_RELOADED event THEN JoystickService SHALL update its internal mappings and getButtonMapping SHALL return the updated values
4. WHEN getButtonMapping is called with an unmapped button THEN the System SHALL return a default DeviceMapping with targetId set to 0

### Requirement 9

**User Story:** As a user, I want manual control to use the latest motor parameters, so that my joystick inputs produce the expected motor behavior based on current settings.

#### Acceptance Criteria

1. WHEN ManualModeViewModel calculates motor control values THEN the System SHALL retrieve the current motor parameters (max_speed, min_speed, max_position, min_position, max_torque, control_mode) from MotorsViewModel
2. WHEN motor configuration is updated via CONFIG_RELOADED event THEN MotorService SHALL update its internal parameters and ManualModeViewModel SHALL use the new parameters for subsequent control calculations
3. WHEN a joystick axis input is received in manual mode THEN the System SHALL scale the input value according to the motor's current max_speed or max_position based on control_mode
4. WHEN a joystick button triggers fixed-value motor control THEN the System SHALL use the motor's current max_speed, max_position, or max_torque based on control_mode

### Requirement 10

**User Story:** As a developer, I want a consistent event-based mechanism for configuration updates, so that all services can respond to configuration changes uniformly.

#### Acceptance Criteria

1. WHEN DeviceConfigViewModel saves configuration THEN the System SHALL publish a CONFIG_RELOADED event through the EventBus
2. WHEN a CONFIG_RELOADED event is published THEN the event SHALL contain the configuration type (motor, cylinder, joystick, serialport, path) and the updated configuration data
3. WHEN a service subscribes to CONFIG_RELOADED events THEN the service SHALL only process events relevant to its configuration type
4. WHEN multiple configuration types are saved together THEN the System SHALL publish separate events for each configuration type

