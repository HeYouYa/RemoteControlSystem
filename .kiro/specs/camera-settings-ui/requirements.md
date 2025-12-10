# Requirements Document

## Introduction

本文档定义了相机参数设置界面的需求规范。该界面用于配置和管理系统中的两个相机设备，包括连接设置、视频流参数、云台控制参数等。界面采用左右分栏布局，左侧显示相机1的设置，右侧显示相机2的设置，与现有的通用设置界面和手动模式设置界面保持一致的视觉风格。

## Glossary

- **Camera_Settings_UI**: 相机参数设置界面组件
- **Camera_Panel**: 单个相机的设置面板，包含该相机的所有配置项
- **Connection_Settings**: 相机连接设置区域，包含IP地址、端口等网络配置
- **Video_Settings**: 视频流参数设置区域，包含RTSP URL、编码类型、分辨率等
- **PTZ_Settings**: 云台控制参数设置区域，包含水平/俯仰转向速度等
- **AI_Tracking_Settings**: AI跟踪模块设置区域，包含跟踪模块的IP、端口、启用状态
- **SettingsPage**: 参数设置主界面框架组件
- **CamerasViewModel**: 相机管理ViewModel，提供相机状态和控制接口
- **DeviceConfigViewModel**: 设备配置ViewModel，提供配置读写接口

## Requirements

### Requirement 1: 界面导航集成

**User Story:** As a 用户, I want 在设置界面导航栏中看到相机设置选项, so that 我可以方便地访问相机配置功能。

#### Acceptance Criteria

1. WHEN SettingsPage 加载完成 THEN Camera_Settings_UI SHALL 作为第二个导航项显示在导航栏中
2. WHEN 用户点击"相机设置"导航项 THEN Camera_Settings_UI SHALL 在内容区域中显示
3. THE SettingsPage 导航栏 SHALL 按照"通用设置"、"相机设置"、"手动模式设置"的顺序排列导航项

### Requirement 2: 界面布局结构

**User Story:** As a 用户, I want 看到清晰美观的左右分栏布局, so that 我可以同时查看和配置两个相机的参数。

#### Acceptance Criteria

1. THE Camera_Settings_UI SHALL 采用左右分栏布局，左侧显示相机1设置，右侧显示相机2设置
2. THE Camera_Settings_UI 左右两个 Camera_Panel SHALL 各占50%的水平空间，中间保持适当间距
3. THE Camera_Settings_UI SHALL 在底部显示统一的操作按钮行（保存、应用、重置），高度为50px
4. WHEN 窗口尺寸变化 THEN Camera_Panel SHALL 自适应调整宽度保持50%比例
5. THE Camera_Panel 内部 SHALL 采用垂直布局，从上到下依次为：状态与设备信息区域、连接设置区域、视频设置区域、云台设置区域、AI跟踪设置区域
6. THE Camera_Panel 各设置区域 SHALL 使用 SettingsCard 组件包装，保持统一的卡片样式
7. THE Camera_Panel 各设置区域 SHALL 保持合理的垂直间距，使用 SettingsStyle.cardSpacing 定义的间距值
8. THE Camera_Panel 内部 SHALL 支持垂直滚动，当内容超出可视区域时显示滚动条

### Requirement 3: 设备信息与连接状态显示

**User Story:** As a 用户, I want 查看相机的设备信息和连接状态, so that 我可以了解相机的当前状态和硬件信息。

#### Acceptance Criteria

1. THE Camera_Panel 设备信息区域 SHALL 显示相机固件版本（只读）
2. THE Camera_Panel 设备信息区域 SHALL 显示云台固件版本（只读）
3. THE Camera_Panel 设备信息区域 SHALL 显示硬件ID（只读）
4. THE Camera_Panel 设备信息区域 SHALL 显示安装方向（只读）
5. THE Camera_Panel 设备信息区域 SHALL 显示最大变倍值（只读）
6. THE Camera_Panel 设备信息区域 SHALL 显示当前变倍值（只读）
7. THE Camera_Panel 状态区域 SHALL 显示相机连接状态指示灯（绿色已连接/红色未连接）

### Requirement 4: 相机连接设置

**User Story:** As a 用户, I want 配置相机的网络连接参数, so that 系统可以正确连接到相机设备。

#### Acceptance Criteria

