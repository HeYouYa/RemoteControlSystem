#include "VideoDecoderWorker.h"
#include <QDebug>
#include <QThread>
#include <QElapsedTimer>

extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/imgutils.h>
#include <libavutil/hwcontext.h>
#include <libavutil/pixdesc.h>
#include <libswscale/swscale.h>
}

namespace RCS {

VideoDecoderWorker::VideoDecoderWorker(QObject* parent)
    : QObject(parent)
    , m_maxRetry(5)
    , m_enableHardwareAccel(true)
    , m_flipVertical(false)
    , m_formatContext(nullptr)
    , m_codecContext(nullptr)
    , m_frame(nullptr)
    , m_frameRGB(nullptr)
    , m_packet(nullptr)
    , m_swsContext(nullptr)
    , m_hwDeviceContext(nullptr)
    , m_videoStreamIndex(-1)
    , m_running(false)
    , m_paused(false)
    , m_stopRequested(false)
    , m_currentFps(0)
    , m_droppedFrames(0)
    , m_retryCount(0)
    , m_rgbBuffer(nullptr)
    , m_bufferSize(0)
    , m_consecutiveDecodeErrors(0)
    , m_maxConsecutiveErrors(50)  // 连续50帧解码失败则重连
{
    qDebug() << "[VideoDecoderWorker] 创建视频解码Worker";
}

VideoDecoderWorker::~VideoDecoderWorker()
{
    stop();
    cleanupFFmpeg();
    qDebug() << "[VideoDecoderWorker] 销毁视频解码Worker";
}

void VideoDecoderWorker::setRtspUrl(const QString& url)
{
    m_rtspUrl = url;
}

void VideoDecoderWorker::setAuthentication(const QString& username, const QString& password)
{
    m_username = username;
    m_password = password;
}

void VideoDecoderWorker::setMaxRetry(int maxRetry)
{
    m_maxRetry = maxRetry;
}

void VideoDecoderWorker::setHardwareAcceleration(bool enable)
{
    m_enableHardwareAccel = enable;
}

void VideoDecoderWorker::setFlipVertical(bool flip)
{
    m_flipVertical = flip;
}

void VideoDecoderWorker::start()
{
    if (m_running) {
        qWarning() << "[VideoDecoderWorker] 已在运行中";
        return;
    }
    
    if (m_rtspUrl.isEmpty()) {
        emit error("RTSP URL未设置");
        return;
    }
    
    qDebug() << "[VideoDecoderWorker] 启动解码，URL:" << m_rtspUrl;
    
    m_stopRequested = false;
    m_running = true;
    m_retryCount = 0;
    
    // 在当前线程（Worker线程）中运行解码循环
    decodeLoop();
}

void VideoDecoderWorker::stop()
{
    qDebug() << "[VideoDecoderWorker] 停止解码请求";
    
    // 先设置停止标志，中断回调会检查这个标志
    // 这些是atomic变量，线程安全
    m_stopRequested = true;
    m_running = false;
    
    // 唤醒暂停状态
    if (m_paused) {
        m_paused = false;
        m_pauseCondition.wakeAll();
    }
    
    // 不需要等待，中断回调会让av_read_frame立即返回
    // cleanupFFmpeg和disconnected信号会在decodeLoop结束时处理
}

void VideoDecoderWorker::pause()
{
    if (!m_running || m_paused) {
        return;
    }
    
    qDebug() << "[VideoDecoderWorker] 暂停解码";
    m_paused = true;
    emit statusChanged("解码已暂停");
}

void VideoDecoderWorker::resume()
{
    if (!m_running || !m_paused) {
        return;
    }
    
    qDebug() << "[VideoDecoderWorker] 恢复解码";
    m_paused = false;
    m_pauseCondition.wakeAll();
    emit statusChanged("解码已恢复");
}

// ==================== FFmpeg初始化与清理 ====================

bool VideoDecoderWorker::initFFmpeg()
{
    qDebug() << "[VideoDecoderWorker] 初始化FFmpeg";
    
    // 分配packet
    m_packet = av_packet_alloc();
    if (!m_packet) {
        qCritical() << "[VideoDecoderWorker] 无法分配AVPacket";
        return false;
    }
    
    // 分配frame
    m_frame = av_frame_alloc();
    if (!m_frame) {
        qCritical() << "[VideoDecoderWorker] 无法分配AVFrame";
        return false;
    }
    
    m_frameRGB = av_frame_alloc();
    if (!m_frameRGB) {
        qCritical() << "[VideoDecoderWorker] 无法分配RGB AVFrame";
        return false;
    }
    
    qDebug() << "[VideoDecoderWorker] FFmpeg初始化完成";
    return true;
}

void VideoDecoderWorker::cleanupFFmpeg()
{
    qDebug() << "[VideoDecoderWorker] 清理FFmpeg资源";
    
    // 清理SwsContext
    if (m_swsContext) {
        sws_freeContext(m_swsContext);
        m_swsContext = nullptr;
    }
    
    // 清理RGB缓冲区
    if (m_rgbBuffer) {
        av_free(m_rgbBuffer);
        m_rgbBuffer = nullptr;
        m_bufferSize = 0;
    }
    
    // 清理帧
    if (m_frameRGB) {
        av_frame_free(&m_frameRGB);
        m_frameRGB = nullptr;
    }
    
    if (m_frame) {
        av_frame_free(&m_frame);
        m_frame = nullptr;
    }
    
    // 清理packet
    if (m_packet) {
        av_packet_free(&m_packet);
        m_packet = nullptr;
    }
    
    // 清理解码器
    if (m_codecContext) {
        avcodec_free_context(&m_codecContext);
        m_codecContext = nullptr;
    }
    
    // 清理格式上下文
    if (m_formatContext) {
        avformat_close_input(&m_formatContext);
        m_formatContext = nullptr;
    }
    
    // 清理硬件设备上下文
    if (m_hwDeviceContext) {
        av_buffer_unref(&m_hwDeviceContext);
        m_hwDeviceContext = nullptr;
    }
    
    m_videoStreamIndex = -1;
    
    qDebug() << "[VideoDecoderWorker] FFmpeg资源清理完成";
}

// ==================== RTSP流打开 ====================

// FFmpeg中断回调，用于中断阻塞的av_read_frame
int VideoDecoderWorker::interruptCallback(void* ctx)
{
    VideoDecoderWorker* worker = static_cast<VideoDecoderWorker*>(ctx);
    if (worker && worker->m_stopRequested) {
        return 1;  // 返回非0值中断阻塞操作
    }
    return 0;
}

bool VideoDecoderWorker::openStream()
{
    qDebug() << "[VideoDecoderWorker] 打开RTSP流:" << m_rtspUrl;
    
    // 分配格式上下文
    m_formatContext = avformat_alloc_context();
    if (!m_formatContext) {
        emit error("无法分配格式上下文");
        return false;
    }
    
    // 设置中断回调，用于在停止时中断阻塞的网络操作
    m_formatContext->interrupt_callback.callback = interruptCallback;
    m_formatContext->interrupt_callback.opaque = this;
    
    // 设置RTSP选项
    AVDictionary* options = nullptr;
    av_dict_set(&options, "rtsp_transport", "tcp", 0);  // 使用TCP传输
    av_dict_set(&options, "stimeout", "5000000", 0);    // 5秒超时
    av_dict_set(&options, "max_delay", "500000", 0);    // 最大延迟500ms
    av_dict_set(&options, "rtsp_flags", "prefer_tcp", 0);  // 优先TCP
    av_dict_set(&options, "fflags", "nobuffer", 0);     // 减少缓冲
    av_dict_set(&options, "flags", "low_delay", 0);     // 低延迟模式
    
    // 如果有认证信息，设置到URL中
    QString urlWithAuth = m_rtspUrl;
    if (!m_username.isEmpty()) {
        // rtsp://username:password@host:port/path
        urlWithAuth.replace("rtsp://", QString("rtsp://%1:%2@")
                           .arg(m_username).arg(m_password));
    }
    
    // 打开输入流
    int ret = avformat_open_input(&m_formatContext, urlWithAuth.toUtf8().constData(), 
                                  nullptr, &options);
    av_dict_free(&options);
    
    if (ret < 0) {
        char errbuf[AV_ERROR_MAX_STRING_SIZE];
        av_strerror(ret, errbuf, sizeof(errbuf));
        QString errorMsg = QString("无法打开RTSP流: %1").arg(errbuf);
        emit error(errorMsg);
        qCritical() << "[VideoDecoderWorker]" << errorMsg;
        return false;
    }
    
    // 获取流信息
    ret = avformat_find_stream_info(m_formatContext, nullptr);
    if (ret < 0) {
        emit error("无法获取流信息");
        return false;
    }
    
    // 打印流信息（调试用）
    av_dump_format(m_formatContext, 0, m_rtspUrl.toUtf8().constData(), 0);
    
    qDebug() << "[VideoDecoderWorker] RTSP流打开成功";
    emit connected();
    
    return true;
}

int VideoDecoderWorker::findVideoStream()
{
    for (unsigned int i = 0; i < m_formatContext->nb_streams; i++) {
        if (m_formatContext->streams[i]->codecpar->codec_type == AVMEDIA_TYPE_VIDEO) {
            qDebug() << "[VideoDecoderWorker] 找到视频流，索引:" << i;
            return static_cast<int>(i);
        }
    }
    
    emit error("未找到视频流");
    return -1;
}

// ==================== 解码器初始化 ====================

bool VideoDecoderWorker::initHardwareAcceleration()
{
    if (!m_enableHardwareAccel) {
        qDebug() << "[VideoDecoderWorker] 硬件加速未启用";
        return false;
    }
    
    qDebug() << "[VideoDecoderWorker] 初始化VAAPI硬件加速";
    
    // 创建VAAPI硬件设备上下文
    int ret = av_hwdevice_ctx_create(&m_hwDeviceContext, AV_HWDEVICE_TYPE_VAAPI,
                                     nullptr, nullptr, 0);
    
    if (ret < 0) {
        char errbuf[AV_ERROR_MAX_STRING_SIZE];
        av_strerror(ret, errbuf, sizeof(errbuf));
        qWarning() << "[VideoDecoderWorker] VAAPI初始化失败:" << errbuf;
        qWarning() << "[VideoDecoderWorker] 回退到软件解码";
        return false;
    }
    
    qDebug() << "[VideoDecoderWorker] VAAPI硬件加速初始化成功";
    return true;
}

bool VideoDecoderWorker::openDecoder()
{
    m_videoStreamIndex = findVideoStream();
    if (m_videoStreamIndex < 0) {
        return false;
    }
    
    AVStream* videoStream = m_formatContext->streams[m_videoStreamIndex];
    AVCodecParameters* codecParams = videoStream->codecpar;
    
    qDebug() << "[VideoDecoderWorker] 视频编码:" 
             << avcodec_get_name(codecParams->codec_id)
             << "分辨率:" << codecParams->width << "x" << codecParams->height;
    
    // 查找解码器
    const AVCodec* codec = nullptr;
    bool usingHardwareAccel = false;
    
    // 尝试硬件加速
    // 注意：VAAPI 的正确使用方式是：使用普通解码器 + hw_device_ctx
    // 而不是使用 xxx_vaapi 解码器名称
    if (m_enableHardwareAccel && initHardwareAcceleration()) {
        usingHardwareAccel = true;
    }
    
    // 查找解码器（使用普通解码器，硬件加速通过 hw_device_ctx 实现）
    codec = avcodec_find_decoder(codecParams->codec_id);
    if (!codec) {
        emit error("无法找到解码器");
        return false;
    }
    
    if (usingHardwareAccel) {
        qDebug() << "[VideoDecoderWorker] 使用解码器:" << codec->name << "(VAAPI硬件加速)";
    } else {
        qDebug() << "[VideoDecoderWorker] 使用软件解码器:" << codec->name;
    }
    
    // 分配解码器上下文
    m_codecContext = avcodec_alloc_context3(codec);
    if (!m_codecContext) {
        emit error("无法分配解码器上下文");
        return false;
    }
    
    // 复制编解码器参数
    int ret = avcodec_parameters_to_context(m_codecContext, codecParams);
    if (ret < 0) {
        emit error("无法复制编解码器参数");
        return false;
    }
    
    // 如果使用硬件加速，关联硬件设备上下文
    if (m_hwDeviceContext) {
        m_codecContext->hw_device_ctx = av_buffer_ref(m_hwDeviceContext);
        qDebug() << "[VideoDecoderWorker] 硬件设备上下文已关联";
    } else {
        // ✅ 软件解码：动态计算线程数
        // 每个相机分配 CPU核心数/相机数 个线程，最少1个，最多4个
        int idealThreads = QThread::idealThreadCount();  // 通常返回16（您的CPU）
        int optimalThreads = std::clamp(idealThreads / 4, 1, 4);  // 假设最多4个相机

        m_codecContext->thread_count = optimalThreads;
        m_codecContext->thread_type = FF_THREAD_FRAME;
        qDebug() << "[VideoDecoderWorker] 软件解码线程数:" << m_codecContext->thread_count
                 << "(总核心数=" << idealThreads << ")";
    }
    
    // 打开解码器
    ret = avcodec_open2(m_codecContext, codec, nullptr);
    if (ret < 0) {
        char errbuf[AV_ERROR_MAX_STRING_SIZE];
        av_strerror(ret, errbuf, sizeof(errbuf));
        QString errorMsg = QString("无法打开解码器: %1").arg(errbuf);
        emit error(errorMsg);
        return false;
    }
    
    // 准备RGB缓冲区
    int numBytes = av_image_get_buffer_size(AV_PIX_FMT_RGB24, 
                                            m_codecContext->width, 
                                            m_codecContext->height, 1);
    m_rgbBuffer = static_cast<uint8_t*>(av_malloc(numBytes * sizeof(uint8_t)));
    m_bufferSize = numBytes;
    
    // 将缓冲区绑定到frameRGB
    av_image_fill_arrays(m_frameRGB->data, m_frameRGB->linesize, m_rgbBuffer,
                        AV_PIX_FMT_RGB24, m_codecContext->width, 
                        m_codecContext->height, 1);
    
    qDebug() << "[VideoDecoderWorker] 解码器打开成功";
    return true;
}

// ==================== 解码循环 ====================

void VideoDecoderWorker::decodeLoop()
{
    qDebug() << "[VideoDecoderWorker] 进入解码循环";
    
    if (!initFFmpeg()) {
        emit error("FFmpeg初始化失败");
        m_running = false;
        return;
    }
    
    if (!openStream()) {
        cleanupFFmpeg();
        m_running = false;
        return;
    }
    
    if (!openDecoder()) {
        cleanupFFmpeg();
        m_running = false;
        return;
    }
    
    emit statusChanged("解码开始");
    
    // 帧率统计
    QElapsedTimer fpsTimer;
    fpsTimer.start();
    int frameCount = 0;
    
    // 主解码循环
    while (m_running && !m_stopRequested) {
        // 检查暂停状态
        if (m_paused) {
            QMutexLocker locker(&m_mutex);
            m_pauseCondition.wait(&m_mutex);
            continue;
        }
        
        // 读取packet
        int ret = av_read_frame(m_formatContext, m_packet);
        
        if (ret < 0) {
            if (ret == AVERROR_EOF) {
                qDebug() << "[VideoDecoderWorker] 流结束";
                break;
            } else if (ret == AVERROR(EAGAIN)) {
                // 暂时没有数据，稍后重试
                QThread::msleep(10);
                continue;
            } else {
                char errbuf[AV_ERROR_MAX_STRING_SIZE];
                av_strerror(ret, errbuf, sizeof(errbuf));
                qWarning() << "[VideoDecoderWorker] 读取packet失败:" << errbuf;
                
                // 尝试重连
                if (reconnect()) {
                    continue;
                } else {
                    break;
                }
            }
        }
        
        // 只处理视频流
        if (m_packet->stream_index == m_videoStreamIndex) {
            if (decodeFrame()) {
                frameCount++;
                
                // 每秒更新一次FPS
                if (fpsTimer.elapsed() >= 1000) {
                    m_currentFps = frameCount;
                    qDebug() << "[VideoDecoderWorker] FPS:" << m_currentFps << "累计丢帧:" << m_droppedFrames;
                    frameCount = 0;
                    fpsTimer.restart();
                }
            } else {
                m_droppedFrames++;
                
                // ⭐ 检测连续解码错误，触发自动重连
                if (m_consecutiveDecodeErrors >= m_maxConsecutiveErrors) {
                    qWarning() << "[VideoDecoderWorker] 连续解码失败" << m_consecutiveDecodeErrors 
                               << "帧，触发自动重连...";
                    m_consecutiveDecodeErrors = 0;
                    
                    // 释放当前packet后重连
                    av_packet_unref(m_packet);
                    
                    if (reconnect()) {
                        qDebug() << "[VideoDecoderWorker] 解码错误恢复成功";
                        continue;
                    } else {
                        qCritical() << "[VideoDecoderWorker] 解码错误恢复失败，退出";
                        break;
                    }
                }
            }
        }
        
        // 释放packet
        av_packet_unref(m_packet);
    }
    
    cleanupFFmpeg();
    m_running = false;
    
    emit statusChanged("解码停止");
    qDebug() << "[VideoDecoderWorker] 解码循环结束";
}

bool VideoDecoderWorker::decodeFrame()
{
    static int successCount = 0;
    static int sendFailCount = 0;
    static int receiveFailCount = 0;
    static int hwTransferFailCount = 0;
    static int convertFailCount = 0;
    
    // 发送packet到解码器
    int ret = avcodec_send_packet(m_codecContext, m_packet);
    if (ret < 0) {
        sendFailCount++;
        m_consecutiveDecodeErrors++;
        if (sendFailCount < 5) {  // 只打印前5次
            char errbuf[AV_ERROR_MAX_STRING_SIZE];
            av_strerror(ret, errbuf, sizeof(errbuf));
            qWarning() << "[VideoDecoderWorker] 发送packet失败:" << errbuf;
        }
        return false;
    }
    
    // 接收解码后的帧
    ret = avcodec_receive_frame(m_codecContext, m_frame);
    if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF) {
        return false;
    } else if (ret < 0) {
        receiveFailCount++;
        m_consecutiveDecodeErrors++;
        if (receiveFailCount < 5) {  // 只打印前5次
            char errbuf[AV_ERROR_MAX_STRING_SIZE];
            av_strerror(ret, errbuf, sizeof(errbuf));
            qWarning() << "[VideoDecoderWorker] 接收解码帧失败:" << errbuf;
        }
        return false;
    }
    
