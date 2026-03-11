#include "ThreeDDataLogger.h"
#include <QDebug>
#include <QDir>
#include <QStandardPaths>
#include <QtMath>

namespace RCS {

ThreeDDataLogger::ThreeDDataLogger(QObject *parent)
    : QObject(parent)
    , m_enableDataLogging(false)
    , m_logFile(nullptr)
    , m_logStream(nullptr)
{
}

ThreeDDataLogger::~ThreeDDataLogger()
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

void ThreeDDataLogger::setDataLoggingEnabled(bool enable, const QString& filePath)
{
    QMutexLocker locker(&m_mutex);
    
    if (enable && !m_enableDataLogging) {
        // 启用数据记录
        m_dataLog.clear();
        m_dataLog.reserve(100000);  // 预分配空间（约30分钟@50Hz）
        m_pendingEntries.clear();
        m_fpsHistory.clear();
        m_latencyHistory.clear();
        m_logStartTimer.start();
        
        // 设置文件路径
        if (filePath.isEmpty()) {
            QString dir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
            QString fileName = QString("3d_experiment_data_%1.csv")
                .arg(QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss"));
            m_logFilePath = QDir(dir).filePath(fileName);
        } else {
            m_logFilePath = filePath;
        }
        
        // 打开文件
        m_logFile = new QFile(m_logFilePath);
        if (!m_logFile->open(QIODevice::WriteOnly | QIODevice::Text)) {
            qWarning() << "[ThreeDDataLogger] 无法打开日志文件:" << m_logFilePath 
                       << "错误:" << m_logFile->errorString();
            delete m_logFile;
            m_logFile = nullptr;
            return;
        }
        
        m_logStream = new QTextStream(m_logFile);
        m_logStream->setCodec("UTF-8");
        
        // 写入CSV文件头
        writeCSVHeader();
        
        m_enableDataLogging = true;
        qInfo() << "[ThreeDDataLogger] 数据记录已启用，文件:" << m_logFilePath;
        emit loggingStateChanged(true);
        
    } else if (!enable && m_enableDataLogging) {
        // 禁用数据记录，自动保存
        locker.unlock();
        saveDataToCSV();
        locker.relock();
        
        qInfo() << "[ThreeDDataLogger] 数据记录已禁用，共记录" << m_dataLog.size() << "个数据点";
        m_enableDataLogging = false;
        emit loggingStateChanged(false);
    }
}

void ThreeDDataLogger::logMotorDataReceived(quint8 motorId, const MotorInfo& info, const QDateTime& receiveTime)
{
    if (!m_enableDataLogging) return;
    
    QMutexLocker locker(&m_mutex);
    
    qint64 receiveTimeUs = receiveTime.toMSecsSinceEpoch() * 1000 + 
                           (receiveTime.time().msec() * 1000) % 1000000;
    
    // 创建或更新待匹配条目
    PendingEntry& entry = m_pendingEntries[motorId];
    entry.service_receive_time_us = receiveTimeUs;
    entry.info = info;
    entry.service_emit_time_us = 0;
    entry.viewmodel_receive_time_us = 0;
}

void ThreeDDataLogger::logSignalEmitted(quint8 motorId, const QDateTime& emitTime)
{
    if (!m_enableDataLogging) return;
    
    QMutexLocker locker(&m_mutex);
    
    if (!m_pendingEntries.contains(motorId)) {
        return;  // 没有对应的接收记录
    }
    
    qint64 emitTimeUs = emitTime.toMSecsSinceEpoch() * 1000 + 
                        (emitTime.time().msec() * 1000) % 1000000;
    
    m_pendingEntries[motorId].service_emit_time_us = emitTimeUs;
}

void ThreeDDataLogger::logViewModelReceived(quint8 motorId, const QDateTime& receiveTime)
{
    if (!m_enableDataLogging) return;
    
    QMutexLocker locker(&m_mutex);
    
    if (!m_pendingEntries.contains(motorId)) {
        return;  // 没有对应的接收记录
    }
    
    qint64 receiveTimeUs = receiveTime.toMSecsSinceEpoch() * 1000 + 
                           (receiveTime.time().msec() * 1000) % 1000000;
    
    m_pendingEntries[motorId].viewmodel_receive_time_us = receiveTimeUs;
}

void ThreeDDataLogger::logModelUpdate(quint8 motorId, double position, const QString& nodeName,
                                     const QString& transformType, const QString& axis,
                                     double scale, double offset, double appliedValue,
                                     bool isDeadbandFiltered, bool isForceUpdate,
                                     const QDateTime& updateTime)
{
    if (!m_enableDataLogging) return;
    
    QMutexLocker locker(&m_mutex);
    
    if (!m_pendingEntries.contains(motorId)) {
        return;  // 没有对应的接收记录
    }
    
    PendingEntry& pending = m_pendingEntries[motorId];
    
    qint64 updateTimeUs = updateTime.toMSecsSinceEpoch() * 1000 + 
                          (updateTime.time().msec() * 1000) % 1000000;
    
    // 创建完整的数据条目
    DataLogEntry entry;
    entry.timestamp_us = updateTimeUs;
    entry.relative_time_ms = m_logStartTimer.elapsed();
    
    // 电机原始数据
    entry.motor_id = motorId;
    entry.raw_position_deg = pending.info.position;
    entry.raw_speed_rpm = pending.info.speed_rpm;
    entry.temperature = pending.info.temperature;
    entry.voltage = pending.info.voltage;
    entry.torque = pending.info.torque;
    
    // 时间同步数据
    entry.service_receive_time_us = pending.service_receive_time_us;
    entry.service_emit_time_us = pending.service_emit_time_us;
    entry.viewmodel_receive_time_us = pending.viewmodel_receive_time_us;
    entry.model_update_time_us = updateTimeUs;
    entry.render_time_us = 0;  // 预留，暂未实现
    
    // 3D模型显示数据
    entry.node_name = nodeName;
    entry.transform_type = transformType;
    entry.axis = axis;
    entry.scale = scale;
    entry.offset = offset;
    entry.applied_value = appliedValue;
    
    // 更新状态
    entry.is_deadband_filtered = isDeadbandFiltered;
    entry.is_force_update = isForceUpdate;
    
    // 计算延迟（毫秒）
    if (entry.service_receive_time_us > 0 && entry.model_update_time_us > 0) {
        entry.latency_ms = (entry.model_update_time_us - entry.service_receive_time_us) / 1000.0;
    } else {
        entry.latency_ms = 0;
    }
    
    if (entry.service_receive_time_us > 0 && entry.service_emit_time_us > 0) {
        entry.service_latency_ms = (entry.service_emit_time_us - entry.service_receive_time_us) / 1000.0;
    } else {
        entry.service_latency_ms = 0;
    }
    
    if (entry.service_emit_time_us > 0 && entry.viewmodel_receive_time_us > 0) {
        entry.transmission_latency_ms = (entry.viewmodel_receive_time_us - entry.service_emit_time_us) / 1000.0;
    } else {
        entry.transmission_latency_ms = 0;
    }
    
    if (entry.viewmodel_receive_time_us > 0 && entry.model_update_time_us > 0) {
        entry.processing_latency_ms = (entry.model_update_time_us - entry.viewmodel_receive_time_us) / 1000.0;
    } else {
        entry.processing_latency_ms = 0;
    }
    
    // 性能指标（从历史记录获取）
    entry.fps = m_fpsHistory.isEmpty() ? 0 : m_fpsHistory.last();
    entry.cpu_usage_percent = 0;  // 预留，暂未实现
    
    // 添加到日志
    m_dataLog.append(entry);
    
    // 记录延迟历史
    if (entry.latency_ms > 0) {
        m_latencyHistory.append(entry.latency_ms);
        // 只保留最近1000个数据点
        if (m_latencyHistory.size() > 1000) {
            m_latencyHistory.removeFirst();
        }
    }
    
    // 立即写入CSV（实时写入，避免数据丢失）
    if (m_logStream) {
        writeEntryToCSV(entry);
        m_logStream->flush();
    }
    
    // 清理已处理的条目
    m_pendingEntries.remove(motorId);
}

void ThreeDDataLogger::logFPS(double fps)
{
    if (!m_enableDataLogging) return;
    
    QMutexLocker locker(&m_mutex);
    
    m_fpsHistory.append(fps);
    // 只保留最近1000个数据点
    if (m_fpsHistory.size() > 1000) {
        m_fpsHistory.removeFirst();
    }
}

bool ThreeDDataLogger::saveDataToCSV()
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_logFile || !m_logFile->isOpen()) {
        qWarning() << "[ThreeDDataLogger] 日志文件未打开，无法保存";
        return false;
    }
    
