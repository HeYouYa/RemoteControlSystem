# Requirements Document

## Introduction

本文档定义了手动模式设置界面（ManualSettings.qml）的UI改进需求。主要改进包括：表头文字居中显示、数据行高度自适应平分、最多显示6行数据（超过则滚动）、添加/删除按钮样式与通用设置保持一致、电机和油缸卡片各占50%高度，以及正确显示配置文件中的参数值。

## Glossary

- **ManualSettings**: 手动模式设置界面，用于配置电机和油缸参数
- **SettingsStyle**: 设置界面的统一样式规范单例对象
- **ActionButton**: 操作按钮组件，支持primary、success、danger、secondary类型
- **deviceConfigViewModel**: 设备配置视图模型，提供电机和油缸配置数据
- **ListView**: Qt Quick的列表视图组件，支持滚动显示
- **SettingsCard**: 设置卡片组件，用于包装设置内容区域

## Requirements

### Requirement 1

**User Story:** As a user, I want the table header text to be centered, so that the interface looks more professional and aligned.

#### Acceptance Criteria

1. WHEN the ManualSettings page is displayed THEN the System SHALL render all motor table header text with horizontal center alignment
2. WHEN the ManualSettings page is displayed THEN the System SHALL render all cylinder table header text with horizontal center alignment

### Requirement 2

**User Story:** As a user, I want the data rows to evenly distribute the available height, so that the interface looks balanced and organized.

#### Acceptance Criteria

1. WHEN the motor table contains N rows where N is less than or equal to 6 THEN the System SHALL calculate each row height as (available data area height) divided by N
2. WHEN the cylinder table contains N rows where N is less than or equal to 6 THEN the System SHALL calculate each row height as (available data area height) divided by N
3. WHEN the motor table contains more than 6 rows THEN the System SHALL set each row height to (available data area height) divided by 6 and enable vertical scrolling
4. WHEN the cylinder table contains more than 6 rows THEN the System SHALL set each row height to (available data area height) divided by 6 and enable vertical scrolling

### Requirement 3

**User Story:** As a user, I want the add and delete buttons to match the style of buttons in GeneralSettings, so that the interface has a consistent look and feel.

#### Acceptance Criteria

1. WHEN the motor card header is displayed THEN the System SHALL render the add button with width 80 pixels and height 32 pixels matching GeneralSettings button dimensions
2. WHEN the motor card header is displayed THEN the System SHALL render the delete button with width 80 pixels and height 32 pixels matching GeneralSettings button dimensions
3. WHEN the cylinder card header is displayed THEN the System SHALL render the add button with width 80 pixels and height 32 pixels matching GeneralSettings button dimensions
4. WHEN the cylinder card header is displayed THEN the System SHALL render the delete button with width 80 pixels and height 32 pixels matching GeneralSettings button dimensions
5. WHEN the add button is rendered THEN the System SHALL apply the success buttonType resulting in green color (#28a745)
6. WHEN the delete button is rendered THEN the System SHALL apply the danger buttonType resulting in red color (#dc3545)

### Requirement 4

**User Story:** As a user, I want the motor and cylinder cards to each occupy 50% of the available height, so that both sections have equal visual importance.

#### Acceptance Criteria

1. WHEN the ManualSettings page is displayed THEN the System SHALL allocate 50% of the available content height to the motor parameter card
2. WHEN the ManualSettings page is displayed THEN the System SHALL allocate 50% of the available content height to the cylinder parameter card

### Requirement 5

**User Story:** As a user, I want to see the actual parameter values from the configuration file, so that I can verify and modify the current settings.

#### Acceptance Criteria

1. WHEN the motor table is populated THEN the System SHALL display the name value from device_config.json for each motor
2. WHEN the motor table is populated THEN the System SHALL display the device_id value from device_config.json for each motor
3. WHEN the motor table is populated THEN the System SHALL display the control_mode value from device_config.json for each motor
4. WHEN the motor table is populated THEN the System SHALL display the speed_value, position_value, or torque_value from device_config.json based on the control_mode for each motor
5. WHEN the motor table is populated THEN the System SHALL display the max_speed, min_speed, max_position, min_position, max_torque, and max_temperature values from device_config.json for each motor
6. WHEN the cylinder table is populated THEN the System SHALL display the id (as name), device_id, has_position_sensor, max_position, and min_position values from device_config.json for each cylinder
