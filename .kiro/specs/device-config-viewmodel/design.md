# DeviceConfigViewModel Design Document

## Overview

本设计文档定义了设备配置 ViewModel（DeviceConfigViewModel）的架构设计。该 ViewModel 负责统一管理所有设备配置的读取、修改和热加载功能，为操作界面、参数设置界面和其他 ViewModel（如 ManualControlViewModel）提供配置访问接口。

**设计目标：**
- 继承 `BaseViewModel` 基类，符合 MVVM 架构规范
- 提供统一的配置读取接口（电机、油缸、手柄、相机）
- 支持配置修改和验证
- 支持配置保存和热加载（保存后自动同步到各服务）
- 与 `ConfigurationManager` 协作管理配置

## Architecture

```
┌─────────────────────────────────────────────────────────────────────────┐
│                           QML 界面                                       │
│  ┌─────────────────┐  ┌─────────────────┐  ┌─────────────────┐        │
│  │ OperationView   │  │ ParameterView   │  │ DeviceConfigView│        │
│  │ (读取配置)       │  │ (修改配置)       │  │ (开发者测试)     │        │
│  └─────────────────┘  └─────────────────┘  └─────────────────┘        │
│           │                   │                   │                    │
│           └───────────────────┼───────────────────┘                    │
│                               ▼                                        │
│                    ┌─────────────────────────┐                         │
│                    │  DeviceConfigViewModel  │                         │
│                    │  ┌───────────────────┐  │                         │
│                    │  │ motorConfigs      │  │                         │
│                    │  │ cylinderConfigs   │  │                         │
│                    │  │ joystickConfigs   │  │                         │
│                    │  │ cameraConfigs     │  │                         │
│                    │  │ getXxxConfig()    │  │                         │
│                    │  │ setXxxConfig()    │  │                         │
│                    │  │ saveConfig()      │  │                         │
│                    │  └───────────────────┘  │                         │
│                    └─────────────────────────┘                         │
│                               │                                        │
│                    ┌──────────┼──────────┐                             │
│                    │          │          │                             │
│                    ▼          ▼          ▼                             │
│  ┌─────────────────┐  ┌─────────────────┐  ┌─────────────────┐        │
│  │ManualControlVM  │  │ AutoModeVM      │  │ 其他 ViewModel   │        │
│  │ (获取电机配置)   │  │ (获取配置)       │  │                 │        │
│  └─────────────────┘  └─────────────────┘  └─────────────────┘        │
│                                                                         │
└─────────────────────────────────────────────────────────────────────────┘
                                    │
                                    │ 依赖
                                    ▼
┌─────────────────────────────────────────────────────────────────────────┐
│                    ConfigurationManager                                  │
│  ┌──────────────────────────────────────────────────────────────────┐  │
│  │ loadDeviceConfig()  saveDeviceConfig()  getDeviceConfig()        │  │
│  └──────────────────────────────────────────────────────────────────┘  │
│                               │                                        │
│                               │ CONFIG_RELOADED 事件                   │
│                               ▼                                        │
│  ┌──────────────┐  ┌──────────────┐  ┌──────────────┐  ┌────────────┐ │
│  │ MotorService │  │CylinderService│  │JoystickService│  │CameraService│ │
│  │ (自动更新)    │  │ (自动更新)    │  │ (自动更新)    │  │ (自动更新)  │ │
│  └──────────────┘  └──────────────┘  └──────────────┘  └────────────┘ │
└─────────────────────────────────────────────────────────────────────────┘
```

### 继承层次

```
QObject
  └── BaseViewModel
        └── DeviceConfigViewModel    # 设备配置 ViewModel
```

### 数据流

```
配置修改流程:
    QML 调用 setMotorConfig(motorId, config)
        │
        ▼
    DeviceConfigViewModel 验证配置
        │
        ├── 验证失败 → 设置错误消息，返回 false
        │
        └── 验证成功 → 更新内存中的配置
                │
                ▼
    QML 调用 saveConfig()
        │
        ▼
    DeviceConfigViewModel 调用 ConfigurationManager.saveDeviceConfig()
        │
        ▼
    ConfigurationManager 保存到文件
        │
        ▼
    DeviceConfigViewModel 发布 CONFIG_RELOADED 事件
        │
        ▼
    各服务（MotorService 等）响应事件，重新加载配置
```