    // 数据已经在记录时实时写入，这里只需要确保刷新
    if (m_logStream) {
        m_logStream->flush();
    }
    
    qInfo() << "[ThreeDDataLogger] 数据已保存到:" << m_logFilePath 
            << "共" << m_dataLog.size() << "条记录";
    
    return true;
}

int ThreeDDataLogger::getLoggedDataCount() const
{
    QMutexLocker locker(&m_mutex);
    return m_dataLog.size();
}

ThreeDDataLogger::PerformanceStats ThreeDDataLogger::getPerformanceStats() const
{
    QMutexLocker locker(&m_mutex);
    
    PerformanceStats stats;
    stats.total_updates = m_dataLog.size();
    stats.deadband_filtered_count = 0;
    stats.force_update_count = 0;
    
    if (m_dataLog.isEmpty()) {
        return stats;
    }
    
    // 统计死区过滤和强制更新
    for (const auto& entry : m_dataLog) {
        if (entry.is_deadband_filtered) {
            stats.deadband_filtered_count++;
        }
        if (entry.is_force_update) {
            stats.force_update_count++;
        }
    }
    
    // 计算FPS统计
    if (!m_fpsHistory.isEmpty()) {
        double sum = 0;
        double min = m_fpsHistory.first();
        double max = m_fpsHistory.first();
        
        for (double fps : m_fpsHistory) {
            sum += fps;
            if (fps < min) min = fps;
            if (fps > max) max = fps;
        }
        
        stats.avg_fps = sum / m_fpsHistory.size();
        stats.min_fps = min;
        stats.max_fps = max;
        
        // 计算标准差
        double variance = 0;
        for (double fps : m_fpsHistory) {
            variance += qPow(fps - stats.avg_fps, 2);
        }
        stats.fps_std_dev = qSqrt(variance / m_fpsHistory.size());
    }
    
    // 计算延迟统计
    if (!m_latencyHistory.isEmpty()) {
        double sum = 0;
        double min = m_latencyHistory.first();
        double max = m_latencyHistory.first();
        
        for (double latency : m_latencyHistory) {
            sum += latency;
            if (latency < min) min = latency;
            if (latency > max) max = latency;
        }
        
        stats.avg_latency_ms = sum / m_latencyHistory.size();
        stats.min_latency_ms = min;
        stats.max_latency_ms = max;
        
        // 计算标准差
        double variance = 0;
        for (double latency : m_latencyHistory) {
            variance += qPow(latency - stats.avg_latency_ms, 2);
        }
        stats.latency_std_dev = qSqrt(variance / m_latencyHistory.size());
    }
    
    return stats;
}

