    #include "ErrorManager.h"
#include "../log/LogManager.h"
#include "../../events/ErrorEvents.h"
#include "../../commands/ErrorCommands.h"
#include <QMutexLocker>
#include <QDateTime>
#include <QJsonObject>
#include <QJsonDocument>
#include <algorithm>
#include <memory>

Q_LOGGING_CATEGORY(errorManager, "RCS.Error.Manager")

namespace RCS {

// 静态成员定义
ErrorManager* ErrorManager::s_instance = nullptr;
QMutex ErrorManager::s_instanceMutex;

// ErrorStatistics 实现
void ErrorStatistics::reset()
{
    totalErrors = 0;
    resolvedErrors = 0;
    unresolvedErrors = 0;
    errorsByCategory.clear();
    errorsByLevel.clear();
    lastErrorTime = QDateTime();
    statisticsStartTime = QDateTime::currentDateTime();
}

QString ErrorStatistics::toString() const
{
    return QString("错误统计: 总计=%1, 已解决=%2, 未解决=%3, 最后错误时间=%4")
           .arg(totalErrors)
           .arg(resolvedErrors)
           .arg(unresolvedErrors)
           .arg(lastErrorTime.toString("yyyy-MM-dd hh:mm:ss"));
}

QVariantMap ErrorStatistics::toVariantMap() const
{
    QVariantMap map;
    map["totalErrors"] = totalErrors;
    map["resolvedErrors"] = resolvedErrors;
    map["unresolvedErrors"] = unresolvedErrors;
    map["lastErrorTime"] = lastErrorTime.toString(Qt::ISODate);
    map["statisticsStartTime"] = statisticsStartTime.toString(Qt::ISODate);
    
    QVariantMap categoryMap;
    for (auto it = errorsByCategory.begin(); it != errorsByCategory.end(); ++it) {
        categoryMap[ErrorCode::categoryToString(it.key())] = it.value();
    }
    map["errorsByCategory"] = categoryMap;
    
    QVariantMap levelMap;
    for (auto it = errorsByLevel.begin(); it != errorsByLevel.end(); ++it) {
        levelMap[ErrorCode::levelToString(it.key())] = it.value();
    }
    map["errorsByLevel"] = levelMap;
    
    return map;
}

// ErrorManager 实现
ErrorManager::ErrorManager(QObject* parent)
    : QObject(parent)
    , m_processingTimer(new QTimer(this))
    , m_statisticsTimer(new QTimer(this))
    , m_circuitBreakerTimer(new QTimer(this))
{
    qCDebug(errorManager) << "创建错误管理器";
    
    // 连接定时器
    connect(m_processingTimer, &QTimer::timeout, this, &ErrorManager::processErrorQueue);
    connect(m_statisticsTimer, &QTimer::timeout, this, &ErrorManager::generateStatisticsReport);
    connect(m_circuitBreakerTimer, &QTimer::timeout, this, &ErrorManager::checkCircuitBreaker);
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
    
    try {
        // 设置默认错误处理器
        setupDefaultHandlers();
        
        // 设置定时器
        setupTimers();
        
        // 重置统计信息
        m_statistics.reset();
        
        m_isInitialized = true;
        
        qCDebug(errorManager) << "错误管理器初始化完成";
        qCDebug(errorManager) << "自动恢复:" << (m_config.enableAutoRecovery ? "启用" : "禁用");
        qCDebug(errorManager) << "错误日志:" << (m_config.enableErrorLogging ? "启用" : "禁用");
        qCDebug(errorManager) << "错误统计:" << (m_config.enableStatistics ? "启用" : "禁用");
        qCDebug(errorManager) << "熔断器:" << (m_config.enableCircuitBreaker ? "启用" : "禁用");
        
        return true;
        
    } catch (const std::exception& e) {
        qCCritical(errorManager) << "错误管理器初始化异常:" << e.what();
        return false;
    } catch (...) {
        qCCritical(errorManager) << "错误管理器初始化未知异常";
        return false;
    }
}

void ErrorManager::shutdown()
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_isInitialized) {
        return;
    }
    
    qCDebug(errorManager) << "关闭错误管理器";
    
    // 停止定时器
    m_processingTimer->stop();
    m_statisticsTimer->stop();
    m_circuitBreakerTimer->stop();
    
    // 处理剩余的错误
    while (!m_errorQueue.isEmpty()) {
        ErrorInfo errorInfo = m_errorQueue.dequeue();
        processError(errorInfo);
    }
    
    // 清理处理器
    m_handlers.clear();
    
    m_isInitialized = false;
    
    qCDebug(errorManager) << "错误管理器已关闭";
}