## Components and Interfaces

### DeviceConfigViewModel

继承 `BaseViewModel`，提供配置管理功能。

```cpp
class DeviceConfigViewModel : public BaseViewModel
{
    Q_OBJECT
    
    // ========== 配置列表属性 ==========
    Q_PROPERTY(QVariantList motorConfigs READ motorConfigs NOTIFY motorConfigsChanged)
    Q_PROPERTY(QVariantList cylinderConfigs READ cylinderConfigs NOTIFY cylinderConfigsChanged)
    Q_PROPERTY(QVariantList joystickConfigs READ joystickConfigs NOTIFY joystickConfigsChanged)
    Q_PROPERTY(QVariantList cameraConfigs READ cameraConfigs NOTIFY cameraConfigsChanged)
    
    // ========== 状态属性 ==========
    Q_PROPERTY(bool hasUnsavedChanges READ hasUnsavedChanges NOTIFY hasUnsavedChangesChanged)
    
public:
    explicit DeviceConfigViewModel(QObject* parent = nullptr);
    ~DeviceConfigViewModel() override;
    
    // ========== 依赖注入 ==========
    void setConfigurationManager(ConfigurationManager* manager);
    void setEventBus(IEventBus* bus);
    
    // ========== 重写基类方法 ==========
    void initialize() override;
    void cleanup() override;
    
    // ========== 配置读取 ==========
    Q_INVOKABLE QVariantMap getMotorConfig(int motorId) const;
    Q_INVOKABLE QVariantMap getCylinderConfig(int cylinderId) const;
    Q_INVOKABLE QVariantMap getJoystickConfig(int joystickId) const;
    Q_INVOKABLE QVariantMap getCameraConfig(int cameraId) const;
    
    // ========== 配置列表访问器 ==========
    QVariantList motorConfigs() const;
    QVariantList cylinderConfigs() const;
    QVariantList joystickConfigs() const;
    QVariantList cameraConfigs() const;
    
    // ========== 配置修改 ==========
    Q_INVOKABLE bool setMotorConfig(int motorId, const QVariantMap& config);
    Q_INVOKABLE bool setCylinderConfig(int cylinderId, const QVariantMap& config);
    Q_INVOKABLE bool setJoystickConfig(int joystickId, const QVariantMap& config);
    Q_INVOKABLE bool setCameraConfig(int cameraId, const QVariantMap& config);
    
    // ========== 配置保存 ==========
    Q_INVOKABLE bool saveConfig();
    Q_INVOKABLE void reloadConfig();
    Q_INVOKABLE void discardChanges();
    
    // ========== 状态查询 ==========
    bool hasUnsavedChanges() const;
    
signals:
    // ========== 配置变化信号 ==========
    void motorConfigsChanged();
    void cylinderConfigsChanged();
    void joystickConfigsChanged();
    void cameraConfigsChanged();
    void motorConfigChanged(int motorId);
    void cylinderConfigChanged(int cylinderId);
    void joystickConfigChanged(int joystickId);
    void cameraConfigChanged(int cameraId);
    
    // ========== 状态信号 ==========
    void hasUnsavedChangesChanged();
    void configSaved();
    void configReloaded();
    
private:
    // ========== 配置验证 ==========
    bool validateMotorConfig(const QVariantMap& config, QString& errorMsg) const;
    bool validateCylinderConfig(const QVariantMap& config, QString& errorMsg) const;
    bool validateJoystickConfig(const QVariantMap& config, QString& errorMsg) const;
    bool validateCameraConfig(const QVariantMap& config, QString& errorMsg) const;
    
    // ========== 内部方法 ==========
    void loadConfigFromManager();
    void setHasUnsavedChanges(bool hasChanges);
    void publishConfigReloadedEvent();
    
    // ========== 依赖对象 ==========
    ConfigurationManager* m_configManager = nullptr;
    IEventBus* m_eventBus = nullptr;
    
    // ========== 配置缓存 ==========
    QVariantList m_motorConfigs;
    QVariantList m_cylinderConfigs;
    QVariantList m_joystickConfigs;
    QVariantList m_cameraConfigs;
    
    // ========== 状态 ==========
    bool m_hasUnsavedChanges = false;
};
```

