#include "VideoEncoderTask.h"
#include <QDebug>

extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/imgutils.h>
#include <libavutil/opt.h>
#include <libswscale/swscale.h>
}

namespace RCS {

// ==================== VideoEncoderTask ====================

VideoEncoderTask::VideoEncoderTask(const QImage& frame,
                                   qint64 pts,
                                   AVCodecContext* codecContext,
                                   AVFormatContext* formatContext,
                                   QMutex* mutex,
                                   RecordingContext* recordingContext,
                                   std::function<void()> onComplete)
    : m_frame(frame.copy())  // 深拷贝图像
    , m_pts(pts)
    , m_codecContext(codecContext)
    , m_formatContext(formatContext)
    , m_mutex(mutex)
    , m_recordingContext(recordingContext)
    , m_swsContext(nullptr)
    , m_onComplete(onComplete)
{
    setAutoDelete(true);  // 任务完成后自动删除
}

VideoEncoderTask::~VideoEncoderTask()
{
    if (m_swsContext) {
        sws_freeContext(m_swsContext);
    }
}

void VideoEncoderTask::run()
{
    // 转换QImage到AVFrame
    AVFrame* avFrame = convertImageToFrame();
    if (!avFrame) {
        qWarning() << "[VideoEncoderTask] 图像转换失败";
        if (m_onComplete) {
            m_onComplete();
        }
        return;
    }
    
    // 设置时间戳
    avFrame->pts = m_pts;
    
    // 编码并写入
    if (!encodeAndWriteFrame(avFrame)) {
        qWarning() << "[VideoEncoderTask] 编码失败, PTS:" << m_pts;
    }
    
    // 释放帧
    av_frame_free(&avFrame);

    // 通知任务完成
    if (m_onComplete) {
        m_onComplete();
    }
}

AVFrame* VideoEncoderTask::convertImageToFrame()
{
    if (m_frame.isNull()) {
        return nullptr;
    }
    
    // 分配AVFrame
    AVFrame* frame = av_frame_alloc();
    if (!frame) {
        return nullptr;
    }
    
    int width = m_codecContext->width;
    int height = m_codecContext->height;
    
    frame->format = m_codecContext->pix_fmt;
    frame->width = width;
    frame->height = height;
    
    // 分配缓冲区
    int ret = av_frame_get_buffer(frame, 0);
    if (ret < 0) {
        av_frame_free(&frame);
        return nullptr;
    }
    
    // 确保QImage格式为RGB888
    QImage rgbImage = m_frame.convertToFormat(QImage::Format_RGB888);
    
    // 初始化SwsContext（RGB24 -> YUV420P）
    if (!m_swsContext) {
        m_swsContext = sws_getContext(
            width, height, AV_PIX_FMT_RGB24,
            width, height, m_codecContext->pix_fmt,
            SWS_BILINEAR, nullptr, nullptr, nullptr);
        
        if (!m_swsContext) {
            av_frame_free(&frame);
            return nullptr;
        }
    }
    
    // 准备源数据
    const uint8_t* srcData[1] = { rgbImage.bits() };
    int srcLinesize[1] = { rgbImage.bytesPerLine() };
    
    // 转换像素格式
    sws_scale(m_swsContext, srcData, srcLinesize, 0, height,
             frame->data, frame->linesize);
    
    return frame;
}

bool VideoEncoderTask::encodeAndWriteFrame(AVFrame* avFrame)
{
    // 加锁保护编码器和格式上下文
    QMutexLocker locker(m_mutex);
    
    // 发送帧到编码器
    int ret = avcodec_send_frame(m_codecContext, avFrame);
    if (ret < 0) {
        char errbuf[AV_ERROR_MAX_STRING_SIZE];
        av_strerror(ret, errbuf, sizeof(errbuf));
        qWarning() << "[VideoEncoderTask] 发送帧到编码器失败:" << errbuf;
        return false;
    }
    
    // 接收编码后的packet
    AVPacket* packet = av_packet_alloc();
    if (!packet) {
        return false;
    }
    
    while (ret >= 0) {
        ret = avcodec_receive_packet(m_codecContext, packet);
        
        if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF) {
            break;
        } else if (ret < 0) {
            av_packet_free(&packet);
            return false;
        }
        
        // 写入文件
        packet->stream_index = 0;  // 假设只有一个视频流
        
        // 重新计算时间戳
        av_packet_rescale_ts(packet, m_codecContext->time_base,
                            m_formatContext->streams[0]->time_base);

        // 确保 DTS 单调递增（跨线程共享的录制上下文内维护）
        if (m_recordingContext && packet->dts != AV_NOPTS_VALUE) {
            packet->dts = m_recordingContext->getAndUpdateLastDts(packet->dts);
            if (packet->pts != AV_NOPTS_VALUE && packet->pts < packet->dts) {
                packet->pts = packet->dts;
            }
        }
        
        ret = av_interleaved_write_frame(m_formatContext, packet);
        if (ret < 0) {
            char errbuf[AV_ERROR_MAX_STRING_SIZE];
            av_strerror(ret, errbuf, sizeof(errbuf));
            qWarning() << "[VideoEncoderTask] 写入帧失败:" << errbuf
                       << "PTS:" << packet->pts << "DTS:" << packet->dts;
        }
        
        av_packet_unref(packet);
    }
    
