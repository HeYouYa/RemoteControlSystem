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
    void unsubscribe(const QString& subscriptionId) override;

private:
    // 订阅者管理
    struct Subscription {
        QString id;
        QString eventType;
        EventSubscriber callback;
    };
    
    mutable QMutex m_mutex;
    QMap<QString, Subscription> m_subscriptions;              // subscriptionId -> Subscription
    QMap<QString, QStringList> m_eventSubscriptions;          // eventType -> subscriptionIds
    
    /**
     * @brief 生成唯一订阅ID
     */
    QString generateSubscriptionId() const;
};

} // namespace RCS
