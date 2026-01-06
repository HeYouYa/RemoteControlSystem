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
 * @note AI模块坐标系固定为 1280x720（硬件固定，无关视频分辨率）
 *       如果视频源分辨率（如1920x1080）不同，需要在上层进行坐标转换
 *       转换公式：
 *         scaleX = 1280.0 / videoWidth
 *         scaleY = 720.0 / videoHeight
 *         aiCoord = videoCoord * scale
 */
struct AITrackingTargetInfo {
    quint16 pos_x = 0;          ///< 目标中心X坐标（AI模块坐标系1280x720）
    quint16 pos_y = 0;          ///< 目标中心Y坐标（AI模块坐标系1280x720）
    quint16 pos_width = 0;      ///< 目标宽度
    quint16 pos_height = 0;     ///< 目标高度
    AITargetType targetType = AITargetType::Arbitrary;      ///< 目标类型
    AITrackStatusCode trackStatus = AITrackStatusCode::Lost; ///< 跟踪状态码
    
    /**
     * @brief 转换为视频坐标系的矩形
     * @param videoWidth 视频宽度
     * @param videoHeight 视频高度
     * @return 视频坐标系下的边界框
     */
    QRectF toVideoRect(int videoWidth, int videoHeight) const {
        constexpr float AI_WIDTH = 1280.0f;
        constexpr float AI_HEIGHT = 720.0f;
        
        float scaleX = static_cast<float>(videoWidth) / AI_WIDTH;
        float scaleY = static_cast<float>(videoHeight) / AI_HEIGHT;
        
        float x = (pos_x - pos_width / 2.0f) * scaleX;
        float y = (pos_y - pos_height / 2.0f) * scaleY;
        float w = pos_width * scaleX;
        float h = pos_height * scaleY;
        
        return QRectF(x, y, w, h);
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
    QString type = "hardware";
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
 */
class CoordinateConverter {
public:
    static constexpr int AI_WIDTH = 1280;
    static constexpr int AI_HEIGHT = 720;
    
    static QRectF videoToAI(const QRectF& bbox, const QSize& videoSize) {
        if (videoSize.width() <= 0 || videoSize.height() <= 0) {
            return QRectF();
        }
        
        float scaleX = static_cast<float>(AI_WIDTH) / videoSize.width();
        float scaleY = static_cast<float>(AI_HEIGHT) / videoSize.height();
        
        return QRectF(
            bbox.x() * scaleX,
            bbox.y() * scaleY,
            bbox.width() * scaleX,
            bbox.height() * scaleY
        );
    }
    
    static QRectF aiToVideo(const QRectF& bbox, const QSize& videoSize) {
        if (videoSize.width() <= 0 || videoSize.height() <= 0) {
            return QRectF();
        }
        
        float scaleX = static_cast<float>(videoSize.width()) / AI_WIDTH;
        float scaleY = static_cast<float>(videoSize.height()) / AI_HEIGHT;
        
        return QRectF(
            bbox.x() * scaleX,
            bbox.y() * scaleY,
            bbox.width() * scaleX,
            bbox.height() * scaleY
        );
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
