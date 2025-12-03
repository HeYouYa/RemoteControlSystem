# Requirements Document

## Introduction

本需求文档定义了设备配置 ViewModel（DeviceConfigViewModel）的功能需求。该 ViewModel 位于 `src/viewmodels/configuration/` 目录下，负责统一管理所有设备配置的读取、修改和热加载功能，为操作界面和参数设置界面提供配置访问接口。

**设计背景：**
- 现有 `DeviceConfigTestViewModel` 位于 `src/viewmodels/` 根目录，主要用于开发者测试界面
- 新的 `DeviceConfigViewModel` 将提供更完整的配置管理功能，支持操作界面和参数设置界面
- 配置数据来源于 `ConfigurationManager`，修改后需要同步到各个服务
- 符合 MVVM 架构规范，继承 `BaseViewModel` 基类

**文件位置：** `src/viewmodels/configuration/DeviceConfigViewModel.h/cpp`

**配置文件：** `config/device_config.json`

**参考实现：**
- `DeviceConfigTestViewModel` - 现有的开发者测试配置界面
- `ConfigurationManager` - 配置管理器
- `MotorService`、`CylinderService`、`JoystickService` - 需要同步配置的服务

## Glossary

- **DeviceConfigViewModel**: 设备配置 ViewModel，提供配置读取、修改和热加载功能
- **ConfigurationManager**: 配置管理器，负责配置文件的加载和保存
- **MotorConfig**: 电机配置，包含 control_mode、speed_value、position_value、torque_value 等
- **CylinderConfig**: 油缸配置，包含 device_id、has_position_sensor 等
- **JoystickConfig**: 手柄配置，包含 button_mappings、control_type 等
- **热加载**: 配置修改后立即同步到各个服务，无需重启应用
- **BaseViewModel**: ViewModel 基类，提供错误处理、加载状态等通用功能

## Requirements

### Requirement 1: 电机配置读取

**User Story:** As a 操作员/开发者, I want to 获取电机配置信息, so that 我可以查看和使用电机的控制参数。

#### Acceptance Criteria

1. WHEN QML 调用 getMotorConfig(motorId) THEN THE DeviceConfigViewModel SHALL 返回指定电机的完整配置对象
2. WHEN QML 访问 motorConfigs 属性 THEN THE DeviceConfigViewModel SHALL 返回所有电机配置的 QVariantList
3. WHEN 电机配置包含 control_mode 字段 THEN THE DeviceConfigViewModel SHALL 返回控制模式（0=速度, 1=位置, 2=力矩）
4. WHEN 电机配置包含 speed_value/position_value/torque_value 字段 THEN THE DeviceConfigViewModel SHALL 返回对应的预设控制值
5. WHEN 电机配置包含 max_speed/max_position/max_torque 字段 THEN THE DeviceConfigViewModel SHALL 返回对应的最大值限制

### Requirement 2: 油缸配置读取

**User Story:** As a 操作员/开发者, I want to 获取油缸配置信息, so that 我可以查看和使用油缸的控制参数。

#### Acceptance Criteria

1. WHEN QML 调用 getCylinderConfig(cylinderId) THEN THE DeviceConfigViewModel SHALL 返回指定油缸的完整配置对象
2. WHEN QML 访问 cylinderConfigs 属性 THEN THE DeviceConfigViewModel SHALL 返回所有油缸配置的 QVariantList
3. WHEN 油缸配置包含 has_position_sensor 字段 THEN THE DeviceConfigViewModel SHALL 返回是否有位置传感器
4. WHEN 油缸配置包含 max_position/min_position 字段 THEN THE DeviceConfigViewModel SHALL 返回位置范围

### Requirement 3: 手柄配置读取

**User Story:** As a 操作员/开发者, I want to 获取手柄配置信息, so that 我可以查看手柄的按键映射。

#### Acceptance Criteria

1. WHEN QML 调用 getJoystickConfig(joystickId) THEN THE DeviceConfigViewModel SHALL 返回指定手柄的完整配置对象
2. WHEN QML 访问 joystickConfigs 属性 THEN THE DeviceConfigViewModel SHALL 返回所有手柄配置的 QVariantList
3. WHEN 手柄配置包含 button_mappings 字段 THEN THE DeviceConfigViewModel SHALL 返回按键映射配置
4. WHEN 手柄配置包含 control_type 字段 THEN THE DeviceConfigViewModel SHALL 返回控制类型（motor/cylinder）

