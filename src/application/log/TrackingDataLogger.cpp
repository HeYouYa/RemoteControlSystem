#include "TrackingDataLogger.h"
#include <QDebug>
#include <QDir>
#include <QStandardPaths>
#include <QtMath>

namespace RCS {

TrackingDataLogger::TrackingDataLogger(QObject *parent)
    : QObject(parent)
    , m_enableDataLogging(false)
    , m_logFile(nullptr)
    , m_logStream(nullptr)
    , m_statsCalculated(false)
{
}

TrackingDataLogger::~TrackingDataLogger()
{
    if (m_enableDataLogging) {
        saveDataToCSV();
    }
    
    if (m_logFile) {
        if (m_logFile->isOpen()) {
            m_logFile->close();
        }
        delete m_logFile;
    }
    
    if (m_logStream) {
        delete m_logStream;
    }
}

void TrackingDataLogger::setDataLoggingEnabled(bool enable, const QString& filePath)
{
    QMutexLocker locker(&m_mutex);
    
    if (enable && !m_enableDataLogging) {
        // 启用数据记录
        m_trackingLog.clear();
        m_trackingLog.reserve(10000);  // 预分配空间（约5分钟@30fps）
        m_logStartTimer.start();
        m_statsCalculated = false;
        
        // 设置文件路径
        if (filePath.isEmpty()) {
            QString dir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
            QString fileName = QString("tracking_data_%1.csv")
                .arg(QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss"));
            m_logFilePath = QDir(dir).filePath(fileName);
        } else {
            m_logFilePath = filePath;
        }
        
        // 打开文件
        m_logFile = new QFile(m_logFilePath);
        if (!m_logFile->open(QIODevice::WriteOnly | QIODevice::Text)) {
            qWarning() << "[TrackingDataLogger] 无法打开日志文件:" << m_logFilePath 
                       << "错误:" << m_logFile->errorString();
            delete m_logFile;
            m_logFile = nullptr;
            return;
        }
        
        m_logStream = new QTextStream(m_logFile);
        m_logStream->setCodec("UTF-8");
        
        // 写入CSV文件头
        writeCSVHeader(*m_logStream);
        
        m_enableDataLogging = true;
        qInfo() << "[TrackingDataLogger] 数据记录已启用，文件:" << m_logFilePath;
        emit loggingStateChanged(true);
        
    } else if (!enable && m_enableDataLogging) {
        // 禁用数据记录，自动保存
        locker.unlock();
        saveDataToCSV();
        locker.relock();
        
        qInfo() << "[TrackingDataLogger] 数据记录已禁用，共记录" << m_trackingLog.size() << "个数据点";
        m_enableDataLogging = false;
        emit loggingStateChanged(false);
    }
}

void TrackingDataLogger::logTrackingData(const TrackingLogEntry& entry)
{
    if (!m_enableDataLogging) return;
    
    QMutexLocker locker(&m_mutex);
    
    // 创建条目副本并设置相对时间戳
    TrackingLogEntry entryWithTime = entry;
    if (entryWithTime.timestamp_ms == 0) {
        // 如果时间戳为0，使用内部计时器计算相对时间
        entryWithTime.timestamp_ms = m_logStartTimer.elapsed();
    }
    
    // 添加到日志
    m_trackingLog.append(entryWithTime);
    
    // 实时写入CSV（可选：也可以批量写入以提高性能）
    if (m_logStream && m_logFile && m_logFile->isOpen()) {
        writeEntryToCSV(*m_logStream, entryWithTime);
        m_logStream->flush();  // 确保数据及时写入
    }
}

bool TrackingDataLogger::saveDataToCSV()
{
    QMutexLocker locker(&m_mutex);
    
    if (m_trackingLog.isEmpty()) {
        qWarning() << "[TrackingDataLogger] 没有数据可保存";
        return false;
    }
    
    // 如果文件已打开且已写入头，说明是实时写入模式，只需关闭文件
    if (m_logFile && m_logFile->isOpen() && m_logStream) {
        m_logStream->flush();
        m_logFile->close();
        qInfo() << "[TrackingDataLogger] 数据已保存到:" << m_logFilePath 
                << "共" << m_trackingLog.size() << "个数据点";
        return true;
    }
    
    // 否则，重新打开文件并写入所有数据（批量写入模式）
    QString filePath = m_logFilePath;
    QVector<TrackingLogEntry> logCopy = m_trackingLog;  // 复制数据
    locker.unlock();  // 释放锁后写文件
    
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        qWarning() << "[TrackingDataLogger] 无法打开文件:" << filePath;
        return false;
    }
    
    QTextStream out(&file);
    out.setCodec("UTF-8");
    
    // 写入CSV头
    writeCSVHeader(out);
    
    // 写入数据
    for (const auto& entry : logCopy) {
        writeEntryToCSV(out, entry);
    }
    
    file.close();
    qInfo() << "[TrackingDataLogger] 数据已保存到:" << filePath 
            << "共" << logCopy.size() << "个数据点";
    
    return true;
}

int TrackingDataLogger::getLoggedDataCount() const
{
    QMutexLocker locker(&m_mutex);
    return m_trackingLog.size();
}

TrackingDataLogger::PerformanceStats TrackingDataLogger::getPerformanceStats() const
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_statsCalculated) {
        // 计算统计信息（需要在非const方法中调用）
        const_cast<TrackingDataLogger*>(this)->calculatePerformanceStats();
    }
    
    return m_performanceStats;
}

