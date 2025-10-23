#pragma once

#include "DeviceInstance.h"

namespace RCS {

/**
 * @brief 相机设备实例
 * 
 * 实现相机设备的特定功能，包括录制控制、分辨率设置等
 */
class CameraDeviceInstance : public DeviceInstance
{
    Q_OBJECT

public:
    explicit CameraDeviceInstance(const DeviceInfo& info, QObject* parent = nullptr);
    ~CameraDeviceInstance() override;

    // DeviceInstance 接口实现
    DeviceOperationResult connect() override;
    DeviceOperationResult disconnect() override;
    DeviceOperationResult sendCommand(const DeviceCommand& command) override;
    DeviceOperationResult performSelfTest() override;
    DeviceOperationResult resetDevice() override;

    // 相机特有功能
    DeviceOperationResult startRecording(const QString& resolution = "1920x1080", int fps = 30);
    DeviceOperationResult stopRecording();
    DeviceOperationResult setResolution(const QString& resolution);
    DeviceOperationResult setFrameRate(int fps);
    
    // 状态查询
    bool isRecording() const { return m_isRecording; }
    QString getCurrentResolution() const { return m_currentResolution; }
    int getCurrentFrameRate() const { return m_currentFps; }

protected slots:
    void onMonitorTimer() override;

private:
    // 相机状态
    bool m_isRecording = false;
    QString m_currentResolution = "1920x1080";
    int m_currentFps = 30;
    
    // 相机统计
    int m_recordedFrames = 0;
    QDateTime m_recordingStartTime;
    
    // 辅助方法
    bool validateResolution(const QString& resolution) const;
    bool validateFrameRate(int fps) const;
    void updateRecordingStats();
};

} // namespace RCS
