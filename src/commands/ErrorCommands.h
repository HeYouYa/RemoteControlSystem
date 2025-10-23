#pragma once

#include "common/base/BaseCommand.h"
#include "application/error/ErrorCode.h"
#include <QString>
#include <QVariantMap>

namespace RCS {

/**
 * @brief 记录错误命令
 */
class RecordErrorCommand : public BaseCommand
{
    Q_OBJECT
    
public:
    explicit RecordErrorCommand(const ErrorCode& error)
        : BaseCommand("RECORD_ERROR")
        , m_error(error)
    {
    }
    
    QVariantMap getPayload() const override {
        QVariantMap payload;
        payload["code"] = static_cast<int>(m_error.code());
        payload["category"] = static_cast<int>(m_error.category());
        payload["level"] = static_cast<int>(m_error.level());
        payload["name"] = m_error.name();
        payload["description"] = m_error.description();
        return payload;
    }
    
    const ErrorCode& error() const { return m_error; }
    
private:
    ErrorCode m_error;
};

/**
 * @brief 清除错误命令
 */
class ClearErrorsCommand : public BaseCommand
{
    Q_OBJECT
    
public:
    enum class ClearType {
        All,            // 清除所有错误
        ByCategory,     // 按类别清除
        ByCode,         // 按错误码清除
        BySource        // 按来源清除
    };
    
    explicit ClearErrorsCommand(ClearType type = ClearType::All, const QString& filter = QString())
        : BaseCommand("CLEAR_ERRORS")
        , m_type(type)
        , m_filter(filter)
    {
    }
    
    QVariantMap getPayload() const override {
        QVariantMap payload;
        payload["type"] = static_cast<int>(m_type);
        payload["filter"] = m_filter;
        return payload;
    }
    
    ClearType type() const { return m_type; }
    QString filter() const { return m_filter; }
    
private:
    ClearType m_type;
    QString m_filter;
};

/**
 * @brief 重置熔断器命令
 */
class ResetCircuitBreakerCommand : public BaseCommand
{
    Q_OBJECT
    
public:
    explicit ResetCircuitBreakerCommand(const QString& circuitName)
        : BaseCommand("RESET_CIRCUIT_BREAKER")
        , m_circuitName(circuitName)
    {
    }
    
    QVariantMap getPayload() const override {
        QVariantMap payload;
        payload["circuitName"] = m_circuitName;
        return payload;
    }
    
    QString circuitName() const { return m_circuitName; }
    
private:
    QString m_circuitName;
};

} // namespace RCS

