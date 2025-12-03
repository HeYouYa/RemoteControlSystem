# ManualControlViewModel Design Document

## Overview

本设计文档定义了手动控制 ViewModel（ManualControlViewModel）的架构设计。该 ViewModel 负责操作界面中手动模式下的手柄控制逻辑，将手柄输入事件转换为设备（电机、油缸）控制指令。

**设计目标：**
- 继承 `BaseViewModel` 基类，符合 MVVM 架构规范
- 与 `OperationViewModel` 协作实现手动/自动模式切换
- 使用重构后的 `MotorsViewModel`、`CylindersViewModel` 进行设备控制
- 通过 `JoystickService` 获取按键映射配置
- 支持紧急停止功能

## Architecture

```
┌─────────────────────────────────────────────────────────────────────────┐
│                           QML 界面 (OperationView)                       │
├─────────────────────────────────────────────────────────────────────────┤
│                                                                         │
│  OperationViewModel          ManualControlViewModel                     │
│  ┌─────────────────┐        ┌─────────────────────────┐                │
│  │ controlMode     │◄──────►│ isEnabled               │                │
│  │ setControlMode  │        │ statusMessage           │                │
│  └─────────────────┘        │ activeControlInfo       │                │
│                             │ enable()/disable()      │                │
│                             │ emergencyStop()         │                │
│                             └─────────────────────────┘                │
│                                        │                                │
│                                        │ 依赖注入                        │
│                                        ▼                                │
│  ┌─────────────────┐  ┌─────────────────┐  ┌─────────────────┐        │
│  │ JoysticksVM     │  │ MotorsVM        │  │ CylindersVM     │        │
│  │ (手柄事件)       │  │ (电机控制)       │  │ (油缸控制)       │        │
│  └─────────────────┘  └─────────────────┘  └─────────────────┘        │
│                                                                         │
└─────────────────────────────────────────────────────────────────────────┘
                                    │
                                    │ Qt Signals/Slots
                                    ▼
┌─────────────────────────────────────────────────────────────────────────┐
│                           Service Layer                                  │
│  ┌──────────────────┐  ┌──────────────┐  ┌──────────────┐              │
│  │ JoystickService  │  │ MotorService │  │CylinderService│              │
│  │ (映射配置)        │  │              │  │              │              │
│  └──────────────────┘  └──────────────┘  └──────────────┘              │
│                                                                         │
│  ┌──────────────────────────────────────────────────────────────────┐  │
│  │                    ConfigurationManager                           │  │
│  │                    (统一配置管理)                                   │  │
│  └──────────────────────────────────────────────────────────────────┘  │
└─────────────────────────────────────────────────────────────────────────┘
```

### 继承层次

```
QObject
  └── BaseViewModel
        └── ManualControlViewModel    # 手动控制 ViewModel
```

### 数据流

```
手柄按钮按下
    │
    ▼
JoysticksViewModel.buttonPressed(joystickId, button)
    │
    ▼
ManualControlViewModel.onButtonPressed()
    │
    ├── 检查 isEnabled（手动模式是否启用）
    │
    ├── 查询 JoystickService.getButtonMapping()
    │
    ├── 根据映射类型执行控制
    │   ├── Motor → MotorsViewModel.setMotorSpeed()
    │   └── Cylinder → CylindersViewModel.extendCylinder()/retractCylinder()
    │
    └── 更新 statusMessage
```

## Components and Interfaces

### ManualControlViewModel

继承 `BaseViewModel`，负责手柄控制逻辑。

