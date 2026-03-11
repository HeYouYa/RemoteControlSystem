#include "VideoStreamController.h"
#include "../workers/VideoDecoderWorker.h"
#include "../workers/VideoEncoderTask.h"
#include "../../../application/log/LogManager.h"
#include "../../../application/error/ErrorManager.h"
#include "../../../application/error/ErrorCode.h"
#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QThreadPool>

namespace RCS {

// ==================== 构造/析构 ====================

VideoStreamController::VideoStreamController(quint8 cameraId, QObject* parent)
    : QObject(parent)
    , m_cameraId(cameraId)
{
}

VideoStreamController::~VideoStreamController()
{
    stopRecording();
    stopDecoder();
}

// ==================== 配置 ====================

void VideoStreamController::setConfig(const Config& config)
{
    QMutexLocker locker(&m_mutex);
    m_config = config;
}

VideoStreamController::Config VideoStreamController::config() const
{
    QMutexLocker locker(&m_mutex);
    return m_config;
}

// ==================== 状态查询 ====================

VideoStreamState VideoStreamController::streamState() const
{
    QMutexLocker locker(&m_mutex);
    return m_streamState;
}

RecordingState VideoStreamController::recordingState() const
{
    QMutexLocker locker(&m_mutex);
    return m_recordingState;
}

QString VideoStreamController::currentRecordingFile() const
{
    QMutexLocker locker(&m_mutex);
    return m_currentRecordingFile;
}

qint64 VideoStreamController::recordingDuration() const
{
    QMutexLocker locker(&m_mutex);
    if (m_recordingState == RecordingState::Idle || m_recordingStartTime.isNull()) {
        return 0;
    }
    return m_recordingStartTime.secsTo(QDateTime::currentDateTime());
}

// ==================== 视频流控制 ====================

bool VideoStreamController::startStream()
{
    QMutexLocker locker(&m_mutex);
    
    if (m_streamState == VideoStreamState::Streaming) {
        return true;  // 已在播放
    }
    
    if (m_config.rtspUrl.isEmpty()) {
        qWarning() << "[VideoStreamController] RTSP URL为空，无法启动:" << m_cameraId;
        return false;
    }
    
    m_streamState = VideoStreamState::Starting;
    emit streamStateChanged(m_streamState);
    
    locker.unlock();
    return startDecoder();
}

bool VideoStreamController::stopStream(bool stopRecordingFirst)
{
    QMutexLocker locker(&m_mutex);
    
    if (m_streamState == VideoStreamState::Idle) {
        return true;
    }
    
    // 先停止录制
    if (stopRecordingFirst && m_recordingState != RecordingState::Idle) {
        locker.unlock();
        stopRecording();
        locker.relock();
    }
    
    locker.unlock();
    stopDecoder();
    locker.relock();
    
    m_streamState = VideoStreamState::Idle;
    emit streamStateChanged(m_streamState);
    
    if (m_logManager) {
        m_logManager->logDevice(QString::number(m_cameraId), "camera", 
                               "video_stream_stopped", LogLevel::Info, "视频流已停止");
    }
    
    return true;
}

bool VideoStreamController::pauseStream()
{
    QMutexLocker locker(&m_mutex);
    
    if (m_streamState != VideoStreamState::Streaming) {
        return false;
    }
    
    if (m_decoderWorker) {
        m_decoderWorker->pause();
    }
    
    m_streamState = VideoStreamState::Paused;
    emit streamStateChanged(m_streamState);
    
    return true;
}

bool VideoStreamController::resumeStream()
{
    QMutexLocker locker(&m_mutex);
    
    if (m_streamState != VideoStreamState::Paused) {
        return false;
    }
    
    if (m_decoderWorker) {
        m_decoderWorker->resume();
    }
    
    m_streamState = VideoStreamState::Streaming;
    emit streamStateChanged(m_streamState);
    
    return true;
}

// ==================== 解码器管理 ====================

bool VideoStreamController::startDecoder()
{
    QMutexLocker locker(&m_mutex);
    
    // 如果已经在运行，先停止
    if (m_decoderWorker) {
        locker.unlock();
        stopDecoder();
        locker.relock();
    }
    
    qDebug() << "[VideoStreamController] 启动视频解码器:" << m_cameraId << m_config.rtspUrl;
    
    // 创建Worker线程
    m_decoderThread = new QThread(this);
    m_decoderThread->setObjectName(QString("VideoDecoder_%1").arg(m_cameraId));
    
    // 创建Worker
    m_decoderWorker = new VideoDecoderWorker();
    m_decoderWorker->moveToThread(m_decoderThread);
    
    // 配置Worker
    m_decoderWorker->setRtspUrl(m_config.rtspUrl);
    m_decoderWorker->setHardwareAcceleration(m_config.hwAccel);
    m_decoderWorker->setFlipVertical(m_config.flipVertical);
    
    // 连接信号（必须在moveToThread之后）
    connect(m_decoderWorker, &VideoDecoderWorker::connected,
            this, &VideoStreamController::onDecoderConnected, Qt::QueuedConnection);
    
    connect(m_decoderWorker, &VideoDecoderWorker::disconnected,
            this, &VideoStreamController::onDecoderDisconnected, Qt::QueuedConnection);
    
    connect(m_decoderWorker, &VideoDecoderWorker::error,
            this, &VideoStreamController::onDecoderError, Qt::QueuedConnection);
    
    connect(m_decoderWorker, &VideoDecoderWorker::frameReady,
            this, &VideoStreamController::onFrameDecoded, Qt::QueuedConnection);
    
    // 线程启动时启动Worker
    connect(m_decoderThread, &QThread::started,
            m_decoderWorker, &VideoDecoderWorker::start);
    
    // 线程结束时清理Worker
    connect(m_decoderThread, &QThread::finished,
            m_decoderWorker, &QObject::deleteLater);
    
    // 启动线程
    m_decoderThread->start();
    
    qDebug() << "[VideoStreamController] 视频解码器线程已启动:" << m_cameraId;
    
    return true;
}

void VideoStreamController::stopDecoder()
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_decoderWorker) {
        return;
    }
    
    qDebug() << "[VideoStreamController] 停止视频解码器:" << m_cameraId;
    
    // 设置停止标志（线程安全的atomic操作）
    m_decoderWorker->stop();
    
    // 等待线程结束
    if (m_decoderThread && m_decoderThread->isRunning()) {
        m_decoderThread->quit();
        
        if (!m_decoderThread->wait(2000)) {
            qWarning() << "[VideoStreamController] 解码器线程2秒内未退出，强制终止:" << m_cameraId;
            m_decoderThread->terminate();
            m_decoderThread->wait(1000);
        }
    }
    
    // 清理线程对象
    if (m_decoderThread) {
        delete m_decoderThread;
        m_decoderThread = nullptr;
    }
    
    m_decoderWorker = nullptr;  // Worker由线程自动删除
    m_streamState = VideoStreamState::Idle;
    
    qDebug() << "[VideoStreamController] 视频解码器已停止:" << m_cameraId;
}

