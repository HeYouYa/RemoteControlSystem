#include "BaseService.h"
#include "../../core/event/EventBus.h"
#include "../../application/log/LogManager.h"
#include "../../application/log/LogLevel.h"
#include "../../application/error/ErrorManager.h"
#include "../../application/error/ErrorCode.h"
#include "../../application/config/ConfigurationManager.h"
#include <QLoggingCategory>

Q_LOGGING_CATEGORY(baseService, "RCS.BaseService")

namespace RCS {

BaseService::BaseService(const QString& serviceName, QObject* parent)
    : QObject(parent)
    , m_serviceName(serviceName)
    , m_isInitialized(false)
    , m_isRunning(false)
    , m_eventBus(nullptr)
    , m_logManager(nullptr)
    , m_errorManager(nullptr)
    , m_configManager(nullptr)
{
    qCDebug(baseService) << "[" << m_serviceName << "] 创建服务";
}

BaseService::~BaseService()
{
    if (m_isRunning) {
        stop();
    }
    if (m_isInitialized) {
        shutdown();
    }
    qCDebug(baseService) << "[" << m_serviceName << "] 销毁服务";
}

bool BaseService::initialize()
{
    if (m_isInitialized) {
        qCWarning(baseService) << "[" << m_serviceName << "] 服务已经初始化";
        return true;
    }
    
    qCDebug(baseService) << "[" << m_serviceName << "] 开始初始化";
    
    // 调用子类的初始化逻辑
    if (!doInitialize()) {
        qCCritical(baseService) << "[" << m_serviceName << "] 初始化失败";
        reportError(ErrorCodes::SERVICE_INIT_FAILED, "服务初始化失败");
        return false;
    }
    
    m_isInitialized = true;
    qCDebug(baseService) << "[" << m_serviceName << "] 初始化完成";
    logInfo("服务初始化完成");
    
    emit statusChanged(m_serviceName, getStatus());
    
    return true;
}

bool BaseService::start()
{
    if (!m_isInitialized) {
        qCWarning(baseService) << "[" << m_serviceName << "] 服务未初始化，无法启动";
        return false;
    }
    
    if (m_isRunning) {
        qCWarning(baseService) << "[" << m_serviceName << "] 服务已经在运行";
        return true;
    }
    
    qCDebug(baseService) << "[" << m_serviceName << "] 开始启动";
    
    // 调用子类的启动逻辑
    if (!doStart()) {
        qCCritical(baseService) << "[" << m_serviceName << "] 启动失败";
        reportError(ErrorCodes::SERVICE_START_FAILED, "服务启动失败");
        return false;
    }
    
    m_isRunning = true;
    qCDebug(baseService) << "[" << m_serviceName << "] 启动完成";
    logInfo("服务已启动");
    
    emit statusChanged(m_serviceName, getStatus());
    
    return true;
}

void BaseService::stop()
{
    if (!m_isRunning) {
        return;
    }
    
    qCDebug(baseService) << "[" << m_serviceName << "] 开始停止";
    
    // 调用子类的停止逻辑
    doStop();
    
    m_isRunning = false;
    qCDebug(baseService) << "[" << m_serviceName << "] 停止完成";
    logInfo("服务已停止");
    
    emit statusChanged(m_serviceName, getStatus());
}

void BaseService::shutdown()
{
    if (!m_isInitialized) {
        return;
    }
    
    // 如果还在运行，先停止
    if (m_isRunning) {
        stop();
    }
    
    qCDebug(baseService) << "[" << m_serviceName << "] 开始关闭";
    
    // 调用子类的关闭逻辑
    doShutdown();
    
    m_isInitialized = false;
    qCDebug(baseService) << "[" << m_serviceName << "] 关闭完成";
    logInfo("服务已关闭");
    
    emit statusChanged(m_serviceName, getStatus());
}

QVariantMap BaseService::getStatus() const
{
    QVariantMap status;
    status["name"] = m_serviceName;
    status["initialized"] = m_isInitialized;
    status["running"] = m_isRunning;
    status["version"] = getVersion();
    return status;
}

void BaseService::setEventBus(IEventBus* eventBus)
{
    m_eventBus = eventBus;
    qCDebug(baseService) << "[" << m_serviceName << "] EventBus 已注入";
}

void BaseService::setLogManager(LogManager* logManager)
{
    m_logManager = logManager;
    qCDebug(baseService) << "[" << m_serviceName << "] LogManager 已注入";
}

void BaseService::setErrorManager(ErrorManager* errorManager)
{
    m_errorManager = errorManager;
    qCDebug(baseService) << "[" << m_serviceName << "] ErrorManager 已注入";
}

void BaseService::setConfigurationManager(ConfigurationManager* configManager)
{
    m_configManager = configManager;
    qCDebug(baseService) << "[" << m_serviceName << "] ConfigurationManager 已注入";
}

// ========== 日志记录辅助方法 ==========

void BaseService::logInfo(const QString& message, const QString& details)
{
    if (m_logManager) {
        m_logManager->writeLog(LogLevel::Info, LogCategory::System,
                              QString("[%1] %2").arg(m_serviceName, message),
                              details);
    }
}

void BaseService::logWarning(const QString& message, const QString& details)
{
    if (m_logManager) {
        m_logManager->writeLog(LogLevel::Warning, LogCategory::System,
                              QString("[%1] %2").arg(m_serviceName, message),
                              details);
    }
}

void BaseService::logError(const QString& message, const QString& details)
{
    if (m_logManager) {
        m_logManager->writeLog(LogLevel::Critical, LogCategory::System,
                              QString("[%1] %2").arg(m_serviceName, message),
                              details);
    }
}

void BaseService::logDebug(const QString& message, const QString& details)
{
    if (m_logManager) {
        m_logManager->writeLog(LogLevel::Debug, LogCategory::System,
                              QString("[%1] %2").arg(m_serviceName, message),
                              details);
    }
}

// ========== 错误报告辅助方法 ==========

void BaseService::reportError(const ErrorCode& errorCode, const QString& message)
{
    if (m_errorManager) {
        m_errorManager->reportError(errorCode,
                                   QString("[%1] %2").arg(m_serviceName, message));
    }
    
    emit errorOccurred(m_serviceName, message);
}

} // namespace RCS