#ifndef THREEDDATALOGGER_H
#define THREEDDATALOGGER_H

#include <QObject>
#include <QFile>
#include <QTextStream>
#include <QDateTime>
#include <QMutex>
#include <QElapsedTimer>
#include <QMap>
#include <QVector>
#include "../../common/types/CoreTypes.h"

namespace RCS {

/**
 * @brief 3D模块数据记录器（用于论文实验数据采集）
 * 
 * 记录电机数据、3D模型更新数据、时间戳、性能指标等
 */
class ThreeDDataLogger : public QObject
{
    Q_OBJECT

public:
    /**
     * @brief 数据记录条目结构
     */
    struct DataLogEntry {
        // 时间戳（微秒精度）
        qint64 timestamp_us;                    ///< 绝对时间戳（微秒）
        qint64 relative_time_ms;                ///< 相对时间（毫秒，从记录开始）
        
        // 电机原始数据
        quint8 motor_id;                        ///< 电机ID (1-6)
        double raw_position_deg;                ///< 原始位置（度）
        double raw_speed_rpm;                   ///< 原始速度（RPM）
        qint8 temperature;                       ///< 温度（℃）
        qint8 voltage;                          ///< 电压（V）
        qint16 torque;                          ///< 力矩（0.1N·m）
        
        // 时间同步数据（微秒）
        qint64 service_receive_time_us;         ///< MotorService接收数据时间
        qint64 service_emit_time_us;            ///< MotorService发射信号时间
        qint64 viewmodel_receive_time_us;        ///< ThreeDViewModel接收信号时间
        qint64 model_update_time_us;             ///< 3D模型更新时间
        qint64 render_time_us;                  ///< 渲染时间（预留）
        
        // 3D模型显示数据
        QString node_name;                     ///< 节点名称
        QString transform_type;                 ///< 变换类型（rotation/translation）
        QString axis;                           ///< 变换轴（x/y/z/-x/-y/-z）
        double scale;                           ///< 缩放系数
        double offset;                          ///< 偏移量
        double applied_value;                   ///< 应用后的值（经过scale和offset）
        
        // 更新状态
        bool is_deadband_filtered;              ///< 是否被死区过滤
        bool is_force_update;                   ///< 是否强制更新
        
        // 性能指标
        double latency_ms;                      ///< 总延迟（毫秒）
        double service_latency_ms;              ///< 服务层延迟
        double transmission_latency_ms;        ///< 传输延迟
        double processing_latency_ms;           ///< 处理延迟
        double fps;                             ///< 当前帧率
        double cpu_usage_percent;               ///< CPU占用率（预留）
    };
    
    /**
     * @brief 性能统计结构
     */
    struct PerformanceStats {
        double avg_fps;                         ///< 平均帧率
        double min_fps;                         ///< 最小帧率
        double max_fps;                         ///< 最大帧率
        double fps_std_dev;                     ///< 帧率标准差
        
        double avg_latency_ms;                  ///< 平均延迟
        double min_latency_ms;                   ///< 最小延迟
        double max_latency_ms;                   ///< 最大延迟
        double latency_std_dev;                 ///< 延迟标准差
        
        int total_updates;                      ///< 总更新次数
        int deadband_filtered_count;            ///< 死区过滤次数
        int force_update_count;                 ///< 强制更新次数
    };

    explicit ThreeDDataLogger(QObject *parent = nullptr);
    ~ThreeDDataLogger();

    /**
     * @brief 启用/禁用数据记录
     * @param enable 是否启用
     * @param filePath 日志文件路径（CSV格式），为空则自动生成
     */
    void setDataLoggingEnabled(bool enable, const QString& filePath = QString());

    /**
     * @brief 记录电机数据接收（MotorService层）
     * @param motorId 电机ID
     * @param info 电机信息
     * @param receiveTime 数据接收时间
     */
    void logMotorDataReceived(quint8 motorId, const MotorInfo& info, const QDateTime& receiveTime);

    /**
     * @brief 记录信号发射（MotorService层）
     * @param motorId 电机ID
     * @param emitTime 信号发射时间
     */
    void logSignalEmitted(quint8 motorId, const QDateTime& emitTime);

    /**
     * @brief 记录ViewModel接收（ThreeDViewModel层）
     * @param motorId 电机ID
     * @param receiveTime ViewModel接收时间
     */
    void logViewModelReceived(quint8 motorId, const QDateTime& receiveTime);

    /**
     * @brief 记录3D模型更新（ThreeDViewModel层）
     * @param motorId 电机ID
     * @param position 位置值
     * @param nodeName 节点名称
     * @param transformType 变换类型
     * @param axis 变换轴
     * @param scale 缩放系数
     * @param offset 偏移量
     * @param appliedValue 应用后的值
     * @param isDeadbandFiltered 是否被死区过滤
     * @param isForceUpdate 是否强制更新
     * @param updateTime 更新时间
     */
    void logModelUpdate(quint8 motorId, double position, const QString& nodeName,
                       const QString& transformType, const QString& axis,
                       double scale, double offset, double appliedValue,
                       bool isDeadbandFiltered, bool isForceUpdate,
                       const QDateTime& updateTime);

    /**
     * @brief 记录帧率
     * @param fps 当前帧率
     */
    void logFPS(double fps);

    /**
     * @brief 保存数据到CSV文件
     * @return 成功返回true
     */
    bool saveDataToCSV();

    /**
     * @brief 获取当前记录的数据点数量
     */
    int getLoggedDataCount() const;

    /**
     * @brief 获取性能统计
     */
    PerformanceStats getPerformanceStats() const;

    /**
     * @brief 清空已记录的数据
     */
    void clearData();

signals:
    /**
     * @brief 数据记录状态变化
     */
    void loggingStateChanged(bool enabled);

private:
    /**
     * @brief 写入CSV文件头
     */
    void writeCSVHeader();

    /**
     * @brief 将数据条目写入CSV
     */
    void writeEntryToCSV(const DataLogEntry& entry);

    /**
     * @brief 计算性能统计
     */
    void calculatePerformanceStats();

    QVector<DataLogEntry> m_dataLog;           ///< 数据日志
    QElapsedTimer m_logStartTimer;             ///< 日志计时器
    bool m_enableDataLogging;                  ///< 是否启用数据记录
    QString m_logFilePath;                     ///< 日志文件路径
    QFile* m_logFile;                          ///< 日志文件
    QTextStream* m_logStream;                  ///< 日志流
    
    // 临时存储（用于匹配不同阶段的时间戳）
    struct PendingEntry {
        qint64 service_receive_time_us;
        qint64 service_emit_time_us;
        qint64 viewmodel_receive_time_us;
        MotorInfo info;
    };
    QMap<quint8, PendingEntry> m_pendingEntries;  ///< 待匹配的条目
    
    // 性能数据
    QVector<double> m_fpsHistory;              ///< FPS历史记录
    QVector<double> m_latencyHistory;          ///< 延迟历史记录
    
    mutable QMutex m_mutex;                    ///< 线程安全锁
};

} // namespace RCS

#endif // THREEDDATALOGGER_H
