#pragma once

#include "common/base/BaseCommand.h"
#include <QString>
#include <QVariant>

namespace RCS {

/**
 * @brief 更新配置命令
 */
class UpdateConfigCommand : public BaseCommand
{
    Q_OBJECT
    
public:
    explicit UpdateConfigCommand(const QString& key, const QVariant& value)
        : BaseCommand("UPDATE_CONFIG")
        , m_key(key)
        , m_value(value)
    {
    }
    
    QString key() const { return m_key; }
    QVariant value() const { return m_value; }
    
    QVariantMap getPayload() const override {
        QVariantMap payload;
        payload["key"] = m_key;
        payload["value"] = m_value;
        return payload;
    }
    
private:
    QString m_key;
    QVariant m_value;
};

/**
 * @brief 重载配置命令
 */
class ReloadConfigCommand : public BaseCommand
{
    Q_OBJECT
    
public:
    explicit ReloadConfigCommand()
        : BaseCommand("RELOAD_CONFIG")
    {
    }
    
    QVariantMap getPayload() const override {
        return QVariantMap();
    }
};

/**
 * @brief 保存配置命令
 */
class SaveConfigCommand : public BaseCommand
{
    Q_OBJECT
    
public:
    explicit SaveConfigCommand()
        : BaseCommand("SAVE_CONFIG")
    {
    }
    
    QVariantMap getPayload() const override {
        return QVariantMap();
    }
};

/**
 * @brief 重置配置命令
 */
class ResetConfigCommand : public BaseCommand
{
    Q_OBJECT
    
public:
    explicit ResetConfigCommand()
        : BaseCommand("RESET_CONFIG")
    {
    }
    
    QVariantMap getPayload() const override {
        return QVariantMap();
    }
};

} // namespace RCS

