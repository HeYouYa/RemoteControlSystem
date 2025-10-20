#include "QueryBus.h"
#include <QFuture>
#include <QtConcurrent>

namespace RCS {

QueryBus::AsyncQueryTask::AsyncQueryTask(QueryBus* bus, std::shared_ptr<IQuery> query, 
                                        std::function<void(std::shared_ptr<IQueryResult>)> callback)
    : m_bus(bus), m_query(query), m_callback(callback)
{
    setAutoDelete(true);
}

void QueryBus::AsyncQueryTask::run()
{
    if (!m_bus || !m_query || !m_callback) {
        return;
    }
    
    auto result = m_bus->executeQuery(m_query);
    
    try {
        m_callback(result);
    } catch (const std::exception& e) {
        qWarning() << "查询回调异常:" << m_query->getType() << "异常:" << e.what();
    } catch (...) {
        qWarning() << "查询回调未知异常:" << m_query->getType();
    }
}

QueryBus::QueryBus(QObject* parent)
    : IQueryBus(parent)
{
    qDebug() << "创建查询总线";
}

QueryBus::~QueryBus()
{
    qDebug() << "销毁查询总线";
    qDebug() << "查询统计 - 执行:" << m_executedCount << "成功:" << m_successCount << "失败:" << m_failedCount;
}

std::shared_ptr<IQueryResult> QueryBus::execute(std::shared_ptr<IQuery> query)
{
    if (!query) {
        qWarning() << "尝试执行空查询";
        return std::make_shared<QueryResult>(false, QVariant(), "查询对象为空");
    }
    
    qDebug() << "执行查询:" << query->getType();
    
    // 验证查询
    auto validationResult = validateQuery(query);
    if (!validationResult->isSuccess()) {
        return validationResult;
    }
    
    return executeQuery(query);
}

void QueryBus::executeAsync(std::shared_ptr<IQuery> query, 
                           std::function<void(std::shared_ptr<IQueryResult>)> callback)
{
    if (!query) {
        qWarning() << "尝试异步执行空查询";
        if (callback) {
            callback(std::make_shared<QueryResult>(false, QVariant(), "查询对象为空"));
        }
        return;
    }
    
    if (!callback) {
        qWarning() << "异步查询缺少回调函数:" << query->getType();
        return;
    }
    
    qDebug() << "异步执行查询:" << query->getType();
    
    // 验证查询
    auto validationResult = validateQuery(query);
    if (!validationResult->isSuccess()) {
        callback(validationResult);
        return;
    }
    
    // 创建异步任务
    auto task = new AsyncQueryTask(this, query, callback);
    QThreadPool::globalInstance()->start(task);
}

void QueryBus::registerHandler(const QString& queryType, std::shared_ptr<IQueryHandler> handler)
{
    if (!handler) {
        qWarning() << "尝试注册空查询处理器:" << queryType;
        return;
    }
    
    QMutexLocker locker(&m_handlerMutex);
    
    if (m_handlers.contains(queryType)) {
        qWarning() << "查询处理器已存在，将被替换:" << queryType;
    }
    
    m_handlers[queryType] = handler;
    qDebug() << "注册查询处理器:" << queryType << "处理器名称:" << handler->getName();
}

void QueryBus::unregisterHandler(const QString& queryType)
{
    QMutexLocker locker(&m_handlerMutex);
    
    if (m_handlers.remove(queryType) > 0) {
        qDebug() << "注销查询处理器:" << queryType;
    } else {
        qWarning() << "尝试注销不存在的处理器:" << queryType;
    }
}

bool QueryBus::hasHandler(const QString& queryType) const
{
    QMutexLocker locker(&m_handlerMutex);
    return m_handlers.contains(queryType);
}

void QueryBus::setQueryTimeout(int timeoutMs)
{
    if (timeoutMs > 0) {
        m_queryTimeoutMs = timeoutMs;
        qDebug() << "设置查询超时时间:" << timeoutMs << "ms";
    } else {
        qWarning() << "无效的超时时间:" << timeoutMs;
    }
}

int QueryBus::getQueryTimeout() const
{
    return m_queryTimeoutMs;
}

QVariantMap QueryBus::getStatistics() const
{
    QMutexLocker locker(&m_statsMutex);
    
    QVariantMap stats;
    stats["executed_count"] = m_executedCount;
    stats["success_count"] = m_successCount;
    stats["failed_count"] = m_failedCount;
    stats["total_execution_time"] = m_totalExecutionTime;
    
    if (m_executedCount > 0) {
        stats["success_rate"] = (double)m_successCount / m_executedCount * 100.0;
        stats["average_execution_time"] = (double)m_totalExecutionTime / m_executedCount;
    } else {
        stats["success_rate"] = 0.0;
        stats["average_execution_time"] = 0.0;
    }
    
    // 按查询类型统计
    QVariantMap typeStats;
    for (auto it = m_queryTypeStats.begin(); it != m_queryTypeStats.end(); ++it) {
        typeStats[it.key()] = it.value();
    }
    stats["query_type_stats"] = typeStats;
    
    return stats;
}

void QueryBus::clearStatistics()
{
    QMutexLocker locker(&m_statsMutex);
    
    m_executedCount = 0;
    m_successCount = 0;
    m_failedCount = 0;
    m_totalExecutionTime = 0;
    m_queryTypeStats.clear();
    
    qDebug() << "查询统计信息已清除";
}

std::shared_ptr<IQueryResult> QueryBus::executeQuery(std::shared_ptr<IQuery> query)
{
    if (!query) {
        return std::make_shared<QueryResult>(false, QVariant(), "查询对象为空");
    }
    
    QElapsedTimer timer;
    timer.start();
    
    QString queryType = query->getType();
    
    // 查找处理器
    auto handler = findHandler(queryType);
    if (!handler) {
        qWarning() << "未找到查询处理器:" << queryType;
        auto result = std::make_shared<QueryResult>(false, QVariant(), 
                                                   QString("未找到查询处理器: %1").arg(queryType));
        recordStatistics(queryType, false, timer.elapsed());
        emit queryFailed(queryType, result->getError());
        return result;
    }
    
    std::shared_ptr<IQueryResult> result;
    
    try {
        // 执行查询
        result = handler->handle(query);
        
        if (!result) {
            result = std::make_shared<QueryResult>(false, QVariant(), "处理器返回空结果");
        }
        
    } catch (const std::exception& e) {
        qCritical() << "查询处理异常:" << queryType << "异常:" << e.what();
        result = std::make_shared<QueryResult>(false, QVariant(), 
                                              QString("查询处理异常: %1").arg(e.what()));
    } catch (...) {
        qCritical() << "查询处理未知异常:" << queryType;
        result = std::make_shared<QueryResult>(false, QVariant(), "查询处理未知异常");
    }
    
    qint64 executionTime = timer.elapsed();
    
    // 检查超时
    if (executionTime > m_queryTimeoutMs) {
        qWarning() << "查询执行超时:" << queryType << "执行时间:" << executionTime << "ms";
        result = std::make_shared<QueryResult>(false, QVariant(), 
                                              QString("查询执行超时: %1ms").arg(executionTime));
    }
    
    // 记录统计
    recordStatistics(queryType, result->isSuccess(), executionTime);
    
    // 发送信号
    if (result->isSuccess()) {
        qDebug() << "查询执行成功:" << queryType << "执行时间:" << executionTime << "ms";
        emit queryExecuted(queryType, true, executionTime);
    } else {
        qWarning() << "查询执行失败:" << queryType << "错误:" << result->getError();
        emit queryFailed(queryType, result->getError());
    }
    
    return result;
}

std::shared_ptr<IQueryHandler> QueryBus::findHandler(const QString& queryType) const
{
    QMutexLocker locker(&m_handlerMutex);
    
    auto it = m_handlers.find(queryType);
    if (it != m_handlers.end()) {
        return it.value();
    }
    
    // 尝试查找通配符处理器
    for (auto handlerIt = m_handlers.begin(); handlerIt != m_handlers.end(); ++handlerIt) {
        if (handlerIt.value() && handlerIt.value()->canHandle(queryType)) {
            return handlerIt.value();
        }
    }
    
    return nullptr;
}

void QueryBus::recordStatistics(const QString& queryType, bool success, qint64 executionTime)
{
    QMutexLocker locker(&m_statsMutex);
    
    m_executedCount++;
    if (success) {
        m_successCount++;
    } else {
        m_failedCount++;
    }
    m_totalExecutionTime += executionTime;
    
    // 按查询类型统计
    m_queryTypeStats[queryType] = m_queryTypeStats.value(queryType, 0) + 1;
    
    // 每100次执行输出一次统计
    if (m_executedCount % 100 == 0) {
        double successRate = (double)m_successCount / m_executedCount * 100.0;
        double avgTime = (double)m_totalExecutionTime / m_executedCount;
        
        qDebug() << "查询执行统计 - 执行:" << m_executedCount << "成功:" << m_successCount 
                 << "失败:" << m_failedCount << "成功率:" << QString::number(successRate, 'f', 1) << "%" 
                 << "平均执行时间:" << QString::number(avgTime, 'f', 1) << "ms";
    }
}

std::shared_ptr<IQueryResult> QueryBus::validateQuery(std::shared_ptr<IQuery> query)
{
    if (!query) {
        return std::make_shared<QueryResult>(false, QVariant(), "查询对象为空");
    }
    
    if (!query->isValid()) {
        return std::make_shared<QueryResult>(false, QVariant(), "查询对象无效");
    }
    
    QString queryType = query->getType();
    if (queryType.isEmpty()) {
        return std::make_shared<QueryResult>(false, QVariant(), "查询类型为空");
    }
    
    // 检查是否有处理器
    if (!hasHandler(queryType)) {
        return std::make_shared<QueryResult>(false, QVariant(), 
                                           QString("未找到查询处理器: %1").arg(queryType));
    }
    
    return std::make_shared<QueryResult>(true);
}

} // namespace RCS
