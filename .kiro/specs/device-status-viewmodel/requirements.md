# Requirements Document

## Introduction

本文档定义了 `DeviceStatusViewModel` 的需求规范。该 ViewModel 负责聚合所有设备的**连接状态**，为 QML 界面提供统一的设备在线状态查询接口。

**注意：** 设备的详细参数和控制功能由各自的 ViewModel 负责（如 `MotorsViewModel`、`CylindersViewModel`）。

## Glossary

- **DeviceStatusViewModel**: 设备状态视图模型，聚合所有设备的连接状态
- **EventBus**: 事件总线，用于订阅设备连接状态变化事件
- **连接状态**: 设备是否在线并能正常通信
- **左手柄/右手柄**: 系统支持的两个操作手柄

## Requirements

### Requirement 1

**User Story:** As a 操作员, I want to 在界面上查看所有电机的连接状态, so that 我可以确认电机是否在线。

#### Acceptance Criteria

1. WHEN DeviceStatusViewModel 初始化完成 THEN THE DeviceStatusViewModel SHALL 订阅电机连接状态变化事件
2. WHEN 电机连接状态发生变化 THEN THE DeviceStatusViewModel SHALL 更新对应电机的连接状态并发出通知信号
3. WHEN QML 调用 isMotorConnected(motorId) THEN THE DeviceStatusViewModel SHALL 返回指定电机是否已连接
4. WHEN QML 访问 connectedMotorCount 属性 THEN THE DeviceStatusViewModel SHALL 返回当前已连接电机的数量（0-6）
5. WHEN 电机连接或断开 THEN THE DeviceStatusViewModel SHALL 发出 motorConnectionChanged 信号

### Requirement 2

**User Story:** As a 操作员, I want to 在界面上查看所有油缸的连接状态, so that 我可以确认油缸是否在线。

#### Acceptance Criteria

1. WHEN DeviceStatusViewModel 初始化完成 THEN THE DeviceStatusViewModel SHALL 订阅油缸连接状态变化事件
2. WHEN 油缸连接状态发生变化 THEN THE DeviceStatusViewModel SHALL 更新对应油缸的连接状态并发出通知信号
3. WHEN QML 调用 isCylinderConnected(cylinderId) THEN THE DeviceStatusViewModel SHALL 返回指定油缸是否已连接
4. WHEN QML 访问 connectedCylinderCount 属性 THEN THE DeviceStatusViewModel SHALL 返回当前已连接油缸的数量（0-6）
5. WHEN 油缸连接或断开 THEN THE DeviceStatusViewModel SHALL 发出 cylinderConnectionChanged 信号

### Requirement 3

**User Story:** As a 操作员, I want to 在界面上查看所有相机的连接状态, so that 我可以确认视频监控是否正常。

#### Acceptance Criteria

1. WHEN DeviceStatusViewModel 初始化完成 THEN THE DeviceStatusViewModel SHALL 订阅相机连接状态变化事件
2. WHEN 相机连接状态发生变化 THEN THE DeviceStatusViewModel SHALL 更新对应相机的连接状态并发出通知信号
3. WHEN QML 调用 isCameraConnected(cameraId) THEN THE DeviceStatusViewModel SHALL 返回指定相机是否已连接
4. WHEN QML 访问 connectedCameraCount 属性 THEN THE DeviceStatusViewModel SHALL 返回当前已连接相机的数量（0-2）
5. WHEN 相机连接或断开 THEN THE DeviceStatusViewModel SHALL 发出 cameraConnectionChanged 信号

### Requirement 4

**User Story:** As a 操作员, I want to 在界面上查看左右手柄的连接状态, so that 我可以确认操作输入设备是否正常。

#### Acceptance Criteria

1. WHEN DeviceStatusViewModel 初始化完成 THEN THE DeviceStatusViewModel SHALL 订阅手柄连接状态变化事件
2. WHEN 手柄连接状态发生变化 THEN THE DeviceStatusViewModel SHALL 更新对应手柄的连接状态并发出通知信号
3. WHEN QML 调用 isJoystickConnected(joystickId) THEN THE DeviceStatusViewModel SHALL 返回指定手柄是否已连接
4. WHEN QML 访问 connectedJoystickCount 属性 THEN THE DeviceStatusViewModel SHALL 返回当前已连接手柄的数量（0-2）
5. WHEN QML 访问 leftJoystickConnected 属性 THEN THE DeviceStatusViewModel SHALL 返回左手柄是否已连接
6. WHEN QML 访问 rightJoystickConnected 属性 THEN THE DeviceStatusViewModel SHALL 返回右手柄是否已连接
7. WHEN 手柄连接或断开 THEN THE DeviceStatusViewModel SHALL 发出 joystickConnectionChanged 信号

### Requirement 5

**User Story:** As a 操作员, I want to 快速了解所有设备的整体状态, so that 我可以判断系统是否准备就绪。

#### Acceptance Criteria

1. WHEN QML 访问 allDevicesReady 属性 THEN THE DeviceStatusViewModel SHALL 返回所有设备是否全部在线的布尔值
2. WHEN QML 访问 overallStatus 属性 THEN THE DeviceStatusViewModel SHALL 返回描述整体状态的文本（如"全部就绪"、"部分离线"）
3. WHEN 任意设备连接状态变化 THEN THE DeviceStatusViewModel SHALL 发出 overallStatusChanged 信号
4. WHEN QML 访问 totalDeviceCount 属性 THEN THE DeviceStatusViewModel SHALL 返回系统设备总数（16）
5. WHEN QML 访问 connectedDeviceCount 属性 THEN THE DeviceStatusViewModel SHALL 返回当前已连接设备总数

### Requirement 6

**User Story:** As a 开发者, I want to DeviceStatusViewModel 与现有架构集成, so that 可以在 ViewModelFactory 中创建并注册到 QML。

#### Acceptance Criteria

1. WHEN ViewModelFactory 创建 DeviceStatusViewModel THEN THE ViewModelFactory SHALL 注入 EventBus 依赖
2. WHEN DeviceStatusViewModel 创建完成 THEN THE ViewModelFactory SHALL 将其注册到 QML 上下文，属性名为 "deviceStatusViewModel"
3. WHEN 用户登出 THEN THE ViewModelFactory SHALL 清理 DeviceStatusViewModel 实例
