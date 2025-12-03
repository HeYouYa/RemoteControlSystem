# Design Document: Settings Integration

## Overview

本设计文档描述参数设置集成功能的实现方案。该功能实现配置热加载机制，使设置界面中的参数修改能够实时生效，同时重构 ManualModeViewModel 以使用正确的架构依赖。

主要功能：
1. **配置热加载**: 通过 EventBus 发布 CONFIG_RELOADED 事件，通知各服务更新配置
2. **ManualModeViewModel 重构**: 使用 MotorsViewModel、CylindersViewModel、JoysticksViewModel 替代测试用 ViewModel
3. **ViewModel 方法扩展**: 为 MotorsViewModel 添加 getMotorParams，为 JoysticksViewModel 添加 getButtonMapping

## Architecture

### 现有架构

```
┌─────────────────────────────────────────────────────────────────┐
│                        Settings UI Layer                         │
├─────────────────────────────────────────────────────────────────┤
│  GeneralSettings.qml          ManualSettings.qml                │
│         │                            │                          │
│         ▼                            ▼                          │
│  DeviceConfigViewModel ◄─────────────┘                          │
│         │                                                       │
│         ▼                                                       │
│  ConfigurationManager ──► device_config.json                    │
└─────────────────────────────────────────────────────────────────┘

┌─────────────────────────────────────────────────────────────────┐
│                    ManualModeViewModel (当前)                    │
├─────────────────────────────────────────────────────────────────┤
│  依赖:                                                          │
│  - JoystickViewModel (不存在!)                                  │
│  - MotorTestViewModel (测试用)                                  │
│  - CylinderTestViewModel (测试用)                               │
│  - JoystickService (直接依赖服务)                               │
└─────────────────────────────────────────────────────────────────┘
```

### 目标架构

```
┌─────────────────────────────────────────────────────────────────┐
│                        Settings UI Layer                         │
├─────────────────────────────────────────────────────────────────┤
│  GeneralSettings.qml          ManualSettings.qml                │
│         │                            │                          │
│         ▼                            ▼                          │
│  DeviceConfigViewModel ◄─────────────┘                          │
│         │                                                       │
│         ├──► saveConfig() ──► ConfigurationManager              │
│         │                            │                          │
│         └──► publishConfigReloadedEvent() ──► EventBus          │
│                                              │                  │
│              ┌───────────────────────────────┼──────────────┐   │
│              ▼                               ▼              ▼   │
│         MotorService              JoystickService    CylinderService
│              │                               │              │   │
│              └──► reloadMotorConfigs()       │              │   │
│                                              │              │   │
└─────────────────────────────────────────────────────────────────┘

┌─────────────────────────────────────────────────────────────────┐
│              ManualModeViewModel (重构后)                        │
│              位置: src/viewmodels/operation/                     │
├─────────────────────────────────────────────────────────────────┤
│  依赖:                                                          │
│  - MotorsViewModel (电机控制 + getMotorParams)                  │
│  - CylindersViewModel (油缸控制)                                │
│  - JoysticksViewModel (手柄事件 + getButtonMapping)             │
│                                                                 │
│  信号连接:                                                       │
│  - JoysticksViewModel::buttonPressed → handleButtonPress        │
│  - JoysticksViewModel::buttonReleased → handleButtonRelease     │
│  - JoysticksViewModel::axisChanged → handleAxisChange           │
└─────────────────────────────────────────────────────────────────┘
```

### 事件流程

```
┌──────────────┐    ┌─────────────────────┐    ┌──────────────┐
│ Settings UI  │───►│ DeviceConfigViewModel│───►│ EventBus     │
│ (保存配置)    │    │ (saveConfig)         │    │              │
└──────────────┘    └─────────────────────┘    └──────┬───────┘
                                                      │
                    ┌─────────────────────────────────┼─────────────────────────────────┐
                    │                                 │                                 │
                    ▼                                 ▼                                 ▼
            ┌──────────────┐                 ┌──────────────┐                 ┌──────────────┐
            │ MotorService │                 │JoystickService│                │CylinderService│
            │ (更新参数)    │                 │ (更新映射)    │                 │ (更新参数)    │
            └──────────────┘                 └──────────────┘                 └──────────────┘
```

## Components and Interfaces

### 1. CONFIG_RELOADED 事件定义

