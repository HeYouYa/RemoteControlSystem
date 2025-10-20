#pragma once

#include <QObject>
#include <QQueue>
#include <QMutex>
#include <QTimer>
#include <QDebug>
#include <QUuid>
#include <memory>
#include <functional>
#include "../../common/interfaces/IEvent.h"

namespace RCS {

/**
 * @brief 基础事件实现
 */
class Event : public IEvent {
public:
    Event(const QString& type, const QVariantMap& data = QVariantMap(), const QString& source = QString())
        : m_type(type), m_data(data), m_source(source), m_timestamp(QDateTime::currentDateTime()) {}
    
    QString getType() const override { return m_type; }
    QVariantMap getData() const override { return m_data; }
    QDateTime getTimestamp() const override { return m_timestamp; }
    QString getSource() const override { return m_source; }

private:
    QString m_type;
    QVariantMap m_data;
    QString m_source;
    QDateTime m_timestamp;
};

/**
 * @brief 事件总线实现
 * 
 * 提供事件的发布、订阅和异步处理功能
 */
class EventBus : public IEventBus {
    Q_OBJECT
    
public:
    explicit EventBus(QObject* parent = nullptr);
    virtual ~EventBus();
    
    // IEventBus接口实现
    void publish(std::shared_ptr<IEvent> event) override;
    QString subscribe(const QString& eventType, EventSubscriber subscriber) override;
    void registerHandler(const QString& eventType, std::shared_ptr<IEventHandler> handler) override;
    void unsubscribe(const QString& subscriptionId) override;
    void unregisterHandler(const QString& eventType) override;
    bool hasHandler(const QString& eventType) const override;
    
    /**
     * @brief 设置异步处理模式
     * @param async 是否异步处理
     */
    void setAsyncMode(bool async);
    
    /**
     * @brief 获取待处理事件数量
     * @return 队列中的事件数量
     */
    int getPendingEventCount() const;
    
    /**
     * @brief 清空事件队列
     */
    void clearQueue();
    
    /**
     * @brief 暂停事件处理
     */
    void pause();
    
    /**
     * @brief 恢复事件处理
     */
    void resume();
    
    /**
     * @brief 检查是否已暂停
     * @return 如果已暂停返回true
     */
    bool isPaused() const;
    
    /**
     * @brief 获取订阅者数量
     * @param eventType 事件类型，为空则返回总数
     * @return 订阅者数量
     */
    int getSubscriberCount(const QString& eventType = QString()) const;

public slots:
    /**
     * @brief 立即处理事件（同步）
     * @param event 要处理的事件
     */
    void processImmediate(std::shared_ptr<IEvent> event);

private slots:
    void processEventQueue();

private:
    // 事件队列管理
    struct QueuedEvent {
        std::shared_ptr<IEvent> event;
        QDateTime queueTime;
        
        bool operator<(const QueuedEvent& other) const {
            // 优先级高的排在前面
            return event->getPriority() < other.event->getPriority();
        }
    };
    
    mutable QMutex m_queueMutex;
    QQueue<QueuedEvent> m_eventQueue;
    QTimer* m_processTimer;
    bool m_isProcessing = false;
    bool m_isPaused = false;
    bool m_asyncMode = true;
    
    // 订阅者管理
    struct Subscription {
        QString id;
        QString eventType;
        EventSubscriber callback;
        bool isActive = true;
    };
    
    mutable QMutex m_subscriptionMutex;
    QMap<QString, Subscription> m_subscriptions;
    QMap<QString, QStringList> m_eventSubscriptions; // eventType -> subscriptionIds
    
    // 处理器管理
    mutable QMutex m_handlerMutex;
    QMap<QString, QList<std::shared_ptr<IEventHandler>>> m_handlers;
    
    // 统计信息
    int m_publishedCount = 0;
    int m_processedCount = 0;
    
    /**
     * @brief 处理单个事件
     * @param event 要处理的事件
     */
    void processEvent(std::shared_ptr<IEvent> event);
    
    /**
     * @brief 通知订阅者
     * @param event 事件
     */
    void notifySubscribers(std::shared_ptr<IEvent> event);
    
    /**
     * @brief 调用事件处理器
     * @param event 事件
     * @return 处理器数量
     */
    int invokeHandlers(std::shared_ptr<IEvent> event);
    
    /**
     * @brief 生成唯一ID
     * @return 唯一标识符
     */
    QString generateUniqueId() const;
    
    /**
     * @brief 记录统计信息
     */
    void recordStatistics();
};

} // namespace RCS
