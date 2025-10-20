#pragma once

#include <QObject>
#include <QMutex>
#include <QTimer>
#include <QThread>
#include <QThreadPool>
#include <QDebug>
#include <QElapsedTimer>
#include <memory>
#include <functional>
#include "../../common/interfaces/IQuery.h"

namespace RCS {

/**
 * @brief 基础查询实现
 */
class Query : public IQuery {
public:
    Query(const QString& type, const QVariantMap& parameters = QVariantMap())
        : m_type(type), m_parameters(parameters), m_timestamp(QDateTime::currentDateTime()) {}
    
    QString getType() const override { return m_type; }
    QVariantMap getParameters() const override { return m_parameters; }
    QDateTime getTimestamp() const override { return m_timestamp; }

private:
    QString m_type;
    QVariantMap m_parameters;
    QDateTime m_timestamp;
};

/**
 * @brief 基础查询结果实现
 */
class QueryResult : public IQueryResult {
public:
    QueryResult(bool success, const QVariant& data = QVariant(), const QString& error = QString(), qint64 executionTime = 0)
        : m_success(success), m_data(data), m_error(error), m_executionTime(executionTime) {}
    
    bool isSuccess() const override { return m_success; }
    QVariant getData() const override { return m_data; }
    QString getError() const override { return m_error; }
    qint64 getExecutionTime() const override { return m_executionTime; }

private:
    bool m_success;
    QVariant m_data;
    QString m_error;
    qint64 m_executionTime;
};

/**
 * @brief 查询总线实现
 * 
 * 提供查询的同步和异步执行功能
 */
class QueryBus : public IQueryBus {
    Q_OBJECT
    
public:
    explicit QueryBus(QObject* parent = nullptr);
    virtual ~QueryBus();
    
    // IQueryBus接口实现
    std::shared_ptr<IQueryResult> execute(std::shared_ptr<IQuery> query) override;
    void executeAsync(std::shared_ptr<IQuery> query, 
                     std::function<void(std::shared_ptr<IQueryResult>)> callback) override;
    void registerHandler(const QString& queryType, std::shared_ptr<IQueryHandler> handler) override;
    void unregisterHandler(const QString& queryType) override;
    bool hasHandler(const QString& queryType) const override;
    
    /**
     * @brief 设置查询超时时间
     * @param timeoutMs 超时时间（毫秒）
     */
    void setQueryTimeout(int timeoutMs);
    
    /**
     * @brief 获取查询超时时间
     * @return 超时时间（毫秒）
     */
    int getQueryTimeout() const;
    
    /**
     * @brief 获取执行统计信息
     * @return 统计信息映射
     */
    QVariantMap getStatistics() const;
    
    /**
     * @brief 清除统计信息
     */
    void clearStatistics();

private:
    // 异步查询任务
    class AsyncQueryTask : public QRunnable {
    public:
        AsyncQueryTask(QueryBus* bus, std::shared_ptr<IQuery> query, 
                      std::function<void(std::shared_ptr<IQueryResult>)> callback);
        void run() override;
        
    private:
        QueryBus* m_bus;
        std::shared_ptr<IQuery> m_query;
        std::function<void(std::shared_ptr<IQueryResult>)> m_callback;
    };
    
    // 处理器管理
    mutable QMutex m_handlerMutex;
    QMap<QString, std::shared_ptr<IQueryHandler>> m_handlers;
    
    // 配置
    int m_queryTimeoutMs = 30000; // 30秒默认超时
    
    // 统计信息
    mutable QMutex m_statsMutex;
    int m_executedCount = 0;
    int m_successCount = 0;
    int m_failedCount = 0;
    qint64 m_totalExecutionTime = 0;
    QMap<QString, int> m_queryTypeStats;
    
    /**
     * @brief 执行单个查询
     * @param query 要执行的查询
     * @return 查询结果
     */
    std::shared_ptr<IQueryResult> executeQuery(std::shared_ptr<IQuery> query);
    
    /**
     * @brief 查找查询处理器
     * @param queryType 查询类型
     * @return 处理器实例，如果不存在返回nullptr
     */
    std::shared_ptr<IQueryHandler> findHandler(const QString& queryType) const;
    
    /**
     * @brief 记录查询执行统计
     * @param queryType 查询类型
     * @param success 是否成功
     * @param executionTime 执行时间
     */
    void recordStatistics(const QString& queryType, bool success, qint64 executionTime);
    
    /**
     * @brief 验证查询有效性
     * @param query 查询对象
     * @return 验证结果
     */
    std::shared_ptr<IQueryResult> validateQuery(std::shared_ptr<IQuery> query);
};

} // namespace RCS
