# Requirements Document

## Introduction

本需求文档定义了设备 ViewModel 架构重构的功能需求。目标是将电机（Motor）、油缸（Cylinder）和相机（Camera）的 ViewModel 重构为继承多设备基类（BaseMultiDeviceViewModel），并将设备状态 ViewModel 重构为继承 BaseViewModel，使其与串口、UDP、手柄等设备 ViewModel 保持架构一致性，符合 MVVM 架构规范。

**设计范围：**

| ViewModel | 当前继承 | 目标继承 | 说明 |
|-----------|---------|---------|------|
| `MotorsViewModel` | `QObject` | `BaseMultiDeviceViewModel` | 管理 6 个电机 |
| `CylindersViewModel` | `QObject` | `BaseMultiDeviceViewModel` | 管理 6 个油缸 |
| `CamerasViewModel` | `QObject` | `BaseMultiDeviceViewModel` | 管理 2 个相机 |
| `DeviceStatusViewModel` | `QObject` | `BaseViewModel` | 设备状态聚合 |

**注意：** `JoysticksViewModel` 已经继承 `BaseMultiDeviceViewModel`，无需修改。

**文件位置：** 所有设备 ViewModel 统一放在 `src/viewmodels/devices/` 目录下。

**参考实现：**
- `SerialPortsViewModel` - 串口多设备 ViewModel（继承 BaseMultiDeviceViewModel）
- `UdpConnectionsViewModel` - UDP 多设备 ViewModel（继承 BaseMultiDeviceViewModel）
- `JoysticksViewModel` - 手柄多设备 ViewModel（已继承 BaseMultiDeviceViewModel）
- `CommunicationStatusViewModel` - 通信状态 ViewModel（继承 BaseViewModel）

## Glossary

- **MotorsViewModel**: 电机多设备 ViewModel，继承 BaseMultiDeviceViewModel，管理 6 个电机
- **CylindersViewModel**: 油缸多设备 ViewModel，继承 BaseMultiDeviceViewModel，管理 6 个油缸
- **CamerasViewModel**: 相机多设备 ViewModel，继承 BaseMultiDeviceViewModel，管理 2 个相机
- **BaseMultiDeviceViewModel**: 多设备 ViewModel 基类，提供设备列表管理、状态聚合等通用功能
- **MotorService**: 电机服务层，提供底层电机控制功能
- **CylinderService**: 油缸服务层，提供底层油缸控制功能
- **CameraService**: 相机服务层，提供底层相机控制功能

## Requirements

### Requirement 1: MotorsViewModel 多设备架构

**User Story:** As a 开发者, I want to 通过统一的多设备接口管理多个电机, so that 我可以从单一界面监控和控制所有电机。

#### Acceptance Criteria

1. WHEN MotorsViewModel 初始化完成 THEN THE MotorsViewModel SHALL 创建包含 6 个电机的设备状态列表
2. WHEN 电机状态变化 THEN THE MotorsViewModel SHALL 更新对应设备状态并发出 deviceStateChanged 信号
3. WHEN QML 调用 getDeviceState(deviceId) THEN THE MotorsViewModel SHALL 返回指定电机的完整状态对象
4. WHEN QML 访问 deviceStates 属性 THEN THE MotorsViewModel SHALL 返回所有电机状态的 QVariantList
5. WHEN QML 访问 connectedCount 属性 THEN THE MotorsViewModel SHALL 返回当前已连接的电机数量
6. WHEN QML 调用 isDeviceConnected(deviceId) THEN THE MotorsViewModel SHALL 返回指定电机的连接状态

### Requirement 2: MotorsViewModel 电机控制

**User Story:** As a 开发者, I want to 独立控制每个电机, so that 我可以灵活管理各个电机的运动。

#### Acceptance Criteria

