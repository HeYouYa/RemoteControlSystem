#ifndef RCS_DEVICE_EVENTS_H
#define RCS_DEVICE_EVENTS_H

#include "../common/base/BaseEvent.h"
#include "../common/types/CoreTypes.h"
#include <QVariant>

namespace RCS {

// ==================== 电机事件 ====================

/**
 * @brief 电机状态变化事件
 */
class MotorStateChangedEvent : public BaseEvent
{
    Q_OBJECT
public:
    explicit MotorStateChangedEvent(quint8 motorId, 
                                   const MotorInfo& info)
        : BaseEvent("MOTOR_STATE_CHANGED", "MotorService")
        , m_motorId(motorId)
        , m_info(info)
    {}
    
    quint8 motorId() const { return m_motorId; }
    const MotorInfo& info() const { return m_info; }
    
    QVariantMap getData() const override {
        return {
            {"motorId", m_motorId},
            {"speed_rpm", m_info.speed_rpm},
            {"position", m_info.position},
            {"temperature", m_info.temperature},
            {"voltage", m_info.voltage},
            {"torque", m_info.torque},
            {"status_bits", m_info.status_bits}
        };
    }
    
private:
    quint8 m_motorId;
    MotorInfo m_info;
};

/**
 * @brief 电机错误事件
 */
class MotorErrorEvent : public BaseEvent
{
    Q_OBJECT
public:
    explicit MotorErrorEvent(quint8 motorId, 
                            const QString& error)
        : BaseEvent("MOTOR_ERROR", "MotorService")
        , m_motorId(motorId)
        , m_error(error)
    {}
    
    quint8 motorId() const { return m_motorId; }
    QString error() const { return m_error; }
    
    QVariantMap getData() const override {
        return {
            {"motorId", m_motorId},
            {"error", m_error}
        };
    }
    
private:
    quint8 m_motorId;
    QString m_error;
};

/**
 * @brief 电机校准完成事件
 */
class MotorCalibratedEvent : public BaseEvent
{
    Q_OBJECT
public:
    explicit MotorCalibratedEvent(quint8 motorId, bool success)
        : BaseEvent("MOTOR_CALIBRATED", "MotorService")
        , m_motorId(motorId)
        , m_success(success)
    {}
    
    quint8 motorId() const { return m_motorId; }
    bool success() const { return m_success; }
    
    QVariantMap getData() const override {
        return {
            {"motorId", m_motorId},
            {"success", m_success}
        };
    }
    
private:
    quint8 m_motorId;
    bool m_success;
};

// ==================== 油缸事件 ====================

/**
 * @brief 油缸状态变化事件
 */
class CylinderStateChangedEvent : public BaseEvent
{
    Q_OBJECT
public:
    explicit CylinderStateChangedEvent(quint8 cylinderId, 
                                      const CylinderInfo& info)
        : BaseEvent("CYLINDER_STATE_CHANGED", "CylinderService")
        , m_cylinderId(cylinderId)
        , m_info(info)
    {}
    
    quint8 cylinderId() const { return m_cylinderId; }
    const CylinderInfo& info() const { return m_info; }
    
    QVariantMap getData() const override {
        return {
            {"cylinderId", m_cylinderId},
            {"status", m_info.status},
            {"position", m_info.position}
        };
    }
    
private:
    quint8 m_cylinderId;
    CylinderInfo m_info;
};

/**
 * @brief 油缸错误事件
 */
class CylinderErrorEvent : public BaseEvent
{
    Q_OBJECT
public:
    explicit CylinderErrorEvent(quint8 cylinderId, 
                               const QString& error)
        : BaseEvent("CYLINDER_ERROR", "CylinderService")
        , m_cylinderId(cylinderId)
        , m_error(error)
    {}
    
    quint8 cylinderId() const { return m_cylinderId; }
    QString error() const { return m_error; }
    
    QVariantMap getData() const override {
        return {
            {"cylinderId", m_cylinderId},
            {"error", m_error}
        };
    }
    
private:
    quint8 m_cylinderId;
    QString m_error;
};

// ==================== 相机事件 ====================

/**
 * @brief 相机响应事件
 */
class CameraResponseEvent : public BaseEvent
{
    Q_OBJECT
public:
    explicit CameraResponseEvent(quint8 cameraId, 
                                CameraCmdId cmdId,
                                const QByteArray& response)
        : BaseEvent("CAMERA_RESPONSE", "CameraService")
        , m_cameraId(cameraId)
        , m_cmdId(cmdId)
        , m_response(response)
    {}
    
    quint8 cameraId() const { return m_cameraId; }
    CameraCmdId cmdId() const { return m_cmdId; }
    QByteArray response() const { return m_response; }
    
    QVariantMap getData() const override {
        return {
            {"cameraId", m_cameraId},
            {"cmdId", static_cast<int>(m_cmdId)},
            {"response", m_response}
        };
    }
    
private:
    quint8 m_cameraId;
    CameraCmdId m_cmdId;
    QByteArray m_response;
};

/**
 * @brief 相机错误事件
 */
class CameraErrorEvent : public BaseEvent
{
    Q_OBJECT
public:
    explicit CameraErrorEvent(quint8 cameraId, 
                             const QString& error)
        : BaseEvent("CAMERA_ERROR", "CameraService")
        , m_cameraId(cameraId)
        , m_error(error)
    {}
    
    quint8 cameraId() const { return m_cameraId; }
    QString error() const { return m_error; }
    
    QVariantMap getData() const override {
        return {
            {"cameraId", m_cameraId},
            {"error", m_error}
        };
    }
    
private:
    quint8 m_cameraId;
    QString m_error;
};

/**
 * @brief 相机视频帧事件
 */
class CameraFrameEvent : public BaseEvent
{
    Q_OBJECT
public:
    explicit CameraFrameEvent(quint8 cameraId, 
                             const QByteArray& frameData)
        : BaseEvent("CAMERA_FRAME", "CameraService")
        , m_cameraId(cameraId)
        , m_frameData(frameData)
    {}
    
    quint8 cameraId() const { return m_cameraId; }
    QByteArray frameData() const { return m_frameData; }
    
    QVariantMap getData() const override {
        return {
            {"cameraId", m_cameraId},
            {"frameSize", m_frameData.size()}
        };
    }
    
private:
    quint8 m_cameraId;
    QByteArray m_frameData;
};

} // namespace RCS

#endif // RCS_DEVICE_EVENTS_H