```cpp
class ManualControlViewModel : public BaseViewModel
{
    Q_OBJECT
    
    // ========== 状态属性 ==========
    Q_PROPERTY(bool isEnabled READ isEnabled NOTIFY isEnabledChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusMessageChanged)
    Q_PROPERTY(QVariantMap activeControlInfo READ activeControlInfo NOTIFY activeControlInfoChanged)
    
public:
    explicit ManualControlViewModel(QObject* parent = nullptr);
    ~ManualControlViewModel() override;
    
    // ========== 依赖注入 ==========
    void setJoysticksViewModel(JoysticksViewModel* vm);
    void setMotorsViewModel(MotorsViewModel* vm);
    void setCylindersViewModel(CylindersViewModel* vm);
    void setJoystickService(JoystickService* service);
    void setDeviceConfigViewModel(DeviceConfigViewModel* vm);  // 获取设备配置
    
    // ========== 重写基类方法 ==========
    void initialize() override;
    void cleanup() override;
    
    // ========== 模式控制 ==========
    Q_INVOKABLE void enable();
    Q_INVOKABLE void disable();
    Q_INVOKABLE void emergencyStop();
    
    // ========== 属性访问器 ==========
    bool isEnabled() const;
    QString statusMessage() const;
    QVariantMap activeControlInfo() const;
    
signals:
    void isEnabledChanged();
    void statusMessageChanged();
    void activeControlInfoChanged();
    void emergencyStopTriggered();
    
private slots:
    // ========== 手柄事件处理 ==========
    void onButtonPressed(int joystickId, int button);
    void onButtonReleased(int joystickId, int button);
    void onAxisChanged(int joystickId, int axis, double value);
    
private:
    // ========== 内部方法 ==========
    void setIsEnabled(bool enabled);
    void setStatusMessage(const QString& message);
    void handleButtonPress(int joystickId, int button);
    void handleButtonRelease(int joystickId, int button);
    void handleAxisChange(int joystickId, int axis, double value);
    void controlMotor(const DeviceMapping& mapping, double value);
    void controlCylinder(const DeviceMapping& mapping, bool pressed);
    qint16 calculateControlValue(const DeviceMapping& mapping, double inputValue);
    void stopAllActiveDevices();
    void connectJoystickSignals();
    void disconnectJoystickSignals();
    
    // ========== 依赖对象 ==========
    JoysticksViewModel* m_joysticksViewModel = nullptr;
    MotorsViewModel* m_motorsViewModel = nullptr;
    CylindersViewModel* m_cylindersViewModel = nullptr;
    JoystickService* m_joystickService = nullptr;
    DeviceConfigViewModel* m_deviceConfigViewModel = nullptr;  // 设备配置
    
    // ========== 状态 ==========
    bool m_isEnabled = false;
    QString m_statusMessage;
    QMap<QString, DeviceMapping> m_activeButtons;  // key: "js{id}_btn{button}"
    
    // ========== 常量 ==========
    static constexpr double AXIS_DEADZONE = 0.1;
    static constexpr int CONTROL_AXIS = 1;  // Y轴
};
```

## Data Models

### DeviceMapping（来自 JoystickService）

```cpp
struct DeviceMapping {
    enum TargetType { Motor, Cylinder };
    enum CylinderAction { Extend, Retract };
    
    TargetType targetType;    // 目标类型
    int targetId;             // 目标设备ID
    bool useFixed;            // 是否使用固定值模式
    CylinderAction action;    // 油缸动作（仅油缸有效）
};
```

### 电机控制模式说明

电机配置中包含以下控制相关字段：
- `control_mode`: 控制模式（0=速度, 1=位置, 2=力矩）
- `speed_value`, `position_value`, `torque_value`: 预设控制值
- `max_speed`, `max_position`, `max_torque`: 最大值限制

**use_fixed 控制逻辑：**

| use_fixed | 行为 |
|-----------|------|
| `true` | 使用电机配置中的预设控制值，根据 control_mode 调用对应的控制函数 |
| `false` | 按钮按下后，通过手柄轴（Y轴）的比例值映射到预设控制值范围（-value ~ +value） |

**控制值计算：**
```cpp
// 从 DeviceConfigViewModel 获取电机配置
QVariantMap motorConfig = m_deviceConfigViewModel->getMotorConfig(motorId);
int controlMode = motorConfig["control_mode"].toInt();

// 根据 control_mode 确定使用哪个预设值
int getPresetValue(const QVariantMap& config) {
    int mode = config["control_mode"].toInt();
    switch (mode) {
        case 0: return config["speed_value"].toInt();     // 速度模式
        case 1: return config["position_value"].toInt();  // 位置模式
        case 2: return config["torque_value"].toInt();    // 力矩模式
    }
}

// use_fixed = true 时
// 直接使用预设值
controlValue = getPresetValue(motorConfig);

// use_fixed = false 时（比例模式）
// axisValue 范围: -1.0 ~ 1.0
// 将轴值映射到预设值范围
controlValue = axisValue * getPresetValue(motorConfig);
```

