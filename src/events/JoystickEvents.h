#ifndef RCS_JOYSTICK_EVENTS_H
#define RCS_JOYSTICK_EVENTS_H

#include "../common/base/BaseEvent.h"

namespace RCS {

/**
 * @brief 手柄连接事件
 */
class JoystickConnectedEvent : public BaseEvent
{
    Q_OBJECT
public:
    explicit JoystickConnectedEvent(int joystickId, const QString& name = QString())
        : BaseEvent("JOYSTICK_CONNECTED", "JoystickService")
        , m_joystickId(joystickId)
        , m_name(name)
    {
    }
    
    int joystickId() const { return m_joystickId; }
    QString name() const { return m_name; }
    
    QVariantMap getData() const override {
        return {
            {"joystickId", m_joystickId},
            {"name", m_name}
        };
    }
    
private:
    int m_joystickId;
    QString m_name;
};

/**
 * @brief 手柄断开事件
 */
class JoystickDisconnectedEvent : public BaseEvent
{
    Q_OBJECT
public:
    explicit JoystickDisconnectedEvent(int joystickId, const QString& name = QString())
        : BaseEvent("JOYSTICK_DISCONNECTED", "JoystickService")
        , m_joystickId(joystickId)
        , m_name(name)
    {
    }
    
    int joystickId() const { return m_joystickId; }
    QString name() const { return m_name; }
    
    QVariantMap getData() const override {
        return {
            {"joystickId", m_joystickId},
            {"name", m_name}
        };
    }
    
private:
    int m_joystickId;
    QString m_name;
};

/**
 * @brief 手柄按钮按下事件
 */
class JoystickButtonPressedEvent : public BaseEvent
{
    Q_OBJECT
public:
    explicit JoystickButtonPressedEvent(int joystickId, int button)
        : BaseEvent("JOYSTICK_BUTTON_PRESSED", "JoystickService")
        , m_joystickId(joystickId)
        , m_button(button)
    {
    }
    
    int joystickId() const { return m_joystickId; }
    int button() const { return m_button; }
    
    QVariantMap getData() const override {
        return {
            {"joystickId", m_joystickId},
            {"button", m_button}
        };
    }
    
private:
    int m_joystickId;
    int m_button;
};

/**
 * @brief 手柄按钮释放事件
 */
class JoystickButtonReleasedEvent : public BaseEvent
{
    Q_OBJECT
public:
    explicit JoystickButtonReleasedEvent(int joystickId, int button)
        : BaseEvent("JOYSTICK_BUTTON_RELEASED", "JoystickService")
        , m_joystickId(joystickId)
        , m_button(button)
    {
    }
    
    int joystickId() const { return m_joystickId; }
    int button() const { return m_button; }
    
    QVariantMap getData() const override {
        return {
            {"joystickId", m_joystickId},
            {"button", m_button}
        };
    }
    
private:
    int m_joystickId;
    int m_button;
};

/**
 * @brief 手柄轴变化事件
 */
class JoystickAxisChangedEvent : public BaseEvent
{
    Q_OBJECT
public:
    explicit JoystickAxisChangedEvent(int joystickId, int axis, double value)
        : BaseEvent("JOYSTICK_AXIS_CHANGED", "JoystickService")
        , m_joystickId(joystickId)
        , m_axis(axis)
        , m_value(value)
    {
    }
    
    int joystickId() const { return m_joystickId; }
    int axis() const { return m_axis; }
    double value() const { return m_value; }
    
    QVariantMap getData() const override { 
        return {
            {"joystickId", m_joystickId},
            {"axis", m_axis},
            {"value", m_value}
        };
    }
    
private:
    int m_joystickId;
    int m_axis;
    double m_value;
};

/**
 * @brief 手柄控制激活事件（门控激活）
 */
class JoystickControlActivatedEvent : public BaseEvent
{
    Q_OBJECT
public:
    explicit JoystickControlActivatedEvent(int joystickId, int targetId, const QString& targetType)
        : BaseEvent("JOYSTICK_CONTROL_ACTIVATED", "JoystickService")
        , m_joystickId(joystickId)
        , m_targetId(targetId)
        , m_targetType(targetType)
    {
    }
    
    int joystickId() const { return m_joystickId; }
    int targetId() const { return m_targetId; }
    QString targetType() const { return m_targetType; }
    
    QVariantMap getData() const override { 
        return {
            {"joystickId", m_joystickId},
            {"targetId", m_targetId},
            {"targetType", m_targetType}
        };
    }
    
private:
    int m_joystickId;
    int m_targetId;
    QString m_targetType;
};

} // namespace RCS

#endif // RCS_JOYSTICK_EVENTS_H