    // 如果是硬件加速，需要从GPU传输到CPU
    AVFrame* cpuFrame = m_frame;
    if (m_frame->format == AV_PIX_FMT_VAAPI) {
        AVFrame* tmpFrame = av_frame_alloc();
        ret = av_hwframe_transfer_data(tmpFrame, m_frame, 0);
        if (ret < 0) {
            hwTransferFailCount++;
            m_consecutiveDecodeErrors++;
            if (hwTransferFailCount < 5) {  // 只打印前5次
                char errbuf[AV_ERROR_MAX_STRING_SIZE];
                av_strerror(ret, errbuf, sizeof(errbuf));
                qWarning() << "[VideoDecoderWorker] 硬件帧传输失败:" << errbuf;
            }
            av_frame_free(&tmpFrame);
            return false;
        }
        cpuFrame = tmpFrame;
    }
    
    // 转换为QImage
    QImage image = convertFrameToImage(cpuFrame);
    
    // 如果创建了临时帧，释放它
    if (cpuFrame != m_frame) {
        av_frame_free(&cpuFrame);
    }
    
    if (!image.isNull()) {
        successCount++;
        // ⭐ 解码成功，重置连续错误计数
        m_consecutiveDecodeErrors = 0;
        if (successCount <= 5) {  // 打印前5次成功
            qDebug() << "[VideoDecoderWorker] 成功解码并发送帧，尺寸:" << image.width() << "x" << image.height();
        }
        emit frameReady(image);
        return true;
    } else {
        convertFailCount++;
        m_consecutiveDecodeErrors++;
        if (convertFailCount < 5) {
            qWarning() << "[VideoDecoderWorker] 帧转换为QImage失败";
        }
    }
    