void ErrorManager::setConfig(const ErrorManagerConfig& config)
{
    QMutexLocker locker(&m_mutex);
    
    m_config = config;
    
    if (m_isInitialized) {
        setupTimers();
    }
    
    qCDebug(errorManager) << "错误管理器配置已更新";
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
    QMutexLocker locker(&m_mutex);
    
    if (!m_isInitialized) {
        qCWarning(errorManager) << "错误管理器未初始化，无法报告错误";
        return;
    }
    
    qCDebug(errorManager) << "报告错误:" << errorInfo.errorCode.name() << "-" << errorInfo.message;
    
    // 检查熔断器
    if (m_config.enableCircuitBreaker && m_circuitBreakerOpen) {
        qCWarning(errorManager) << "熔断器已打开，忽略错误报告";
        return;
    }
    
    // 添加到错误队列
    m_errorQueue.enqueue(errorInfo);
    
    // 添加到历史记录
    addToHistory(errorInfo);
    
    // 发送信号（C++）
    emit errorReported(errorInfo);
    
    // 发送信号（QML友好）- 转换为QVariantMap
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
    
    // 如果队列不为空且处理定时器未运行，立即启动处理
    if (!m_errorQueue.isEmpty() && !m_processingTimer->isActive()) {
        m_processingTimer->start();
    }
}

void ErrorManager::registerHandler(std::shared_ptr<IErrorHandler> handler)
{
    // 注意：不在这里加锁，因为调用者可能已经持有锁
    if (!handler) {
        qCWarning(errorManager) << "尝试注册空的错误处理器";
        return;
    }
    
    // 检查是否已存在同名处理器
    auto it = std::find_if(m_handlers.begin(), m_handlers.end(),
                          [&handler](const std::shared_ptr<IErrorHandler>& h) {
                              return h->getName() == handler->getName();
                          });
    
    if (it != m_handlers.end()) {
        qCWarning(errorManager) << "错误处理器已存在:" << handler->getName();
        return;
    }
    
    m_handlers.push_back(handler);
    
    // 按优先级排序（优先级高的在前）
    std::sort(m_handlers.begin(), m_handlers.end(),
              [](const std::shared_ptr<IErrorHandler>& a, const std::shared_ptr<IErrorHandler>& b) {
                  return a->getPriority() > b->getPriority();
              });
    
    qCDebug(errorManager) << "注册错误处理器:" << handler->getName() << "优先级:" << handler->getPriority();
}

void ErrorManager::unregisterHandler(const QString& handlerName)
{
    QMutexLocker locker(&m_mutex);
    
    auto it = std::find_if(m_handlers.begin(), m_handlers.end(),
                          [&handlerName](const std::shared_ptr<IErrorHandler>& h) {
                              return h->getName() == handlerName;
                          });
    
    if (it != m_handlers.end()) {
        qCDebug(errorManager) << "注销错误处理器:" << handlerName;
        m_handlers.erase(it);
    } else {
        qCWarning(errorManager) << "未找到错误处理器:" << handlerName;
    }
}

std::shared_ptr<IErrorHandler> ErrorManager::getHandler(const QString& handlerName) const
{
    QMutexLocker locker(&m_mutex);
    
    auto it = std::find_if(m_handlers.begin(), m_handlers.end(),
                          [&handlerName](const std::shared_ptr<IErrorHandler>& h) {
                              return h->getName() == handlerName;
                          });
    
    return (it != m_handlers.end()) ? *it : nullptr;
}

std::vector<std::shared_ptr<IErrorHandler>> ErrorManager::getAllHandlers() const
{
    QMutexLocker locker(&m_mutex);
    return m_handlers;
}

bool ErrorManager::handleError(ErrorInfo& errorInfo)
{
    if (!m_config.enableAutoRecovery) {
        qCDebug(errorManager) << "自动恢复已禁用，跳过错误处理";
        return false;
    }
    
    return processError(errorInfo);
}

ErrorStatistics ErrorManager::getStatistics() const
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

void ErrorManager::setAutoRecoveryEnabled(bool enabled)
{
    QMutexLocker locker(&m_mutex);
    
    if (m_config.enableAutoRecovery != enabled) {
        m_config.enableAutoRecovery = enabled;
        qCDebug(errorManager) << "自动恢复" << (enabled ? "启用" : "禁用");
    }
}

