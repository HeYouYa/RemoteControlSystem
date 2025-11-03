#pragma once

#include "common/base/BaseEvent.h"
#include "common/types/CoreTypes.h"
#include <QString>
#include <QVariantMap>

namespace RCS {

/**
 * @brief 相机事件基类
 */
class CameraEvent : public BaseEvent
{
    Q_OBJECT
    
public:
    explicit CameraEvent(quint8 cameraId,
                        const QString& eventType,
                        const QVariantMap& eventData)
        : BaseEvent(eventType, "Camera")
        , m_cameraId(cameraId)
        , m_eventData(eventData)
    {
    }
    
    // IEvent 接口实现
    QVariantMap getData() const override {
        QVariantMap data = m_eventData;
        data["cameraId"] = m_cameraId;
        return data;
    }
    
    // 业务 getter
    quint8 cameraId() const { return m_cameraId; }
    QVariantMap eventData() const { return m_eventData; }
    
private:
    quint8 m_cameraId;
    QVariantMap m_eventData;
};

/**
 * @brief 相机状态变化事件
 */
class CameraStateChangedEvent : public BaseEvent
{
    Q_OBJECT
    
public:
    explicit CameraStateChangedEvent(quint8 cameraId, const CameraInfo& state)
        : BaseEvent("CAMERA_STATE_CHANGED", "Camera")
        , m_cameraId(cameraId)
        , m_state(state)
    {
    }
    
    // IEvent 接口实现
    QVariantMap getData() const override {
        QVariantMap data;
        data["cameraId"] = m_cameraId;
        data["id"] = m_state.id;
        data["name"] = m_state.name;
        data["streamState"] = static_cast<int>(m_state.streamState);
        data["recordingState"] = static_cast<int>(m_state.recordingState);
        data["controlMode"] = static_cast<int>(m_state.controlMode);
        data["isTracking"] = m_state.isTracking;
        return data;
    }
    
    // 业务 getter
    quint8 cameraId() const { return m_cameraId; }
    CameraInfo state() const { return m_state; }
    
private:
    quint8 m_cameraId;
    CameraInfo m_state;
};

/**
 * @brief 相机连接事件
 */
class CameraConnectedEvent : public BaseEvent
{
    Q_OBJECT
    
public:
    explicit CameraConnectedEvent(quint8 cameraId, bool videoConnected, bool controlConnected)
        : BaseEvent("CAMERA_CONNECTED", "Camera")
        , m_cameraId(cameraId)
        , m_videoConnected(videoConnected)
        , m_controlConnected(controlConnected)
    {
    }
    
    // IEvent 接口实现
    QVariantMap getData() const override {
        QVariantMap data;
        data["cameraId"] = m_cameraId;
        data["videoConnected"] = m_videoConnected;
        data["controlConnected"] = m_controlConnected;
        return data;
    }
    
    // 业务 getter
    quint8 cameraId() const { return m_cameraId; }
    bool videoConnected() const { return m_videoConnected; }
    bool controlConnected() const { return m_controlConnected; }
    
private:
    quint8 m_cameraId;
    bool m_videoConnected;
    bool m_controlConnected;
};

/**
 * @brief 相机错误事件
 */
class CameraErrorEvent : public BaseEvent
{
    Q_OBJECT
    
public:
    explicit CameraErrorEvent(quint8 cameraId, const QString& errorMessage)
        : BaseEvent("CAMERA_ERROR", "Camera")
        , m_cameraId(cameraId)
        , m_errorMessage(errorMessage)
    {
    }
    
    // IEvent 接口实现
    QVariantMap getData() const override {
        QVariantMap data;
        data["cameraId"] = m_cameraId;
        data["errorMessage"] = m_errorMessage;
        return data;
    }
    
    // 业务 getter
    quint8 cameraId() const { return m_cameraId; }
    QString errorMessage() const { return m_errorMessage; }
    
private:
    quint8 m_cameraId;
    QString m_errorMessage;
};

/**
 * @brief 录制状态变化事件
 */
class RecordingStateChangedEvent : public BaseEvent
{
    Q_OBJECT
    
public:
    explicit RecordingStateChangedEvent(quint8 cameraId, 
                                       RecordingState state,
                                       const QString& filePath)
        : BaseEvent("RECORDING_STATE_CHANGED", "Camera")
        , m_cameraId(cameraId)
        , m_state(state)
        , m_filePath(filePath)
    {
    }
    
    // IEvent 接口实现
    QVariantMap getData() const override {
        QVariantMap data;
        data["cameraId"] = m_cameraId;
        data["state"] = static_cast<int>(m_state);
        data["filePath"] = m_filePath;
        return data;
    }
    
    // 业务 getter
    quint8 cameraId() const { return m_cameraId; }
    RecordingState state() const { return m_state; }
    QString filePath() const { return m_filePath; }
    
private:
    quint8 m_cameraId;
    RecordingState m_state;
    QString m_filePath;
};

} // namespace RCS