    av_packet_free(&packet);
    return true;
}

// ==================== RecordingContext ====================

RecordingContext::RecordingContext()
    : m_initialized(false)
    , m_codecContext(nullptr)
    , m_formatContext(nullptr)
    , m_frameCount(0)
    , m_lastDts(AV_NOPTS_VALUE)
{
}

RecordingContext::~RecordingContext()
{
    cleanup();
}

bool RecordingContext::initialize(const QString& outputPath, int width, int height, int fps)
{
    if (m_initialized) {
        qWarning() << "[RecordingContext] 已经初始化";
        return false;
    }
    
    m_outputPath = outputPath;
    
    qDebug() << "[RecordingContext] 初始化录制上下文:" << outputPath 
             << width << "x" << height << "@" << fps << "fps";
    
    // 分配输出格式上下文
    int ret = avformat_alloc_output_context2(&m_formatContext, nullptr, "mp4", 
                                             outputPath.toUtf8().constData());
    if (ret < 0 || !m_formatContext) {
        qCritical() << "[RecordingContext] 无法创建输出上下文";
        return false;
    }
    
    // 查找H.264编码器
    const AVCodec* codec = avcodec_find_encoder(AV_CODEC_ID_H264);
    if (!codec) {
        qCritical() << "[RecordingContext] 未找到H.264编码器";
        cleanup();
        return false;
    }
    
    // 创建视频流
    AVStream* stream = avformat_new_stream(m_formatContext, nullptr);
    if (!stream) {
        qCritical() << "[RecordingContext] 无法创建视频流";
        cleanup();
        return false;
    }
    
    stream->id = m_formatContext->nb_streams - 1;
    
    // 分配编码器上下文
    m_codecContext = avcodec_alloc_context3(codec);
    if (!m_codecContext) {
        qCritical() << "[RecordingContext] 无法分配编码器上下文";
        cleanup();
        return false;
    }
    
    // 设置编码参数
    m_codecContext->codec_id = AV_CODEC_ID_H264;
    m_codecContext->width = width;
    m_codecContext->height = height;
    m_codecContext->time_base = AVRational{1, fps};
    m_codecContext->framerate = AVRational{fps, 1};
    m_codecContext->pix_fmt = AV_PIX_FMT_YUV420P;
    m_codecContext->bit_rate = 2000000;  // 2 Mbps
    m_codecContext->gop_size = fps;      // GOP大小 = 1秒
    m_codecContext->max_b_frames = 0;    // 禁用B帧（低延迟）
    
    // 设置H.264编码参数（ultrafast + zerolatency）
    av_opt_set(m_codecContext->priv_data, "preset", "ultrafast", 0);
    av_opt_set(m_codecContext->priv_data, "tune", "zerolatency", 0);
    av_opt_set(m_codecContext->priv_data, "profile", "baseline", 0);
    
    // 如果是MP4格式，需要设置全局头
    if (m_formatContext->oformat->flags & AVFMT_GLOBALHEADER) {
        m_codecContext->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
    }
    
    // 打开编码器
    ret = avcodec_open2(m_codecContext, codec, nullptr);
    if (ret < 0) {
        char errbuf[AV_ERROR_MAX_STRING_SIZE];
        av_strerror(ret, errbuf, sizeof(errbuf));
        qCritical() << "[RecordingContext] 无法打开编码器:" << errbuf;
        cleanup();
        return false;
    }
    
    // 复制编码器参数到流
    ret = avcodec_parameters_from_context(stream->codecpar, m_codecContext);
    if (ret < 0) {
        qCritical() << "[RecordingContext] 无法复制编码器参数";
        cleanup();
        return false;
    }
    
    stream->time_base = m_codecContext->time_base;
    
    // 打印格式信息
    av_dump_format(m_formatContext, 0, outputPath.toUtf8().constData(), 1);
    
    // 打开输出文件
    if (!(m_formatContext->oformat->flags & AVFMT_NOFILE)) {
        ret = avio_open(&m_formatContext->pb, outputPath.toUtf8().constData(), 
                       AVIO_FLAG_WRITE);
        if (ret < 0) {
            char errbuf[AV_ERROR_MAX_STRING_SIZE];
            av_strerror(ret, errbuf, sizeof(errbuf));
            qCritical() << "[RecordingContext] 无法打开输出文件:" << errbuf;
            cleanup();
            return false;
        }
    }
    
    // 写入文件头
    ret = avformat_write_header(m_formatContext, nullptr);
    if (ret < 0) {
        char errbuf[AV_ERROR_MAX_STRING_SIZE];
        av_strerror(ret, errbuf, sizeof(errbuf));
        qCritical() << "[RecordingContext] 无法写入文件头:" << errbuf;
        cleanup();
        return false;
    }
    
    m_frameCount = 0;
    m_lastDts = AV_NOPTS_VALUE;
    m_initialized = true;
    
    qDebug() << "[RecordingContext] 录制上下文初始化成功";
    return true;
}