1. WHEN QML 调用 setMotorSpeed(deviceId, speed) THEN THE MotorsViewModel SHALL 向 MotorService 发送速度控制命令
2. WHEN QML 调用 setMotorPosition(deviceId, position) THEN THE MotorsViewModel SHALL 向 MotorService 发送位置控制命令
3. WHEN QML 调用 setMotorTorque(deviceId, torque) THEN THE MotorsViewModel SHALL 向 MotorService 发送力矩控制命令
4. WHEN QML 调用 stopMotor(deviceId) THEN THE MotorsViewModel SHALL 向 MotorService 发送停止命令
5. WHEN QML 调用 stopAllMotors() THEN THE MotorsViewModel SHALL 停止所有电机

### Requirement 3: CylindersViewModel 多设备架构

**User Story:** As a 开发者, I want to 通过统一的多设备接口管理多个油缸, so that 我可以从单一界面监控和控制所有油缸。

#### Acceptance Criteria

1. WHEN CylindersViewModel 初始化完成 THEN THE CylindersViewModel SHALL 创建包含 6 个油缸的设备状态列表
2. WHEN 油缸状态变化 THEN THE CylindersViewModel SHALL 更新对应设备状态并发出 deviceStateChanged 信号
3. WHEN QML 调用 getDeviceState(deviceId) THEN THE CylindersViewModel SHALL 返回指定油缸的完整状态对象
4. WHEN QML 访问 deviceStates 属性 THEN THE CylindersViewModel SHALL 返回所有油缸状态的 QVariantList
5. WHEN QML 访问 connectedCount 属性 THEN THE CylindersViewModel SHALL 返回当前已连接的油缸数量
6. WHEN QML 调用 isDeviceConnected(deviceId) THEN THE CylindersViewModel SHALL 返回指定油缸的连接状态

### Requirement 4: CylindersViewModel 油缸控制

**User Story:** As a 开发者, I want to 独立控制每个油缸, so that 我可以灵活管理各个油缸的伸缩。

#### Acceptance Criteria

1. WHEN QML 调用 extendCylinder(deviceId) THEN THE CylindersViewModel SHALL 向 CylinderService 发送伸出命令
2. WHEN QML 调用 retractCylinder(deviceId) THEN THE CylindersViewModel SHALL 向 CylinderService 发送缩回命令
3. WHEN QML 调用 stopCylinder(deviceId) THEN THE CylindersViewModel SHALL 向 CylinderService 发送停止命令
4. WHEN QML 调用 stopAllCylinders() THEN THE CylindersViewModel SHALL 停止所有油缸

### Requirement 5: CamerasViewModel 多设备架构

**User Story:** As a 开发者, I want to 通过统一的多设备接口管理多个相机, so that 我可以从单一界面监控和控制所有相机。

#### Acceptance Criteria

1. WHEN CamerasViewModel 初始化完成 THEN THE CamerasViewModel SHALL 创建包含 2 个相机的设备状态列表
2. WHEN 相机状态变化 THEN THE CamerasViewModel SHALL 更新对应设备状态并发出 deviceStateChanged 信号
3. WHEN QML 调用 getDeviceState(deviceId) THEN THE CamerasViewModel SHALL 返回指定相机的完整状态对象
4. WHEN QML 访问 deviceStates 属性 THEN THE CamerasViewModel SHALL 返回所有相机状态的 QVariantList
5. WHEN QML 访问 connectedCount 属性 THEN THE CamerasViewModel SHALL 返回当前已连接的相机数量
6. WHEN QML 调用 isDeviceConnected(deviceId) THEN THE CamerasViewModel SHALL 返回指定相机的连接状态

### Requirement 6: CamerasViewModel 相机控制

**User Story:** As a 开发者, I want to 独立控制每个相机, so that 我可以灵活管理各个相机的视频流和云台。

#### Acceptance Criteria

