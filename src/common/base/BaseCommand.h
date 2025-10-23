#pragma once

#include "../interfaces/ICommand.h"
#include <QObject>
#include <QDateTime>
#include <QString>
#include <QVariantMap>

namespace RCS {

/**
 * @brief 命令基类
 * 
 * 提供命令的通用实现，子类只需实现业务相关的 getPayload() 方法
 * 
 * 使用示例：
 * @code
 * class MyCommand : public BaseCommand {
 *     Q_OBJECT
 * public:
 *     MyCommand(const QString& param)
 *         : BaseCommand("MY_COMMAND")
 *         , m_param(param)
 *     {}
 *     
 *     QVariantMap getPayload() const override {
 *         return {{"param", m_param}};
 *     }
 *     
 * private:
 *     QString m_param;
 * };
 * @endcode
 */
class BaseCommand : public QObject, public ICommand
{
    Q_OBJECT
    
public:
    /**
     * @brief 构造函数
     * @param type 命令类型
     * @param targetId 目标ID（可选）
     * @param parent 父对象（可选）
     */
    explicit BaseCommand(const QString& type, 
                        const QString& targetId = QString(),
                        QObject* parent = nullptr)
        : QObject(parent)
        , m_type(type)
        , m_targetId(targetId)
        , m_timestamp(QDateTime::currentDateTime())
        , m_priority(0)
    {
    }
    
    virtual ~BaseCommand() = default;
    
    // ============ ICommand 接口实现 ============
    
    /**
     * @brief 获取命令类型
     * @return 命令类型字符串
     * @note 使用 final 防止子类覆盖
     */
    QString getType() const override final { 
        return m_type; 
    }
    
    /**
     * @brief 获取目标ID
     * @return 目标ID
     * @note 使用 final 防止子类覆盖
     */
    QString getTargetId() const override final { 
        return m_targetId; 
    }
    
    /**
     * @brief 获取命令时间戳
     * @return 命令创建时间
     * @note 使用 final 防止子类覆盖
     */
    QDateTime getTimestamp() const override final { 
        return m_timestamp; 
    }
    
    /**
     * @brief 获取命令优先级
     * @return 优先级（数值越大优先级越高）
     */
    int getPriority() const override { 
        return m_priority; 
    }
    
    /**
     * @brief 检查命令是否有效
     * @return 默认返回 true，子类可覆盖进行自定义验证
     */
    bool isValid() const override { 
        return true; 
    }
    
    /**
     * @brief 获取命令载荷
     * @return 命令携带的数据
     * @note 子类必须实现此方法
     */
    virtual QVariantMap getPayload() const override = 0;
    
    // ============ 便利方法 ============
    
    /**
     * @brief 设置命令优先级
     * @param priority 优先级值
     */
    void setPriority(int priority) { 
        m_priority = priority; 
    }
    
protected:
    QString m_type;          ///< 命令类型
    QString m_targetId;      ///< 目标ID
    QDateTime m_timestamp;   ///< 命令创建时间
    int m_priority;          ///< 命令优先级
};

} // namespace RCS

