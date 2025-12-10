# Requirements Document

## Introduction

本功能实现基于OpenCV的软件区域跟踪，允许用户在视频画面上框选一个区域（如机械臂末端），系统自动跟踪该区域并控制云台保持目标在画面中心位置。该功能作为硬件AI跟踪的补充方案，无需额外硬件设备，适用于没有思翼AI模块的相机。

## Glossary

- **SoftwareAITracker**: 软件AI跟踪器，使用OpenCV实现的目标跟踪组件
- **Region Tracking**: 区域跟踪，基于用户框选区域的视觉跟踪
- **CSRT Tracker**: OpenCV提供的判别式相关滤波跟踪器，精度高但速度稍慢
- **KCF Tracker**: OpenCV提供的核相关滤波跟踪器，速度快但精度稍低
- **Proportional Control**: 比例控制器，用于计算云台目标角度
- **Angle Control (0x0E)**: 云台角度控制命令，发送目标角度，云台内部闭环到位
- **Velocity Control (0x07)**: 云台速度控制命令，作为角度控制的回退方案
- **Bounding Box (bbox)**: 边界框，表示目标区域的矩形
- **Frame Center**: 画面中心点，跟踪目标的期望位置
- **Tracking Error**: 跟踪误差，目标中心与画面中心的偏差

## Requirements

### Requirement 0

**User Story:** As a developer, I want OpenCV to be properly integrated into the project build system, so that I can use OpenCV tracking algorithms.

#### Acceptance Criteria

1. WHEN building the project THEN the System SHALL find and link OpenCV 4.x libraries
2. WHEN OpenCV is not installed THEN the build system SHALL display a clear error message with installation instructions
3. WHEN OpenCV is found THEN the System SHALL link opencv_core, opencv_imgproc, opencv_video, and opencv_tracking modules

### Requirement 1

**User Story:** As an operator, I want to select a region on the video display by drawing a rectangle, so that the system can track that region.

#### Acceptance Criteria

1. WHEN the user presses and drags the mouse on the video display area THEN the System SHALL draw a selection rectangle following the mouse movement
2. WHEN the user releases the mouse button after drawing a rectangle THEN the System SHALL capture the selected region as the tracking target
3. WHEN the selected region is smaller than 20x20 pixels THEN the System SHALL reject the selection and display an error message
4. WHEN the selected region extends beyond the video frame boundaries THEN the System SHALL clip the region to valid bounds
5. WHEN a valid region is selected THEN the System SHALL initialize the tracker with the selected region within 100ms

### Requirement 2

**User Story:** As an operator, I want the system to track the selected region across video frames, so that I can monitor the target's position continuously.

#### Acceptance Criteria

1. WHEN tracking is active THEN the System SHALL process each video frame and update the target position
2. WHEN the tracker successfully locates the target THEN the System SHALL emit the updated bounding box coordinates
3. WHEN the tracker loses the target for more than 10 consecutive frames THEN the System SHALL emit a tracking lost signal
4. WHEN tracking is active THEN the System SHALL process video frames in a dedicated thread to maintain 25fps processing rate without blocking the UI
5. WHEN the target is partially occluded THEN the System SHALL continue tracking if at least 30% of the target remains visible (Note: relies on CSRT/KCF tracker's built-in occlusion handling capability)

### Requirement 3

**User Story:** As an operator, I want the gimbal to automatically follow the tracked target, so that the target stays centered in the video frame.

#### Acceptance Criteria

1. WHEN the target center deviates from the frame center by more than the dead zone (default 50 pixels) THEN the System SHALL generate gimbal control commands to reduce the error
2. WHEN generating gimbal control commands THEN the System SHALL use angle control (0x0E) with proportional gain and slew rate limiting to ensure smooth movement
3. WHEN the tracking error is within the dead zone THEN the System SHALL consider the target centered and maintain current gimbal position
4. WHEN the calculated target angle exceeds gimbal limits (Yaw ±135°, Pitch -90°~+25°) THEN the System SHALL clamp the angle to safe values and emit a limit warning
5. WHEN tracking is stopped THEN the System SHALL immediately stop all gimbal movement
6. WHEN angle control ACK times out for 5 consecutive frames THEN the System SHALL fall back to velocity control (0x07)

### Requirement 4

**User Story:** As an operator, I want to stop tracking at any time, so that I can regain manual control of the gimbal.

#### Acceptance Criteria

1. WHEN the user requests to stop tracking THEN the System SHALL stop the tracker and release resources within 50ms
2. WHEN tracking is stopped THEN the System SHALL switch the camera control mode back to Manual
3. WHEN tracking is stopped THEN the System SHALL clear the tracking overlay from the video display
4. WHEN a new tracking request is received while tracking is active THEN the System SHALL stop the current tracking and start new tracking

### Requirement 5

**User Story:** As a developer, I want the SoftwareAITracker to integrate with the existing AITrackingService, so that it can be used interchangeably with the HardwareAITracker.

#### Acceptance Criteria

1. WHEN SoftwareAITracker is registered THEN the System SHALL store it in AITrackingService's tracker map
2. WHEN startTracking is called on AITrackingService with a software tracker THEN the System SHALL delegate to SoftwareAITracker
3. WHEN SoftwareAITracker emits trackingTargetUpdated THEN the System SHALL forward the signal through AITrackingService
4. WHEN SoftwareAITracker emits trackingLost THEN the System SHALL forward the signal through AITrackingService
5. WHEN the tracker type in configuration is "software" THEN the System SHALL create a SoftwareAITracker instance

### Requirement 6

**User Story:** As a developer, I want the tracking algorithm to be configurable, so that I can optimize for different scenarios.

#### Acceptance Criteria

1. WHEN initializing the tracker THEN the System SHALL support selecting between CSRT and KCF algorithms
2. WHEN control parameters (Kp, slewRate, smoothingAlpha) are specified in configuration THEN the System SHALL use those parameters for gimbal control
3. WHEN no configuration is provided THEN the System SHALL use default values (CSRT tracker, Kp=0.8, deadZone=50px, slewRate=3°/frame)
4. WHEN the dead zone threshold is configured THEN the System SHALL use that value for determining when to stop gimbal movement
5. WHEN FOV calibration table is provided THEN the System SHALL use interpolated FOV values for pixel-to-angle mapping

### Requirement 7

**User Story:** As an operator, I want to see the tracking status on the video display, so that I know if tracking is working correctly.

#### Acceptance Criteria

1. WHEN tracking is active and target is found THEN the System SHALL draw a green bounding box around the target
2. WHEN tracking is active but target is temporarily lost THEN the System SHALL draw a yellow bounding box at the last known position
3. WHEN tracking has failed THEN the System SHALL draw a red bounding box and display "Tracking Lost" message
4. WHEN tracking is active THEN the System SHALL display the tracking confidence percentage
