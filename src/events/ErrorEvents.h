#pragma once

#include "common/base/BaseEvent.h"
#include "application/error/ErrorCode.h"
#include <QString>
#include <QVariantMap>

namespace RCS {

/**
 * @brief 错误发生事件
 */
class ErrorOccurredEvent : public BaseEvent
{
    Q_OBJECT
    
public:
    explicit ErrorOccurredEvent(const ErrorCode& error)
        : BaseEvent("ERROR_OCCURRED", "ErrorManager")
        , m_error(error)
    {
    }
    
    QVariantMap getData() const override {
        QVariantMap data;
        data["code"] = static_cast<int>(m_error.code());
        data["category"] = static_cast<int>(m_error.category());
        data["level"] = static_cast<int>(m_error.level());
        data["name"] = m_error.name();
        data["description"] = m_error.description();
        return data;
    }
    
    const ErrorCode& error() const { return m_error; }
    
private:
    ErrorCode m_error;
};

/**
 * @brief 错误恢复事件
 */
class ErrorRecoveredEvent : public BaseEvent
{
    Q_OBJECT
    
public:
    explicit ErrorRecoveredEvent(const ErrorCode& error, const QString& recoveryMethod)
        : BaseEvent("ERROR_RECOVERED", "ErrorManager")
        , m_error(error)
        , m_recoveryMethod(recoveryMethod)
    {
    }
    
    QVariantMap getData() const override {
        QVariantMap data;
        data["code"] = static_cast<int>(m_error.code());
        data["name"] = m_error.name();
        data["description"] = m_error.description();
        data["recoveryMethod"] = m_recoveryMethod;
        return data;
    }
    
    const ErrorCode& error() const { return m_error; }
    QString recoveryMethod() const { return m_recoveryMethod; }
    
private:
    ErrorCode m_error;
    QString m_recoveryMethod;
};

/**
 * @brief 错误清除事件
 */
class ErrorsClearedEvent : public BaseEvent
{
    Q_OBJECT
    
public:
    explicit ErrorsClearedEvent(int clearedCount)
        : BaseEvent("ERRORS_CLEARED", "ErrorManager")
        , m_clearedCount(clearedCount)
    {
    }
    
    QVariantMap getData() const override {
        QVariantMap data;
        data["clearedCount"] = m_clearedCount;
        return data;
    }
    
    int clearedCount() const { return m_clearedCount; }
    
private:
    int m_clearedCount;
};

/**
 * @brief 熔断器状态变更事件
 */
class CircuitBreakerStateChangedEvent : public BaseEvent
{
    Q_OBJECT
    
public:
    enum class State {
        Closed,     // 正常
        Open,       // 熔断
        HalfOpen    // 半开（测试恢复）
    };
    
    explicit CircuitBreakerStateChangedEvent(const QString& circuit, State oldState, State newState)
        : BaseEvent("CIRCUIT_BREAKER_STATE_CHANGED", "ErrorManager")
        , m_circuit(circuit)
        , m_oldState(oldState)
        , m_newState(newState)
    {
    }
    
    QVariantMap getData() const override {
        QVariantMap data;
        data["circuit"] = m_circuit;
        data["oldState"] = static_cast<int>(m_oldState);
        data["newState"] = static_cast<int>(m_newState);
        return data;
    }
    
    QString circuit() const { return m_circuit; }
    State oldState() const { return m_oldState; }
    State newState() const { return m_newState; }
    
private:
    QString m_circuit;
    State m_oldState;
    State m_newState;
};

} // namespace RCS

