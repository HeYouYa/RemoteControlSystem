# 配置事件设计建议

## 推荐方案：混合方案

### 设计思路
使用一个通用事件 `ModuleConfigUpdatedEvent`，通过 `module` 字段区分不同模块。

### 实现代码

```cpp
// 1. 定义通用事件（只需要一个）
class ModuleConfigUpdatedEvent : public BaseEvent {
public:
    ModuleConfigUpdatedEvent(const QString& module, const QJsonObject& config)
        : BaseEvent("MODULE_CONFIG_UPDATED", "ConfigurationManager")
        , m_module(module)
        , m_config(config) {}
    
    QString module() const { return m_module; }
    QJsonObject config() const { return m_config; }
    
private:
    QString m_module;
    QJsonObject m_config;
};

// 2. 发布事件（ConfigurationManager）
void ConfigurationManager::publishConfigUpdateEvents() {
    if (!m_eventBus) return;
    
    QJsonObject deviceConfig = getDeviceConfig();
    
    // 遍历配置，发布各模块的更新事件
    QStringList modules = {"joystick", "camera", "motor", "cylinder", "serial", "udp"};
    for (const QString& module : modules) {
        if (deviceConfig.contains(module)) {
            m_eventBus->publish(std::make_shared<ModuleConfigUpdatedEvent>(
                module, deviceConfig[module].toObject()));
        }
    }
}

// 3. 订阅事件（各个服务）
// 方式1：简单过滤
void JoystickService::setupEventHandlers() {
    m_eventBus->subscribe("MODULE_CONFIG_UPDATED", [this](auto event) {
        auto configEvent = std::dynamic_pointer_cast<ModuleConfigUpdatedEvent>(event);
        if (configEvent && configEvent->module() == "joystick") {
            handleConfigUpdate(configEvent->config());
        }
    });
}

// 方式2：使用事件过滤器（如果 EventBus 支持）
void JoystickService::setupEventHandlers() {
    m_eventBus->subscribe("MODULE_CONFIG_UPDATED", 
        [this](auto event) {
            auto configEvent = std::dynamic_pointer_cast<ModuleConfigUpdatedEvent>(event);
            handleConfigUpdate(configEvent->config());
        },
        // 过滤器：只接收 joystick 模块的事件
        [](auto event) {
            auto configEvent = std::dynamic_pointer_cast<ModuleConfigUpdatedEvent>(event);
            return configEvent && configEvent->module() == "joystick";
        }
    );
}
```

### 优势对比

| 特性 | 独立事件方案 | 单一事件方案 | 混合方案 ✅ |
|------|------------|------------|-----------|
| 代码量 | 大（每个模块一个类） | 小 | 小（一个类） |
| 类型安全 | ✅ 编译时 | ❌ 运行时 | ⚠️ 运行时 |
| 性能 | ✅ 精确订阅 | ❌ 广播 | ✅ 过滤订阅 |
| 扩展性 | ❌ 需要新增类 | ✅ 无需修改 | ✅ 无需修改 |
| 维护成本 | 高 | 低 | 低 |
| IDE支持 | ✅ 自动补全 | ❌ 字符串 | ⚠️ 字符串 |

### 适用场景

- **小型项目（<10个模块）**：单一事件方案
- **中型项目（10-30个模块）**：混合方案 ✅ **推荐**
- **大型项目（>30个模块）**：独立事件方案 + 代码生成工具

### 迁移建议

如果你觉得当前的独立事件方案代码量太大，可以：

1. **保留现有代码**：不影响已有功能
2. **新增混合方案**：逐步迁移到 `ModuleConfigUpdatedEvent`
3. **逐步废弃**：标记旧事件为 `@deprecated`
4. **最终移除**：完全迁移后删除旧代码

### 示例：简化后的代码对比

**之前（7个事件类）：**
```cpp
JoystickConfigUpdatedEvent
CameraConfigUpdatedEvent
MotorConfigUpdatedEvent
CylinderConfigUpdatedEvent
SerialConfigUpdatedEvent
UdpConfigUpdatedEvent
DeviceConfigUpdatedEvent
```

**之后（1个事件类）：**
```cpp
ModuleConfigUpdatedEvent  // 通过 module 参数区分
```

**代码减少：** ~200 行 → ~50 行

## Reducer 的必要性

### 是否需要 Reducer？

**需要 Reducer 的场景：**
- ✅ 需要状态历史记录（撤销/重做）
- ✅ 需要调试状态变化
- ✅ 需要时间旅行调试
- ✅ 需要状态持久化
- ✅ 复杂的状态管理逻辑

**不需要 Reducer 的场景：**
- ❌ 简单的配置读取
- ❌ 不需要状态追踪
- ❌ 性能要求极高（Reducer 有轻微开销）

### 你的项目建议

**ConfigurationManager 可以简化：**

```cpp
// 不使用 Reducer（简化方案）
class ConfigurationManager {
    void updateConfig(QJsonObject config) {
        m_config = config;
        
        // 直接发布事件，不经过 StateStore
        publishConfigUpdateEvents();
    }
};

// 使用 Reducer（完整方案）
class ConfigurationManager {
    void updateConfig(QJsonObject config) {
        m_config = config;
        
        // 1. 更新到 StateStore（集中管理）
        updateConfigState();
        
        // 2. 发布事件（通知服务）
        publishConfigUpdateEvents();
    }
};
```

**建议：**
- 如果你不需要配置历史记录，可以**不使用 Reducer**
- 如果需要调试配置变化，**保留 Reducer**

## 最终建议

### 简化方案（推荐）

1. **事件：** 使用混合方案（`ModuleConfigUpdatedEvent`）
2. **状态：** 不使用 Reducer，直接在 ConfigurationManager 中管理
3. **通知：** 通过 EventBus 发布配置更新事件

### 完整方案（如果需要高级功能）

1. **事件：** 使用混合方案
2. **状态：** 使用 StateStore + Reducer
3. **通知：** EventBus + StateStore 双重通知

选择哪个方案取决于你的需求复杂度。








