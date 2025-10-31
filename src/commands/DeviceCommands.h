#ifndef RCS_DEVICE_COMMANDS_H
#define RCS_DEVICE_COMMANDS_H

#include "../common/base/BaseCommand.h"
#include "../common/types/CoreTypes.h"
#include <QVariant>

namespace RCS {

// ==================== 电机命令 ====================

/**
 * @brief 电机控制命令（业务层）
 */
class ControlMotorCommand : public BaseCommand
{
    Q_OBJECT
public:
    explicit ControlMotorCommand(quint8 motorId, 
                                MotorControlType controlType, 
                                qint16 value)
        : BaseCommand("MOTOR_CONTROL")
        , m_motorId(motorId)
        , m_controlType(controlType)
        , m_value(value)
    {}
    
    quint8 motorId() const { return m_motorId; }
    MotorControlType controlType() const { return m_controlType; }
    qint16 value() const { return m_value; }
    
    QVariantMap getPayload() const override {
        return {
            {"motorId", m_motorId},
            {"controlType", static_cast<int>(m_controlType)},
            {"value", m_value}
        };
    }
    
private:
    quint8 m_motorId;
    MotorControlType m_controlType;
    qint16 m_value;
};

/**
 * @brief 电机停止命令
 */
class MotorStopCommand : public BaseCommand
{
    Q_OBJECT
public:
    explicit MotorStopCommand(quint8 motorId)
        : BaseCommand("MOTOR_STOP")
        , m_motorId(motorId)
    {}
    
    quint8 motorId() const { return m_motorId; }
    
    QVariantMap getPayload() const override {
        return {{"motorId", m_motorId}};
    }
    
private:
    quint8 m_motorId;
};

/**
 * @brief 电机校准命令
 */
class MotorCalibrateCommand : public BaseCommand
{
    Q_OBJECT
public:
    explicit MotorCalibrateCommand(quint8 motorId)
        : BaseCommand("MOTOR_CALIBRATE")
        , m_motorId(motorId)
    {}
    
    quint8 motorId() const { return m_motorId; }
    
    QVariantMap getPayload() const override {
        return {{"motorId", m_motorId}};
    }
    
private:
    quint8 m_motorId;
};

// ==================== 油缸命令 ====================

/**
 * @brief 油缸伸出命令
 */
class ExtendCylinderCommand : public BaseCommand
{
    Q_OBJECT
public:
    explicit ExtendCylinderCommand(quint8 cylinderId)
        : BaseCommand("EXTEND_CYLINDER")
        , m_cylinderId(cylinderId)
    {}
    
    quint8 cylinderId() const { return m_cylinderId; }
    
    QVariantMap getPayload() const override {
        return {{"cylinderId", m_cylinderId}};
    }
    
private:
    quint8 m_cylinderId;
};

/**
 * @brief 油缸缩回命令
 */
class RetractCylinderCommand : public BaseCommand
{
    Q_OBJECT
public:
    explicit RetractCylinderCommand(quint8 cylinderId)
        : BaseCommand("RETRACT_CYLINDER")
        , m_cylinderId(cylinderId)
    {}
    
    quint8 cylinderId() const { return m_cylinderId; }
    
    QVariantMap getPayload() const override {
        return {{"cylinderId", m_cylinderId}};
    }
    
private:
    quint8 m_cylinderId;
};

/**
 * @brief 油缸停止命令
 */
class CylinderStopCommand : public BaseCommand
{
    Q_OBJECT
public:
    explicit CylinderStopCommand(quint8 cylinderId)
        : BaseCommand("CYLINDER_STOP")
        , m_cylinderId(cylinderId)
    {}
    
    quint8 cylinderId() const { return m_cylinderId; }
    
    QVariantMap getPayload() const override {
        return {{"cylinderId", m_cylinderId}};
    }
    
private:
    quint8 m_cylinderId;
};

// ==================== 相机命令 ====================

/**
 * @brief 相机控制命令（业务层）
 */
class ControlCameraCommand : public BaseCommand
{
    Q_OBJECT
public:
    explicit ControlCameraCommand(quint8 cameraId, 
                                 CameraCmdId cmdId,
                                 const QByteArray& payload = QByteArray())
        : BaseCommand("CAMERA_CONTROL")
        , m_cameraId(cameraId)
        , m_cmdId(cmdId)
        , m_cmdPayload(payload)
    {}
    
    quint8 cameraId() const { return m_cameraId; }
    CameraCmdId cmdId() const { return m_cmdId; }
    QByteArray cmdPayload() const { return m_cmdPayload; }
    
    QVariantMap getPayload() const override {
        return {
            {"cameraId", m_cameraId},
            {"cmdId", static_cast<int>(m_cmdId)},
            {"cmdPayload", m_cmdPayload}
        };
    }
    
private:
    quint8 m_cameraId;
    CameraCmdId m_cmdId;
    QByteArray m_cmdPayload;
};

/**
 * @brief 相机拍照命令
 */
class CameraTakePhotoCommand : public BaseCommand
{
    Q_OBJECT
public:
    explicit CameraTakePhotoCommand(quint8 cameraId)
        : BaseCommand("CAMERA_TAKE_PHOTO")
        , m_cameraId(cameraId)
    {}
    
    quint8 cameraId() const { return m_cameraId; }
    
    QVariantMap getPayload() const override {
        return {{"cameraId", m_cameraId}};
    }
    
private:
    quint8 m_cameraId;
};

/**
 * @brief 相机录像控制命令
 */
class CameraRecordCommand : public BaseCommand
{
    Q_OBJECT
public:
    explicit CameraRecordCommand(quint8 cameraId, bool start)
        : BaseCommand(start ? "CAMERA_START_RECORDING" : "CAMERA_STOP_RECORDING")
        , m_cameraId(cameraId)
        , m_start(start)
    {}
    
    quint8 cameraId() const { return m_cameraId; }
    bool isStart() const { return m_start; }
    
    QVariantMap getPayload() const override {
        return {
            {"cameraId", m_cameraId},
            {"start", m_start}
        };
    }
    
private:
    quint8 m_cameraId;
    bool m_start;
};

/**
 * @brief 相机视频流控制命令
 */
class CameraStreamCommand : public BaseCommand
{
    Q_OBJECT
public:
    explicit CameraStreamCommand(quint8 cameraId, bool start)
        : BaseCommand(start ? "CAMERA_START_STREAM" : "CAMERA_STOP_STREAM")
        , m_cameraId(cameraId)
        , m_start(start)
    {}
    
    quint8 cameraId() const { return m_cameraId; }
    bool isStart() const { return m_start; }
    
    QVariantMap getPayload() const override {
        return {
            {"cameraId", m_cameraId},
            {"start", m_start}
        };
    }
    
private:
    quint8 m_cameraId;
    bool m_start;
};

} // namespace RCS

#endif // RCS_DEVICE_COMMANDS_H