```cpp
// src/events/ConfigEvents.h
namespace RCS {

/**
 * @brief 配置类型枚举
 */
enum class ConfigType {
    Motor,      // 电机配置
    Cylinder,   // 油缸配置
    Joystick,   // 手柄配置
    SerialPort, // 串口配置
    Path        // 路径配置
};

/**
 * @brief 配置重载事件数据
 */
struct ConfigReloadedEventData {
    ConfigType configType;      // 配置类型
    QVariantMap configData;     // 配置数据
};

} // namespace RCS
```

### 2. DeviceConfigViewModel 扩展

```cpp
// 在 saveConfig() 方法中添加事件发布
bool DeviceConfigViewModel::saveConfig() {
    // 1. 保存配置到文件
    bool success = m_configManager->saveConfig();
    
    if (success) {
        // 2. 发布配置重载事件
        publishConfigReloadedEvent();
    }
    
    return success;
}

void DeviceConfigViewModel::publishConfigReloadedEvent() {
    if (!m_eventBus) return;
    
    // 发布电机配置事件
    QVariantMap motorEvent;
    motorEvent["type"] = "CONFIG_RELOADED";
    motorEvent["configType"] = static_cast<int>(ConfigType::Motor);
    motorEvent["data"] = m_motorConfigs;
    m_eventBus->publish("config.reloaded.motor", motorEvent);
    
    // 发布油缸配置事件
    QVariantMap cylinderEvent;
    cylinderEvent["type"] = "CONFIG_RELOADED";
    cylinderEvent["configType"] = static_cast<int>(ConfigType::Cylinder);
    cylinderEvent["data"] = m_cylinderConfigs;
    m_eventBus->publish("config.reloaded.cylinder", cylinderEvent);
    
    // 发布手柄配置事件
    QVariantMap joystickEvent;
    joystickEvent["type"] = "CONFIG_RELOADED";
    joystickEvent["configType"] = static_cast<int>(ConfigType::Joystick);
    joystickEvent["data"] = m_joystickConfigs;
    m_eventBus->publish("config.reloaded.joystick", joystickEvent);
}
```

### 3. MotorsViewModel 扩展

```cpp
// src/viewmodels/devices/MotorsViewModel.h
class MotorsViewModel : public BaseMultiDeviceViewModel {
    // ... 现有代码 ...
    
public:
    /**
     * @brief 获取电机参数
     * @param motorId 电机ID (1-6)
     * @return 电机参数结构
     */
    Q_INVOKABLE MotorParams getMotorParams(int motorId) const;
};

// src/viewmodels/devices/MotorsViewModel.cpp
MotorParams MotorsViewModel::getMotorParams(int motorId) const {
    if (!isValidMotorId(motorId) || !m_motorService) {
        return MotorParams();  // 返回默认值，motorId = 0
    }
    return m_motorService->getMotorParams(static_cast<quint8>(motorId));
}
```

### 4. JoysticksViewModel 扩展

**设计决策分析：配置获取来源**

| 方案 | 来源 | 优点 | 缺点 |
|------|------|------|------|
| A | 设备 ViewModel (MotorsViewModel, JoysticksViewModel) | 1. 数据与服务状态一致<br>2. 热加载后自动更新<br>3. 符合分层架构 | 1. 需要添加新方法<br>2. 依赖服务层 |
| B | DeviceConfigViewModel | 1. 已有接口<br>2. 直接访问配置 | 1. 可能与服务状态不一致<br>2. 热加载后需要手动刷新<br>3. 跨层依赖 |

**选择方案 A**：从设备 ViewModel 获取配置，原因：
1. 保证数据一致性：服务热加载后，ViewModel 返回的数据自动更新
2. 符合架构规范：ManualModeViewModel 只依赖同层的设备 ViewModel
3. 职责清晰：DeviceConfigViewModel 负责配置编辑，设备 ViewModel 负责运行时状态

**JoysticksViewModel 已有方法分析：**
- `getButtonMappingsForJoystick(int joystickIndex)` - 返回 QVariantList，用于 QML 显示
- 需要添加 `getButtonMapping(int joystickId, int button)` - 返回 DeviceMapping，用于 C++ 控制逻辑