int64_t RecordingContext::getAndUpdateLastDts(int64_t currentDts)
{
    if (currentDts == AV_NOPTS_VALUE) {
        return currentDts;
    }

    if (m_lastDts != AV_NOPTS_VALUE && currentDts <= m_lastDts) {
        currentDts = m_lastDts + 1;
    }

    m_lastDts = currentDts;
    return currentDts;
}

void RecordingContext::finalize()
{
    if (!m_initialized) {
        return;
    }
    
    QMutexLocker locker(&m_mutex);
    
    qDebug() << "[RecordingContext] 完成录制，共" << m_frameCount << "帧";
    
    // 刷新编码器
    if (m_codecContext) {
        avcodec_send_frame(m_codecContext, nullptr);
        
        AVPacket* packet = av_packet_alloc();
        while (avcodec_receive_packet(m_codecContext, packet) == 0) {
            packet->stream_index = 0;
            av_packet_rescale_ts(packet, m_codecContext->time_base,
                                m_formatContext->streams[0]->time_base);
            av_interleaved_write_frame(m_formatContext, packet);
            av_packet_unref(packet);
        }
        av_packet_free(&packet);
    }
    
    // 写入文件尾
    if (m_formatContext) {
        av_write_trailer(m_formatContext);
    }
}

void RecordingContext::cleanup()
{
    if (!m_initialized) {
        return;
    }
    
    qDebug() << "[RecordingContext] 清理录制上下文";
    
    QMutexLocker locker(&m_mutex);
    
    // 关闭编码器
    if (m_codecContext) {
        avcodec_free_context(&m_codecContext);
        m_codecContext = nullptr;
    }
    
    // 关闭输出文件
    if (m_formatContext) {
        if (!(m_formatContext->oformat->flags & AVFMT_NOFILE)) {
            avio_closep(&m_formatContext->pb);
        }
        avformat_free_context(m_formatContext);
        m_formatContext = nullptr;
    }
    
    m_frameCount = 0;
    m_lastDts = AV_NOPTS_VALUE;
    m_initialized = false;
}

} // namespace RCS