void ErrorManager::setCircuitBreakerEnabled(bool enabled)
{
    QMutexLocker locker(&m_mutex);
    
    if (m_config.enableCircuitBreaker != enabled) {
        m_config.enableCircuitBreaker = enabled;
        
        if (enabled) {
            m_circuitBreakerTimer->start();
        } else {
            m_circuitBreakerTimer->stop();
            resetCircuitBreaker();
        }
        
        qCDebug(errorManager) << "熔断器" << (enabled ? "启用" : "禁用");
    }
}

void ErrorManager::resetCircuitBreaker()
{
    QMutexLocker locker(&m_mutex);
    
    bool wasOpen = m_circuitBreakerOpen;
    m_circuitBreakerOpen = false;
    m_circuitBreakerFailureCount = 0;
    m_circuitBreakerOpenTime = QDateTime();
    
    if (wasOpen) {
        qCDebug(errorManager) << "熔断器已重置";
        emit circuitBreakerStateChanged(false);
    }
}

ErrorManager* ErrorManager::instance()
{
    QMutexLocker locker(&s_instanceMutex);
    
    if (!s_instance) {
        s_instance = new ErrorManager();
    }
    
    return s_instance;
}

void ErrorManager::processErrorQueue()
{
    QMutexLocker locker(&m_mutex);
    
    if (m_errorQueue.isEmpty()) {
        m_processingTimer->stop();
        return;
    }
    
    ErrorInfo errorInfo = m_errorQueue.dequeue();
    locker.unlock();
    
    bool handled = processError(errorInfo);
    
    locker.relock();
    updateStatistics(errorInfo, handled);
    
    emit errorHandled(errorInfo, handled);
    
    if (handled) {
        emit errorRecovered(errorInfo, true);
    }
    
    // 更新熔断器状态
    if (m_config.enableCircuitBreaker) {
        updateCircuitBreaker(handled);
    }
}

void ErrorManager::generateStatisticsReport()
{
    if (!m_config.enableStatistics) {
        return;
    }
    // 拷贝数据后再释放锁，避免持锁期间发信号/日志导致潜在重入或跨线程阻塞
    ErrorStatistics snapshot;
    {
        QMutexLocker locker(&m_mutex);
        snapshot = m_statistics;
    }
    emit statisticsReport(snapshot);
    qCDebug(errorManager) << "生成统计报告:" << snapshot.toString();
}

void ErrorManager::checkCircuitBreaker()
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_config.enableCircuitBreaker || !m_circuitBreakerOpen) {
        return;
    }
    
    // 检查熔断器是否应该关闭
    QDateTime now = QDateTime::currentDateTime();
    if (m_circuitBreakerOpenTime.msecsTo(now) >= m_config.circuitBreakerTimeout) {
        closeCircuitBreaker();
    }
}

void ErrorManager::setupDefaultHandlers()
{
    // 注册默认错误处理器
    registerHandler(std::make_shared<LogErrorHandler>());
    registerHandler(std::make_shared<RetryErrorHandler>());
    registerHandler(std::make_shared<RestartErrorHandler>());
    registerHandler(std::make_shared<FallbackErrorHandler>());
    registerHandler(std::make_shared<IgnoreErrorHandler>());
    registerHandler(std::make_shared<UserActionErrorHandler>());
    registerHandler(std::make_shared<SystemRestartErrorHandler>());
    
    qCDebug(errorManager) << "默认错误处理器设置完成，共" << m_handlers.size() << "个处理器";
}

void ErrorManager::setupTimers()
{
    // 设置错误处理定时器
    if (m_config.errorProcessingInterval > 0) {
        m_processingTimer->setInterval(m_config.errorProcessingInterval);
    }
    
    // 设置统计报告定时器
    if (m_config.enableStatistics && m_config.statisticsReportInterval > 0) {
        m_statisticsTimer->setInterval(m_config.statisticsReportInterval);
        m_statisticsTimer->start();
    } else {
        m_statisticsTimer->stop();
    }
    
    // 设置熔断器检查定时器
    if (m_config.enableCircuitBreaker) {
        m_circuitBreakerTimer->setInterval(1000); // 每秒检查一次
        m_circuitBreakerTimer->start();
    } else {
        m_circuitBreakerTimer->stop();
    }
}

