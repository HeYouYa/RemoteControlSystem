#pragma once

#include "common/base/BaseEvent.h"
#include <QString>
#include <QVariant>
#include <QVariantMap>
#include <QJsonObject>

namespace RCS {

/**
 * @brief 配置变更事件
 */
class ConfigChangedEvent : public BaseEvent
{
    Q_OBJECT
    
public:
    explicit ConfigChangedEvent(const QString& key, const QVariant& oldValue, const QVariant& newValue)
        : BaseEvent("CONFIG_CHANGED", "ConfigurationManager")
        , m_key(key)
        , m_oldValue(oldValue)
        , m_newValue(newValue)
    {
    }
    
    QVariantMap getData() const override {
        QVariantMap data;
        data["key"] = m_key;
        data["oldValue"] = m_oldValue;
        data["newValue"] = m_newValue;
        return data;
    }
    
    QString key() const { return m_key; }
    QVariant oldValue() const { return m_oldValue; }
    QVariant newValue() const { return m_newValue; }
    
private:
    QString m_key;
    QVariant m_oldValue;
    QVariant m_newValue;
};

/**
 * @brief 配置重载事件
 */
class ConfigReloadedEvent : public BaseEvent
{
    Q_OBJECT
    
public:
    explicit ConfigReloadedEvent(bool success)
        : BaseEvent("CONFIG_RELOADED", "ConfigurationManager")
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

/**
 * @brief 配置保存事件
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

// ========== 配置热更新事件（用于通知各个服务） ==========

/**
 * @brief 设备配置更新事件（完整配置）
 */
class DeviceConfigUpdatedEvent : public BaseEvent
{
    Q_OBJECT
    
public:
    explicit DeviceConfigUpdatedEvent(const QJsonObject& config)
        : BaseEvent("DEVICE_CONFIG_UPDATED", "ConfigurationManager")
        , m_config(config)
    {
    }
    
    QVariantMap getData() const override {
        QVariantMap data;
        data["config"] = m_config.toVariantMap();
        return data;
    }
    
    QJsonObject config() const { return m_config; }
    
private:
    QJsonObject m_config;
};

/**
 * @brief 手柄配置更新事件
 */
class JoystickConfigUpdatedEvent : public BaseEvent
{
    Q_OBJECT
    
public:
    explicit JoystickConfigUpdatedEvent(const QJsonObject& config)
        : BaseEvent("JOYSTICK_CONFIG_UPDATED", "ConfigurationManager")
        , m_config(config)
    {
    }
    
    QVariantMap getData() const override {
        QVariantMap data;
        data["config"] = m_config.toVariantMap();
        return data;
    }
    
    QJsonObject config() const { return m_config; }
    
private:
    QJsonObject m_config;
};

/**
 * @brief 相机配置更新事件
 */
class CameraConfigUpdatedEvent : public BaseEvent
{
    Q_OBJECT
    
public:
    explicit CameraConfigUpdatedEvent(const QJsonObject& config)
        : BaseEvent("CAMERA_CONFIG_UPDATED", "ConfigurationManager")
        , m_config(config)
    {
    }
    
    QVariantMap getData() const override {
        QVariantMap data;
        data["config"] = m_config.toVariantMap();
        return data;
    }
    
    QJsonObject config() const { return m_config; }
    
private:
    QJsonObject m_config;
};

/**
 * @brief 电机配置更新事件
 */
class MotorConfigUpdatedEvent : public BaseEvent
{
    Q_OBJECT
    
public:
    explicit MotorConfigUpdatedEvent(const QJsonObject& config)
        : BaseEvent("MOTOR_CONFIG_UPDATED", "ConfigurationManager")
        , m_config(config)
    {
    }
    
    QVariantMap getData() const override {
        QVariantMap data;
        data["config"] = m_config.toVariantMap();
        return data;
    }
    
    QJsonObject config() const { return m_config; }
    
private:
    QJsonObject m_config;
};

/**
 * @brief 油缸配置更新事件
 */
class CylinderConfigUpdatedEvent : public BaseEvent
{
    Q_OBJECT
    
public:
    explicit CylinderConfigUpdatedEvent(const QJsonObject& config)
        : BaseEvent("CYLINDER_CONFIG_UPDATED", "ConfigurationManager")
        , m_config(config)
    {
    }
    
    QVariantMap getData() const override {
        QVariantMap data;
        data["config"] = m_config.toVariantMap();
        return data;
    }
    
    QJsonObject config() const { return m_config; }
    
private:
    QJsonObject m_config;
};

/**
 * @brief 串口配置更新事件
 */
class SerialConfigUpdatedEvent : public BaseEvent
{
    Q_OBJECT
    
public:
    explicit SerialConfigUpdatedEvent(const QJsonObject& config)
        : BaseEvent("SERIAL_CONFIG_UPDATED", "ConfigurationManager")
        , m_config(config)
    {
    }
    
    QVariantMap getData() const override {
        QVariantMap data;
        data["config"] = m_config.toVariantMap();
        return data;
    }
    
    QJsonObject config() const { return m_config; }
    
private:
    QJsonObject m_config;
};

/**
 * @brief UDP配置更新事件
 */
class UdpConfigUpdatedEvent : public BaseEvent
{
    Q_OBJECT
    
public:
    explicit UdpConfigUpdatedEvent(const QJsonObject& config)
        : BaseEvent("UDP_CONFIG_UPDATED", "ConfigurationManager")
        , m_config(config)
    {
    }
    
    QVariantMap getData() const override {
        QVariantMap data;
        data["config"] = m_config.toVariantMap();
        return data;
    }
    
    QJsonObject config() const { return m_config; }
    
private:
    QJsonObject m_config;
};

} // namespace RCS

