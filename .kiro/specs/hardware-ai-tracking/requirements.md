# Requirements Document

## Introduction

本功能为远程控制系统（RCS）添加硬件AI跟踪能力，通过集成思翼AI跟踪模块II，实现相机的自动目标跟踪功能。用户可以在视频画面上框选目标，AI模块将自动控制云台跟踪该目标，保持目标在画面中心。

## Glossary

- **AI跟踪模块**: 思翼AI跟踪模块II，独立的硬件设备，提供10Tops@INT8算力
- **CameraService**: 现有的相机服务，管理视频流、PTZ控制、录制等功能
- **AITrackingService**: 新增的AI跟踪服务，管理AI跟踪器实例
- **HardwareAITracker**: 硬件AI跟踪器，与思翼AI模块通信
- **跟踪目标**: 用户框选的需要跟踪的物体
- **边界框(bbox)**: 目标的矩形边界框，包含位置和尺寸信息
- **AI模块坐标系**: AI模块使用的坐标系，基于1280x720分辨率
- **视频坐标系**: 实际视频流的坐标系，通常为1920x1080

## Requirements

### Requirement 1

**User Story:** As a 操作员, I want to 在视频画面上框选目标启动AI跟踪, so that 云台能自动跟踪该目标保持其在画面中心。

#### Acceptance Criteria

1. WHEN 用户在视频画面上框选一个目标区域 THEN THE AITrackingService SHALL 将视频坐标转换为AI模块坐标并发送跟踪命令
2. WHEN AI模块成功锁定目标 THEN THE CameraService SHALL 更新跟踪状态为正在跟踪并发出状态变化信号
3. WHEN 用户点击停止跟踪按钮 THEN THE AITrackingService SHALL 发送停止跟踪命令并恢复手动控制模式
4. IF 框选区域无效（过小或超出边界）THEN THE AITrackingService SHALL 拒绝跟踪请求并返回错误信息

### Requirement 2

**User Story:** As a 操作员, I want to 实时看到跟踪目标的位置和状态, so that 我能了解跟踪是否正常工作。

#### Acceptance Criteria

1. WHEN AI模块发送跟踪坐标数据流 THEN THE HardwareAITracker SHALL 解析数据并更新当前跟踪目标信息
2. WHEN 跟踪目标位置更新 THEN THE CameraService SHALL 发出trackingUpdated信号包含目标边界框
3. WHEN 跟踪状态变为间歇丢失 THEN THE AITrackingService SHALL 发出状态变化信号但保持跟踪模式
4. WHEN 跟踪状态变为完全丢失 THEN THE AITrackingService SHALL 发出trackingLost信号

### Requirement 3

**User Story:** As a 系统管理员, I want to 通过配置文件配置AI跟踪模块参数, so that 我能灵活配置不同相机的AI跟踪方式。

#### Acceptance Criteria

1. WHEN 系统启动时读取device_config.json THEN THE AITrackingService SHALL 解析ai_tracking配置节并注册相应的跟踪器
2. WHEN 配置中ai_tracking.enabled为true且type为hardware THEN THE AITrackingService SHALL 创建HardwareAITracker实例
3. WHEN 配置中ai_tracking.enabled为false THEN THE AITrackingService SHALL 跳过该相机的跟踪器注册
4. WHEN 配置热更新时 THEN THE AITrackingService SHALL 重新加载AI跟踪配置并更新跟踪器

### Requirement 4

**User Story:** As a 开发者, I want to AI跟踪模块与现有CameraService无缝集成, so that 现有功能不受影响且代码易于维护。

#### Acceptance Criteria

1. WHEN AITrackingService初始化完成 THEN THE CameraService SHALL 通过setAITrackingService方法接收依赖注入
2. WHEN CameraService.startTracking被调用且存在AI跟踪器 THEN THE CameraService SHALL 委托给AITrackingService处理
3. WHEN CameraService.stopTracking被调用 THEN THE CameraService SHALL 同时停止AI跟踪并恢复手动模式
4. WHEN AI跟踪器不存在 THEN THE CameraService SHALL 使用现有的占位实现

### Requirement 5

**User Story:** As a 开发者, I want to AI模块通信协议正确编解码, so that 能与思翼AI跟踪模块正常通信。

#### Acceptance Criteria

1. WHEN 构建跟踪目标命令 THEN THE AITrackingCodec SHALL 按照SDK协议格式生成正确的数据帧
2. WHEN 接收到AI模块响应 THEN THE AITrackingCodec SHALL 验证CRC校验并解析数据载荷
3. WHEN 解析跟踪坐标流数据 THEN THE AITrackingCodec SHALL 正确提取目标位置、尺寸和跟踪状态
4. IF CRC校验失败 THEN THE AITrackingCodec SHALL 返回解析失败并记录错误日志

### Requirement 6

**User Story:** As a 操作员, I want to AI跟踪在网络异常时能优雅降级, so that 系统不会因AI模块问题而崩溃。

#### Acceptance Criteria

1. WHEN AI模块UDP连接超时 THEN THE HardwareAITracker SHALL 发出错误信号并更新状态为断开
2. WHEN AI模块重新连接成功 THEN THE HardwareAITracker SHALL 恢复正常状态并可重新启动跟踪
3. WHEN 发送跟踪命令失败 THEN THE AITrackingService SHALL 返回失败并通过错误管理器报告错误
4. WHEN AI跟踪服务不可用 THEN THE CameraService SHALL 继续提供手动PTZ控制功能