// ==================== 解码器信号处理 ====================

void VideoStreamController::onDecoderConnected()
{
    QMutexLocker locker(&m_mutex);
    
    m_streamState = VideoStreamState::Streaming;
    
    qDebug() << "[VideoStreamController] ✅ 视频流已连接:" << m_cameraId;
    
    emit streamStateChanged(m_streamState);
    emit streamConnected();
    
    if (m_logManager) {
        m_logManager->logDevice(QString::number(m_cameraId), "camera", 
                               "video_stream_connected", LogLevel::Info, "视频流已连接");
    }
}

void VideoStreamController::onDecoderDisconnected()
{
    QMutexLocker locker(&m_mutex);
    
    m_streamState = VideoStreamState::Idle;
    
    qDebug() << "[VideoStreamController] 视频流已断开:" << m_cameraId;
    
    emit streamStateChanged(m_streamState);
    emit streamDisconnected();
}

void VideoStreamController::onDecoderError(const QString& errorMessage)
{
    qWarning() << "[VideoStreamController] 解码器错误:" << m_cameraId << errorMessage;
    
    emit errorOccurred(errorMessage);
    
    if (m_logManager) {
        m_logManager->logDevice(QString::number(m_cameraId), "camera",
                               "decoder_error", LogLevel::Critical, errorMessage);
    }
}

