#ifndef RCS_VIDEO_STREAM_CONTROLLER_H
#define RCS_VIDEO_STREAM_CONTROLLER_H

#include <QObject>
#include <QMutex>
#include <QThread>
#include <QDateTime>
#include <QImage>
#include <QWaitCondition>
#include <memory>

#include "../../../common/types/CoreTypes.h"

namespace RCS {

// 前向声明
class VideoDecoderWorker;
class RecordingContext;
class LogManager;
class ErrorManager;

/**
 * @brief 视频流控制器
 * 
 * 负责管理单个相机的视频流相关功能：
 * - 视频解码器生命周期管理
 * - 视频流控制（启动/停止/暂停/恢复）
 * - 视频录制控制
 * - 帧处理和分发
 * 
 * 设计原则：
 * - 每个相机一个 VideoStreamController 实例
 * - 内聚视频相关的所有状态和逻辑
 * - CameraService 通过简单接口调用
 */
class VideoStreamController : public QObject
{
    Q_OBJECT

public:
    /**
     * @brief 视频流配置
     */
    struct Config {
        QString rtspUrl;           ///< RTSP流地址
        QString resolution;        ///< 分辨率 (如 "1920x1080")
        int frameRate = 25;        ///< 帧率
        bool flipVertical = false; ///< 是否垂直翻转
        bool hwAccel = true;       ///< 是否启用硬件加速
        QString recordingPath;     ///< 录制文件保存路径
    };

    explicit VideoStreamController(quint8 cameraId, QObject* parent = nullptr);
    ~VideoStreamController();

    // ==================== 配置 ====================
    void setConfig(const Config& config);
    Config config() const;
    
    // ==================== 依赖注入 ====================
    void setLogManager(LogManager* manager) { m_logManager = manager; }
    void setErrorManager(ErrorManager* manager) { m_errorManager = manager; }

    // ==================== 状态查询 ====================
    VideoStreamState streamState() const;
    RecordingState recordingState() const;
    QString currentRecordingFile() const;
    qint64 recordingDuration() const;
    bool isStreaming() const { return streamState() == VideoStreamState::Streaming; }
    bool isRecording() const { return recordingState() == RecordingState::Recording; }

    // ==================== 视频流控制 ====================
    
    /**
     * @brief 启动视频流
     * @return 成功返回true
     */
    bool startStream();
    
    /**
     * @brief 停止视频流
     * @param stopRecordingFirst 是否先停止录制（默认true）
     * @return 成功返回true
     */
    bool stopStream(bool stopRecordingFirst = true);
    
    /**
     * @brief 暂停视频流
     */
    bool pauseStream();
    
    /**
     * @brief 恢复视频流
     */
    bool resumeStream();

    // ==================== 录制控制 ====================
    
    /**
     * @brief 开始录制
     * @param outputPath 输出文件路径（空则自动生成）
     * @return 成功返回true
     */
    bool startRecording(const QString& outputPath = QString());
    
    /**
     * @brief 停止录制
     */
    bool stopRecording();
    
    /**
     * @brief 暂停录制
     */
    bool pauseRecording();
    
    /**
     * @brief 恢复录制
     */
    bool resumeRecording();

signals:
    /**
     * @brief 视频帧就绪信号
     * @param frame 解码后的视频帧
     */
    void frameReady(const QImage& frame);
    
    /**
     * @brief 视频流状态变化
     */
    void streamStateChanged(VideoStreamState state);
    
    /**
     * @brief 视频流已连接
     */
    void streamConnected();
    
    /**
     * @brief 视频流已断开
     */
    void streamDisconnected();
    
    /**
     * @brief 录制状态变化
     */
    void recordingStateChanged(RecordingState state, const QString& filePath);
    
    /**
     * @brief 错误发生
     */
    void errorOccurred(const QString& errorMessage);

private slots:
    void onDecoderConnected();
    void onDecoderDisconnected();
    void onDecoderError(const QString& errorMessage);
    void onFrameDecoded(const QImage& frame);

private:
    // ==================== 私有方法 ====================
    bool startDecoder();
    void stopDecoder();
    QString generateRecordingFilename() const;
    void processFrameForRecording(const QImage& frame);

    // ==================== 成员变量 ====================
    quint8 m_cameraId;
    Config m_config;
    
    // 解码器
    VideoDecoderWorker* m_decoderWorker = nullptr;
    QThread* m_decoderThread = nullptr;
    
    // 录制
    RecordingContext* m_recordingContext = nullptr;
    QString m_currentRecordingFile;
    QDateTime m_recordingStartTime;
    int m_pendingEncodingTasks = 0;  // 待处理的编码任务数（用于背压控制）
    
    // 状态
    VideoStreamState m_streamState = VideoStreamState::Idle;
    RecordingState m_recordingState = RecordingState::Idle;
    QDateTime m_lastFrameTime;
    
    // 线程安全
    mutable QMutex m_mutex;
    QWaitCondition m_pendingTasksCondition;  // 编码任务完成通知
    
    // 依赖
    LogManager* m_logManager = nullptr;
    ErrorManager* m_errorManager = nullptr;
};

} // namespace RCS

#endif // RCS_VIDEO_STREAM_CONTROLLER_H
