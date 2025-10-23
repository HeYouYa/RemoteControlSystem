#pragma once

#include "../interfaces/IQuery.h"
#include <QObject>
#include <QDateTime>
#include <QString>
#include <QVariantMap>

namespace RCS {

/**
 * @brief 查询基类
 * 
 * 提供查询的通用实现，子类只需实现业务相关的 getParameters() 方法
 * 
 * 使用示例：
 * @code
 * class MyQuery : public BaseQuery {
 *     Q_OBJECT
 * public:
 *     MyQuery(const QString& id)
 *         : BaseQuery("MY_QUERY")
 *         , m_id(id)
 *     {}
 *     
 *     QVariantMap getParameters() const override {
 *         return {{"id", m_id}};
 *     }
 *     
 * private:
 *     QString m_id;
 * };
 * @endcode
 */
class BaseQuery : public QObject, public IQuery
{
    Q_OBJECT
    
public:
    /**
     * @brief 构造函数
     * @param type 查询类型
     * @param parent 父对象（可选）
     */
    explicit BaseQuery(const QString& type, QObject* parent = nullptr)
        : QObject(parent)
        , m_type(type)
        , m_timestamp(QDateTime::currentDateTime())
        , m_priority(0)
    {
    }
    
    virtual ~BaseQuery() = default;
    
    // ============ IQuery 接口实现 ============
    
    /**
     * @brief 获取查询类型
     * @return 查询类型字符串
     * @note 使用 final 防止子类覆盖
     */
    QString getType() const override final { 
        return m_type; 
    }
    
    /**
     * @brief 获取查询时间戳
     * @return 查询创建时间
     * @note 使用 final 防止子类覆盖
     */
    QDateTime getTimestamp() const override final { 
        return m_timestamp; 
    }
    
    /**
     * @brief 获取查询优先级
     * @return 优先级（数值越大优先级越高）
     */
    int getPriority() const override { 
        return m_priority; 
    }
    
    /**
     * @brief 检查查询是否有效
     * @return 默认返回 true，子类可覆盖进行自定义验证
     */
    bool isValid() const override { 
        return true; 
    }
    
    /**
     * @brief 获取查询参数
     * @return 查询参数
     * @note 子类必须实现此方法
     */
    virtual QVariantMap getParameters() const override = 0;
    
    // ============ 便利方法 ============
    
    /**
     * @brief 设置查询优先级
     * @param priority 优先级值
     */
    void setPriority(int priority) { 
        m_priority = priority; 
    }
    
protected:
    QString m_type;          ///< 查询类型
    QDateTime m_timestamp;   ///< 查询创建时间
    int m_priority;          ///< 查询优先级
};

} // namespace RCS