void VideoStreamController::onFrameDecoded(const QImage& frame)
{
    {
        QMutexLocker locker(&m_mutex);
        m_lastFrameTime = QDateTime::currentDateTime();
    }
    
    // 发送帧就绪信号
    emit frameReady(frame);
    
    // 处理录制
    processFrameForRecording(frame);
}

// ==================== 录制控制 ====================

bool VideoStreamController::startRecording(const QString& outputPath)
{
    QMutexLocker locker(&m_mutex);
    
    // 检查视频流状态
    if (m_streamState != VideoStreamState::Streaming) {
        if (m_errorManager) {
            m_errorManager->reportError(
                ErrorCodes::CAMERA_RECORDING_FAILED,
                QString("相机%1视频流未运行，无法录制").arg(m_cameraId),
                "VideoStreamController::startRecording",
                __FILE__, __LINE__, Q_FUNC_INFO
            );
        }
        qWarning() << "[VideoStreamController] 视频流未运行，无法录制:" << m_cameraId;
        return false;
    }
    
    if (m_recordingState != RecordingState::Idle) {
        qWarning() << "[VideoStreamController] 已在录制中:" << m_cameraId;
        return false;
    }
    
    // 生成录制文件路径
    QString filePath = outputPath.isEmpty() 
        ? m_config.recordingPath + "/" + generateRecordingFilename() 
        : outputPath;
    
    // 确保录制目录存在
    QFileInfo fileInfo(filePath);
    QDir dir = fileInfo.dir();
    if (!dir.exists()) {
        if (!dir.mkpath(".")) {
            qCritical() << "[VideoStreamController] 无法创建录制目录:" << dir.path();
            return false;
        }
    }
    
    qDebug() << "[VideoStreamController] 开始录制:" << m_cameraId << filePath;
    
    // 创建录制上下文
    m_recordingContext = new RecordingContext();
    
    // 解析分辨率
    int width = 1920, height = 1080;
    if (!m_config.resolution.isEmpty()) {
        QStringList parts = m_config.resolution.split('x', Qt::SkipEmptyParts);
        if (parts.size() == 2) {
            bool ok1, ok2;
            int w = parts[0].toInt(&ok1);
            int h = parts[1].toInt(&ok2);
            if (ok1 && ok2) {
                width = w;
                height = h;
            }
        }
    }
    
    // 初始化录制上下文
    if (!m_recordingContext->initialize(filePath, width, height, m_config.frameRate)) {
        delete m_recordingContext;
        m_recordingContext = nullptr;
        
        qCritical() << "[VideoStreamController] 录制上下文初始化失败:" << m_cameraId;
        
        if (m_errorManager) {
            m_errorManager->reportError(
                ErrorCodes::CAMERA_RECORDING_FAILED,
                QString("相机%1录制初始化失败").arg(m_cameraId),
                "VideoStreamController::startRecording",
                __FILE__, __LINE__, Q_FUNC_INFO
            );
        }
        
        return false;
    }
    
    // 更新状态
    m_currentRecordingFile = filePath;
    m_recordingStartTime = QDateTime::currentDateTime();
    m_pendingEncodingTasks = 0;
    m_recordingState = RecordingState::Recording;
    
    emit recordingStateChanged(RecordingState::Recording, filePath);
    
    if (m_logManager) {
        m_logManager->logDevice(QString::number(m_cameraId), "camera", "recording_started",
                               LogLevel::Info, QString("开始录制: %1").arg(filePath));
    }
    
    qDebug() << "[VideoStreamController] 录制已启动:" << m_cameraId;
    
    return true;
}

