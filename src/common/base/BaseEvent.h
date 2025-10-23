#pragma once

#include "../interfaces/IEvent.h"
#include <QObject>
#include <QDateTime>
#include <QString>
#include <QVariantMap>

namespace RCS {

/**
 * @brief 事件基类
 * 
 * 提供事件的通用实现，子类只需实现业务相关的 getData() 方法
 * 
 * 使用示例：
 * @code
 * class MyEvent : public BaseEvent {
 *     Q_OBJECT
 * public:
 *     MyEvent(const QString& data)
 *         : BaseEvent("MY_EVENT", "MySource")
 *         , m_data(data)
 *     {}
 *     
 *     QVariantMap getData() const override {
 *         return {{"data", m_data}};
 *     }
 *     
 * private:
 *     QString m_data;
 * };
 * @endcode
 */
class BaseEvent : public QObject, public IEvent
{
    Q_OBJECT
    
public:
    /**
     * @brief 构造函数
     * @param type 事件类型
     * @param source 事件源（可选）
     * @param parent 父对象（可选）
     */
    explicit BaseEvent(const QString& type,
                      const QString& source = QString(),
                      QObject* parent = nullptr)
        : QObject(parent)
        , m_type(type)
        , m_source(source)
        , m_timestamp(QDateTime::currentDateTime())
        , m_priority(0)
    {
    }
    
    virtual ~BaseEvent() = default;
    
    // ============ IEvent 接口实现 ============
    
    /**
     * @brief 获取事件类型
     * @return 事件类型字符串
     * @note 使用 final 防止子类覆盖
     */
    QString getType() const override final { 
        return m_type; 
    }
    
    /**
     * @brief 获取事件源
     * @return 事件来源标识
     * @note 使用 final 防止子类覆盖
     */
    QString getSource() const override final { 
        return m_source; 
    }
    
    /**
     * @brief 获取事件时间戳
     * @return 事件发生时间
     * @note 使用 final 防止子类覆盖
     */
    QDateTime getTimestamp() const override final { 
        return m_timestamp; 
    }
    
    /**
     * @brief 获取事件优先级
     * @return 优先级（数值越大优先级越高）
     */
    int getPriority() const override { 
        return m_priority; 
    }
    
    /**
     * @brief 检查事件是否可以传播
     * @return 默认返回 true，允许传播
     */
    bool canPropagate() const override { 
        return true; 
    }
    
    /**
     * @brief 获取事件数据
     * @return 事件携带的数据
     * @note 子类必须实现此方法
     */
    virtual QVariantMap getData() const override = 0;
    
    // ============ 便利方法 ============
    
    /**
     * @brief 设置事件优先级
     * @param priority 优先级值
     */
    void setPriority(int priority) { 
        m_priority = priority; 
    }
    
protected:
    QString m_type;          ///< 事件类型
    QString m_source;        ///< 事件源
    QDateTime m_timestamp;   ///< 事件发生时间
    int m_priority;          ///< 事件优先级
};

} // namespace RCS