```cpp
// src/viewmodels/devices/JoysticksViewModel.h
class JoysticksViewModel : public BaseMultiDeviceViewModel {
    // ... 现有代码 ...
    
public:
    /**
     * @brief 获取单个按钮的映射配置（用于 C++ 控制逻辑）
     * @param joystickId 手柄ID (0=左, 1=右)
     * @param button 按钮编号
     * @return 设备映射配置结构体
     * @note 与 getButtonMappingsForJoystick 不同，此方法返回原生结构体而非 QVariantList
     */
    DeviceMapping getButtonMapping(int joystickId, int button) const;
};

// src/viewmodels/devices/JoysticksViewModel.cpp
DeviceMapping JoysticksViewModel::getButtonMapping(int joystickId, int button) const {
    if (!m_joystickService) {
        return DeviceMapping();  // 返回默认值，targetId = 0
    }
    return m_joystickService->getButtonMapping(joystickId, button);
}
```

### 5. ManualModeViewModel 重构

**控制逻辑分析：**

| 设备类型 | 控制方式 | 是否需要参数 | 说明 |
|----------|----------|--------------|------|
| 电机 | 比例控制 | ✅ 需要 | 根据 max_speed/max_position/max_torque 计算控制值 |
| 油缸 | 开关控制 | ❌ 不需要 | 简单的伸出/缩回/停止，无需参数计算 |

**结论：**
- `MotorsViewModel` 需要添加 `getMotorParams()` 方法
- `CylindersViewModel` 不需要添加参数获取方法（油缸是开关控制）

```cpp
// src/viewmodels/operation/ManualModeViewModel.h
class ManualModeViewModel : public QObject {
    Q_OBJECT
    
public:
    // 依赖注入 - 使用设备 ViewModel
    void setMotorsViewModel(MotorsViewModel* vm);
    void setCylindersViewModel(CylindersViewModel* vm);
    void setJoysticksViewModel(JoysticksViewModel* vm);
    
private:
    // 依赖对象 - 替换测试 ViewModel
    MotorsViewModel* m_motorsViewModel;
    CylindersViewModel* m_cylindersViewModel;
    JoysticksViewModel* m_joysticksViewModel;
    
    // 控制方法
    void controlMotor(const DeviceMapping& mapping, double value);
    void controlCylinder(const DeviceMapping& mapping, int buttonState);  // 无需参数
    qint16 calculateControlValue(const DeviceMapping& mapping, double inputValue, const MotorParams& params);
};

// src/viewmodels/operation/ManualModeViewModel.cpp
void ManualModeViewModel::controlMotor(const DeviceMapping& mapping, double value) {
    if (!m_motorsViewModel) return;
    
    // 从 MotorsViewModel 获取电机参数
    MotorParams params = m_motorsViewModel->getMotorParams(mapping.targetId);
    if (params.motorId == 0) {
        qCWarning(manualModeViewModel) << "电机" << mapping.targetId << "未注册";
        return;
    }
    
    // 计算控制值
    qint16 controlValue = calculateControlValue(mapping, value, params);
    
    // 通过 MotorsViewModel 控制电机
    if (controlValue == 0) {
        m_motorsViewModel->stopMotor(mapping.targetId);
    } else {
        switch (params.controlType) {
            case MotorControlType::Speed:
                m_motorsViewModel->setMotorSpeed(mapping.targetId, controlValue);
                break;
            case MotorControlType::Position:
                m_motorsViewModel->setMotorPosition(mapping.targetId, controlValue);
                break;
            case MotorControlType::Torque:
                m_motorsViewModel->setMotorTorque(mapping.targetId, controlValue);
                break;
        }
    }
}

void ManualModeViewModel::handleButtonPress(int joystickId, int button) {
    if (!m_joysticksViewModel) return;
    
    // 从 JoysticksViewModel 获取按钮映射
    DeviceMapping mapping = m_joysticksViewModel->getButtonMapping(joystickId, button);
    
    if (mapping.targetId == 0) {
        qCDebug(manualModeViewModel) << "按钮没有映射";
        return;
    }
    
    // 根据映射类型控制设备
    if (mapping.targetType == DeviceMapping::Motor) {
        controlMotor(mapping, 1.0);
    } else if (mapping.targetType == DeviceMapping::Cylinder) {
        controlCylinder(mapping, 1);
    }
}

void ManualModeViewModel::connectJoystickSignals() {
    if (!m_joysticksViewModel) return;
    
    // 连接 JoysticksViewModel 的信号
    connect(m_joysticksViewModel, &JoysticksViewModel::buttonPressed,
            this, &ManualModeViewModel::onJoystickButtonPressed);
    connect(m_joysticksViewModel, &JoysticksViewModel::buttonReleased,
            this, &ManualModeViewModel::onJoystickButtonReleased);
    connect(m_joysticksViewModel, &JoysticksViewModel::axisChanged,
            this, &ManualModeViewModel::onJoystickAxisChanged);
}
```