void TrackingDataLogger::clearData()
{
    QMutexLocker locker(&m_mutex);
    m_trackingLog.clear();
    m_statsCalculated = false;
}

void TrackingDataLogger::writeCSVHeader(QTextStream& out)
{
    // 写入CSV头（包含所有扩展字段）
    out << "timestamp_ms,error_yaw_deg,error_pitch_deg,error_total_deg,"
        << "speed_pan,speed_tilt,target_center_x,target_center_y,"
        << "gimbal_yaw,gimbal_pitch,actual_yaw_vel,actual_pitch_vel,"
        << "pid_p_yaw,pid_i_yaw,pid_d_yaw,pid_p_pitch,pid_i_pitch,pid_d_pitch,"
        << "speed_pan_raw,speed_tilt_raw,"
        << "target_width,target_height,target_smoothed_x,target_smoothed_y,"
        << "target_predicted_x,target_predicted_y,target_velocity_x,target_velocity_y,"
        << "tracking_state,lost_frame_count,is_in_deadzone,is_at_limit,"
        << "roi_x,roi_y,roi_width,roi_height,roi_expand_ratio,downscale_ratio,"
        << "tracker_type,frame_processing_time_ms,experiment_mode,hybrid_control_enabled,"
        << "video_width,video_height,frame_center_x,frame_center_y\n";
}

