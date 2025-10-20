#pragma once

#include <QObject>
#include <QString>
#include <QVariantMap>
#include <QDateTime>
#include <functional>
#include <memory>

namespace RCS {

/**
 * @brief 事件接口
 */
class IEvent {
public:
    virtual ~IEvent() = default;
    
    /**
     * @brief 获取事件类型
     * @return 事件类型字符串
     */
    virtual QString getType() const = 0;
    
    /**
     * @brief 获取事件数据
     * @return 事件携带的数据
     */
    virtual QVariantMap getData() const = 0;
    
    /**
     * @brief 获取事件时间戳
     * @return 事件发生时间
     */
    virtual QDateTime getTimestamp() const = 0;
    
    /**
     * @brief 获取事件源
     * @return 事件来源标识
     */
    virtual QString getSource() const = 0;
    
    /**
     * @brief 获取事件优先级
     * @return 事件优先级（数值越大优先级越高）
     */
    virtual int getPriority() const { return 0; }
    
    /**
     * @brief 检查事件是否可以传播
     * @return 如果可以传播返回true
     */
    virtual bool canPropagate() const { return true; }
};

/**
 * @brief 事件处理器接口
 */
class IEventHandler {
public:
    virtual ~IEventHandler() = default;
    
    /**
     * @brief 处理事件
     * @param event 要处理的事件
     */
    virtual void handle(std::shared_ptr<IEvent> event) = 0;
    
    /**
     * @brief 检查是否可以处理指定类型的事件
     * @param eventType 事件类型
     * @return 如果可以处理返回true
     */
    virtual bool canHandle(const QString& eventType) const = 0;
    
    /**
     * @brief 获取处理器名称
     * @return 处理器名称
     */
    virtual QString getName() const = 0;
    
    /**
     * @brief 获取处理器优先级
     * @return 处理器优先级（数值越大优先级越高）
     */
    virtual int getPriority() const { return 0; }
};

/**
 * @brief 事件订阅者回调类型
 */
using EventSubscriber = std::function<void(std::shared_ptr<IEvent>)>;

/**
 * @brief 事件总线接口
 */
class IEventBus : public QObject {
    Q_OBJECT
    
public:
    explicit IEventBus(QObject* parent = nullptr) : QObject(parent) {}
    virtual ~IEventBus() = default;
    
    /**
     * @brief 发布事件
     * @param event 要发布的事件
     */
    virtual void publish(std::shared_ptr<IEvent> event) = 0;
    
    /**
     * @brief 订阅事件
     * @param eventType 事件类型
     * @param subscriber 订阅回调
     * @return 订阅ID
     */
    virtual QString subscribe(const QString& eventType, EventSubscriber subscriber) = 0;
    
    /**
     * @brief 注册事件处理器
     * @param eventType 事件类型
     * @param handler 事件处理器
     */
    virtual void registerHandler(const QString& eventType, std::shared_ptr<IEventHandler> handler) = 0;
    
    /**
     * @brief 取消订阅
     * @param subscriptionId 订阅ID
     */
    virtual void unsubscribe(const QString& subscriptionId) = 0;
    
    /**
     * @brief 注销事件处理器
     * @param eventType 事件类型
     */
    virtual void unregisterHandler(const QString& eventType) = 0;
    
    /**
     * @brief 检查是否有处理器可以处理指定事件
     * @param eventType 事件类型
     * @return 如果有处理器可以处理返回true
     */
    virtual bool hasHandler(const QString& eventType) const = 0;
    
    /**
     * @brief 清空事件队列
     */
    virtual void clearQueue() = 0;

signals:
    /**
     * @brief 事件发布信号
     * @param eventType 事件类型
     * @param eventData 事件数据
     */
    void eventPublished(const QString& eventType, const QVariantMap& eventData);
    
    /**
     * @brief 事件处理完成信号
     * @param eventType 事件类型
     * @param handlerCount 处理器数量
     */
    void eventProcessed(const QString& eventType, int handlerCount);
};

} // namespace RCS
