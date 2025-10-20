#pragma once

#include <QObject>
#include <QString>
#include <QVariantMap>
#include <QVariant>
#include <QDateTime>
#include <memory>
#include <functional>

namespace RCS {

/**
 * @brief 查询接口
 */
class IQuery {
public:
    virtual ~IQuery() = default;
    
    /**
     * @brief 获取查询类型
     * @return 查询类型字符串
     */
    virtual QString getType() const = 0;
    
    /**
     * @brief 获取查询参数
     * @return 查询参数
     */
    virtual QVariantMap getParameters() const = 0;
    
    /**
     * @brief 获取查询时间戳
     * @return 查询创建时间
     */
    virtual QDateTime getTimestamp() const = 0;
    
    /**
     * @brief 获取查询优先级
     * @return 优先级（数值越大优先级越高）
     */
    virtual int getPriority() const { return 0; }
    
    /**
     * @brief 检查查询是否有效
     * @return 如果查询有效返回true
     */
    virtual bool isValid() const { return true; }
};

/**
 * @brief 查询结果接口
 */
class IQueryResult {
public:
    virtual ~IQueryResult() = default;
    
    /**
     * @brief 检查查询是否成功
     * @return 如果成功返回true
     */
    virtual bool isSuccess() const = 0;
    
    /**
     * @brief 获取查询结果数据
     * @return 结果数据
     */
    virtual QVariant getData() const = 0;
    
    /**
     * @brief 获取错误信息
     * @return 错误信息，成功时为空
     */
    virtual QString getError() const = 0;
    
    /**
     * @brief 获取执行时间
     * @return 查询执行耗时（毫秒）
     */
    virtual qint64 getExecutionTime() const = 0;
};

/**
 * @brief 查询处理器接口
 */
class IQueryHandler {
public:
    virtual ~IQueryHandler() = default;
    
    /**
     * @brief 处理查询
     * @param query 要处理的查询
     * @return 查询结果
     */
    virtual std::shared_ptr<IQueryResult> handle(std::shared_ptr<IQuery> query) = 0;
    
    /**
     * @brief 检查是否可以处理指定类型的查询
     * @param queryType 查询类型
     * @return 如果可以处理返回true
     */
    virtual bool canHandle(const QString& queryType) const = 0;
    
    /**
     * @brief 获取处理器名称
     * @return 处理器名称
     */
    virtual QString getName() const = 0;
};

/**
 * @brief 查询总线接口
 */
class IQueryBus : public QObject {
    Q_OBJECT
    
public:
    explicit IQueryBus(QObject* parent = nullptr) : QObject(parent) {}
    virtual ~IQueryBus() = default;
    
    /**
     * @brief 执行查询（同步）
     * @param query 要执行的查询
     * @return 查询结果
     */
    virtual std::shared_ptr<IQueryResult> execute(std::shared_ptr<IQuery> query) = 0;
    
    /**
     * @brief 异步执行查询
     * @param query 要执行的查询
     * @param callback 结果回调
     */
    virtual void executeAsync(std::shared_ptr<IQuery> query, 
                             std::function<void(std::shared_ptr<IQueryResult>)> callback) = 0;
    
    /**
     * @brief 注册查询处理器
     * @param queryType 查询类型
     * @param handler 查询处理器
     */
    virtual void registerHandler(const QString& queryType, std::shared_ptr<IQueryHandler> handler) = 0;
    
    /**
     * @brief 注销查询处理器
     * @param queryType 查询类型
     */
    virtual void unregisterHandler(const QString& queryType) = 0;
    
    /**
     * @brief 检查是否有处理器可以处理指定查询
     * @param queryType 查询类型
     * @return 如果有处理器可以处理返回true
     */
    virtual bool hasHandler(const QString& queryType) const = 0;

signals:
    /**
     * @brief 查询执行完成信号
     * @param queryType 查询类型
     * @param success 是否成功
     * @param executionTime 执行时间
     */
    void queryExecuted(const QString& queryType, bool success, qint64 executionTime);
    
    /**
     * @brief 查询执行失败信号
     * @param queryType 查询类型
     * @param error 错误信息
     */
    void queryFailed(const QString& queryType, const QString& error);
};

} // namespace RCS