void TrackingDataLogger::writeEntryToCSV(QTextStream& out, const TrackingLogEntry& entry)
{
    out << entry.timestamp_ms << ","
        << QString::number(entry.error_yaw_deg, 'f', 4) << ","
        << QString::number(entry.error_pitch_deg, 'f', 4) << ","
        << QString::number(entry.error_total_deg, 'f', 4) << ","
        << QString::number(entry.speed_pan, 'f', 2) << ","
        << QString::number(entry.speed_tilt, 'f', 2) << ","
        << QString::number(entry.target_center_x, 'f', 1) << ","
        << QString::number(entry.target_center_y, 'f', 1) << ","
        << QString::number(entry.gimbal_yaw, 'f', 2) << ","
        << QString::number(entry.gimbal_pitch, 'f', 2) << ","
        << QString::number(entry.actual_yaw_vel, 'f', 2) << ","
        << QString::number(entry.actual_pitch_vel, 'f', 2) << ","
        // PID各项
        << QString::number(entry.pid_p_yaw, 'f', 2) << ","
        << QString::number(entry.pid_i_yaw, 'f', 2) << ","
        << QString::number(entry.pid_d_yaw, 'f', 2) << ","
        << QString::number(entry.pid_p_pitch, 'f', 2) << ","
        << QString::number(entry.pid_i_pitch, 'f', 2) << ","
        << QString::number(entry.pid_d_pitch, 'f', 2) << ","
        << QString::number(entry.speed_pan_raw, 'f', 2) << ","
        << QString::number(entry.speed_tilt_raw, 'f', 2) << ","
        // 目标尺寸和位置
        << QString::number(entry.target_width, 'f', 1) << ","
        << QString::number(entry.target_height, 'f', 1) << ","
        << QString::number(entry.target_smoothed_x, 'f', 1) << ","
        << QString::number(entry.target_smoothed_y, 'f', 1) << ","
        << QString::number(entry.target_predicted_x, 'f', 1) << ","
        << QString::number(entry.target_predicted_y, 'f', 1) << ","
        << QString::number(entry.target_velocity_x, 'f', 1) << ","
        << QString::number(entry.target_velocity_y, 'f', 1) << ","
        // 跟踪状态
        << static_cast<int>(entry.tracking_state) << ","
        << entry.lost_frame_count << ","
        << (entry.is_in_deadzone ? 1 : 0) << ","
        << (entry.is_at_limit ? 1 : 0) << ","
        // ROI和性能
        << entry.roi_x << ","
        << entry.roi_y << ","
        << entry.roi_width << ","
        << entry.roi_height << ","
        << QString::number(entry.roi_expand_ratio, 'f', 2) << ","
        << QString::number(entry.downscale_ratio, 'f', 3) << ","
        << static_cast<int>(entry.tracker_type) << ","
        << QString::number(entry.frame_processing_time_ms, 'f', 2) << ","
        << static_cast<int>(entry.experiment_mode) << ","
        << static_cast<int>(entry.hybrid_control_enabled) << ","
        // 视频流信息
        << entry.video_width << ","
        << entry.video_height << ","
        << QString::number(entry.frame_center_x, 'f', 1) << ","
        << QString::number(entry.frame_center_y, 'f', 1) << "\n";
}

void TrackingDataLogger::calculatePerformanceStats()
{
    if (m_trackingLog.isEmpty()) {
        m_performanceStats = PerformanceStats();
        m_statsCalculated = true;
        return;
    }
    
    double sumErrorYaw = 0.0;
    double sumErrorPitch = 0.0;
    double maxErrorTotal = 0.0;
    double sumFrameTime = 0.0;
    double maxFrameTime = 0.0;
    int deadzoneCount = 0;
    
    for (const auto& entry : m_trackingLog) {
        sumErrorYaw += qAbs(entry.error_yaw_deg);
        sumErrorPitch += qAbs(entry.error_pitch_deg);
        maxErrorTotal = qMax(maxErrorTotal, static_cast<double>(entry.error_total_deg));
        sumFrameTime += entry.frame_processing_time_ms;
        maxFrameTime = qMax(maxFrameTime, static_cast<double>(entry.frame_processing_time_ms));
        if (entry.is_in_deadzone) {
            deadzoneCount++;
        }
    }
    
    int count = m_trackingLog.size();
    m_performanceStats.avg_error_yaw = sumErrorYaw / count;
    m_performanceStats.avg_error_pitch = sumErrorPitch / count;
    m_performanceStats.max_error_total = maxErrorTotal;
    m_performanceStats.avg_frame_time_ms = sumFrameTime / count;
    m_performanceStats.max_frame_time_ms = maxFrameTime;
    m_performanceStats.total_samples = count;
    m_performanceStats.deadzone_count = deadzoneCount;
    m_performanceStats.deadzone_percentage = (deadzoneCount * 100.0) / count;
    
    m_statsCalculated = true;
}

} // namespace RCS
