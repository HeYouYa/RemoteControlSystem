#ifndef RCS_CAMERA_TEST_VIEWMODEL_H
#define RCS_CAMERA_TEST_VIEWMODEL_H

#include <QObject>
#include <QString>
#include <QStringList>
#include <QImage>
#include <QDateTime>
#include "../core/command/CommandBus.h"
#include "../core/event/EventBus.h"
#include "../core/state/StateStore.h"
#include "../common/types/CoreTypes.h"
#include "../services/device/CameraService.h"
#include "VideoImageProvider.h"

namespace RCS {

/**
 * @brief 相机测试视图模型
 * 
 * 提供相机测试UI的数据和操作接口：
 * - 视频流播放/暂停/停止
 * - 视频录制控制
 * - PTZ云台控制
 * - 相机状态监控
 */
class CameraTestViewModel : public QObject
{
    Q_OBJECT
    
    // 相机选择
    Q_PROPERTY(int selectedCameraId READ selectedCameraId WRITE setSelectedCameraId NOTIFY selectedCameraIdChanged)
    Q_PROPERTY(QStringList cameraList READ cameraList NOTIFY cameraListChanged)
    
    // 连接状态 (新的两层状态模型)
    Q_PROPERTY(QString cameraConnectionState READ cameraConnectionState NOTIFY cameraConnectionStateChanged)
    Q_PROPERTY(QString videoState READ videoState NOTIFY videoStateChanged)
    
    // 视频流状态
    Q_PROPERTY(QString streamState READ streamState NOTIFY streamStateChanged)
    Q_PROPERTY(bool isStreaming READ isStreaming NOTIFY isStreamingChanged)
    Q_PROPERTY(bool isPaused READ isPaused NOTIFY isPausedChanged)
    Q_PROPERTY(int currentFps READ currentFps NOTIFY currentFpsChanged)
    Q_PROPERTY(int droppedFrames READ droppedFrames NOTIFY droppedFramesChanged)
    
    // 录制状态
    Q_PROPERTY(QString recordingState READ recordingState NOTIFY recordingStateChanged)
    Q_PROPERTY(bool isRecording READ isRecording NOTIFY isRecordingChanged)
    Q_PROPERTY(QString recordingFilePath READ recordingFilePath NOTIFY recordingFilePathChanged)
    Q_PROPERTY(qint64 recordingDuration READ recordingDuration NOTIFY recordingDurationChanged)
    
    // PTZ控制参数
    Q_PROPERTY(int panSpeed READ panSpeed WRITE setPanSpeed NOTIFY panSpeedChanged)
    Q_PROPERTY(int tiltSpeed READ tiltSpeed WRITE setTiltSpeed NOTIFY tiltSpeedChanged)
    Q_PROPERTY(int zoomSpeed READ zoomSpeed WRITE setZoomSpeed NOTIFY zoomSpeedChanged)
    Q_PROPERTY(float currentPan READ currentPan NOTIFY currentPanChanged)
    Q_PROPERTY(float currentTilt READ currentTilt NOTIFY currentTiltChanged)
    Q_PROPERTY(float currentZoom READ currentZoom NOTIFY currentZoomChanged)
    
    // 控制模式
    Q_PROPERTY(QString controlMode READ controlMode NOTIFY controlModeChanged)
    
    // UI状态
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusMessageChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)
    
    // 日志
    Q_PROPERTY(QString cameraDataLog READ cameraDataLog NOTIFY cameraDataLogChanged)
    Q_PROPERTY(bool autoScroll READ autoScroll WRITE setAutoScroll NOTIFY autoScrollChanged)
    
public:
    explicit CameraTestViewModel(QObject* parent = nullptr);
    ~CameraTestViewModel();
    
    // 依赖注入
    void setEventBus(IEventBus* eventBus);
    void setStateStore(IStateStore* stateStore);
    void setCameraService(CameraService* cameraService);
    
    // VideoImageProvider访问
    VideoImageProvider* videoImageProvider() const { return m_videoImageProvider; }
    
    // 初始化
    Q_INVOKABLE void initialize();
    
    // 属性访问器
    int selectedCameraId() const { return m_selectedCameraId; }
    void setSelectedCameraId(int id);
    
    QStringList cameraList() const { return m_cameraList; }
    
    // 新的两层状态访问器
    QString cameraConnectionState() const { return m_cameraConnectionState; }
    QString videoState() const { return m_videoState; }
    
    QString streamState() const { return m_streamState; }
    bool isStreaming() const { return m_isStreaming; }
    bool isPaused() const { return m_isPaused; }
    int currentFps() const { return m_currentFps; }
    int droppedFrames() const { return m_droppedFrames; }
    