**控制函数调用：**
```cpp
// 根据 control_mode 调用对应的控制函数
switch (controlMode) {
    case 0:  // 速度模式
        m_motorsViewModel->setMotorSpeed(motorId, controlValue);
        break;
    case 1:  // 位置模式
        m_motorsViewModel->setMotorPosition(motorId, controlValue);
        break;
    case 2:  // 力矩模式
        m_motorsViewModel->setMotorTorque(motorId, controlValue);
        break;
}
```

**注意：** `DeviceConfigViewModel` 将在单独的 spec 中设计，提供以下接口：
- `getMotorConfig(motorId)` - 获取电机配置
- `getCylinderConfig(cylinderId)` - 获取油缸配置
- `getJoystickConfig(joystickId)` - 获取手柄配置
- 配置修改和热加载功能

### ActiveControlInfo（QVariantMap）

```json
{
    "hasActiveControl": true,
    "deviceType": "motor",
    "deviceId": 1,
    "controlMode": "fixed",
    "joystickId": 0,
    "button": 0
}
```

### StatusMessage 示例

| 场景 | 消息 |
|------|------|
| 手动模式启用 | "手动模式已启用" |
| 手动模式禁用 | "手动模式已禁用" |
| 控制电机（固定值） | "控制电机 1 (固定值)" |
| 控制电机（比例） | "电机 1 等待轴输入" |
| 控制油缸 | "控制油缸 1 伸出" |
| 设备停止 | "设备已停止" |
| 紧急停止 | "紧急停止" |
| 错误 | "错误：手柄视图模型未初始化" |

## Correctness Properties

*A property is a characteristic or behavior that should hold true across all valid executions of a system-essentially, a formal statement about what the system should do. Properties serve as the bridge between human-readable specifications and machine-verifiable correctness guarantees.*

### Property 1: 启用/禁用状态一致性

*For any* ManualControlViewModel 实例，调用 `enable()` 后 `isEnabled` 应该为 true（前提是依赖已注入），调用 `disable()` 后 `isEnabled` 应该为 false。

**Validates: Requirements 1.1, 1.2**

### Property 2: 自动模式互斥

*For any* ManualControlViewModel 实例，当 OperationViewModel 的 `controlMode` 为 "Auto" 时，`isEnabled` 应该为 false；当 `controlMode` 为 "Manual" 时，`isEnabled` 应该为 true。

**Validates: Requirements 4.1, 4.2, 4.3**

### Property 3: 死区过滤

*For any* 轴值 `value`，如果 `|value| < 0.1`，则该值应该被视为 0，不触发设备控制。

**Validates: Requirements 3.3, 3.4**

### Property 4: 按钮映射执行

*For any* 有效的按钮映射，当按钮按下时应该执行对应的设备控制，当按钮释放时应该停止设备。

**Validates: Requirements 2.1, 2.2, 2.5**

### Property 7: 固定值模式控制值

*For any* 电机映射且 `use_fixed = true`，按钮按下时应该使用电机配置中的预设控制值（根据 control_mode 选择 speed_value/position_value/torque_value），并调用对应的控制函数（setMotorSpeed/setMotorPosition/setMotorTorque）。

**Validates: Requirements 2.3**

### Property 8: 比例模式控制值

*For any* 电机映射且 `use_fixed = false`，控制值应该等于轴值乘以电机配置的预设控制值（根据 control_mode 选择 speed_value/position_value/torque_value），并调用对应的控制函数。

**Validates: Requirements 2.4, 3.1**

### Property 5: 紧急停止完整性

*For any* ManualControlViewModel 实例，调用 `emergencyStop()` 后，所有活动按钮状态应该被清除，且 `emergencyStopTriggered` 信号应该被发出。

**Validates: Requirements 5.1, 5.2, 5.3, 5.4**

### Property 6: 禁用时事件忽略

*For any* ManualControlViewModel 实例，当 `isEnabled` 为 false 时，所有手柄事件应该被忽略，不触发任何设备控制。

**Validates: Requirements 4.3**

## Error Handling

| 错误场景 | 处理方式 |
|---------|---------|
| JoysticksViewModel 未注入 | `enable()` 失败，设置错误消息，保持禁用状态 |
| MotorsViewModel 未注入 | 电机控制失败，记录警告日志 |
| CylindersViewModel 未注入 | 油缸控制失败，记录警告日志 |
| JoystickService 未注入 | 无法获取映射配置，记录警告日志 |
| 无效设备ID | 控制方法忽略，记录调试日志 |
| 按钮无映射 | 忽略按钮事件，记录调试日志 |

