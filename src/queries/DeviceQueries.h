#ifndef RCS_DEVICE_QUERIES_H
#define RCS_DEVICE_QUERIES_H

#include "../common/base/BaseQuery.h"
#include "../common/types/CoreTypes.h"
#include <QVariant>

namespace RCS {

// ==================== 电机查询 ====================

/**
 * @brief 查询电机状态
 */
class GetMotorStateQuery : public BaseQuery
{
    Q_OBJECT
public:
    explicit GetMotorStateQuery(quint8 motorId)
        : BaseQuery("GET_MOTOR_STATE")
        , m_motorId(motorId)
    {}
    
    quint8 motorId() const { return m_motorId; }
    
    QVariantMap getParameters() const override {
        return {{"motorId", m_motorId}};
    }
    
private:
    quint8 m_motorId;
};

/**
 * @brief 查询所有电机状态
 */
class GetAllMotorsQuery : public BaseQuery
{
    Q_OBJECT
public:
    explicit GetAllMotorsQuery()
        : BaseQuery("GET_ALL_MOTORS")
    {}
    
    QVariantMap getParameters() const override {
        return {};
    }
};

/**
 * @brief 查询电机参数
 */
class GetMotorParamsQuery : public BaseQuery
{
    Q_OBJECT
public:
    explicit GetMotorParamsQuery(quint8 motorId)
        : BaseQuery("GET_MOTOR_PARAMS")
        , m_motorId(motorId)
    {}
    
    quint8 motorId() const { return m_motorId; }
    
    QVariantMap getParameters() const override {
        return {{"motorId", m_motorId}};
    }
    
private:
    quint8 m_motorId;
};

// ==================== 油缸查询 ====================

/**
 * @brief 查询油缸状态
 */
class GetCylinderStateQuery : public BaseQuery
{
    Q_OBJECT
public:
    explicit GetCylinderStateQuery(quint8 cylinderId)
        : BaseQuery("GET_CYLINDER_STATE")
        , m_cylinderId(cylinderId)
    {}
    
    quint8 cylinderId() const { return m_cylinderId; }
    
    QVariantMap getParameters() const override {
        return {{"cylinderId", m_cylinderId}};
    }
    
private:
    quint8 m_cylinderId;
};

/**
 * @brief 查询所有油缸状态
 */
class GetAllCylindersQuery : public BaseQuery
{
    Q_OBJECT
public:
    explicit GetAllCylindersQuery()
        : BaseQuery("GET_ALL_CYLINDERS")
    {}
    
    QVariantMap getParameters() const override {
        return {};
    }
};

/**
 * @brief 查询油缸参数
 */
class GetCylinderParamsQuery : public BaseQuery
{
    Q_OBJECT
public:
    explicit GetCylinderParamsQuery(quint8 cylinderId)
        : BaseQuery("GET_CYLINDER_PARAMS")
        , m_cylinderId(cylinderId)
    {}
    
    quint8 cylinderId() const { return m_cylinderId; }
    
    QVariantMap getParameters() const override {
        return {{"cylinderId", m_cylinderId}};
    }
    
private:
    quint8 m_cylinderId;
};

// ==================== 相机查询 ====================

/**
 * @brief 查询相机状态
 */
class GetCameraStateQuery : public BaseQuery
{
    Q_OBJECT
public:
    explicit GetCameraStateQuery(quint8 cameraId)
        : BaseQuery("GET_CAMERA_STATE")
        , m_cameraId(cameraId)
    {}
    
    quint8 cameraId() const { return m_cameraId; }
    
    QVariantMap getParameters() const override {
        return {{"cameraId", m_cameraId}};
    }
    
private:
    quint8 m_cameraId;
};

/**
 * @brief 查询所有相机
 */
class GetAllCamerasQuery : public BaseQuery
{
    Q_OBJECT
public:
    explicit GetAllCamerasQuery()
        : BaseQuery("GET_ALL_CAMERAS")
    {}
    
    QVariantMap getParameters() const override {
        return {};
    }
};

/**
 * @brief 查询相机参数
 */
class GetCameraParamsQuery : public BaseQuery
{
    Q_OBJECT
public:
    explicit GetCameraParamsQuery(quint8 cameraId)
        : BaseQuery("GET_CAMERA_PARAMS")
        , m_cameraId(cameraId)
    {}
    
    quint8 cameraId() const { return m_cameraId; }
    
    QVariantMap getParameters() const override {
        return {{"cameraId", m_cameraId}};
    }
    
private:
    quint8 m_cameraId;
};

} // namespace RCS

#endif // RCS_DEVICE_QUERIES_H




