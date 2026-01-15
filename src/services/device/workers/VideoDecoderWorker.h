#ifndef RCS_VIDEO_DECODER_WORKER_H
#define RCS_VIDEO_DECODER_WORKER_H

#include <QObject>
#include <QImage>
#include <QString>
#include <QMutex>
#include <QWaitCondition>
#include <atomic>

// FFmpeg前向声明
struct AVFormatContext;
struct AVCodecContext;
struct AVFrame;
struct AVPacket;
struct SwsContext;
struct AVBufferRef;

namespace RCS {

/**
 * @brief 视频解码Worker
 * 
 * 负责RTSP视频流的接收和解码，支持VAAPI硬件加速。
 * 运行在独立的QThread中，解码后的帧通过信号发送到主线程。
 * 
 * 功能：
 * - RTSP视频流连接
 * - H.264/H.265解码（优先VAAPI硬件加速）
 * - 自动重连机制
 * - 帧率控制
 * - 错误处理
 */
class VideoDecoderWorker : public QObject
{
    Q_OBJECT
    
public:
    explicit VideoDecoderWorker(QObject* parent = nullptr);
    ~VideoDecoderWorker();
    
    /**
     * @brief 设置RTSP URL
     * @param url RTSP流地址
     */
    void setRtspUrl(const QString& url);
    
    /**
     * @brief 设置认证信息
     * @param username 用户名
     * @param password 密码
     */
    void setAuthentication(const QString& username, const QString& password);
    
    /**
     * @brief 设置最大重连次数
     * @param maxRetry 最大重试次数（0表示无限重试）
     */
    void setMaxRetry(int maxRetry);
    
    /**
     * @brief 设置是否启用VAAPI硬件加速
     * @param enable true=启用硬件加速，false=软件解码
     */
    void setHardwareAcceleration(bool enable);
    
    /**
     * @brief 设置是否垂直翻转视频
     * @param flip true=翻转，false=不翻转
     */
    void setFlipVertical(bool flip);
    
    /**
     * @brief 获取当前帧率
     */
    int getCurrentFps() const { return m_currentFps; }
    
    /**
     * @brief 获取丢帧数
     */
    int getDroppedFrames() const { return m_droppedFrames; }
    
    /**
     * @brief 是否正在运行
     */
    bool isRunning() const { return m_running; }
    
public slots:
    /**
     * @brief 开始解码
     */
    void start();
    
    /**
     * @brief 停止解码
     */
    void stop();
    
    /**
     * @brief 暂停解码
     */
    void pause();
    
    /**
     * @brief 恢复解码
     */
    void resume();
    
signals:
    /**
     * @brief 解码帧就绪信号
     * @param frame 解码后的图像帧（RGB格式）
     */
    void frameReady(const QImage& frame);
    
    /**
     * @brief 连接成功信号
     */
    void connected();
    
    /**
     * @brief 断开连接信号
     */
    void disconnected();
    
    /**
     * @brief 错误信号
     * @param errorMessage 错误消息
     */
    void error(const QString& errorMessage);
    
    /**
     * @brief 状态信息信号
     * @param message 状态消息
     */
    void statusChanged(const QString& message);
    
private:
    /**
     * @brief 主解码循环
     */
    void decodeLoop();
    
    /**
     * @brief 初始化FFmpeg
     * @return 成功返回true
     */
    bool initFFmpeg();
    
    /**
     * @brief 清理FFmpeg资源
     */
    void cleanupFFmpeg();
    
    /**
     * @brief 打开RTSP流
     * @return 成功返回true
     */
    bool openStream();
    
    /**
     * @brief 查找视频流
     * @return 成功返回视频流索引，失败返回-1
     */
    int findVideoStream();
    
    /**
     * @brief 打开解码器（优先硬件加速）
     * @return 成功返回true
     */
    bool openDecoder();
    
    /**
     * @brief 初始化VAAPI硬件加速
     * @return 成功返回true
     */
    bool initHardwareAcceleration();
    
    /**
     * @brief 解码一帧
     * @return 成功返回true
     */
    bool decodeFrame();
    
    /**
     * @brief 转换AVFrame到QImage
     * @param avFrame FFmpeg帧
     * @return QImage
     */
    QImage convertFrameToImage(AVFrame* avFrame);
    
    /**
     * @brief 重连
     * @return 成功返回true
     */
    bool reconnect();
    
    // 配置参数
    QString m_rtspUrl;
    QString m_username;
    QString m_password;
    int m_maxRetry;
    bool m_enableHardwareAccel;
    bool m_flipVertical;
    
    // FFmpeg上下文
    AVFormatContext* m_formatContext;
    AVCodecContext* m_codecContext;
    AVFrame* m_frame;
    AVFrame* m_frameRGB;
    AVPacket* m_packet;
    SwsContext* m_swsContext;
    AVBufferRef* m_hwDeviceContext;  // VAAPI硬件设备上下文
    
    int m_videoStreamIndex;
    
    // 状态控制
    std::atomic<bool> m_running;
    std::atomic<bool> m_paused;
    std::atomic<bool> m_stopRequested;
    
    QMutex m_mutex;
    QWaitCondition m_pauseCondition;
    
    // 统计信息
    std::atomic<int> m_currentFps;
    std::atomic<int> m_droppedFrames;
    int m_retryCount;
    
    // 图像缓冲
    uint8_t* m_rgbBuffer;
    int m_bufferSize;
    
    // ⭐ 解码错误恢复
    int m_consecutiveDecodeErrors;   // 连续解码错误计数
    int m_maxConsecutiveErrors;      // 触发重连的阈值
    
    // FFmpeg中断回调（用于停止阻塞的av_read_frame）
    static int interruptCallback(void* ctx);
};

} // namespace RCS

#endif // RCS_VIDEO_DECODER_WORKER_H

