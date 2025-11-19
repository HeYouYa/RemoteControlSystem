#pragma once

#include "common/base/BaseEvent.h"
#include <QString>
#include <QVariant>
#include <QVariantMap>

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

/**
 * @brief 操作模式变化事件
 */
class OperationModeChangedEvent : public BaseEvent
{
    Q_OBJECT
    
public:
    explicit OperationModeChangedEvent(const QString& mode, bool isManual)
        : BaseEvent("OPERATION_MODE_CHANGED", "OperationViewModel")
        , m_mode(mode)
        , m_isManual(isManual)
    {
    }
    
    QVariantMap getData() const override {
        QVariantMap data;
        data["mode"] = m_mode;
        data["isManual"] = m_isManual;
        data["isAuto"] = !m_isManual;
        return data;
    }
    
    QString mode() const { return m_mode; }
    bool isManual() const { return m_isManual; }
    
private:
    QString m_mode;
    bool m_isManual;
};

} // namespace RCS

