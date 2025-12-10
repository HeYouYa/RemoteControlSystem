# Requirements Document

## Introduction

本文档定义了相机设置API的需求规范。该API为相机设置界面提供后端支持，扩展现有的配置热更新机制，使其能够向设备发送参数命令。

**设计原则：**
- 复用现有的 `ConfigurationManager` + `CONFIG_RELOADED` 事件机制
- 扩展 `CameraService::reloadCameraConfigs()` 支持向设备发送参数命令
- 新增私有方法处理具体的设备通信

**配置流程：**
```
保存按钮 → ConfigurationManager::saveDeviceConfig() → 只保存到文件
应用按钮 → ConfigurationManager::saveAndApplyConfig() → 保存 + CONFIG_RELOADED事件
                                                              ↓
                                              CameraService::reloadCameraConfigs()
                                                              ↓
                                              检测变化 → 调用私有方法发送命令到设备
```

## Glossary

- **CameraService**: 相机服务，负责相机设备的控制和状态管理
- **CamerasViewModel**: 相机ViewModel，为QML提供相机控制接口
- **CameraParams**: 相机参数结构，包含所有可配置的相机参数
- **CameraCodec**: 相机协议编解码器，构建A8Mini协议命令帧
- **ConfigurationManager**: 配置管理器，负责配置文件的加载、保存和热更新通知
- **CONFIG_RELOADED**: 配置重载事件，触发各服务重新加载配置

## Requirements

### Requirement 1: 扩展配置热更新支持设备命令

**User Story:** As a 用户, I want 修改相机参数后点击应用能立即生效, so that 我可以实时调整相机设置。

#### Acceptance Criteria

1. WHEN CONFIG_RELOADED 事件触发 THEN CameraService SHALL 调用 reloadCameraConfigs() 重新加载配置
2. WHEN reloadCameraConfigs() 检测到 motionMode 参数变化 THEN CameraService SHALL 调用私有方法 setGimbalMotionMode() 发送命令到设备
3. WHEN reloadCameraConfigs() 检测到 codec、resolution 或 frameRate 参数变化 THEN CameraService SHALL 调用私有方法 setEncodingParams() 发送命令到设备
4. WHEN reloadCameraConfigs() 检测到 flipVertical 参数变化 THEN CameraService SHALL 更新视频解码器的翻转设置
5. WHEN reloadCameraConfigs() 检测到 panSpeed 或 tiltSpeed 参数变化 THEN CameraService SHALL 更新本地 CameraParams 中的速度参数
6. THE reloadCameraConfigs() SHALL 记录所有参数变更到日志

### Requirement 2: 云台运动模式设置

**User Story:** As a 用户, I want 设置云台的运动模式, so that 我可以选择锁定模式、跟随模式或FPV模式。

#### Acceptance Criteria

1. THE CameraService SHALL 提供私有方法 `setGimbalMotionMode(quint8 cameraId, int mode)` 设置运动模式
2. WHEN mode 值为 0 THEN CameraService SHALL 设置云台为锁定模式
3. WHEN mode 值为 1 THEN CameraService SHALL 设置云台为跟随模式
4. WHEN mode 值为 2 THEN CameraService SHALL 设置云台为FPV模式
5. WHEN 设置成功 THEN CameraService SHALL 更新 CameraInfo 中的 motionMode 字段并发出状态变化信号
6. THE 方法 SHALL 使用 CameraCodec::CMD_SET_SYSTEM_PARAMS (0x0C) 构建命令并发送

### Requirement 3: 视频编码参数设置

**User Story:** As a 用户, I want 设置视频编码参数, so that 我可以调整视频质量和性能。

#### Acceptance Criteria

