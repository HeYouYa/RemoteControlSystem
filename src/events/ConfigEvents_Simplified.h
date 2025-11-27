#pragma once

#include "common/base/BaseEvent.h"
#include <QString>
#include <QVariant>
#include <QVariantMap>
#include <QJsonObject>

namespace RCS {

// ========== 方案对比示例 ==========

/**
 * 【推荐方案】混合方案：通用事件 + 模块标识
 * 
 * 优点：
 * 1. 只需要一个事件类型，代码简洁
 * 2. 支持精确订阅（通过 module 字段过滤）
 * 3. 灵活扩展，新增模块不需要定义新事件
 * 4. 性能好，服务可以通过事件过滤器只处理关心的模块
 */
class ModuleConfigUpdatedEvent : public BaseEvent
{
    Q_OBJECT
    
public:
    /**
     * @brief 构造函数
     * @param module 模块名称（如 "joystick", "camera", "motor"）
     * @param config 模块配置
     */
    explicit ModuleConfigUpdatedEvent(const QString& module, const QJsonObject& config)
        : BaseEvent("MODULE_CONFIG_UPDATED", "ConfigurationManager")
        , m_module(module)
        , m_config(config)
    {
    }
    
    QVariantMap getData() const override {
        QVariantMap data;
        data["module"] = m_module;
        data["config"] = m_config.toVariantMap();
        return data;
    }
    
    QString module() const { return m_module; }
    QJsonObject config() const { return m_config; }
    
private:
    QString m_module;
    QJsonObject m_config;
};

// ========== 使用示例 ==========

/*
// 发布端（ConfigurationManager）：
void ConfigurationManager::publishConfigUpdateEvents()
{
    if (!m_eventBus) return;
    
    QJsonObject deviceConfig = getDeviceConfig();
    
    // 发布各个模块的配置更新事件
    if (deviceConfig.contains("joystick")) {
        m_eventBus->publish(std::make_shared<ModuleConfigUpdatedEvent>(
            "joystick", deviceConfig["joystick"].toObject()));
    }
    
    if (deviceConfig.contains("camera")) {
        m_eventBus->publish(std::make_shared<ModuleConfigUpdatedEvent>(
            "camera", deviceConfig["camera"].toObject()));
    }
    
    // ... 其他模块
}

// 订阅端（各个服务）：
// 方式1：订阅所有配置更新，自己过滤
m_eventBus->subscribe("MODULE_CONFIG_UPDATED", [this](std::shared_ptr<IEvent> event) {
    auto configEvent = std::dynamic_pointer_cast<ModuleConfigUpdatedEvent>(event);
    if (configEvent && configEvent->module() == "joystick") {
        // 处理手柄配置更新
        handleConfigUpdate(configEvent->config());
    }
});

// 方式2：使用事件过滤器（更高效）
m_eventBus->subscribe("MODULE_CONFIG_UPDATED", 
    [this](std::shared_ptr<IEvent> event) {
        auto configEvent = std::dynamic_pointer_cast<ModuleConfigUpdatedEvent>(event);
        handleConfigUpdate(configEvent->config());
    },
    [](std::shared_ptr<IEvent> event) {
        // 过滤器：只接收 joystick 模块的事件
        auto configEvent = std::dynamic_pointer_cast<ModuleConfigUpdatedEvent>(event);
        return configEvent && configEvent->module() == "joystick";
    }
);
*/

// ========== 对比总结 ==========

/*
┌─────────────────────────────────────────────────────────────────────┐
│                         方案对比                                      │
├─────────────────┬───────────────────┬─────────────────────────────┤
│     方案        │      优点          │         缺点                 │
├─────────────────┼───────────────────┼─────────────────────────────┤
│ 方案A：         │ ✅ 类型安全        │ ❌ 代码量大                  │
│ 每个模块独立事件 │ ✅ IDE自动补全好   │ ❌ 维护成本高                │
│ (当前方案)      │ ✅ 编译时检查      │ ❌ 扩展性差                  │
├─────────────────┼───────────────────┼─────────────────────────────┤
│ 方案B：         │ ✅ 代码简洁        │ ❌ 性能差（广播）            │
│ 单一通用事件    │ ✅ 扩展性好        │ ❌ 所有服务都收到通知        │
│                 │                   │ ❌ 需要手动解析              │
├─────────────────┼───────────────────┼─────────────────────────────┤
│ 方案C：         │ ✅ 代码简洁        │ ⚠️ 需要字符串匹配           │
│ 混合方案        │ ✅ 性能好（过滤）  │ ⚠️ 运行时检查               │
│ (推荐)          │ ✅ 扩展性好        │                             │
│                 │ ✅ 支持精确订阅    │                             │
└─────────────────┴───────────────────┴─────────────────────────────┘

推荐使用方案C（混合方案）：
1. 小型项目（<10个模块）：方案B（单一事件）
2. 中型项目（10-30个模块）：方案C（混合方案）✅
3. 大型项目（>30个模块）：方案A（独立事件）+ 代码生成工具
*/

} // namespace RCS