    return false;
}

QImage VideoDecoderWorker::convertFrameToImage(AVFrame* avFrame)
{
    if (!avFrame) {
        return QImage();
    }
    
    int width = avFrame->width;
    int height = avFrame->height;
    
    // 初始化或重新初始化SwsContext
    if (!m_swsContext || 
        m_codecContext->width != width || 
        m_codecContext->height != height) {
        
        if (m_swsContext) {
            sws_freeContext(m_swsContext);
        }
        
        m_swsContext = sws_getContext(
            width, height, static_cast<AVPixelFormat>(avFrame->format),
            width, height, AV_PIX_FMT_RGB24,
            SWS_BILINEAR, nullptr, nullptr, nullptr);
        
        if (!m_swsContext) {
            qWarning() << "[VideoDecoderWorker] 无法创建SwsContext";
            return QImage();
        }
    }
    
    // 转换像素格式
    sws_scale(m_swsContext, avFrame->data, avFrame->linesize, 
             0, height, m_frameRGB->data, m_frameRGB->linesize);

    // 创建QImage（使用detach确保数据拷贝）
    QImage image(m_frameRGB->data[0], width, height,
                m_frameRGB->linesize[0], QImage::Format_RGB888);

    // ✅ 优化：只拷贝一次，后续使用隐式共享
    QImage result = image.copy();

    // 修复某些相机视频上下颠倒的问题
    if (m_flipVertical) {
        result = result.mirrored(false, false);  // 垂直翻转
    }

    // ✅ 优化：detach确保数据独立，避免Qt信号传递时的拷贝
    result.detach();

    return result;
}

