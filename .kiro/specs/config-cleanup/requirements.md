# Requirements Document

## Introduction

本功能旨在完善 `device_config.json` 配置文件的使用，清理未使用的配置项，并重构路径配置结构。主要变更包括：

1. 清理未使用的配置项（`version`、`max_retry`、`username`、`password`）
2. 将 `paths.recording` 和 `paths.config` 移除，改为在每个相机配置中添加 `recording_path`
3. 新增 `paths.database` 配置项（数据库路径）
4. 修改通用设置界面，设置模型路径、日志路径、数据库路径
5. 相机录制路径将在后续相机设置界面中单独设置

## Glossary

- **DeviceConfigViewModel**: 设备配置视图模型，负责加载、解析和保存 `device_config.json` 配置文件
- **GeneralSettings**: 通用设置界面，用于配置串口、路径、手柄等通用参数
- **CameraService**: 相机服务，负责相机视频流、云台控制和录制功能
- **ConfigurationManager**: 配置管理器，负责读取和写入配置文件
- **LogManager**: 日志管理器，负责应用程序日志的记录和管理
- **UserRepository**: 用户数据仓储，负责用户数据的SQLite数据库存储
- **LogRepository**: 日志数据仓储，负责日志数据的SQLite数据库存储
- **paths**: 配置文件中的路径配置节，包含 model、logs、database 三个路径
- **recording_path**: 相机级别的录制路径配置，每个相机可独立设置录制保存目录

## Requirements

### Requirement 1: 清理未使用的配置项

**User Story:** As a developer, I want to clean up unused configuration fields, so that the configuration file is cleaner and easier to maintain.

#### Acceptance Criteria

1. WHEN the system saves device_config.json THEN THE DeviceConfigViewModel SHALL NOT write `version` field
2. WHEN the system loads camera configuration THEN THE CameraService SHALL NOT read `max_retry` field
3. WHEN the system loads camera configuration THEN THE CameraService SHALL NOT read `username` or `password` fields
4. WHEN the configuration file is saved THEN THE DeviceConfigViewModel SHALL NOT write `max_retry`, `username`, or `password` fields to camera configs
5. WHEN the CameraParams structure is defined THEN THE Structure SHALL NOT contain `max_retry`, `username`, or `password` members

### Requirement 2: 重构路径配置结构

**User Story:** As a user, I want to configure model, logs, and database paths in general settings, so that I can specify where application data is stored.

#### Acceptance Criteria

1. WHEN the paths configuration is loaded THEN THE DeviceConfigViewModel SHALL read `model`, `logs`, and `database` fields from paths object
2. WHEN the paths configuration is loaded THEN THE DeviceConfigViewModel SHALL NOT read `recording` or `config` fields from paths object
3. WHEN the configuration file is saved THEN THE DeviceConfigViewModel SHALL write only `model`, `logs`, and `database` fields to paths object
4. WHEN the default paths config is created THEN THE System SHALL include model, logs, and database fields with empty string defaults

### Requirement 3: 修改通用设置界面

**User Story:** As a user, I want the general settings to show model path, logs path, and database path, so that I can configure these system-wide paths.

#### Acceptance Criteria

1. WHEN the GeneralSettings path card is displayed THEN THE System SHALL show three input fields: "模型路径", "日志路径", "数据库路径"
2. WHEN the user clicks browse button for model path THEN THE System SHALL open a file selection dialog for 3D model files (*.fbx *.obj *.gltf)
3. WHEN the user clicks browse button for logs or database path THEN THE System SHALL open a folder selection dialog
4. WHEN the user saves configuration THEN THE DeviceConfigViewModel SHALL persist model, logs, and database paths to the paths object
5. WHEN the configuration is reloaded THEN THE GeneralSettings SHALL display the saved model, logs, and database paths

### Requirement 4: 添加相机级别录制路径

**User Story:** As a user, I want each camera to have its own recording path, so that I can organize recordings by camera.

#### Acceptance Criteria

1. WHEN the camera configuration is loaded THEN THE CameraService SHALL read `recording_path` field for each camera
2. WHEN a camera starts recording THEN THE CameraService SHALL use the camera-specific `recording_path` as the output directory
3. IF the camera `recording_path` is empty or not set THEN THE CameraService SHALL use a default path "/tmp/recordings/cam{id}"
4. WHEN the configuration file is saved THEN THE DeviceConfigViewModel SHALL write `recording_path` for each camera in the cameras array

### Requirement 5: 完善日志路径配置使用

**User Story:** As a developer, I want the LogManager to use the configured logs path, so that log files are stored in the user-specified location.

#### Acceptance Criteria

1. WHEN the LogManager initializes THEN THE LogManager SHALL read the `paths.logs` configuration from device_config.json
2. WHEN `paths.logs` is configured and non-empty THEN THE LogManager SHALL use the configured path as the log file directory
3. WHEN `paths.logs` is empty or not configured THEN THE LogManager SHALL fall back to the default QStandardPaths location

### Requirement 6: 完善数据库路径配置使用

**User Story:** As a developer, I want the database repositories to use the configured database path, so that database files are stored in the user-specified location.

#### Acceptance Criteria

1. WHEN the UserRepository initializes THEN THE UserRepository SHALL read the `paths.database` configuration
2. WHEN the LogRepository initializes THEN THE LogRepository SHALL read the `paths.database` configuration
3. WHEN `paths.database` is configured and non-empty THEN THE Repositories SHALL use the configured path as the database directory
4. WHEN `paths.database` is empty or not configured THEN THE Repositories SHALL fall back to the default QStandardPaths::AppDataLocation

### Requirement 7: 完善模型路径配置使用

**User Story:** As a developer, I want the 3D viewer to use the configured model path, so that the model file location is configurable.

#### Acceptance Criteria

1. WHEN the 3D viewer component loads THEN THE System SHALL read the `paths.model` configuration
2. WHEN `paths.model` is configured and non-empty THEN THE 3D viewer SHALL load the model from the configured path
3. WHEN `paths.model` is empty or not configured THEN THE 3D viewer SHALL fall back to the default qrc resource path "qrc:/models/MainAssembly_fixed.fbx"

### Requirement 8: 更新配置文件结构

**User Story:** As a developer, I want the configuration file structure to be consistent and clean, so that the codebase is maintainable.

#### Acceptance Criteria

1. WHEN DeviceConfigTestViewModel creates default camera config THEN THE System SHALL include `recording_path` field with default value
2. WHEN DeviceConfigTestViewModel creates default camera config THEN THE System SHALL NOT include `max_retry`, `username`, or `password` fields
3. WHEN the configuration is validated THEN THE System SHALL verify that each camera has a valid `recording_path` or empty string
4. WHEN the device_config.json is updated THEN THE File SHALL have the new paths structure with model, logs, and database fields