### 6. MotorService 配置热加载

```cpp
// src/services/device/MotorService.cpp
bool MotorService::reloadMotorConfigs() {
    // 从 ConfigurationManager 重新加载配置
    auto configManager = ServiceLocator::get<ConfigurationManager>();
    if (!configManager) {
        qCWarning(motorService) << "ConfigurationManager not available";
        return false;
    }
    
    QMutexLocker locker(&m_mutex);
    
    // 更新所有已注册电机的参数
    for (auto it = m_motors.begin(); it != m_motors.end(); ++it) {
        quint8 motorId = it.key();
        QString motorKey = QString("motor%1").arg(motorId);
        
        QVariantMap motorConfig = configManager->getMotorConfig(motorKey);
        if (!motorConfig.isEmpty()) {
            MotorParams& params = it.value().params;
            params.maxSpeed = motorConfig.value("max_speed", params.maxSpeed).toInt();
            params.minSpeed = motorConfig.value("min_speed", params.minSpeed).toInt();
            params.maxPosition = motorConfig.value("max_position", params.maxPosition).toInt();
            params.minPosition = motorConfig.value("min_position", params.minPosition).toInt();
            params.maxTorque = motorConfig.value("max_torque", params.maxTorque).toInt();
            params.maxTemperature = motorConfig.value("max_temperature", params.maxTemperature).toInt();
            params.controlType = static_cast<MotorControlType>(
                motorConfig.value("control_mode", static_cast<int>(params.controlType)).toInt()
            );
            
            qCInfo(motorService) << "电机" << motorId << "参数已更新";
        }
    }
    
    return true;
}

// 订阅配置重载事件
void MotorService::subscribeToConfigEvents() {
    if (m_eventBus) {
        m_eventBus->subscribe("config.reloaded.motor", [this](const QVariantMap& event) {
            reloadMotorConfigs();
        });
    }
}
```

## Data Models

### MotorParams 结构

```cpp
struct MotorParams {
    quint8 motorId = 0;                           // 电机ID
    MotorControlType controlType = MotorControlType::Speed;  // 控制类型
    qint16 maxSpeed = 20;                         // 最大速度
    qint16 minSpeed = -20;                        // 最小速度
    qint32 maxPosition = 1000;                    // 最大位置
    qint32 minPosition = -1000;                   // 最小位置
    quint8 maxTorque = 100;                       // 最大力矩
    qint8 maxTemperature = 60;                    // 最大温度
};
```

### DeviceMapping 结构

```cpp
struct DeviceMapping {
    enum TargetType { Motor, Cylinder, All };
    enum Action { Forward, Reverse, Extend, Retract, Stop };
    
    TargetType targetType = Motor;    // 目标类型
    int targetId = 0;                 // 目标ID (0 表示未映射)
    bool useFixed = true;             // 是否使用固定值
    Action action = Forward;          // 动作
    int controlAxis = -1;             // 控制轴 (-1=无)
};
```

## Correctness Properties

*A property is a characteristic or behavior that should hold true across all valid executions of a system-essentially, a formal statement about what the system should do. Properties serve as the bridge between human-readable specifications and machine-verifiable correctness guarantees.*


### Property 1: Configuration save triggers event publication

*For any* configuration save operation in DeviceConfigViewModel, when saveConfig() succeeds, the system should publish CONFIG_RELOADED events through the EventBus for each modified configuration type.

**Validates: Requirements 1.1, 2.1, 3.1, 4.1, 10.1**

### Property 2: Motor parameter hot reload consistency

*For any* motor configuration update, when MotorService receives a CONFIG_RELOADED event, the motor parameters (max_speed, min_speed, max_position, min_position, max_torque, max_temperature, control_mode) should be updated to match the new configuration values.

**Validates: Requirements 1.2, 1.3**

### Property 3: Cylinder parameter hot reload consistency

*For any* cylinder configuration update, when CylinderService receives a CONFIG_RELOADED event, the cylinder parameters (max_position, min_position, has_position_sensor) should be updated to match the new configuration values.

**Validates: Requirements 2.2, 2.3**

### Property 4: Joystick mapping hot reload consistency

