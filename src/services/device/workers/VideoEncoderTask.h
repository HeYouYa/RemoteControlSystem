#ifndef RCS_VIDEO_ENCODER_TASK_H
#define RCS_VIDEO_ENCODER_TASK_H

#include <QRunnable>
#include <QImage>
#include <QMutex>
#include <QString>
#include <functional>
#include <cstdint>

// FFmpeg前向声明
struct AVCodecContext;
struct AVFormatContext;
struct AVFrame;
struct AVPacket;
struct SwsContext;

namespace RCS {

class RecordingContext;

/**
 * @brief 视频编码任务（用于QThreadPool）
 * 
 * 将单帧图像编码为H.264并写入文件。
 * 使用线程池可以并行编码多帧，提高录制性能。
 */
class VideoEncoderTask : public QRunnable
{
public:
    /**
     * @brief 构造函数
     * @param frame 待编码的图像帧
     * @param pts 演示时间戳
     * @param codecContext 编码器上下文（共享，需要外部加锁）
     * @param formatContext 格式上下文（共享，需要外部加锁）
     * @param mutex 保护编码器和格式上下文的互斥锁
     */
    VideoEncoderTask(const QImage& frame,
                     qint64 pts,
                     AVCodecContext* codecContext,
                     AVFormatContext* formatContext,
                     QMutex* mutex,
                     RecordingContext* recordingContext,
                     std::function<void()> onComplete = nullptr);
    
    ~VideoEncoderTask();
    
    /**
     * @brief 执行编码任务
     */
    void run() override;
    
private:
    /**
     * @brief 将QImage转换为AVFrame
     * @return AVFrame指针，调用者负责释放
     */
    AVFrame* convertImageToFrame();
    
    /**
     * @brief 编码并写入帧
     * @param avFrame FFmpeg帧
     * @return 成功返回true
     */
    bool encodeAndWriteFrame(AVFrame* avFrame);
    
    QImage m_frame;              // 图像帧（深拷贝）
    qint64 m_pts;                // 演示时间戳
    
    AVCodecContext* m_codecContext;    // 编码器上下文（共享）
    AVFormatContext* m_formatContext;  // 格式上下文（共享）
    QMutex* m_mutex;                   // 互斥锁（共享）
    RecordingContext* m_recordingContext;  // 录制上下文（用于时间戳修正）
    
    SwsContext* m_swsContext;    // 像素格式转换上下文（私有）
    std::function<void()> m_onComplete;  // 任务完成回调
};

/**
 * @brief 录制上下文
 * 
 * 管理单个相机的录制状态和FFmpeg上下文。
 */
class RecordingContext
{
public:
    RecordingContext();
    ~RecordingContext();
    
    /**
     * @brief 初始化录制上下文
     * @param outputPath 输出文件路径
     * @param width 视频宽度
     * @param height 视频高度
     * @param fps 帧率
     * @return 成功返回true
     */
    bool initialize(const QString& outputPath, int width, int height, int fps);
    
    /**
     * @brief 清理录制上下文
     */
    void cleanup();
    
    /**
     * @brief 是否已初始化
     */
    bool isInitialized() const { return m_initialized; }
    
    /**
     * @brief 获取编码器上下文
     */
    AVCodecContext* codecContext() { return m_codecContext; }
    
    /**
     * @brief 获取格式上下文
     */
    AVFormatContext* formatContext() { return m_formatContext; }
    
    /**
     * @brief 获取互斥锁
     */
    QMutex* mutex() { return &m_mutex; }
    
    /**
     * @brief 获取帧计数
     */
    qint64 frameCount() const { return m_frameCount; }
    
    /**
     * @brief 增加帧计数
     */
    void incrementFrameCount() { m_frameCount++; }

    /**
     * @brief 获取并更新最后 DTS（用于确保 DTS 单调递增）
     * @param currentDts 当前包 DTS
     * @return 修正后的 DTS
     */
    int64_t getAndUpdateLastDts(int64_t currentDts);
    
    /**
     * @brief 完成录制（写入文件尾）
     */
    void finalize();
    
private:
    bool m_initialized;
    
    AVCodecContext* m_codecContext;
    AVFormatContext* m_formatContext;
    
    QMutex m_mutex;           // 保护编码器和格式上下文
    qint64 m_frameCount;      // 已编码帧数
    int64_t m_lastDts;        // 上一次写入的 DTS
    
    QString m_outputPath;     // 输出文件路径
};

} // namespace RCS

#endif // RCS_VIDEO_ENCODER_TASK_H