## Data Models

### 电机配置对象 (QVariantMap)

```json
{
    "device_id": 1,
    "id": "motor1",
    "control_mode": 0,
    "speed_value": 0,
    "position_value": 0,
    "torque_value": 0,
    "max_speed": 20,
    "min_speed": -20,
    "max_position": 1000,
    "min_position": -1000,
    "max_torque": 100,
    "max_temperature": 60
}
```

### 油缸配置对象 (QVariantMap)

```json
{
    "device_id": 1,
    "id": "Cylinder_1",
    "has_position_sensor": true,
    "max_position": 150.0,
    "min_position": 0.0,
    "safety_margin": 5.0
}
```

### 手柄配置对象 (QVariantMap)

```json
{
    "id": 0,
    "name": "左手柄",
    "control_type": "motor",
    "usb_port": "3-2",
    "button_mappings": {
        "0": { "device_id": 1, "use_fixed": true },
        "1": { "motor_id": 2, "use_fixed": true }
    }
}
```

### 相机配置对象 (QVariantMap)

```json
{
    "camera_id": 1,
    "id": "cam01",
    "name": "相机1",
    "ip": "192.168.144.26",
    "port": 37260,
    "rtsp_url": "rtsp://192.168.144.26:8554/main.264",
    "resolution": "1920x1080",
    "frameRate": 25,
    "panSpeed": 50,
    "tiltSpeed": 50
}
```

## Correctness Properties

*A property is a characteristic or behavior that should hold true across all valid executions of a system-essentially, a formal statement about what the system should do. Properties serve as the bridge between human-readable specifications and machine-verifiable correctness guarantees.*

### Property 1: 配置读取一致性

*For any* 有效的设备ID，`getXxxConfig(deviceId)` 返回的配置应该与 `xxxConfigs` 列表中对应索引的配置相同。

**Validates: Requirements 1.1, 2.1, 3.1, 4.1**

### Property 2: 配置修改后读取一致性

*For any* 有效的配置修改，调用 `setXxxConfig(deviceId, config)` 后，`getXxxConfig(deviceId)` 应该返回修改后的配置。

**Validates: Requirements 5.1, 5.2, 5.3, 5.4**

### Property 3: 配置验证 - 控制模式范围

*For any* 电机配置，如果 `control_mode` 不在 0-2 范围内，`setMotorConfig()` 应该返回 false 并设置错误消息。

**Validates: Requirements 7.1**

### Property 4: 配置验证 - 速度值范围

*For any* 电机配置，如果 `speed_value` 超出 `min_speed` 到 `max_speed` 范围，`setMotorConfig()` 应该返回 false 并设置错误消息。

**Validates: Requirements 7.2**

### Property 5: 配置验证 - 位置范围

*For any* 油缸配置，如果 `min_position` 大于 `max_position`，`setCylinderConfig()` 应该返回 false 并设置错误消息。

**Validates: Requirements 7.3**

### Property 6: 未保存更改标记

*For any* 配置修改操作，`hasUnsavedChanges` 应该变为 true；调用 `saveConfig()` 或 `discardChanges()` 后应该变为 false。

**Validates: Requirements 5.5, 6.1**

### Property 7: 保存后热加载

*For any* 成功的 `saveConfig()` 调用，应该发布 `CONFIG_RELOADED` 事件。

**Validates: Requirements 6.2, 6.3**

## Error Handling

| 错误场景 | 处理方式 |
|---------|---------|
| ConfigurationManager 未注入 | `initialize()` 失败，设置错误消息 |
| 无效设备ID | `getXxxConfig()` 返回空 QVariantMap |
| 配置验证失败 | `setXxxConfig()` 返回 false，设置错误消息 |
| 保存失败 | `saveConfig()` 返回 false，设置错误消息，发出 operationFailed 信号 |
| 配置文件不存在 | 使用默认配置，记录警告日志 |

## Testing Strategy

### 单元测试

使用 Qt Test 框架：

