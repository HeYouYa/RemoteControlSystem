#include "EventBus.h"
#include <algorithm>

namespace RCS {

EventBus::EventBus(QObject* parent)
    : IEventBus(parent)
    , m_processTimer(new QTimer(this))
{
    qDebug() << "创建事件总线";
    
    // 使用异步模式，避免跨线程同步调用
    m_asyncMode = true;
    qDebug() << "EventBus强制使用异步模式，确保线程安全";
    
    // 设置处理定时器 - 优化：批量处理，提高吞吐量
    m_processTimer->setInterval(1); // 1000Hz处理频率，每次批量处理多个事件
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
    
    processEvent(event);
    recordStatistics();
}

void EventBus::processEventQueue()
{
    if (m_isPaused || m_isProcessing) {
        return;
    }
    
    // ✅ 优化：增大批量处理到100个，提高吞吐量避免队列积压
    // 虽然会增加单次处理延迟(~100ms)，但可以防止队列无限增长
    const int MAX_BATCH_SIZE = 100;
    QList<QueuedEvent> batch;
    
    {
        QMutexLocker locker(&m_queueMutex);
        int batchSize = qMin(MAX_BATCH_SIZE, m_eventQueue.size());
        for (int i = 0; i < batchSize; ++i) {
            if (!m_eventQueue.isEmpty()) {
                batch.append(m_eventQueue.dequeue());
            }
        }
    }
    
    if (batch.isEmpty()) {
        return;
    }
    
    m_isProcessing = true;
    QDateTime now = QDateTime::currentDateTime();
    
    // 批量处理所有事件
    for (const auto& queuedEvent : batch) {
        qint64 waitTime = queuedEvent.queueTime.msecsTo(now);
        
        // 只在等待时间超过5秒时才警告（降低日志频率）
        if (waitTime > 5000) {
            qWarning() << "事件等待时间过长:" << queuedEvent.event->getType() << "等待时间:" << waitTime << "ms";
        }
        
        // 处理事件
        processEvent(queuedEvent.event);
        recordStatistics();
    }
    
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
    // 先复制订阅者列表，然后释放锁，最后调用回调
    // 这样可以大幅减少锁持有时间，避免阻塞其他线程
    QList<EventSubscriber> callbacks;
    QString eventType = event->getType();
    
    {
        QMutexLocker locker(&m_subscriptionMutex);
        
        // 获取该事件类型的所有订阅
        QStringList subscriptionIds = m_eventSubscriptions.value(eventType);
        
        // 添加通配符订阅（如果存在）
        subscriptionIds.append(m_eventSubscriptions.value("*"));
        
        // 复制回调函数到临时列表
        for (const QString& subscriptionId : subscriptionIds) {
            auto it = m_subscriptions.find(subscriptionId);
            if (it != m_subscriptions.end() && it.value().isActive) {
                callbacks.append(it.value().callback);
            }
        }
    }  // 锁在这里释放，持锁时间<1ms
    
    // 在锁外调用回调函数，不阻塞其他线程
    for (const auto& callback : callbacks) {
        try {
            callback(event);
        } catch (const std::exception& e) {
            qWarning() << "事件订阅回调异常:" << eventType << "异常:" << e.what();
        } catch (...) {
            qWarning() << "事件订阅回调未知异常:" << eventType;
        }
    }
}

int EventBus::invokeHandlers(std::shared_ptr<IEvent> event)
{
    // 先复制处理器列表，然后释放锁，最后调用处理器
    QList<std::shared_ptr<IEventHandler>> handlers;
    QString eventType = event->getType();
    
    {
        QMutexLocker locker(&m_handlerMutex);
        
        // 获取该事件类型的处理器
        if (m_handlers.contains(eventType)) {
            handlers.append(m_handlers[eventType]);
        }
        
        // 添加通配符处理器
        if (m_handlers.contains("*")) {
            handlers.append(m_handlers["*"]);
        }
    }  // 锁在这里释放
    
    // 在锁外调用处理器
    int handlerCount = 0;
    for (auto handler : handlers) {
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
    
    return handlerCount;
}

QString EventBus::generateUniqueId() const
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

void EventBus::recordStatistics()
{
    m_processedCount++;
    
    // 每100次处理输出一次统计，并监控队列积压
    if (m_processedCount % 100 == 0) {
        int queueLength = getPendingEventCount();
        
        qDebug() << "事件处理统计 - 发布:" << m_publishedCount
                 << "处理:" << m_processedCount
                 << "队列长度:" << queueLength;
        
        // ⚠️ 队列积压警告
        if (queueLength > 50) {
            qWarning() << "[性能警告] EventBus 队列积压:" << queueLength
                       << "建议检查订阅者处理速度";
        }
    }
}

} // namespace RCS

