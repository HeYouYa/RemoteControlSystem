#pragma once

#include "common/base/BaseEvent.h"
#include <QString>
#include <QVariant>
#include <QVariantMap>

namespace RCS {

/**
 * @brief 配置类型枚举
 * 
 * 用于标识不同类型的配置，服务可以根据此类型过滤事件
 */
enum class ConfigType {
    Motor,      // 电机配置
    Cylinder,   // 油缸配置
    Joystick,   // 手柄配置
    SerialPort, // 串口配置
    Path,       // 路径配置
    Camera,     // 相机配置
    All         // 所有配置（用于全量重载）
};

/**
 * @brief 配置类型转字符串
 * @param type 配置类型
 * @return 配置类型的字符串表示
 */
inline QString configTypeToString(ConfigType type) {
    switch (type) {
        case ConfigType::Motor:      return "motor";
        case ConfigType::Cylinder:   return "cylinder";
        case ConfigType::Joystick:   return "joystick";
        case ConfigType::SerialPort: return "serialport";
        case ConfigType::Path:       return "path";
        case ConfigType::Camera:     return "camera";
        case ConfigType::All:        return "all";
        default:                     return "unknown";
    }
}

/**
 * @brief 字符串转配置类型
 * @param str 配置类型字符串
 * @return 配置类型枚举值
 */
inline ConfigType stringToConfigType(const QString& str) {
    if (str == "motor")      return ConfigType::Motor;
    if (str == "cylinder")   return ConfigType::Cylinder;
    if (str == "joystick")   return ConfigType::Joystick;
    if (str == "serialport") return ConfigType::SerialPort;
    if (str == "path")       return ConfigType::Path;
    if (str == "camera")     return ConfigType::Camera;
    if (str == "all")        return ConfigType::All;
    return ConfigType::All;
}

/**
 * @brief 配置重载事件数据结构
 * 
 * 包含配置类型和更新后的配置数据
 */
struct ConfigReloadedEventData {
    ConfigType configType;      // 配置类型
    QVariantMap configData;     // 配置数据
    
    ConfigReloadedEventData() : configType(ConfigType::All) {}
    ConfigReloadedEventData(ConfigType type, const QVariantMap& data)
        : configType(type), configData(data) {}
};

/**
 * @brief 配置重载事件（通用）
 * 
 * 当配置文件被重新加载时发布此事件，
 * 各服务（MotorService、CylinderService、JoystickService等）订阅此事件以更新配置。
 */
class ConfigReloadedEvent : public BaseEvent
{
    Q_OBJECT
    
public:
    explicit ConfigReloadedEvent(bool success)
        : BaseEvent("CONFIG_RELOADED", "ConfigurationManager")
        , m_success(success)
        , m_configType(ConfigType::All)
    {
    }
    
    QVariantMap getData() const override {
        QVariantMap data;
        data["success"] = m_success;
        data["configType"] = static_cast<int>(m_configType);
        data["configTypeStr"] = configTypeToString(m_configType);
        return data;
    }
    
    bool success() const { return m_success; }
    ConfigType configType() const { return m_configType; }
    
private:
    bool m_success;
    ConfigType m_configType;
};

/**
 * @brief 类型化配置重载事件
 * 
 * 用于发布特定类型的配置重载事件，包含配置数据。
 * 事件类型格式: "config.reloaded.<configType>"
 * 例如: "config.reloaded.motor", "config.reloaded.joystick"
 */
class TypedConfigReloadedEvent : public BaseEvent
{
    Q_OBJECT
    
public:
    /**
     * @brief 构造类型化配置重载事件
     * @param configType 配置类型
     * @param configData 配置数据
     */
    TypedConfigReloadedEvent(ConfigType configType, const QVariantMap& configData)
        : BaseEvent(QString("config.reloaded.%1").arg(configTypeToString(configType)), 
                    "DeviceConfigViewModel")
        , m_configType(configType)
        , m_configData(configData)
    {
    }
    
    QVariantMap getData() const override {
        QVariantMap data;
        data["configType"] = static_cast<int>(m_configType);
        data["configTypeStr"] = configTypeToString(m_configType);
        data["data"] = m_configData;
        return data;
    }
    
    ConfigType configType() const { return m_configType; }
    QVariantMap configData() const { return m_configData; }
    
private:
    ConfigType m_configType;
    QVariantMap m_configData;
};

/**
 * @brief 配置保存事件
 * 
 * 当配置文件被保存时发布此事件。
 */
class ConfigSavedEvent : public BaseEvent
{
    Q_OBJECT
    
public:
    explicit ConfigSavedEvent(bool success)
        : BaseEvent("CONFIG_SAVED", "ConfigurationManager")
        , m_success(success)
    {
    }
    
    QVariantMap getData() const override {
        QVariantMap data;
        data["success"] = m_success;
        return data;
    }
    
    bool success() const { return m_success; }
    
private:
    bool m_success;
};

} // namespace RCS