void ThreeDDataLogger::clearData()
{
    QMutexLocker locker(&m_mutex);
    m_dataLog.clear();
    m_pendingEntries.clear();
    m_fpsHistory.clear();
    m_latencyHistory.clear();
}

void ThreeDDataLogger::writeCSVHeader()
{
    if (!m_logStream) return;
    
    *m_logStream << "timestamp_us,relative_time_ms,"
                 << "motor_id,raw_position_deg,raw_speed_rpm,temperature,voltage,torque,"
                 << "service_receive_time_us,service_emit_time_us,viewmodel_receive_time_us,"
                 << "model_update_time_us,render_time_us,"
                 << "node_name,transform_type,axis,scale,offset,applied_value,"
                 << "is_deadband_filtered,is_force_update,"
                 << "latency_ms,service_latency_ms,transmission_latency_ms,processing_latency_ms,"
                 << "fps,cpu_usage_percent"
                 << Qt::endl;
}

void ThreeDDataLogger::writeEntryToCSV(const DataLogEntry& entry)
{
    if (!m_logStream) return;
    
    *m_logStream << entry.timestamp_us << ","
                 << entry.relative_time_ms << ","
                 << entry.motor_id << ","
                 << QString::number(entry.raw_position_deg, 'f', 3) << ","
                 << QString::number(entry.raw_speed_rpm, 'f', 2) << ","
                 << entry.temperature << ","
                 << entry.voltage << ","
                 << entry.torque << ","
                 << entry.service_receive_time_us << ","
                 << entry.service_emit_time_us << ","
                 << entry.viewmodel_receive_time_us << ","
                 << entry.model_update_time_us << ","
                 << entry.render_time_us << ","
                 << entry.node_name << ","
                 << entry.transform_type << ","
                 << entry.axis << ","
                 << QString::number(entry.scale, 'f', 6) << ","
                 << QString::number(entry.offset, 'f', 3) << ","
                 << QString::number(entry.applied_value, 'f', 3) << ","
                 << (entry.is_deadband_filtered ? "1" : "0") << ","
                 << (entry.is_force_update ? "1" : "0") << ","
                 << QString::number(entry.latency_ms, 'f', 3) << ","
                 << QString::number(entry.service_latency_ms, 'f', 3) << ","
                 << QString::number(entry.transmission_latency_ms, 'f', 3) << ","
                 << QString::number(entry.processing_latency_ms, 'f', 3) << ","
                 << QString::number(entry.fps, 'f', 2) << ","
                 << QString::number(entry.cpu_usage_percent, 'f', 2)
                 << Qt::endl;
}

} // namespace RCS