## Testing Strategy

### 单元测试

使用 Qt Test 框架：

1. **启用/禁用测试**：验证 enable()/disable() 正确设置 isEnabled
2. **依赖检查测试**：验证缺少依赖时 enable() 失败
3. **信号测试**：验证状态变化时信号正确发出
4. **紧急停止测试**：验证 emergencyStop() 清除状态并发出信号

### 属性测试（Property-Based Testing）

使用 RapidCheck 库：

1. **启用/禁用状态一致性**：生成随机启用/禁用序列，验证状态
2. **死区过滤**：生成随机轴值，验证死区处理
3. **模式互斥**：生成随机模式切换，验证互斥行为

**测试框架配置：**
- 每个属性测试运行至少 100 次迭代
- 使用 `rc::gen::inRange<double>(-1.0, 1.0)` 生成轴值
- 使用 `rc::gen::inRange<int>(0, 23)` 生成按钮编号

**测试标注格式：**
- 每个属性测试必须标注：`**Feature: manual-control-viewmodel, Property {number}: {property_text}**`

## File Structure

```
src/viewmodels/operation/
├── ManualControlViewModel.h     # 手动控制 ViewModel 头文件
└── ManualControlViewModel.cpp   # 手动控制 ViewModel 实现
```

## Integration Notes

### 与 OperationViewModel 的协作

**设计原则：** OperationViewModel 控制 ManualControlViewModel，而不是反向依赖。

```cpp
// OperationViewModel 中
class OperationViewModel : public QObject {
    // ...
    void setManualControlViewModel(ManualControlViewModel* vm);
    
private:
    ManualControlViewModel* m_manualControlViewModel = nullptr;
};

void OperationViewModel::setManualControlViewModel(ManualControlViewModel* vm) {
    m_manualControlViewModel = vm;
}

void OperationViewModel::setControlModeAuto(bool enabled) {
    setControlModeInternal(enabled ? "Auto" : "Manual");
    
    // 控制 ManualControlViewModel 的启用/禁用
    if (m_manualControlViewModel) {
        if (enabled) {
            m_manualControlViewModel->disable();
        } else {
            m_manualControlViewModel->enable();
        }
    }
    
    emit controlModeChanged();
}
```

**优点：**
- ManualControlViewModel 不需要知道 OperationViewModel
- 单向依赖，更清晰的职责划分
- OperationViewModel 作为操作界面的协调者，负责模式切换

### 与 ViewModelFactory 的集成

```cpp
// ViewModelFactory 中添加
ManualControlViewModel* ViewModelFactory::createManualControlViewModel(QQmlApplicationEngine* engine) {
    auto* vm = new ManualControlViewModel(this);
    
    // 注入依赖
    vm->setJoysticksViewModel(m_joysticksViewModel);
    vm->setMotorsViewModel(m_motorsViewModel);
    vm->setCylindersViewModel(m_cylindersViewModel);
    vm->setJoystickService(m_container->resolve<JoystickService>());
    
    // 初始化
    vm->initialize();
    
    // 注册到 QML
    registerToQmlContext(engine, "manualControlViewModel", vm);
    trackViewModel(vm);
    
    return vm;
}

// 创建 OperationViewModel 时，注入 ManualControlViewModel
OperationViewModel* ViewModelFactory::createOperationViewModel(QQmlApplicationEngine* engine) {
    auto* vm = new OperationViewModel(this);
    
    // 注入 ManualControlViewModel（如果已创建）
    if (m_manualControlViewModel) {
        vm->setManualControlViewModel(m_manualControlViewModel);
    }
    
    // ...
}
```

### QML 使用示例

```qml
// OperationView.qml
Connections {
    target: manualControlViewModel
    enabled: manualControlViewModel !== null
    
    function onEmergencyStopTriggered() {
        console.log("紧急停止已触发")
    }
}

Button {
    text: "紧急停止"
    onClicked: manualControlViewModel.emergencyStop()
}

Text {
    text: manualControlViewModel ? manualControlViewModel.statusMessage : ""
}
```