1. THE Camera_Panel 连接设置区域 SHALL 显示相机名称输入框
2. THE Camera_Panel 连接设置区域 SHALL 显示IP地址输入框，支持IPv4格式验证
3. THE Camera_Panel 连接设置区域 SHALL 显示命令端口输入框，范围为1-65535
4. THE Camera_Panel 连接设置区域 SHALL 显示重试间隔时间输入框，单位为毫秒
5. WHEN 用户修改连接参数 THEN Camera_Settings_UI SHALL 标记为有未保存的更改

### Requirement 5: 视频流参数设置

**User Story:** As a 用户, I want 配置相机的视频流参数, so that 我可以获得合适的视频质量和性能。

#### Acceptance Criteria

1. THE Camera_Panel 视频设置区域 SHALL 显示RTSP URL输入框
2. THE Camera_Panel 视频设置区域 SHALL 显示编码类型选择器，选项包含"H264"和"H265"
3. THE Camera_Panel 视频设置区域 SHALL 显示分辨率选择器，选项包含"1920x1080"和"1280x720"
4. THE Camera_Panel 视频设置区域 SHALL 显示帧率输入框，范围为1-25
5. THE Camera_Panel 视频设置区域 SHALL 显示录制路径输入框

### Requirement 6: 云台控制参数设置

**User Story:** As a 用户, I want 配置云台的控制参数, so that 我可以调整云台的响应速度和运动模式。

#### Acceptance Criteria

1. THE Camera_Panel 云台设置区域 SHALL 显示运动模式选择器，选项包含"锁定模式"、"跟随模式"、"FPV模式"
2. THE Camera_Panel 云台设置区域 SHALL 显示水平转向速度滑块，范围为0-100
3. THE Camera_Panel 云台设置区域 SHALL 显示俯仰转向速度滑块，范围为0-100
4. WHEN 用户调整速度滑块 THEN Camera_Panel SHALL 实时显示当前速度数值
5. THE Camera_Panel 云台设置区域 SHALL 显示垂直翻转开关

### Requirement 7: AI跟踪模块设置

**User Story:** As a 用户, I want 配置AI跟踪模块的参数, so that 我可以启用和配置目标跟踪功能。

#### Acceptance Criteria

1. THE Camera_Panel AI跟踪设置区域 SHALL 显示启用/禁用开关
2. THE Camera_Panel AI跟踪设置区域 SHALL 显示跟踪类型选择器，选项包含"硬件跟踪"和"软件跟踪"
3. THE Camera_Panel AI跟踪设置区域 SHALL 显示跟踪模块IP地址输入框
4. THE Camera_Panel AI跟踪设置区域 SHALL 显示跟踪模块端口输入框
5. WHEN AI跟踪被禁用 THEN Camera_Panel SHALL 禁用跟踪类型、IP和端口输入控件
6. WHEN 跟踪类型设置为"软件跟踪" THEN Camera_Panel SHALL 禁用IP和端口输入控件

### Requirement 8: 配置操作功能

**User Story:** As a 用户, I want 保存、应用和重置相机配置, so that 我可以管理配置的生命周期。

#### Acceptance Criteria

1. WHEN 用户点击"保存配置"按钮 THEN Camera_Settings_UI SHALL 将当前配置持久化到配置文件
2. WHEN 用户点击"应用配置"按钮 THEN Camera_Settings_UI SHALL 将当前配置应用到运行中的相机服务
3. WHEN 用户点击"重置"按钮 THEN Camera_Settings_UI SHALL 恢复到上次保存的配置
4. WHEN 配置操作完成 THEN Camera_Settings_UI SHALL 显示操作结果提示对话框
5. WHEN 存在未保存的更改 THEN Camera_Settings_UI SHALL 在操作前显示确认对话框

### Requirement 9: 视觉风格一致性

**User Story:** As a 用户, I want 相机设置界面与其他设置界面保持一致的视觉风格, so that 我可以获得统一的用户体验。

#### Acceptance Criteria

1. THE Camera_Settings_UI SHALL 使用 SettingsStyle 定义的颜色规范
2. THE Camera_Settings_UI SHALL 使用 SettingsCard 组件包装各设置区域
3. THE Camera_Settings_UI SHALL 使用 ActionButton 组件作为操作按钮
4. THE Camera_Settings_UI SHALL 使用 StyledComboBox 和 StyledSpinBox 等统一样式的输入组件
5. THE Camera_Settings_UI SHALL 遵循现有设置界面的间距和布局规范