1. **配置读取测试**：验证 getXxxConfig() 返回正确的配置
2. **配置修改测试**：验证 setXxxConfig() 正确更新配置
3. **配置验证测试**：验证无效配置被拒绝
4. **信号测试**：验证配置变化时信号正确发出

### 属性测试（Property-Based Testing）

使用 RapidCheck 库：

1. **配置读取一致性**：生成随机设备ID，验证读取一致性
2. **配置修改后读取一致性**：生成随机配置，验证修改后读取
3. **配置验证**：生成随机无效配置，验证被拒绝

**测试框架配置：**
- 每个属性测试运行至少 100 次迭代
- 使用 `rc::gen::inRange<int>(1, 6)` 生成电机/油缸ID
- 使用 `rc::gen::inRange<int>(0, 2)` 生成控制模式

**测试标注格式：**
- 每个属性测试必须标注：`**Feature: device-config-viewmodel, Property {number}: {property_text}**`

## File Structure

```
src/viewmodels/configuration/
├── DeviceConfigViewModel.h     # 设备配置 ViewModel 头文件
└── DeviceConfigViewModel.cpp   # 设备配置 ViewModel 实现
```

## Integration Notes

### 与 ConfigurationManager 的协作

```cpp
void DeviceConfigViewModel::setConfigurationManager(ConfigurationManager* manager) {
    m_configManager = manager;
}

void DeviceConfigViewModel::initialize() {
    BaseViewModel::initialize();
    
    if (!m_configManager) {
        setErrorMessage("ConfigurationManager 未注入");
        return;
    }
    
    // 从 ConfigurationManager 加载配置
    loadConfigFromManager();
    
    setInitialized(true);
}

void DeviceConfigViewModel::loadConfigFromManager() {
    QJsonObject config = m_configManager->getDeviceConfig();
    
    // 解析电机配置
    QJsonObject motors = config["motors"].toObject();
    m_motorConfigs.clear();
    for (const QString& key : motors.keys()) {
        m_motorConfigs.append(motors[key].toObject().toVariantMap());
    }
    
    // 解析其他配置...
}

bool DeviceConfigViewModel::saveConfig() {
    // 构建配置 JSON
    QJsonObject config;
    // ... 构建配置 ...
    
    // 保存到文件
    if (!m_configManager->saveDeviceConfig(config)) {
        setErrorMessage("保存配置失败");
        emit operationFailed("保存配置失败");
        return false;
    }
    
    // 发布配置重载事件
    publishConfigReloadedEvent();
    
    setHasUnsavedChanges(false);
    emit configSaved();
    emit operationSucceeded("配置已保存");
    return true;
}

void DeviceConfigViewModel::publishConfigReloadedEvent() {
    if (m_eventBus) {
        auto event = std::make_shared<ConfigReloadedEvent>();
        m_eventBus->publish(event);
    }
}
```

### 与 ViewModelFactory 的集成

```cpp
DeviceConfigViewModel* ViewModelFactory::createDeviceConfigViewModel(QQmlApplicationEngine* engine) {
    auto* vm = new DeviceConfigViewModel(this);
    
    // 注入依赖
    vm->setConfigurationManager(m_container->resolve<ConfigurationManager>());
    vm->setEventBus(m_container->resolve<IEventBus>());
    
    // 初始化
    vm->initialize();
    
    // 注册到 QML
    registerToQmlContext(engine, "deviceConfigViewModel", vm);
    trackViewModel(vm);
    
    return vm;
}
```

### QML 使用示例

```qml
// 读取配置
Text {
    text: "电机1控制模式: " + deviceConfigViewModel.getMotorConfig(1).control_mode
}

// 修改配置
Button {
    text: "设置速度值"
    onClicked: {
        var config = deviceConfigViewModel.getMotorConfig(1)
        config.speed_value = 10
        if (!deviceConfigViewModel.setMotorConfig(1, config)) {
            console.log("设置失败: " + deviceConfigViewModel.errorMessage)
        }
    }
}

// 保存配置
Button {
    text: "保存"
    enabled: deviceConfigViewModel.hasUnsavedChanges
    onClicked: {
        if (deviceConfigViewModel.saveConfig()) {
            console.log("配置已保存并热加载")
        }
    }
}
```
