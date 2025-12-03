# Requirements Document

## Introduction

本需求文档定义了手动控制 ViewModel（ManualControlViewModel）的功能需求。该 ViewModel 位于 `src/viewmodels/operation/` 目录下，专门负责操作界面中手动模式下的手柄控制逻辑，包括手柄按键与设备（电机、油缸）的映射、控制指令发送、以及与自动模式的互斥管理。

**设计背景：**
- 现有 `ManualModeViewModel` 位于 `src/viewmodels/` 根目录，依赖旧的 `MotorTestViewModel` 和 `CylinderTestViewModel`
- 新的 `ManualControlViewModel` 将使用重构后的 `MotorsViewModel`、`CylindersViewModel`
- 符合 MVVM 架构规范，继承 `BaseViewModel` 基类
- 与 `OperationViewModel` 协作，实现手动/自动模式切换
- 相机控制（AI跟踪、云台）将在单独的模块中设计，不在本 ViewModel 范围内

**文件位置：** `src/viewmodels/operation/ManualControlViewModel.h/cpp`

**参考实现：**
- `AutoModeViewModel` - 自动模式 ViewModel
- `OperationViewModel` - 操作界面 ViewModel
- `MotorsViewModel` - 电机多设备 ViewModel
- `CylindersViewModel` - 油缸多设备 ViewModel
- `JoysticksViewModel` - 手柄多设备 ViewModel

## Glossary

- **ManualControlViewModel**: 手动控制 ViewModel，负责手柄输入到设备（电机、油缸）控制的映射和执行
- **JoysticksViewModel**: 手柄多设备 ViewModel，提供手柄连接状态和输入事件
- **MotorsViewModel**: 电机多设备 ViewModel，提供电机控制接口
- **CylindersViewModel**: 油缸多设备 ViewModel，提供油缸控制接口
- **JoystickService**: 手柄服务层，提供按键映射配置（从 ConfigurationManager 加载并缓存）
- **ConfigurationManager**: 配置管理器，统一管理所有设备配置（包括手柄映射）
- **DeviceConfigViewModel**: 设备配置 ViewModel，提供电机/油缸配置的获取和修改接口（将在单独 spec 中设计）
- **DeviceMapping**: 设备映射配置，定义按键与设备的对应关系
- **ControlMode**: 控制模式，"Manual"（手动）或 "Auto"（自动）
- **BaseViewModel**: ViewModel 基类，提供错误处理、加载状态等通用功能

## Requirements

### Requirement 1: 手动模式启用与禁用

**User Story:** As a 操作员, I want to 启用或禁用手动控制模式, so that 我可以在需要时使用手柄控制设备。

#### Acceptance Criteria

1. WHEN QML 调用 enable() THEN THE ManualControlViewModel SHALL 连接手柄事件信号并设置 isEnabled 为 true
2. WHEN QML 调用 disable() THEN THE ManualControlViewModel SHALL 断开手柄事件信号、停止所有活动设备并设置 isEnabled 为 false
3. WHEN 手动模式启用且 JoysticksViewModel 未注入 THEN THE ManualControlViewModel SHALL 设置错误消息并保持禁用状态
4. WHEN 手动模式启用成功 THEN THE ManualControlViewModel SHALL 发出 isEnabledChanged 信号
5. WHEN 手动模式禁用 THEN THE ManualControlViewModel SHALL 清除所有活动按钮状态

### Requirement 2: 手柄按钮事件处理

**User Story:** As a 操作员, I want to 按下手柄按钮控制对应设备, so that 我可以通过手柄操作电机和油缸。

#### Acceptance Criteria

1. WHEN 手柄按钮按下且手动模式启用 THEN THE ManualControlViewModel SHALL 查询按钮映射并执行对应设备控制
2. WHEN 手柄按钮释放且手动模式启用 THEN THE ManualControlViewModel SHALL 停止对应设备
3. WHEN 按钮映射目标为电机且 use_fixed 为 true THEN THE ManualControlViewModel SHALL 使用电机配置中的预设控制值（speed_value/position_value/torque_value）并根据 control_mode 调用对应控制函数
4. WHEN 按钮映射目标为电机且 use_fixed 为 false THEN THE ManualControlViewModel SHALL 等待轴输入并将轴值按比例映射到电机配置的预设控制值范围
5. WHEN 按钮映射目标为油缸 THEN THE ManualControlViewModel SHALL 执行伸出或缩回动作
6. WHEN 按钮没有映射配置 THEN THE ManualControlViewModel SHALL 忽略该按钮事件

### Requirement 3: 手柄轴事件处理

**User Story:** As a 操作员, I want to 使用手柄摇杆控制设备速度, so that 我可以精确控制电机运动。

#### Acceptance Criteria