bool VideoStreamController::stopRecording()
{
    QMutexLocker locker(&m_mutex);
    
    if (m_recordingState == RecordingState::Idle) {
        return true;
    }
    
    qDebug() << "[VideoStreamController] 停止录制:" << m_cameraId;

    // 标记停止，阻止新帧进入录制队列
    m_recordingState = RecordingState::Stopping;

    // 等待编码任务完成（仅等待本控制器的任务）
    while (m_pendingEncodingTasks > 0) {
        m_pendingTasksCondition.wait(&m_mutex, 200);
    }
    
    // 完成录制
    if (m_recordingContext) {
        m_recordingContext->finalize();
        m_recordingContext->cleanup();
        delete m_recordingContext;
        m_recordingContext = nullptr;
    }
    
    QString recordedFile = m_currentRecordingFile;
    qint64 duration = m_recordingStartTime.secsTo(QDateTime::currentDateTime());
    
    // 重置状态
    m_recordingState = RecordingState::Idle;
    m_currentRecordingFile.clear();
    
    emit recordingStateChanged(RecordingState::Idle, QString());
    
    if (m_logManager) {
        m_logManager->logDevice(QString::number(m_cameraId), "camera", "recording_stopped",
                               LogLevel::Info, 
                               QString("停止录制: %1, 时长: %2秒").arg(recordedFile).arg(duration));
    }
    
    qDebug() << "[VideoStreamController] 录制已停止:" << m_cameraId 
             << "文件:" << recordedFile << "时长:" << duration << "秒";
    
    return true;
}

bool VideoStreamController::pauseRecording()
{
    QMutexLocker locker(&m_mutex);
    
    if (m_recordingState != RecordingState::Recording) {
        return false;
    }
    
    m_recordingState = RecordingState::Paused;
    emit recordingStateChanged(RecordingState::Paused, m_currentRecordingFile);
    
    qDebug() << "[VideoStreamController] 暂停录制:" << m_cameraId;
    
    return true;
}

bool VideoStreamController::resumeRecording()
{
    QMutexLocker locker(&m_mutex);
    
    if (m_recordingState != RecordingState::Paused) {
        return false;
    }
    
    m_recordingState = RecordingState::Recording;
    emit recordingStateChanged(RecordingState::Recording, m_currentRecordingFile);
    
    qDebug() << "[VideoStreamController] 恢复录制:" << m_cameraId;
    
    return true;
}

// ==================== 私有方法 ====================

QString VideoStreamController::generateRecordingFilename() const
{
    QString timestamp = QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss");
    return QString("camera%1_%2.mp4").arg(m_cameraId).arg(timestamp);
}

void VideoStreamController::processFrameForRecording(const QImage& frame)
{
    QMutexLocker locker(&m_mutex);
    
    // 检查是否正在录制
    if (m_recordingState != RecordingState::Recording || 
        !m_recordingContext || 
        !m_recordingContext->isInitialized()) {
        return;
    }
    
    // 背压控制：限制活跃线程与待处理任务数
    static const int MAX_PENDING_TASKS = 20;  // 最多允许20个待处理任务
    QThreadPool* pool = QThreadPool::globalInstance();
    int activeThreads = pool->activeThreadCount();
    int maxThreads = pool->maxThreadCount();

    if (activeThreads >= maxThreads || m_pendingEncodingTasks >= MAX_PENDING_TASKS) {
        // 队列满，丢弃帧
        static int dropCount = 0;
        if (++dropCount % 100 == 0) {
            qWarning() << "[VideoStreamController] 编码队列满，已丢弃" << dropCount
                       << "帧，活跃线程:" << activeThreads << "/" << maxThreads
                       << "待处理任务:" << m_pendingEncodingTasks << "相机:" << m_cameraId;
        }
        return;
    }
    
    // 创建编码任务
    qint64 pts = m_recordingContext->frameCount();
    // 增加待处理任务计数
    m_pendingEncodingTasks++;

    // 创建完成回调，用于减少待处理任务计数
    auto onComplete = [this]() {
        QMutexLocker locker(&m_mutex);
        if (m_pendingEncodingTasks > 0) {
            m_pendingEncodingTasks--;
        }
        m_pendingTasksCondition.wakeAll();
    };

    auto task = new VideoEncoderTask(
        frame,
        pts,
        m_recordingContext->codecContext(),
        m_recordingContext->formatContext(),
        m_recordingContext->mutex(),
        m_recordingContext,
        onComplete
    );
    
    // 提交到线程池
    pool->start(task);
    
    // 增加帧计数
    m_recordingContext->incrementFrameCount();
}

} // namespace RCS