1. WHEN QML 调用 startVideoStream(deviceId) THEN THE CamerasViewModel SHALL 向 CameraService 发送启动视频流命令
2. WHEN QML 调用 stopVideoStream(deviceId) THEN THE CamerasViewModel SHALL 向 CameraService 发送停止视频流命令
3. WHEN QML 调用 controlPTZ(deviceId, pan, tilt, zoom) THEN THE CamerasViewModel SHALL 向 CameraService 发送云台控制命令
4. WHEN QML 调用 stopPTZ(deviceId) THEN THE CamerasViewModel SHALL 向 CameraService 发送停止云台命令
5. WHEN QML 调用 startRecording(deviceId) THEN THE CamerasViewModel SHALL 向 CameraService 发送开始录制命令
6. WHEN QML 调用 stopRecording(deviceId) THEN THE CamerasViewModel SHALL 向 CameraService 发送停止录制命令

### Requirement 6.1: CamerasViewModel 视频流显示

**User Story:** As a 开发者, I want to 在 QML 中显示相机视频流, so that 操作员可以实时查看相机画面。

#### Acceptance Criteria

1. WHEN CamerasViewModel 初始化时传入 QQmlApplicationEngine THEN THE CamerasViewModel SHALL 为每个相机注册 ImageProvider
2. WHEN CameraService 接收到视频帧 THEN THE CamerasViewModel SHALL 更新对应相机的 ImageProvider
3. WHEN QML 使用 Image 组件引用 "image://camera1/frame" THEN THE CamerasViewModel SHALL 返回相机1的当前视频帧
4. WHEN QML 使用 Image 组件引用 "image://camera2/frame" THEN THE CamerasViewModel SHALL 返回相机2的当前视频帧
5. WHEN 视频帧更新 THEN THE CamerasViewModel SHALL 发出 videoFrameUpdated(cameraId) 信号

### Requirement 7: 向后兼容性

**User Story:** As a 开发者, I want to 保持现有 QML 接口的兼容性, so that 现有界面代码无需大量修改。

#### Acceptance Criteria

1. WHEN QML 访问 motorStates 属性 THEN THE MotorsViewModel SHALL 返回与 deviceStates 相同的数据
2. WHEN QML 访问 cylinderStates 属性 THEN THE CylindersViewModel SHALL 返回与 deviceStates 相同的数据
3. WHEN QML 访问 cameraStates 属性 THEN THE CamerasViewModel SHALL 返回与 deviceStates 相同的数据
4. WHEN QML 调用 getMotorState(motorId) THEN THE MotorsViewModel SHALL 返回与 getDeviceState(motorId) 相同的数据
5. WHEN QML 调用 getCylinderState(cylinderId) THEN THE CylindersViewModel SHALL 返回与 getDeviceState(cylinderId) 相同的数据
6. WHEN QML 调用 getCameraState(cameraId) THEN THE CamerasViewModel SHALL 返回与 getDeviceState(cameraId) 相同的数据



### Requirement 8: DeviceStatusViewModel MVVM 架构

**User Story:** As a 开发者, I want to DeviceStatusViewModel 继承 BaseViewModel, so that 它符合 MVVM 架构规范并拥有通用功能。

#### Acceptance Criteria

1. WHEN DeviceStatusViewModel 初始化完成 THEN THE DeviceStatusViewModel SHALL 调用 BaseViewModel 的 initialize() 方法
2. WHEN DeviceStatusViewModel 清理资源 THEN THE DeviceStatusViewModel SHALL 调用 BaseViewModel 的 cleanup() 方法
3. WHEN DeviceStatusViewModel 发生错误 THEN THE DeviceStatusViewModel SHALL 使用 BaseViewModel 的 setError() 方法设置错误状态
4. WHEN QML 访问 isLoading 属性 THEN THE DeviceStatusViewModel SHALL 返回从 BaseViewModel 继承的加载状态
5. WHEN QML 访问 errorMessage 属性 THEN THE DeviceStatusViewModel SHALL 返回从 BaseViewModel 继承的错误消息

