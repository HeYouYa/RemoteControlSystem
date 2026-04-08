#ifndef TRACKINGDATALOGGER_H
#define TRACKINGDATALOGGER_H

#include <QObject>
#include <QFile>
#include <QTextStream>
#include <QDateTime>
#include <QMutex>
#include <QElapsedTimer>
#include <QVector>

namespace RCS {

/**
 * @brief 相机软件跟踪模块数据记录器（用于论文实验数据采集）
 * 
 * 记录跟踪误差、PID控制数据、目标位置、ROI信息、性能指标等
 */
class TrackingDataLogger : public QObject
{
    Q_OBJECT

public:
    /**
     * @brief 跟踪数据记录条目结构
     */
    struct TrackingLogEntry {
        qint64 timestamp_ms;      ///< 相对时间戳(ms)
        float error_yaw_deg;      ///< Yaw角度误差(°)
        float error_pitch_deg;    ///< Pitch角度误差(°)
        float error_total_deg;    ///< 总角度误差(°)
        float speed_pan;          ///< Pan速度命令
        float speed_tilt;         ///< Tilt速度命令
        float target_center_x;    ///< 目标中心X(像素)
        float target_center_y;    ///< 目标中心Y(像素)
        float gimbal_yaw;         ///< 云台Yaw角度(°)
        float gimbal_pitch;       ///< 云台Pitch角度(°)
        float actual_yaw_vel;     ///< 实际Yaw角速度(°/s)
        float actual_pitch_vel;   ///< 实际Pitch角速度(°/s)
        
        // PID各项输出
        float pid_p_yaw;          ///< Yaw P项输出
        float pid_i_yaw;          ///< Yaw I项输出
        float pid_d_yaw;          ///< Yaw D项输出
        float pid_p_pitch;        ///< Pitch P项输出
        float pid_i_pitch;        ///< Pitch I项输出
        float pid_d_pitch;        ///< Pitch D项输出
        float speed_pan_raw;      ///< 原始Pan速度（PID输出，未平滑）
        float speed_tilt_raw;     ///< 原始Tilt速度（PID输出，未平滑）
        
        // 目标尺寸和位置
        float target_width;       ///< 目标宽度（像素）
        float target_height;      ///< 目标高度（像素）
        float target_smoothed_x;  ///< 平滑后的目标中心X（像素）
        float target_smoothed_y;  ///< 平滑后的目标中心Y（像素）
        float target_predicted_x; ///< 预测的目标中心X（像素）
        float target_predicted_y; ///< 预测的目标中心Y（像素）
        float target_velocity_x;  ///< 目标速度X（像素/秒）
        float target_velocity_y;  ///< 目标速度Y（像素/秒）
        
        // 跟踪状态
        quint8 tracking_state;    ///< 跟踪状态（0=Idle, 1=Recognizing, 2=Tracking, 3=TrackingLost, 4=TrackingFailed）
        quint16 lost_frame_count; ///< 连续丢帧数
        bool is_in_deadzone;      ///< 是否在死区内（1/0）
        bool is_at_limit;         ///< 是否到达限位（1/0）
        
        // ROI和性能
        qint16 roi_x;             ///< ROI区域X坐标
        qint16 roi_y;             ///< ROI区域Y坐标
        quint16 roi_width;        ///< ROI区域宽度
        quint16 roi_height;       ///< ROI区域高度
        float roi_expand_ratio;   ///< ROI扩展系数
        float downscale_ratio;    ///< 降采样比例
        quint8 tracker_type;      ///< 跟踪器类型（0=CSRT, 1=KCF）
        float frame_processing_time_ms; ///< 帧处理时间（毫秒）
        
        // 实验模式标记
        quint8 experiment_mode;    ///< 实验模式（0=默认ROI+降采样, 1=全图原始处理）
        quint8 hybrid_control_enabled; ///< 混合闭环控制（0=禁用/纯P, 1=启用/完整PID）
        
        // 视频流信息
        quint16 video_width;      ///< 视频宽度（像素）
        quint16 video_height;     ///< 视频高度（像素）
        float frame_center_x;     ///< 画面中心X（像素）
        float frame_center_y;     ///< 画面中心Y（像素）
    };
    
    /**
     * @brief 性能统计结构
     */
    struct PerformanceStats {
        double avg_error_yaw;         ///< 平均Yaw误差
        double avg_error_pitch;       ///< 平均Pitch误差
        double max_error_total;       ///< 最大总误差
        double avg_frame_time_ms;     ///< 平均帧处理时间
        double max_frame_time_ms;     ///< 最大帧处理时间
        int total_samples;            ///< 总样本数
        int deadzone_count;           ///< 死区内次数
        double deadzone_percentage;     ///< 死区内时间比例（%）
    };

    explicit TrackingDataLogger(QObject *parent = nullptr);
    ~TrackingDataLogger();

    /**
     * @brief 启用/禁用数据记录
     * @param enable 是否启用
     * @param filePath 日志文件路径（CSV格式），为空则自动生成
     */
    void setDataLoggingEnabled(bool enable, const QString& filePath = QString());

    /**
     * @brief 记录跟踪数据
     * @param entry 跟踪数据条目
     */
    void logTrackingData(const TrackingLogEntry& entry);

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
    void writeCSVHeader(QTextStream& out);

    /**
     * @brief 将数据条目写入CSV
     */
    void writeEntryToCSV(QTextStream& out, const TrackingLogEntry& entry);

    /**
     * @brief 计算性能统计
     */
    void calculatePerformanceStats();

    QVector<TrackingLogEntry> m_trackingLog;  ///< 跟踪数据日志
    QElapsedTimer m_logStartTimer;            ///< 日志计时器
    bool m_enableDataLogging;                 ///< 是否启用数据记录
    QString m_logFilePath;                    ///< 日志文件路径
    QFile* m_logFile;                         ///< 日志文件
    QTextStream* m_logStream;                 ///< 日志流
    
    // 性能统计
    PerformanceStats m_performanceStats;      ///< 性能统计
    bool m_statsCalculated;                    ///< 统计是否已计算
    
    mutable QMutex m_mutex;                   ///< 线程安全锁
};

} // namespace RCS

#endif // TRACKINGDATALOGGER_H