bool VideoDecoderWorker::reconnect()
{
    if (m_maxRetry > 0 && m_retryCount >= m_maxRetry) {
        emit error(QString("重连失败，已达最大重试次数: %1").arg(m_maxRetry));
        return false;
    }
    
    m_retryCount++;
    qDebug() << "[VideoDecoderWorker] 尝试重连，第" << m_retryCount << "次";
    
    emit statusChanged(QString("重连中...(%1/%2)").arg(m_retryCount).arg(m_maxRetry));
    
    // 清理现有连接
    cleanupFFmpeg();
    
    // 等待一段时间再重连（让相机有时间发送新的I帧）
    QThread::sleep(2);
    
    // 重新初始化
    if (!initFFmpeg()) {
        return false;
    }
    
    if (!openStream()) {
        return false;
    }
    
    if (!openDecoder()) {
        return false;
    }
    
    // ⭐ 重连后跳过非关键帧，等待I帧
    qDebug() << "[VideoDecoderWorker] 等待关键帧(I帧)...";
    int skippedFrames = 0;
    const int maxSkipFrames = 100;  // 最多跳过100帧
    bool foundKeyFrame = false;
    
    while (skippedFrames < maxSkipFrames && m_running && !m_stopRequested) {
        int ret = av_read_frame(m_formatContext, m_packet);
        if (ret < 0) {
            av_packet_unref(m_packet);
            break;
        }
        
        if (m_packet->stream_index == m_videoStreamIndex) {
            // 检查是否是关键帧
            if (m_packet->flags & AV_PKT_FLAG_KEY) {
                qDebug() << "[VideoDecoderWorker] 找到关键帧，跳过了" << skippedFrames << "帧";
                
                // 用关键帧初始化解码器
                ret = avcodec_send_packet(m_codecContext, m_packet);
                if (ret >= 0) {
                    ret = avcodec_receive_frame(m_codecContext, m_frame);
                    if (ret >= 0) {
                        qDebug() << "[VideoDecoderWorker] 关键帧解码成功";
                        foundKeyFrame = true;
                    }
                }
                av_packet_unref(m_packet);
                break;
            }
        }
        
        av_packet_unref(m_packet);
        skippedFrames++;
    }
    
    if (!foundKeyFrame) {
        qWarning() << "[VideoDecoderWorker] 未能在" << maxSkipFrames << "帧内找到可解码的关键帧";
    }
    
    m_retryCount = 0;  // 重置重试计数
    m_consecutiveDecodeErrors = 0;  // 重置连续错误计数
    emit statusChanged("重连成功");
    
    return true;
}

} // namespace RCS

