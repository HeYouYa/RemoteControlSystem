#include "ErrorHandler.h"
#include "../log/LogManager.h"
#include <QJsonObject>
#include <QJsonDocument>
#include <QThread>
#include <QTimer>
#include <QLoggingCategory>

Q_LOGGING_CATEGORY(errorHandler, "RCS.Error.Handler")

namespace RCS {

// ErrorInfo 实现
QString ErrorInfo::toString() const
{
    return QString("[%1] %2: %3 (Context: %4, File: %5:%6, Function: %7, Time: %8)")
           .arg(errorCode.code())
           .arg(errorCode.name())
           .arg(message)
           .arg(context.isEmpty() ? "N/A" : context)
           .arg(file.isEmpty() ? "N/A" : file)
           .arg(line)
           .arg(function.isEmpty() ? "N/A" : function)
           .arg(timestamp.toString("yyyy-MM-dd hh:mm:ss.zzz"));
}

QVariantMap ErrorInfo::toVariantMap() const
{
    QVariantMap map;
    map["code"] = errorCode.code();
    map["name"] = errorCode.name();
    map["level"] = static_cast<int>(errorCode.level());
    map["levelString"] = ErrorCode::levelToString(errorCode.level());
    map["category"] = static_cast<int>(errorCode.category());
    map["description"] = errorCode.description();
    map["strategy"] = static_cast<int>(errorCode.recoveryStrategy());
    map["message"] = message;
    map["context"] = context;
    map["file"] = file;
    map["line"] = line;
    map["function"] = function;
    map["timestamp"] = timestamp.toString(Qt::ISODate);
    map["retryCount"] = retryCount;
    map["additionalData"] = additionalData;
    return map;
}

ErrorInfo ErrorInfo::fromVariantMap(const QVariantMap& map)
{
    ErrorInfo info;
    
    ErrorCode code;
    code.setCode(map.value("code", 0).toInt());
    code.setName(map.value("name").toString());
    code.setLevel(static_cast<ErrorLevel>(map.value("level", 0).toInt()));
    code.setCategory(static_cast<ErrorCategory>(map.value("category", 0).toInt()));
    code.setDescription(map.value("description").toString());
    code.setRecoveryStrategy(static_cast<RecoveryStrategy>(map.value("strategy", 0).toInt()));
    
    info.errorCode = code;
    info.message = map.value("message").toString();
    info.context = map.value("context").toString();
    info.file = map.value("file").toString();
    info.line = map.value("line", 0).toInt();
    info.function = map.value("function").toString();
    info.timestamp = QDateTime::fromString(map.value("timestamp").toString(), Qt::ISODate);
    info.retryCount = map.value("retryCount", 0).toInt();
    info.additionalData = map.value("additionalData").toMap();
    
    return info;
}

// RetryErrorHandler 实现
RetryErrorHandler::RetryErrorHandler(int maxRetries, int retryInterval)
    : m_maxRetries(maxRetries)
    , m_retryInterval(retryInterval)
{
    qCDebug(errorHandler) << "创建重试错误处理器，最大重试次数:" << maxRetries << "重试间隔:" << retryInterval << "ms";
}

bool RetryErrorHandler::handleError(const ErrorInfo& errorInfo)
{
    qCDebug(errorHandler) << "重试错误处理器处理错误:" << errorInfo.errorCode.name();
    
    if (errorInfo.retryCount >= m_maxRetries) {
        qCWarning(errorHandler) << "已达到最大重试次数:" << m_maxRetries;
        return false;
    }
    
    if (m_retryCallback) {
        qCDebug(errorHandler) << "执行重试操作，当前重试次数:" << errorInfo.retryCount + 1;
        
        // 等待重试间隔
        if (m_retryInterval > 0) {
            QThread::msleep(m_retryInterval);
        }
        
        bool success = m_retryCallback();
        
        if (success) {
            qCDebug(errorHandler) << "重试操作成功";
            return true;
        } else {
            qCWarning(errorHandler) << "重试操作失败";
            return false;
        }
    }
    
    qCWarning(errorHandler) << "未设置重试回调函数";
    return false;
}

bool RetryErrorHandler::canHandle(const ErrorCode& errorCode) const
{
    return errorCode.recoveryStrategy() == RecoveryStrategy::Retry;
}

// RestartErrorHandler 实现
RestartErrorHandler::RestartErrorHandler()
{
    qCDebug(errorHandler) << "创建重启错误处理器";
}

bool RestartErrorHandler::handleError(const ErrorInfo& errorInfo)
{
    qCDebug(errorHandler) << "重启错误处理器处理错误:" << errorInfo.errorCode.name();
    
    if (m_restartCallback) {
        qCDebug(errorHandler) << "执行重启操作";
        return m_restartCallback();
    }
    
    qCWarning(errorHandler) << "未设置重启回调函数";
    return false;
}

bool RestartErrorHandler::canHandle(const ErrorCode& errorCode) const
{
    return errorCode.recoveryStrategy() == RecoveryStrategy::Restart;
}

// FallbackErrorHandler 实现
FallbackErrorHandler::FallbackErrorHandler()
{
    qCDebug(errorHandler) << "创建降级错误处理器";
}

bool FallbackErrorHandler::handleError(const ErrorInfo& errorInfo)
{
    qCDebug(errorHandler) << "降级错误处理器处理错误:" << errorInfo.errorCode.name();
    
    if (m_fallbackCallback) {
        qCDebug(errorHandler) << "执行降级操作";
        return m_fallbackCallback();
    }
    
    qCWarning(errorHandler) << "未设置降级回调函数";
    return false;
}

bool FallbackErrorHandler::canHandle(const ErrorCode& errorCode) const
{
    return errorCode.recoveryStrategy() == RecoveryStrategy::Fallback;
}

// IgnoreErrorHandler 实现
IgnoreErrorHandler::IgnoreErrorHandler()
{
    qCDebug(errorHandler) << "创建忽略错误处理器";
}

bool IgnoreErrorHandler::handleError(const ErrorInfo& errorInfo)
{
    qCDebug(errorHandler) << "忽略错误处理器处理错误:" << errorInfo.errorCode.name() << "- 忽略处理";
    return true; // 总是返回成功，表示错误已被忽略
}

bool IgnoreErrorHandler::canHandle(const ErrorCode& errorCode) const
{
    return errorCode.recoveryStrategy() == RecoveryStrategy::Ignore;
}

// UserActionErrorHandler 实现
UserActionErrorHandler::UserActionErrorHandler()
{
    qCDebug(errorHandler) << "创建用户操作错误处理器";
}

bool UserActionErrorHandler::handleError(const ErrorInfo& errorInfo)
{
    qCDebug(errorHandler) << "用户操作错误处理器处理错误:" << errorInfo.errorCode.name();
    
    if (m_userActionCallback) {
        qCDebug(errorHandler) << "执行用户操作";
        return m_userActionCallback(errorInfo);
    }
    
    qCWarning(errorHandler) << "未设置用户操作回调函数";
    return false;
}

bool UserActionErrorHandler::canHandle(const ErrorCode& errorCode) const
{
    return errorCode.recoveryStrategy() == RecoveryStrategy::UserAction;
}

// SystemRestartErrorHandler 实现
SystemRestartErrorHandler::SystemRestartErrorHandler()
{
    qCDebug(errorHandler) << "创建系统重启错误处理器";
}

bool SystemRestartErrorHandler::handleError(const ErrorInfo& errorInfo)
{
    qCDebug(errorHandler) << "系统重启错误处理器处理错误:" << errorInfo.errorCode.name();
    
    if (m_systemRestartCallback) {
        qCWarning(errorHandler) << "执行系统重启操作";
        return m_systemRestartCallback();
    }
    
    qCWarning(errorHandler) << "未设置系统重启回调函数";
    return false;
}

bool SystemRestartErrorHandler::canHandle(const ErrorCode& errorCode) const
{
    return errorCode.recoveryStrategy() == RecoveryStrategy::SystemRestart;
}

// LogErrorHandler 实现
LogErrorHandler::LogErrorHandler()
{
    qCDebug(errorHandler) << "创建日志错误处理器";
}

bool LogErrorHandler::handleError(const ErrorInfo& errorInfo)
{
    // 使用LogManager记录错误
    LogManager* logManager = LogManager::instance();
    if (logManager) {
        LogLevel logLevel = LogLevel::Info; // 默认值
        switch (errorInfo.errorCode.level()) {
        case ErrorLevel::Info:
            logLevel = LogLevel::Info;
            break;
        case ErrorLevel::Warning:
            logLevel = LogLevel::Warning;
            break;
        case ErrorLevel::Error:
            logLevel = LogLevel::Critical;
            break;
        case ErrorLevel::Critical:
            logLevel = LogLevel::Critical;
            break;
        case ErrorLevel::Fatal:
            logLevel = LogLevel::Fatal;
            break;
        }
        
        LogCategory logCategory;
        switch (errorInfo.errorCode.category()) {
        case ErrorCategory::System:
            logCategory = LogCategory::System;
            break;
        case ErrorCategory::Application:
            logCategory = LogCategory::Application;
            break;
        case ErrorCategory::Network:
            logCategory = LogCategory::Network;
            break;
        case ErrorCategory::Device:
            logCategory = LogCategory::Device;
            break;
        case ErrorCategory::Security:
            logCategory = LogCategory::Security;
            break;
        default:
            logCategory = LogCategory::Application;
            break;
        }
        
        QString logMessage = QString("错误处理: %1").arg(errorInfo.toString());
        logManager->writeLog(logLevel, logCategory, logMessage, 
                           errorInfo.file, errorInfo.line, errorInfo.function);
    }
    
    return true; // 日志记录总是成功
}

bool LogErrorHandler::canHandle(const ErrorCode& errorCode) const
{
    // 日志处理器可以处理所有错误
    Q_UNUSED(errorCode)
    return true;
}

} // namespace RCS
