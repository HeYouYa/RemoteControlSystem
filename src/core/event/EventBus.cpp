#include "EventBus.h"
#include <QDebug>
#include <QUuid>

namespace RCS {

EventBus::EventBus(QObject* parent)
    : IEventBus(parent)
{
    qDebug() << "[EventBus] 创建事件总线";
}

EventBus::~EventBus()
{
    QMutexLocker locker(&m_mutex);
    m_subscriptions.clear();
    m_eventSubscriptions.clear();
    qDebug() << "[EventBus] 销毁事件总线";
}

void EventBus::publish(std::shared_ptr<IEvent> event)
{
    if (!event) {
        qWarning() << "[EventBus] 尝试发布空事件";
        return;
    }
    
    QString eventType = event->getType();
    
    // 发出 Qt 信号
    emit eventPublished(eventType, event->getData());
    
    // 获取订阅者列表（需要复制，避免在回调中修改订阅列表导致死锁）
    QList<EventSubscriber> subscribers;
    {
        QMutexLocker locker(&m_mutex);
        QStringList subscriptionIds = m_eventSubscriptions.value(eventType);
        
        for (const QString& subId : subscriptionIds) {
            if (m_subscriptions.contains(subId)) {
                subscribers.append(m_subscriptions[subId].callback);
            }
        }
    }
    
    // 同步调用所有订阅者（简化设计，不需要异步队列）
    int handlerCount = 0;
    for (const auto& subscriber : subscribers) {
        try {
            subscriber(event);
            handlerCount++;
        } catch (const std::exception& e) {
            qWarning() << "[EventBus] 事件处理异常:" << e.what();
        } catch (...) {
            qWarning() << "[EventBus] 事件处理未知异常";
        }
    }
    
    // 发出处理完成信号
    if (handlerCount > 0) {
        emit eventProcessed(eventType, handlerCount);
    }
}

QString EventBus::subscribe(const QString& eventType, EventSubscriber subscriber)
{
    if (!subscriber) {
        qWarning() << "[EventBus] 尝试订阅空回调";
        return QString();
    }
    
    QMutexLocker locker(&m_mutex);
    
    QString subscriptionId = generateSubscriptionId();
    
    Subscription sub;
    sub.id = subscriptionId;
    sub.eventType = eventType;
    sub.callback = subscriber;
    
    m_subscriptions[subscriptionId] = sub;
    m_eventSubscriptions[eventType].append(subscriptionId);
    
    qDebug() << "[EventBus] 新订阅:" << eventType << "ID:" << subscriptionId;
    
    return subscriptionId;
}

void EventBus::unsubscribe(const QString& subscriptionId)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_subscriptions.contains(subscriptionId)) {
        qWarning() << "[EventBus] 订阅ID不存在:" << subscriptionId;
        return;
    }
    
    QString eventType = m_subscriptions[subscriptionId].eventType;
    m_subscriptions.remove(subscriptionId);
    m_eventSubscriptions[eventType].removeAll(subscriptionId);
    
    // 如果该事件类型没有订阅者了，删除映射
    if (m_eventSubscriptions[eventType].isEmpty()) {
        m_eventSubscriptions.remove(eventType);
    }
    
    qDebug() << "[EventBus] 取消订阅:" << eventType << "ID:" << subscriptionId;
}

QString EventBus::generateSubscriptionId() const
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

} // namespace RCS