    QString recordingState() const { return m_recordingState; }
    bool isRecording() const { return m_isRecording; }
    QString recordingFilePath() const { return m_recordingFilePath; }
    qint64 recordingDuration() const { return m_recordingDuration; }
    
    int panSpeed() const { return m_panSpeed; }
    void setPanSpeed(int speed);
    
    int tiltSpeed() const { return m_tiltSpeed; }
    void setTiltSpeed(int speed);
    
    int zoomSpeed() const { return m_zoomSpeed; }
    void setZoomSpeed(int speed);
    
    float currentPan() const { return m_currentPan; }
    float currentTilt() const { return m_currentTilt; }
    float currentZoom() const { return m_currentZoom; }
    
    QString controlMode() const { return m_controlMode; }
    
    QString statusMessage() const { return m_statusMessage; }
    QString errorMessage() const { return m_errorMessage; }
    
    QString cameraDataLog() const { return m_cameraDataLog; }
    
    bool autoScroll() const { return m_autoScroll; }
    void setAutoScroll(bool scroll);
    
public slots:
    // 视频流控制
    void startVideoStream();
    void stopVideoStream();
    void pauseVideoStream();
    void resumeVideoStream();
    
    // 录制控制
    void startRecording();
    void stopRecording();
    void pauseRecording();
    void resumeRecording();
    
    // PTZ控制
    void movePanTilt(int panSpeed, int tiltSpeed);
    void stopGimbal();
    void controlZoom(int zoomSpeed);
    void resetGimbalPosition();
    
    // 相机管理
    void connectCamera();
    void disconnectCamera();
    void refreshCameraList();
    
    // 日志
    void clearLog();
    
signals:
    // 属性变化信号
    void selectedCameraIdChanged();
    void cameraListChanged();
    
    // 新的两层状态信号
    void cameraConnectionStateChanged();
    void videoStateChanged();
    
    // 视频帧更新信号 (用于通知QML刷新)
    void videoFrameUpdated();
    
    void streamStateChanged();
    void isStreamingChanged();
    void isPausedChanged();
    void currentFpsChanged();
    void droppedFramesChanged();
    
    void recordingStateChanged();
    void isRecordingChanged();
    void recordingFilePathChanged();
    void recordingDurationChanged();
    
    void panSpeedChanged();
    void tiltSpeedChanged();
    void zoomSpeedChanged();
    void currentPanChanged();
    void currentTiltChanged();
    void currentZoomChanged();
    
    void controlModeChanged();
    
    void statusMessageChanged();
    void errorMessageChanged();
    
    void cameraDataLogChanged();
    void autoScrollChanged();
    
    // 视频帧信号（用于QML显示）
    void videoFrameReady(const QImage& frame);
    
private slots:
    // 事件处理
    void onCameraEvent(std::shared_ptr<IEvent> event);
    
private:
    // 辅助方法
    void updateCameraState();
    void addLog(const QString& message);
    void setStatusMessage(const QString& message);
    void setErrorMessage(const QString& message);
    
    // 状态转换辅助方法
    QString cameraConnectionStateToString(CameraConnectionState state) const;
    QString videoStateToString(VideoState state) const;
    QString videoStreamStateToString(VideoStreamState state) const;
    QString recordingStateToString(RecordingState state) const;
    
    // 依赖
    IEventBus* m_eventBus;
    IStateStore* m_stateStore;
    CameraService* m_cameraService;
    VideoImageProvider* m_videoImageProvider;
    
    // 相机选择
    int m_selectedCameraId;
    QStringList m_cameraList;
    
    // 新的两层状态
    QString m_cameraConnectionState;  // "Offline", "Probing", "Online"
    QString m_videoState;              // "Stopped", "Playing", "Recording"
    
    // 视频流状态
    QString m_streamState;
    bool m_isStreaming;
    bool m_isPaused;
    int m_currentFps;
    quint32 m_droppedFrames;
    
    // 录制状态
    QString m_recordingState;
    bool m_isRecording;
    QString m_recordingFilePath;
    qint64 m_recordingDuration;
    
    // PTZ控制参数
    int m_panSpeed;
    int m_tiltSpeed;
    int m_zoomSpeed;
    float m_currentPan;
    float m_currentTilt;
    float m_currentZoom;
    
    // 控制模式
    QString m_controlMode;
    
    // UI状态
    QString m_statusMessage;
    QString m_errorMessage;
    
    // 日志
    QString m_cameraDataLog;
    bool m_autoScroll;
    int m_logLineCount;
    static constexpr int MAX_LOG_LINES = 1000;
};

} // namespace RCS

#endif // RCS_CAMERA_TEST_VIEWMODEL_H