1. WHEN 手柄轴变化且有活动按钮（比例模式） THEN THE ManualControlViewModel SHALL 根据轴值计算控制值并控制电机
2. WHEN 手柄轴变化且没有活动按钮 THEN THE ManualControlViewModel SHALL 查询轴映射并执行对应控制
3. WHEN 轴值在死区范围内（绝对值小于 0.1） THEN THE ManualControlViewModel SHALL 将轴值视为 0
4. WHEN 轴值超出死区 THEN THE ManualControlViewModel SHALL 按比例计算控制值

### Requirement 4: 自动模式互斥

**User Story:** As a 系统, I want to 在自动模式下禁用手柄控制, so that 自动流程不会被手柄输入干扰。

#### Acceptance Criteria

1. WHEN 控制模式切换为自动模式 THEN THE ManualControlViewModel SHALL 自动禁用手动控制
2. WHEN 控制模式切换为手动模式 THEN THE ManualControlViewModel SHALL 自动启用手动控制
3. WHEN 自动模式下收到手柄事件 THEN THE ManualControlViewModel SHALL 忽略所有手柄输入
4. WHEN OperationViewModel 切换控制模式 THEN THE OperationViewModel SHALL 调用 ManualControlViewModel 的 enable()/disable() 方法

### Requirement 5: 紧急停止

**User Story:** As a 操作员, I want to 紧急停止所有设备, so that 我可以在危险情况下立即停止所有运动。

#### Acceptance Criteria

1. WHEN QML 调用 emergencyStop() THEN THE ManualControlViewModel SHALL 立即停止所有电机
2. WHEN QML 调用 emergencyStop() THEN THE ManualControlViewModel SHALL 立即停止所有油缸
3. WHEN 紧急停止执行 THEN THE ManualControlViewModel SHALL 清除所有活动按钮状态
4. WHEN 紧急停止执行 THEN THE ManualControlViewModel SHALL 发出 emergencyStopTriggered 信号

### Requirement 6: 状态反馈

**User Story:** As a 操作员, I want to 查看当前控制状态, so that 我可以了解手柄控制的执行情况。

#### Acceptance Criteria

1. WHEN 设备控制执行 THEN THE ManualControlViewModel SHALL 更新 statusMessage 属性
2. WHEN 发生错误 THEN THE ManualControlViewModel SHALL 使用 BaseViewModel 的 setErrorMessage() 设置错误
3. WHEN QML 访问 activeControlInfo 属性 THEN THE ManualControlViewModel SHALL 返回当前活动控制的设备信息
4. WHEN QML 访问 isEnabled 属性 THEN THE ManualControlViewModel SHALL 返回手动模式是否启用

### Requirement 7: 依赖注入与初始化

**User Story:** As a 开发者, I want to 通过依赖注入配置 ManualControlViewModel, so that 它可以与其他 ViewModel 和服务协作。

#### Acceptance Criteria

1. WHEN ViewModelFactory 创建 ManualControlViewModel THEN THE ManualControlViewModel SHALL 接受 JoysticksViewModel 注入
2. WHEN ViewModelFactory 创建 ManualControlViewModel THEN THE ManualControlViewModel SHALL 接受 MotorsViewModel 注入
3. WHEN ViewModelFactory 创建 ManualControlViewModel THEN THE ManualControlViewModel SHALL 接受 CylindersViewModel 注入
4. WHEN ViewModelFactory 创建 ManualControlViewModel THEN THE ManualControlViewModel SHALL 接受 JoystickService 注入（用于获取映射配置，映射配置由 ConfigurationManager 统一加载）
5. WHEN ViewModelFactory 创建 ManualControlViewModel THEN THE ManualControlViewModel SHALL 接受 DeviceConfigViewModel 注入（用于获取电机/油缸配置）
6. WHEN initialize() 调用 THEN THE ManualControlViewModel SHALL 调用 BaseViewModel 的 initialize() 并设置初始状态
7. WHEN 配置重载事件发生 THEN THE ManualControlViewModel SHALL 通过 JoystickService 获取最新的映射配置

### Requirement 8: MVVM 架构符合性

**User Story:** As a 开发者, I want to ManualControlViewModel 继承 BaseViewModel, so that 它符合 MVVM 架构规范并拥有通用功能。

#### Acceptance Criteria

1. WHEN ManualControlViewModel 初始化完成 THEN THE ManualControlViewModel SHALL 调用 BaseViewModel 的 initialize() 方法
2. WHEN ManualControlViewModel 清理资源 THEN THE ManualControlViewModel SHALL 调用 BaseViewModel 的 cleanup() 方法
3. WHEN ManualControlViewModel 发生错误 THEN THE ManualControlViewModel SHALL 使用 BaseViewModel 的 setErrorMessage() 方法设置错误状态
4. WHEN QML 访问 isLoading 属性 THEN THE ManualControlViewModel SHALL 返回从 BaseViewModel 继承的加载状态
5. WHEN QML 访问 errorMessage 属性 THEN THE ManualControlViewModel SHALL 返回从 BaseViewModel 继承的错误消息
