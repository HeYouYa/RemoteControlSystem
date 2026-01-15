#pragma once

#include <QObject>
#include <QString>
#include <QRectF>
#include <QSize>

namespace RCS {

// ==================== AI跟踪枚举类型 ====================

/**
 * @brief AI跟踪状态
 * 表示AI跟踪器的当前工作状态
 */
enum class AITrackingState {
    Idle = 0,           ///< 空闲：未启动跟踪
    Recognizing,        ///< 识别中：正在识别目标
    Tracking,           ///< 跟踪中：正在跟踪目标
    TrackingLost,       ///< 跟踪丢失：目标丢失
    TrackingFailed      ///< 跟踪失败：跟踪操作失败
};

/**
 * @brief AI目标类型
 * 思翼AI跟踪模块支持的目标类型
 */
enum class AITargetType : quint8 {
    Person = 0,         ///< 人
    Car = 1,            ///< 小汽车
    Bus = 2,            ///< 公交车
    Truck = 3,          ///< 卡车
    Boat = 4,           ///< 船
    Insulator = 5,      ///< 绝缘子
    Arbitrary = 255     ///< 任意目标（框选跟踪）
};

/**
 * @brief AI跟踪状态码
 * 思翼AI模块返回的跟踪状态码
 */
enum class AITrackStatusCode : quint8 {
    NormalAI = 0,           ///< AI识别正常跟踪
    IntermittentLost = 1,   ///< 间歇丢失（短暂遮挡）
    Lost = 2,               ///< 完全丢失
    Cancelled = 3,          ///< 跟踪已取消
    NormalArbitrary = 4     ///< 任意目标正常跟踪
};


// ==================== AI跟踪数据结构 ====================

/**
 * @brief AI跟踪目标信息
 * 包含目标位置、尺寸和跟踪状态
 * 
 * @note AI模块坐标系与当前视频流分辨率一致，无需额外转换
 *       pos_x/pos_y 是目标中心点坐标
 */
struct AITrackingTargetInfo {
    quint16 pos_x = 0;          ///< 目标中心X坐标（与视频流分辨率一致）
    quint16 pos_y = 0;          ///< 目标中心Y坐标（与视频流分辨率一致）
    quint16 pos_width = 0;      ///< 目标宽度
    quint16 pos_height = 0;     ///< 目标高度
    AITargetType targetType = AITargetType::Arbitrary;      ///< 目标类型
    AITrackStatusCode trackStatus = AITrackStatusCode::Lost; ///< 跟踪状态码
    
    /**
     * @brief 转换为视频坐标系的矩形（左上角+宽高）
     * @note AI模块返回的是中心点坐标，需要转换为左上角坐标
     * @return 视频坐标系下的边界框
     */
    QRectF toVideoRect() const {
        // pos_x/pos_y 是中心点，转换为左上角坐标
        float x = pos_x - pos_width / 2.0f;
        float y = pos_y - pos_height / 2.0f;
        return QRectF(x, y, pos_width, pos_height);
    }
    
    bool isValid() const {
        return pos_width > 0 && pos_height > 0;
    }
    
    bool isTracking() const {
        return trackStatus == AITrackStatusCode::NormalAI ||
               trackStatus == AITrackStatusCode::NormalArbitrary;
    }
    
    AITrackingTargetInfo() = default;
};

/**
 * @brief AI跟踪配置
 */
struct AITrackingConfig {
    bool enabled = false;
    QString type = "hardware";      ///< 跟踪器类型: "hardware" 或 "software"
    QString trackerType = "kcf";    ///< 软件跟踪算法: "kcf"(快速) 或 "csrt"(精确但慢)
    QString aiModuleIp;
    quint16 aiModulePort = 37260;
    
    bool isValid() const {
        return enabled && !aiModuleIp.isEmpty() && aiModulePort > 0;
    }
    
    AITrackingConfig() = default;
};

// ==================== 坐标转换工具 ====================

/**
 * @brief 坐标转换器
 * @note AI模块坐标系与视频流分辨率一致，此类主要用于中心点与左上角坐标的转换
 */
class CoordinateConverter {
public:
    /**
     * @brief 将左上角+宽高的bbox转换为中心点+宽高格式（发送给AI模块）
     */
    static void bboxToCenterPoint(const QRectF& bbox, 
                                   quint16& centerX, quint16& centerY,
                                   quint16& width, quint16& height) {
        centerX = static_cast<quint16>(bbox.x() + bbox.width() / 2.0);
        centerY = static_cast<quint16>(bbox.y() + bbox.height() / 2.0);
        width = static_cast<quint16>(bbox.width());
        height = static_cast<quint16>(bbox.height());
    }
    
    /**
     * @brief 将中心点+宽高转换为左上角+宽高的bbox（从AI模块接收）
     */
    static QRectF centerPointToBbox(quint16 centerX, quint16 centerY,
                                     quint16 width, quint16 height) {
        float x = centerX - width / 2.0f;
        float y = centerY - height / 2.0f;
        return QRectF(x, y, width, height);
    }
    
private:
    CoordinateConverter() = delete;
};

} // namespace RCS

Q_DECLARE_METATYPE(RCS::AITrackingState)
Q_DECLARE_METATYPE(RCS::AITargetType)
Q_DECLARE_METATYPE(RCS::AITrackStatusCode)
Q_DECLARE_METATYPE(RCS::AITrackingTargetInfo)
Q_DECLARE_METATYPE(RCS::AITrackingConfig)