### Requirement 4: 相机配置读取

**User Story:** As a 操作员/开发者, I want to 获取相机配置信息, so that 我可以查看相机的连接参数。

#### Acceptance Criteria

1. WHEN QML 调用 getCameraConfig(cameraId) THEN THE DeviceConfigViewModel SHALL 返回指定相机的完整配置对象
2. WHEN QML 访问 cameraConfigs 属性 THEN THE DeviceConfigViewModel SHALL 返回所有相机配置的 QVariantList
3. WHEN 相机配置包含 ip/port/rtsp_url 字段 THEN THE DeviceConfigViewModel SHALL 返回连接参数

### Requirement 5: 配置修改

**User Story:** As a 开发者/管理员, I want to 修改设备配置, so that 我可以调整设备的控制参数。

#### Acceptance Criteria

1. WHEN QML 调用 setMotorConfig(motorId, config) THEN THE DeviceConfigViewModel SHALL 更新指定电机的配置
2. WHEN QML 调用 setCylinderConfig(cylinderId, config) THEN THE DeviceConfigViewModel SHALL 更新指定油缸的配置
3. WHEN QML 调用 setJoystickConfig(joystickId, config) THEN THE DeviceConfigViewModel SHALL 更新指定手柄的配置
4. WHEN QML 调用 setCameraConfig(cameraId, config) THEN THE DeviceConfigViewModel SHALL 更新指定相机的配置
5. WHEN 配置修改成功 THEN THE DeviceConfigViewModel SHALL 发出对应的 configChanged 信号

### Requirement 6: 配置保存与热加载

**User Story:** As a 开发者/管理员, I want to 保存配置并立即生效, so that 修改后的配置无需重启应用即可使用。

#### Acceptance Criteria

1. WHEN QML 调用 saveConfig() THEN THE DeviceConfigViewModel SHALL 将配置保存到文件
2. WHEN 配置保存成功 THEN THE DeviceConfigViewModel SHALL 通知 ConfigurationManager 重新加载配置
3. WHEN ConfigurationManager 重新加载配置 THEN THE DeviceConfigViewModel SHALL 发布 CONFIG_RELOADED 事件
4. WHEN CONFIG_RELOADED 事件发布 THEN 各个服务（MotorService、CylinderService、JoystickService） SHALL 自动更新配置
5. WHEN 配置保存失败 THEN THE DeviceConfigViewModel SHALL 设置错误消息并发出 operationFailed 信号

### Requirement 7: 配置验证

**User Story:** As a 系统, I want to 验证配置的有效性, so that 无效的配置不会被保存。

#### Acceptance Criteria

1. WHEN 电机配置的 control_mode 不在 0-2 范围内 THEN THE DeviceConfigViewModel SHALL 拒绝保存并设置错误消息
2. WHEN 电机配置的 speed_value 超出 min_speed/max_speed 范围 THEN THE DeviceConfigViewModel SHALL 拒绝保存并设置错误消息
3. WHEN 油缸配置的 min_position 大于 max_position THEN THE DeviceConfigViewModel SHALL 拒绝保存并设置错误消息
4. WHEN 手柄配置的 button_mappings 包含无效的设备ID THEN THE DeviceConfigViewModel SHALL 拒绝保存并设置错误消息

### Requirement 8: MVVM 架构符合性

**User Story:** As a 开发者, I want to DeviceConfigViewModel 继承 BaseViewModel, so that 它符合 MVVM 架构规范并拥有通用功能。

#### Acceptance Criteria

1. WHEN DeviceConfigViewModel 初始化完成 THEN THE DeviceConfigViewModel SHALL 调用 BaseViewModel 的 initialize() 方法
2. WHEN DeviceConfigViewModel 清理资源 THEN THE DeviceConfigViewModel SHALL 调用 BaseViewModel 的 cleanup() 方法
3. WHEN DeviceConfigViewModel 发生错误 THEN THE DeviceConfigViewModel SHALL 使用 BaseViewModel 的 setErrorMessage() 方法设置错误状态
4. WHEN QML 访问 isLoading 属性 THEN THE DeviceConfigViewModel SHALL 返回从 BaseViewModel 继承的加载状态
5. WHEN QML 访问 errorMessage 属性 THEN THE DeviceConfigViewModel SHALL 返回从 BaseViewModel 继承的错误消息
