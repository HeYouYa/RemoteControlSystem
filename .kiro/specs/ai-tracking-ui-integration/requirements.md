# Requirements Document

## Introduction

本功能为AI跟踪模块添加UI和ViewModel层集成，使用户能够通过视频画面框选目标启动AI跟踪。基于已完成的AITrackingService、HardwareAITracker和CameraService跟踪方法，本阶段将完成CamerasViewModel的跟踪接口扩展，以及QML UI层的框选跟踪功能。

## Glossary

- **CamerasViewModel**: 相机ViewModel，管理相机状态和控制，暴露给QML层
- **CameraControlPanel**: QML相机控制面板组件，包含PTZ控制和视频显示
- **框选模式**: 用户点击"启动AI跟踪"按钮后进入的模式，此时可在视频画面上框选目标
- **框选跟踪**: 用户在视频画面上拖拽鼠标框选目标区域，确认后启动AI跟踪
- **跟踪框**: 显示在视频画面上的矩形框，标识当前跟踪目标的位置
- **AITrackingService**: 已实现的AI跟踪服务，管理HardwareAITracker实例
- **bbox**: 边界框(Bounding Box)，表示目标区域的矩形

## Requirements

### Requirement 1

**User Story:** As a 操作员, I want to 点击按钮启动AI跟踪并框选目标, so that 云台能自动跟踪该目标。

#### Acceptance Criteria

1. WHEN 用户点击AITrackingOverlay中的"启动AI跟踪"按钮 THEN THE CameraControlPanel SHALL 进入框选模式
2. WHEN 进入框选模式 THEN THE AITrackingOverlay SHALL 显示"请框选目标"提示和"取消"按钮
3. WHEN 用户在框选模式下按下鼠标并拖拽 THEN THE CameraControlPanel SHALL 显示框选矩形预览
4. WHEN 用户释放鼠标完成框选 THEN THE CameraControlPanel SHALL 显示确认对话框询问是否开始跟踪
5. WHEN 用户确认框选 THEN THE CamerasViewModel SHALL 调用startTracking方法并传递框选区域
6. IF 框选区域无效（宽高均小于10像素）THEN THE CameraControlPanel SHALL 显示错误提示并保持框选模式

### Requirement 2

**User Story:** As a 操作员, I want to 实时看到跟踪目标的位置和状态, so that 我能了解跟踪是否正常工作。

#### Acceptance Criteria

1. WHEN AI跟踪目标位置更新 THEN THE CameraControlPanel SHALL 在视频画面上绘制跟踪框
2. WHEN 跟踪状态为正常跟踪 THEN THE 跟踪框 SHALL 显示为绿色
3. WHEN 跟踪状态为间歇丢失 THEN THE 跟踪框 SHALL 显示为黄色并闪烁
4. WHEN 跟踪丢失 THEN THE CameraControlPanel SHALL 隐藏跟踪框并显示"跟踪丢失"提示
5. WHEN AI跟踪启用 THEN THE AITrackingOverlay SHALL 在视频画面右上角显示跟踪状态信息

### Requirement 5

**User Story:** As a 操作员, I want to 在视频画面右上角看到AI跟踪状态栏, so that 我能快速了解跟踪模块的工作状态并控制跟踪功能。

#### Acceptance Criteria

1. WHEN AI跟踪功能可用 THEN THE AITrackingOverlay SHALL 显示在视频画面右上角（与左上角相机参数栏对称）
2. WHEN 跟踪状态为空闲 THEN THE AITrackingOverlay SHALL 显示"启动AI跟踪"按钮
3. WHEN 跟踪状态为跟踪中 THEN THE AITrackingOverlay SHALL 显示目标类型、置信度和"停止跟踪"按钮
4. WHEN 跟踪框选模式激活 THEN THE AITrackingOverlay SHALL 显示"请框选目标"提示和"取消"按钮
5. WHEN 跟踪丢失 THEN THE AITrackingOverlay SHALL 显示"跟踪丢失"状态和"重新跟踪"按钮

### Requirement 3

**User Story:** As a 操作员, I want to 通过按钮停止AI跟踪, so that 我能恢复手动控制云台。

#### Acceptance Criteria

1. WHEN 正在跟踪时 THEN THE AITrackingOverlay SHALL 显示"停止跟踪"按钮
2. WHEN 用户点击AITrackingOverlay中的"停止跟踪"按钮 THEN THE CamerasViewModel SHALL 调用stopTracking方法
3. WHEN 跟踪停止成功 THEN THE AITrackingOverlay SHALL 恢复显示"启动AI跟踪"按钮
4. WHEN 用户在框选模式下点击AITrackingOverlay中的"取消"按钮 THEN THE CameraControlPanel SHALL 退出框选模式

### Requirement 4

**User Story:** As a 开发者, I want to CamerasViewModel提供完整的跟踪控制接口, so that QML层能方便地控制AI跟踪。

#### Acceptance Criteria

1. WHEN CamerasViewModel初始化 THEN THE CamerasViewModel SHALL 连接CameraService的跟踪相关信号
2. WHEN QML调用startTracking THEN THE CamerasViewModel SHALL 验证参数并调用CameraService.startTracking
3. WHEN QML调用stopTracking THEN THE CamerasViewModel SHALL 调用CameraService.stopTracking
4. WHEN 跟踪目标更新 THEN THE CamerasViewModel SHALL 发出trackingUpdated信号包含跟踪框坐标
5. WHEN 跟踪丢失 THEN THE CamerasViewModel SHALL 发出trackingLost信号