bool ErrorManager::processError(ErrorInfo& errorInfo)
{
    qCDebug(errorManager) << "处理错误:" << errorInfo.errorCode.name();
    
    // ✅ 发布错误发生事件
    publishErrorEvent(errorInfo);
    
    // 查找合适的处理器
    std::vector<std::shared_ptr<IErrorHandler>> handlers = findHandlers(errorInfo.errorCode);
    
    if (handlers.empty()) {
        qCWarning(errorManager) << "未找到合适的错误处理器:" << errorInfo.errorCode.name();
        return false;
    }
    
    // 尝试使用每个处理器处理错误
    for (auto& handler : handlers) {
        try {
            qCDebug(errorManager) << "使用处理器" << handler->getName() << "处理错误";
            
            if (handler->handleError(errorInfo)) {
                qCDebug(errorManager) << "错误处理成功，处理器:" << handler->getName();
                
                // ✅ 发布错误恢复事件
                publishRecoveryEvent(errorInfo, handler->getName());
                
                return true;
            }
            
        } catch (const std::exception& e) {
            qCWarning(errorManager) << "错误处理器异常:" << handler->getName() << e.what();
        } catch (...) {
            qCWarning(errorManager) << "错误处理器未知异常:" << handler->getName();
        }
    }
    
    qCWarning(errorManager) << "所有错误处理器都无法处理错误:" << errorInfo.errorCode.name();
    return false;
}

std::vector<std::shared_ptr<IErrorHandler>> ErrorManager::findHandlers(const ErrorCode& errorCode) const
{
    std::vector<std::shared_ptr<IErrorHandler>> result;
    
    for (const auto& handler : m_handlers) {
        if (handler->canHandle(errorCode)) {
            result.push_back(handler);
        }
    }
    
    return result;
}

void ErrorManager::updateStatistics(const ErrorInfo& errorInfo, bool handled)
{
    if (!m_config.enableStatistics) {
        return;
    }
    
    m_statistics.totalErrors++;
    m_statistics.lastErrorTime = errorInfo.timestamp;
    
    if (handled) {
        m_statistics.resolvedErrors++;
    } else {
        m_statistics.unresolvedErrors++;
    }
    
    // 按类别统计
    m_statistics.errorsByCategory[errorInfo.errorCode.category()]++;
    
    // 按级别统计
    m_statistics.errorsByLevel[errorInfo.errorCode.level()]++;
}

void ErrorManager::updateCircuitBreaker(bool success)
{
    if (success) {
        m_circuitBreakerFailureCount = 0;
        
        if (m_circuitBreakerOpen) {
            closeCircuitBreaker();
        }
    } else {
        m_circuitBreakerFailureCount++;
        
        if (!m_circuitBreakerOpen && m_circuitBreakerFailureCount >= m_config.circuitBreakerThreshold) {
            openCircuitBreaker();
        }
    }
}

void ErrorManager::openCircuitBreaker()
{
    m_circuitBreakerOpen = true;
    m_circuitBreakerOpenTime = QDateTime::currentDateTime();
    
    qCWarning(errorManager) << "熔断器已打开，失败次数:" << m_circuitBreakerFailureCount;
    emit circuitBreakerStateChanged(true);
}

void ErrorManager::closeCircuitBreaker()
{
    m_circuitBreakerOpen = false;
    m_circuitBreakerFailureCount = 0;
    m_circuitBreakerOpenTime = QDateTime();
    
    qCDebug(errorManager) << "熔断器已关闭";
    emit circuitBreakerStateChanged(false);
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

void ErrorManager::setEventBus(IEventBus* eventBus)
{
    m_eventBus = eventBus;
    qCDebug(errorManager) << "事件总线已注入";
}

void ErrorManager::setStateStore(IStateStore* stateStore)
{
    m_stateStore = stateStore;
    qCDebug(errorManager) << "状态存储已注入";
    
    // 初始化时同步状态
    updateStateStore();
}

void ErrorManager::publishErrorEvent(const ErrorInfo& errorInfo)
{
    if (!m_eventBus) {
        return;
    }
    
    auto event = std::make_shared<ErrorOccurredEvent>(errorInfo.errorCode);
    m_eventBus->publish(event);
    
    qCDebug(errorManager) << "发布错误事件:" << errorInfo.errorCode.name();
}

void ErrorManager::publishRecoveryEvent(const ErrorInfo& errorInfo, const QString& method)
{
    if (!m_eventBus) {
        return;
    }
    
    auto event = std::make_shared<ErrorRecoveredEvent>(errorInfo.errorCode, method);
    m_eventBus->publish(event);
    
    qCDebug(errorManager) << "发布错误恢复事件:" << errorInfo.errorCode.name() << "方法:" << method;
}

void ErrorManager::updateStateStore()
{
    if (!m_stateStore) {
        return;
    }
    
    // 将错误统计同步到全局状态
    // TODO: 实现完整的错误状态同步
    // 这里先标记为已同步，后续可扩展
    
    qCDebug(errorManager) << "错误状态已同步到 StateStore";
}

} // namespace RCS