*For any* joystick configuration update, when JoystickService receives a CONFIG_RELOADED event, the button mappings (target, action, control_axis, use_fixed) and joystick parameters (deadzone, long_press_time, require_long_press) should be updated to match the new configuration values.

**Validates: Requirements 3.2, 3.3, 3.4**

### Property 5: MotorsViewModel getMotorParams returns correct data

*For any* valid motor ID (1-6), when getMotorParams is called on MotorsViewModel, the returned MotorParams should contain the same values as stored in MotorService for that motor.

**Validates: Requirements 7.1, 7.2**

### Property 6: JoysticksViewModel getButtonMapping returns correct data

*For any* valid joystick ID and button number, when getButtonMapping is called on JoysticksViewModel, the returned DeviceMapping should contain the same values as stored in JoystickService for that button.

**Validates: Requirements 8.1, 8.2**

### Property 7: ManualModeViewModel control routing correctness

*For any* joystick button press event with a valid mapping, when ManualModeViewModel handles the event, it should route the control command to the correct ViewModel (MotorsViewModel for motor targets, CylindersViewModel for cylinder targets).

**Validates: Requirements 6.5**

### Property 8: Motor control value calculation correctness

*For any* joystick axis input value and motor parameters, when ManualModeViewModel calculates the control value, the result should be scaled according to the motor's max_speed (for speed mode), max_position (for position mode), or max_torque (for torque mode).

**Validates: Requirements 9.3, 9.4**

### Property 9: Configuration event contains correct data

*For any* CONFIG_RELOADED event published, the event should contain the configuration type identifier and the complete updated configuration data for that type.

**Validates: Requirements 10.2**

### Property 10: Service event filtering correctness

*For any* service subscribed to CONFIG_RELOADED events, the service should only process events that match its configuration type (MotorService processes motor events, JoystickService processes joystick events, etc.).

**Validates: Requirements 10.3**

## Error Handling

1. **配置加载失败**: 如果配置文件读取失败，保持当前参数值不变，记录错误日志
2. **无效电机ID**: getMotorParams 返回默认 MotorParams（motorId = 0）
3. **无效按钮映射**: getButtonMapping 返回默认 DeviceMapping（targetId = 0）
4. **服务未注入**: ViewModel 方法检查服务是否为 null，返回默认值或跳过操作
5. **事件发布失败**: 记录错误日志，不影响配置保存结果

## Testing Strategy

### 单元测试

1. **DeviceConfigViewModel 测试**
   - 测试 saveConfig() 成功后发布事件
   - 测试配置数据正确传递到事件

2. **MotorsViewModel 测试**
   - 测试 getMotorParams() 返回正确数据
   - 测试无效 motorId 返回默认值

3. **JoysticksViewModel 测试**
   - 测试 getButtonMapping() 返回正确数据
   - 测试未映射按钮返回默认值

4. **ManualModeViewModel 测试**
   - 测试依赖注入正确
   - 测试信号连接正确
   - 测试控制路由正确

### 属性测试 (Property-Based Testing)

使用 Qt Test 框架进行属性测试，每个测试运行至少 100 次迭代：

1. **Property 1 测试**: 生成随机配置数据，保存后验证事件发布
   - **Feature: settings-integration, Property 1: Configuration save triggers event publication**

2. **Property 2 测试**: 生成随机电机参数，发布事件后验证 MotorService 状态
   - **Feature: settings-integration, Property 2: Motor parameter hot reload consistency**

3. **Property 5 测试**: 生成随机电机ID，验证 getMotorParams 返回值与 MotorService 一致
   - **Feature: settings-integration, Property 5: MotorsViewModel getMotorParams returns correct data**

4. **Property 6 测试**: 生成随机手柄ID和按钮号，验证 getButtonMapping 返回值与 JoystickService 一致
   - **Feature: settings-integration, Property 6: JoysticksViewModel getButtonMapping returns correct data**

5. **Property 7 测试**: 生成随机按钮映射，验证控制命令路由到正确的 ViewModel
   - **Feature: settings-integration, Property 7: ManualModeViewModel control routing correctness**

6. **Property 8 测试**: 生成随机轴输入值和电机参数，验证控制值计算正确
   - **Feature: settings-integration, Property 8: Motor control value calculation correctness**

### 集成测试

1. **端到端配置热加载测试**
   - 修改配置 → 保存 → 验证服务参数更新

2. **手动模式控制测试**
   - 模拟手柄输入 → 验证设备控制命令正确

