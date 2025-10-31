#include "EventBus.h"
#include <algorithm>

namespace RCS {

EventBus::EventBus(QObject* parent)
    : IEventBus(parent)
    , m_processTimer(new QTimer(this))
{
    qDebug() << "创建事件总线";
    
    // 设置处理定时器
    m_processTimer->setInterval(5); // 200Hz处理频率
    m_processTimer->setSingleShot(false);
    connect(m_processTimer, &QTimer::timeout, this, &EventBus::processEventQueue);
    m_processTimer->start();
}

EventBus::~EventBus()
{
    qDebug() << "销毁事件总线";
    qDebug() << "事件统计 - 发布:" << m_publishedCount << "处理:" << m_processedCount;
}

void EventBus::publish(std::shared_ptr<IEvent> event)
{
    if (!event) {
        qWarning() << "尝试发布空事件";
        return;
    }
    
//    qDebug() << "发布事件:" << event->getType() << "来源:" << event->getSource();
    
    m_publishedCount++;
    
    // 发送发布信号
    emit eventPublished(event->getType(), event->getData());
    
    if (m_asyncMode) {
        // 异步模式：添加到队列
        QMutexLocker locker(&m_queueMutex);
        
        QueuedEvent queuedEvent;
        queuedEvent.event = event;
        queuedEvent.queueTime = QDateTime::currentDateTime();
        
        m_eventQueue.enqueue(queuedEvent);
        
//        qDebug() << "事件已加入队列，当前队列长度:" << m_eventQueue.size();
    } else {
        // 同步模式：立即处理
        processImmediate(event);
    }
}

QString EventBus::subscribe(const QString& eventType, EventSubscriber subscriber)
{
    if (!subscriber) {
        qWarning() << "尝试订阅空回调函数:" << eventType;
        return QString();
    }
    
    QMutexLocker locker(&m_subscriptionMutex);
    
    QString subscriptionId = generateUniqueId();
    
    Subscription subscription;
    subscription.id = subscriptionId;
    subscription.eventType = eventType;
    subscription.callback = subscriber;
    subscription.isActive = true;
    
    m_subscriptions[subscriptionId] = subscription;
    
    // 更新事件订阅映射
    if (!m_eventSubscriptions.contains(eventType)) {
        m_eventSubscriptions[eventType] = QStringList();
    }
    m_eventSubscriptions[eventType].append(subscriptionId);
    
    qDebug() << "添加事件订阅:" << eventType << "订阅ID:" << subscriptionId;
    return subscriptionId;
}

void EventBus::registerHandler(const QString& eventType, std::shared_ptr<IEventHandler> handler)
{
    if (!handler) {
        qWarning() << "尝试注册空事件处理器:" << eventType;
        return;
    }
    
    QMutexLocker locker(&m_handlerMutex);
    
    if (!m_handlers.contains(eventType)) {
        m_handlers[eventType] = QList<std::shared_ptr<IEventHandler>>();
    }
    
    // 检查是否已存在相同处理器
    auto& handlerList = m_handlers[eventType];
    for (auto existingHandler : handlerList) {
        if (existingHandler && existingHandler->getName() == handler->getName()) {
            qWarning() << "事件处理器已存在:" << eventType << "处理器:" << handler->getName();
            return;
        }
    }
    
    handlerList.append(handler);
    
    // 按优先级排序
    std::sort(handlerList.begin(), handlerList.end(), 
              [](const std::shared_ptr<IEventHandler>& a, const std::shared_ptr<IEventHandler>& b) {
                  return a->getPriority() > b->getPriority();
              });
    
    qDebug() << "注册事件处理器:" << eventType << "处理器:" << handler->getName() 
             << "优先级:" << handler->getPriority();
}

void EventBus::unsubscribe(const QString& subscriptionId)
{
    QMutexLocker locker(&m_subscriptionMutex);
    
    auto it = m_subscriptions.find(subscriptionId);
    if (it != m_subscriptions.end()) {
        QString eventType = it.value().eventType;
        m_subscriptions.erase(it);
        
        // 更新事件订阅映射
        if (m_eventSubscriptions.contains(eventType)) {
            m_eventSubscriptions[eventType].removeAll(subscriptionId);
            if (m_eventSubscriptions[eventType].isEmpty()) {
                m_eventSubscriptions.remove(eventType);
            }
        }
        
        qDebug() << "移除事件订阅:" << eventType << "订阅ID:" << subscriptionId;
    } else {
        qWarning() << "尝试移除不存在的订阅:" << subscriptionId;
    }
}

void EventBus::unregisterHandler(const QString& eventType)
{
    QMutexLocker locker(&m_handlerMutex);
    
    if (m_handlers.remove(eventType) > 0) {
        qDebug() << "注销事件处理器:" << eventType;
    } else {
        qWarning() << "尝试注销不存在的处理器:" << eventType;
    }
}

bool EventBus::hasHandler(const QString& eventType) const
{
    QMutexLocker locker(&m_handlerMutex);
    return m_handlers.contains(eventType) && !m_handlers[eventType].isEmpty();
}

void EventBus::setAsyncMode(bool async)
{
    if (m_asyncMode != async) {
        m_asyncMode = async;
        qDebug() << "设置事件处理模式:" << (async ? "异步" : "同步");
    }
}

int EventBus::getPendingEventCount() const
{
    QMutexLocker locker(&m_queueMutex);
    return m_eventQueue.size();
}

void EventBus::clearQueue()
{
    QMutexLocker locker(&m_queueMutex);
    int count = m_eventQueue.size();
    m_eventQueue.clear();
    qDebug() << "清空事件队列，清除事件数量:" << count;
}

void EventBus::pause()
{
    if (!m_isPaused) {
        m_isPaused = true;
        qDebug() << "暂停事件处理";
    }
}

void EventBus::resume()
{
    if (m_isPaused) {
        m_isPaused = false;
        qDebug() << "恢复事件处理";
    }
}

bool EventBus::isPaused() const
{
    return m_isPaused;
}

int EventBus::getSubscriberCount(const QString& eventType) const
{
    QMutexLocker locker(&m_subscriptionMutex);
    
    if (eventType.isEmpty()) {
        return m_subscriptions.size();
    } else {
        return m_eventSubscriptions.value(eventType).size();
    }
}

void EventBus::processImmediate(std::shared_ptr<IEvent> event)
{
    if (!event) {
        qWarning() << "尝试立即处理空事件";
        return;
    }
    
//    qDebug() << "立即处理事件:" << event->getType();
    processEvent(event);
    recordStatistics();
}

void EventBus::processEventQueue()
{
    if (m_isPaused || m_isProcessing) {
        return;
    }
    
    QueuedEvent queuedEvent;
    bool hasEvent = false;
    
    {
        QMutexLocker locker(&m_queueMutex);
        if (!m_eventQueue.isEmpty()) {
            queuedEvent = m_eventQueue.dequeue();
            hasEvent = true;
        }
    }
    
    if (!hasEvent) {
        return;
    }
    
    m_isProcessing = true;
    
    // 检查事件是否超时
    QDateTime now = QDateTime::currentDateTime();
    qint64 waitTime = queuedEvent.queueTime.msecsTo(now);
    
    if (waitTime > 1000) { // 1秒超时警告
        qWarning() << "事件等待时间过长:" << queuedEvent.event->getType() << "等待时间:" << waitTime << "ms";
    }
    
    // 处理事件
    processEvent(queuedEvent.event);
    recordStatistics();
    
//    qDebug() << "事件处理完成:" << queuedEvent.event->getType() << "等待时间:" << waitTime << "ms";
    
    m_isProcessing = false;
}

void EventBus::processEvent(std::shared_ptr<IEvent> event)
{
    if (!event) {
        return;
    }
    
    // 通知订阅者
    notifySubscribers(event);
    
    // 调用事件处理器
    int handlerCount = invokeHandlers(event);
    
    // 发送处理完成信号
    emit eventProcessed(event->getType(), handlerCount);
}

void EventBus::notifySubscribers(std::shared_ptr<IEvent> event)
{
    QMutexLocker locker(&m_subscriptionMutex);
    
    QString eventType = event->getType();
    
    // 获取该事件类型的所有订阅
    QStringList subscriptionIds = m_eventSubscriptions.value(eventType);
    
    // 添加通配符订阅（如果存在）
    subscriptionIds.append(m_eventSubscriptions.value("*"));
    
    for (const QString& subscriptionId : subscriptionIds) {
        auto it = m_subscriptions.find(subscriptionId);
        if (it != m_subscriptions.end() && it.value().isActive) {
            try {
                it.value().callback(event);
            } catch (const std::exception& e) {
                qWarning() << "事件订阅回调异常:" << eventType << "订阅ID:" << subscriptionId << "异常:" << e.what();
            } catch (...) {
                qWarning() << "事件订阅回调未知异常:" << eventType << "订阅ID:" << subscriptionId;
            }
        }
    }
}

int EventBus::invokeHandlers(std::shared_ptr<IEvent> event)
{
    QMutexLocker locker(&m_handlerMutex);
    
    QString eventType = event->getType();
    int handlerCount = 0;
    
    // 获取该事件类型的处理器
    if (m_handlers.contains(eventType)) {
        auto& handlerList = m_handlers[eventType];
        
        for (auto handler : handlerList) {
            if (handler && handler->canHandle(eventType)) {
                try {
                    handler->handle(event);
                    handlerCount++;
                } catch (const std::exception& e) {
                    qWarning() << "事件处理器异常:" << eventType << "处理器:" << handler->getName() << "异常:" << e.what();
                } catch (...) {
                    qWarning() << "事件处理器未知异常:" << eventType << "处理器:" << handler->getName();
                }
                
                // 如果事件不能传播，停止处理
                if (!event->canPropagate()) {
                    break;
                }
            }
        }
    }
    
    // 检查通配符处理器
    if (m_handlers.contains("*")) {
        auto& handlerList = m_handlers["*"];
        
        for (auto handler : handlerList) {
            if (handler && handler->canHandle(eventType)) {
                try {
                    handler->handle(event);
                    handlerCount++;
                } catch (const std::exception& e) {
                    qWarning() << "通配符事件处理器异常:" << eventType << "处理器:" << handler->getName() << "异常:" << e.what();
                } catch (...) {
                    qWarning() << "通配符事件处理器未知异常:" << eventType << "处理器:" << handler->getName();
                }
                
                // 如果事件不能传播，停止处理
                if (!event->canPropagate()) {
                    break;
                }
            }
        }
    }
    
    return handlerCount;
}

QString EventBus::generateUniqueId() const
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

void EventBus::recordStatistics()
{
    m_processedCount++;
    
    // 每1000次处理输出一次统计
    if (m_processedCount % 1000 == 0) {
        qDebug() << "事件处理统计 - 发布:" << m_publishedCount << "处理:" << m_processedCount 
                 << "队列长度:" << getPendingEventCount();
    }
}

} // namespace RCS