1. THE CameraService SHALL 提供私有方法 `setEncodingParams(quint8 cameraId, const QString& codec, const QString& resolution, int frameRate)`
2. THE codec 参数 SHALL 支持 "h264" 和 "h265" 两种编码类型
3. THE resolution 参数 SHALL 支持 "1920x1080" 和 "1280x720" 两种分辨率
4. THE frameRate 参数 SHALL 限制在 1-30 范围内
5. WHEN 编码参数设置成功 THEN CameraService SHALL 记录日志
6. THE 方法 SHALL 使用 CameraCodec::CMD_SET_ENCODING_PARAMS (0x21) 构建命令并发送

### Requirement 4: 手动变焦控制

**User Story:** As a 用户, I want 控制相机变焦, so that 我可以放大或缩小画面。

#### Acceptance Criteria

1. THE CameraService SHALL 提供 `setManualZoom(quint8 cameraId, int direction)` 公开方法控制变焦
2. WHEN direction 为 1 THEN CameraService SHALL 发送放大命令
3. WHEN direction 为 -1 THEN CameraService SHALL 发送缩小命令
4. WHEN direction 为 0 THEN CameraService SHALL 发送停止变焦命令
5. THE 方法 SHALL 使用 CameraCodec::CMD_SET_MANUAL_ZOOM (0x05) 构建命令并发送
6. THE CamerasViewModel SHALL 提供 `Q_INVOKABLE void zoomIn(int cameraId)` 方法供QML调用
7. THE CamerasViewModel SHALL 提供 `Q_INVOKABLE void zoomOut(int cameraId)` 方法供QML调用
8. THE CamerasViewModel SHALL 提供 `Q_INVOKABLE void zoomStop(int cameraId)` 方法供QML调用

### Requirement 5: 设备重启功能

**User Story:** As a 用户, I want 重启相机或云台设备, so that 我可以在设备异常时进行恢复。

#### Acceptance Criteria

1. THE CameraService SHALL 提供 `rebootCamera(quint8 cameraId)` 公开方法重启相机
2. THE CameraService SHALL 提供 `rebootGimbal(quint8 cameraId)` 公开方法重启云台
3. WHEN 重启命令发送成功 THEN CameraService SHALL 记录日志
4. THE 方法 SHALL 使用 CameraCodec::CMD_SET_REBOOT (0x80) 构建命令并发送
5. THE CamerasViewModel SHALL 提供 `Q_INVOKABLE void rebootCamera(int cameraId)` 方法供QML调用
6. THE CamerasViewModel SHALL 提供 `Q_INVOKABLE void rebootGimbal(int cameraId)` 方法供QML调用

### Requirement 6: 设备信息请求接口

**User Story:** As a 用户, I want 手动刷新设备信息, so that 我可以获取最新的固件版本和设备状态。

#### Acceptance Criteria

1. THE CameraService SHALL 提供 `requestDeviceInfo(quint8 cameraId)` 公开方法请求设备信息（已实现）
2. THE CamerasViewModel SHALL 提供 `Q_INVOKABLE void refreshDeviceInfo(int cameraId)` 方法供QML调用
3. WHEN 调用 refreshDeviceInfo THEN CameraService SHALL 发送固件版本、硬件ID、系统信息、变倍信息请求
4. WHEN 设备响应到达 THEN CameraService SHALL 更新 CameraInfo 并发出 cameraStateChanged 信号
5. THE QML界面 SHALL 通过 getCameraState() 获取设备信息（固件版本、运动模式、变倍等）

### Requirement 7: CameraCodec 协议扩展

**User Story:** As a 开发者, I want CameraCodec 支持构建系统参数和编码参数命令, so that CameraService 可以向设备发送这些命令。

#### Acceptance Criteria

1. THE CameraCodec SHALL 提供 `buildSystemParamsPayload(int motionMode)` 静态方法构建系统参数载荷
2. THE CameraCodec SHALL 提供 `buildEncodingParamsPayload(const QString& codec, const QString& resolution, int frameRate)` 静态方法构建编码参数载荷
3. THE CameraCodec SHALL 提供 `buildRebootPayload(bool rebootCamera, bool rebootGimbal)` 静态方法构建重启命令载荷
4. THE 载荷格式 SHALL 符合A8Mini协议规范
