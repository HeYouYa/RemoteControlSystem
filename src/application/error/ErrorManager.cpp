#include "ErrorManager.h"
#include "../log/LogManager.h"
#include "../log/LogLevel.h"
#include <QMutexLocker>

Q_LOGGING_CATEGORY(errorManager, "RCS.Error.Manager")

namespace RCS {

ErrorManager::ErrorManager(QObject* parent)
    : QObject(parent)
{
    qCDebug(errorManager) << "创建错误管理器";
}

ErrorManager::~ErrorManager()
{
    qCDebug(errorManager) << "销毁错误管理器";
    shutdown();
}

bool ErrorManager::initialize(const ErrorManagerConfig& config)
{
    QMutexLocker locker(&m_mutex);
    
    if (m_isInitialized) {
        qCWarning(errorManager) << "错误管理器已经初始化";
        return true;
    }
    
    qCDebug(errorManager) << "初始化错误管理器";
    
    m_config = config;
    m_statistics.reset();
    m_isInitialized = true;
    
    qCDebug(errorManager) << "错误管理器初始化完成";
    qCDebug(errorManager) << "错误日志:" << (m_config.enableErrorLogging ? "启用" : "禁用");
    qCDebug(errorManager) << "最大历史记录:" << m_config.maxErrorHistory;
    
    return true;
}

void ErrorManager::shutdown()
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_isInitialized) {
        return;
    }
    
    qCDebug(errorManager) << "关闭错误管理器";
    
    m_isInitialized = false;
    
    qCDebug(errorManager) << "错误管理器已关闭";
}

void ErrorManager::reportError(const ErrorCode& errorCode, const QString& message, 
                              const QString& context, const QString& file, int line, 
                              const QString& function, const QVariantMap& additionalData)
{
    ErrorInfo errorInfo(errorCode, message, context);
    errorInfo.file = file;
    errorInfo.line = line;
    errorInfo.function = function;
    errorInfo.additionalData = additionalData;
    
    reportError(errorInfo);
}

void ErrorManager::reportError(const ErrorInfo& errorInfo)
{
    // 1. 记录日志
    logError(errorInfo);
    
    // 2. 更新统计
    updateErrorStatistics(errorInfo);
    
    // 3. 添加到历史记录
    {
        QMutexLocker locker(&m_mutex);
        addToHistory(errorInfo);
    }
    
    // 4. 发送信号（C++）
    emit errorReported(errorInfo);
    
    // 5. 发送信号（QML友好）- 转换为QVariantMap
    QVariantMap errorData;
    errorData["errorCode"] = QString::number(errorInfo.errorCode.code());
    errorData["errorLevel"] = ErrorCode::levelToString(errorInfo.errorCode.level());
    errorData["errorCategory"] = ErrorCode::categoryToString(errorInfo.errorCode.category());
    errorData["message"] = errorInfo.message;
    errorData["context"] = errorInfo.context;
    errorData["timestamp"] = errorInfo.timestamp.toString(Qt::ISODate);
    errorData["file"] = errorInfo.file;
    errorData["line"] = errorInfo.line;
    errorData["function"] = errorInfo.function;
    emit errorOccurred(errorData);
}

ErrorManager::ErrorStatistics ErrorManager::getStatistics() const
{
    QMutexLocker locker(&m_mutex);
    return m_statistics;
}

void ErrorManager::resetStatistics()
{
    QMutexLocker locker(&m_mutex);
    
    m_statistics.reset();
    qCDebug(errorManager) << "错误统计已重置";
}

QList<ErrorInfo> ErrorManager::getErrorHistory(int maxCount) const
{
    QMutexLocker locker(&m_mutex);
    
    if (maxCount < 0 || maxCount >= m_errorHistory.size()) {
        return m_errorHistory;
    }
    
    return m_errorHistory.mid(0, maxCount);
}

void ErrorManager::clearErrorHistory()
{
    QMutexLocker locker(&m_mutex);
    
    m_errorHistory.clear();
    qCDebug(errorManager) << "错误历史记录已清空";
}

void ErrorManager::setLogManager(LogManager* logManager)
{
    m_logManager = logManager;
    qCDebug(errorManager) << "LogManager已注入到ErrorManager";
}

// ============================================================================
// 私有辅助方法
// ============================================================================

void ErrorManager::logError(const ErrorInfo& errorInfo)
{
    if (!m_config.enableErrorLogging) {
        return;
    }
    
    // 如果有 LogManager，使用它记录日志
    if (m_logManager) {
        // 映射错误级别到日志级别
        LogLevel logLevel = LogLevel::Info;  // 默认值
        switch (errorInfo.errorCode.level()) {
        case ErrorLevel::Info:     logLevel = LogLevel::Info; break;
        case ErrorLevel::Warning:  logLevel = LogLevel::Warning; break;
        case ErrorLevel::Error:    logLevel = LogLevel::Critical; break;
        case ErrorLevel::Critical: logLevel = LogLevel::Critical; break;
        case ErrorLevel::Fatal:    logLevel = LogLevel::Fatal; break;
        }
        
        // 构建日志消息
        QString message = QString("[ERROR] %1: %2")
            .arg(errorInfo.errorCode.name())
            .arg(errorInfo.message);
        
        if (!errorInfo.context.isEmpty()) {
            message += QString(" | Context: %1").arg(errorInfo.context);
        }
        
        // 使用 LogManager 记录
        m_logManager->writeLog(
            logLevel,
            LogCategory::Application,
            message,
            errorInfo.file,
            errorInfo.line,
            errorInfo.function
        );
    } else {
        // 降级方案：使用 Qt 日志
        QString logMessage = QString("[%1] %2 | %3")
            .arg(errorInfo.errorCode.name())
            .arg(errorInfo.timestamp.toString("yyyy-MM-dd hh:mm:ss"))
            .arg(errorInfo.message);
        
        if (!errorInfo.context.isEmpty()) {
            logMessage += QString(" | Context: %1").arg(errorInfo.context);
        }
        
        if (!errorInfo.file.isEmpty() && errorInfo.line > 0) {
            logMessage += QString(" | %1:%2").arg(errorInfo.file).arg(errorInfo.line);
        }
        
        if (!errorInfo.function.isEmpty()) {
            logMessage += QString(" in %1").arg(errorInfo.function);
        }
        
        switch (errorInfo.errorCode.level()) {
        case ErrorLevel::Info:
            qCInfo(errorManager) << logMessage;
            break;
        case ErrorLevel::Warning:
            qCWarning(errorManager) << logMessage;
            break;
        case ErrorLevel::Error:
            qCCritical(errorManager) << logMessage;
            break;
        case ErrorLevel::Critical:
        case ErrorLevel::Fatal:
            qCCritical(errorManager) << "*** CRITICAL ***" << logMessage;
            break;
        }
    }
}

void ErrorManager::updateErrorStatistics(const ErrorInfo& errorInfo)
{
    QMutexLocker locker(&m_mutex);
    
    m_statistics.totalErrors++;
    m_statistics.errorsByCategory[errorInfo.errorCode.category()]++;
    m_statistics.errorsByLevel[errorInfo.errorCode.level()]++;
}

void ErrorManager::addToHistory(const ErrorInfo& errorInfo)
{
    m_errorHistory.prepend(errorInfo);
    trimHistory();
}

void ErrorManager::trimHistory()
{
    while (m_errorHistory.size() > m_config.maxErrorHistory) {
        m_errorHistory.removeLast();
    }
}

} // namespace RCS

