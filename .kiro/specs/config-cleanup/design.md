# Design Document: Config Cleanup

## Overview

本设计文档描述了配置文件清理和重构的技术实现方案。主要目标是：
1. 清理未使用的配置项（version、max_retry、username、password）
2. 重构路径配置结构（paths 只保留 model、logs、database）
3. 将录制路径移到相机级别配置
4. 修改通用设置界面以反映新的路径配置

## Architecture

```
┌─────────────────────────────────────────────────────────────────┐
│                    Configuration Flow                            │
├─────────────────────────────────────────────────────────────────┤
│                                                                  │
│  device_config.json                                              │
│       │                                                          │
│       ▼                                                          │
│  ConfigurationManager ──────────────────────────────────────┐    │
│       │                                                     │    │
│       ▼                                                     ▼    │
│  DeviceConfigViewModel                              CameraService │
│       │                                                     │    │
│       ▼                                                     │    │
│  GeneralSettings.qml                                        │    │
│  (model, logs, database paths)                              │    │
│                                                             │    │
│  paths.model ──► 3D Viewer                                  │    │
│  paths.logs ───► LogManager/LogRepository                   │    │
│  paths.database ► UserRepository/LogRepository              │    │
│                                                             │    │
│  camera.recording_path ◄────────────────────────────────────┘    │
│                                                                  │
└─────────────────────────────────────────────────────────────────┘
```

## Components and Interfaces

### 1. DeviceConfigViewModel 修改

需要修改的方法：
- `loadConfigFromManager()`: 更新路径配置解析逻辑
- `saveConfig()`: 更新保存逻辑，排除废弃字段
- `setPathConfig()`: 更新为只处理 model、logs、database

```cpp
// 路径配置结构变更
// 旧: m_pathConfig["model"], ["recording"], ["logs"], ["config"]
// 新: m_pathConfig["model"], ["logs"], ["database"]
```

### 2. GeneralSettings.qml 修改

需要修改的属性和UI：
- 移除 `recordingPath` 和 `configPath` 属性
- 添加 `databasePath` 属性
- 更新路径设置卡片显示三个路径：模型、日志、数据库

### 3. CameraService 修改

需要修改的方法：
- `reloadCameraConfigs()`: 移除 max_retry、username、password 读取
- 录制功能使用 camera.recording_path

### 4. CameraParams 结构修改

```cpp
// 移除的字段
// quint8 max_retry;
// QString username;
// QString password;

// 保留的字段
QString recording_path;  // 相机级别录制路径
```

### 5. ApplicationBootstrap 修改

需要修改数据库初始化逻辑，从配置读取 paths.database：
- `initializeUserRepository()`: 使用配置的数据库路径
- `initializeLogRepository()`: 使用配置的数据库路径

## Data Models

### 新的 paths 配置结构

```json
{
    "paths": {
        "model": "/path/to/model.fbx",
        "logs": "/path/to/logs",
        "database": "/path/to/database"
    }
}
```

### 新的相机配置结构

```json
{
    "cameras": [
        {
            "camera_id": 1,
            "id": "cam01",
            "name": "相机1",
            "ip": "192.168.144.26",
            "port": 37260,
            "rtsp_url": "rtsp://192.168.144.26:8554/main.264",
            "codec": "h264",
            "resolution": "1920x1080",
            "frameRate": 25,
            "flip_vertical": false,
            "retry_interval_ms": 300,
            "recording_path": "/home/user/videos/cam01",
            "panSpeed": 50,
            "tiltSpeed": 50,
            "ai_tracking": {
                "enabled": false,
                "type": "hardware",
                "ip": "192.168.144.60",
                "port": 37260
            }
        }
    ]
}
```

### 移除的字段

| 字段 | 原位置 | 原因 |
|------|--------|------|
| version | 根级别 | 未被使用 |
| max_retry | cameras[].* | 不再需要 |
| username | cameras[].* | 不再需要 |
| password | cameras[].* | 不再需要 |
| paths.recording | paths | 移到相机级别 |
| paths.config | paths | 配置路径是固定的 |

## Correctness Properties

*A property is a characteristic or behavior that should hold true across all valid executions of a system-essentially, a formal statement about what the system should do. Properties serve as the bridge between human-readable specifications and machine-verifiable correctness guarantees.*

### Property 1: Deprecated fields exclusion on save

*For any* device configuration, when saved to JSON, the output SHALL NOT contain the fields: `version` (at root level), `max_retry`, `username`, or `password` (in camera configs).

**Validates: Requirements 1.1, 1.4**

### Property 2: Paths configuration round-trip consistency

*For any* paths configuration containing `model`, `logs`, and `database` fields, when loaded and then saved, the resulting paths object SHALL contain exactly these three fields with their original values preserved.

**Validates: Requirements 2.1, 2.3, 3.4**

### Property 3: Deprecated paths fields ignored on load

*For any* configuration file containing `paths.recording` or `paths.config` fields, when loaded by DeviceConfigViewModel, the resulting pathConfig SHALL NOT contain `recording` or `config` keys.

**Validates: Requirements 2.2**

### Property 4: Camera recording_path round-trip consistency

*For any* camera configuration with a `recording_path` field, when loaded and then saved, the camera's `recording_path` value SHALL be preserved exactly.

**Validates: Requirements 4.1, 4.4**

### Property 5: Camera config validation accepts valid recording_path

*For any* camera configuration, validation SHALL pass if `recording_path` is either a non-empty valid path string or an empty string.

**Validates: Requirements 8.3**

## Error Handling

| 场景 | 处理方式 |
|------|----------|
| paths.logs 为空 | 使用 QStandardPaths::AppDataLocation + "/logs" |
| paths.database 为空 | 使用 QStandardPaths::AppDataLocation |
| paths.model 为空 | 使用默认 qrc 资源路径 |
| camera.recording_path 为空 | 使用 "/tmp/recordings/cam{id}" |
| 配置文件包含废弃字段 | 加载时忽略，保存时不写入 |

## Testing Strategy

### 单元测试

1. DeviceConfigViewModel 测试
   - 测试 loadConfigFromManager() 正确解析新路径结构
   - 测试 saveConfig() 不写入废弃字段
   - 测试 setPathConfig() 只接受 model、logs、database

2. 配置验证测试
   - 测试相机配置验证接受有效的 recording_path
   - 测试路径配置验证

### 属性测试

使用 Qt Test 框架进行属性测试，每个属性测试运行至少 100 次迭代。

测试文件：`tests/config/ConfigCleanupPropertyTests.cpp`

属性测试标注格式：
```cpp
// **Feature: config-cleanup, Property 1: Deprecated fields exclusion on save**
// **Validates: Requirements 1.1, 1.4**
void testDeprecatedFieldsExclusionOnSave();
```

### 集成测试

1. 配置加载-保存完整流程测试
2. GeneralSettings UI 与 DeviceConfigViewModel 交互测试
3. 数据库路径配置与 Repository 初始化测试
