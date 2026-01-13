#pragma once

#include <QPointF>
#include <QRectF>
#include <QSize>
#include <QtMath>

namespace RCS {

/**
 * @brief 坐标转换工具类
 * 
 * 提供像素坐标与角度坐标之间的转换功能
 */
class CoordinateTransform {
public:
    /**
     * @brief 像素偏移转换为角度偏移
     * @param pixelOffset 像素偏移量 (x=水平, y=垂直)
     * @param screenSize 屏幕尺寸
     * @param fovDegrees 视场角 (horizontal, vertical)
     * @return 角度偏移 (yaw, pitch)
     */
    static QPointF pixelToAngle(const QPointF& pixelOffset, 
                               const QSize& screenSize,
                               const QPointF& fovDegrees)
    {
        float screen_center_x = screenSize.width() / 2.0f;
        float screen_center_y = screenSize.height() / 2.0f;
        
        // 像素归一化到 [-1, 1]
        float norm_x = pixelOffset.x() / screen_center_x;
        float norm_y = pixelOffset.y() / screen_center_y;
        
        // 转换为角度
        float delta_yaw = norm_x * (fovDegrees.x() / 2.0f);
        float delta_pitch = -norm_y * (fovDegrees.y() / 2.0f);  // Y轴反向
        
        return QPointF(delta_yaw, delta_pitch);
    }
    
    /**
     * @brief 角度偏移转换为像素偏移
     * @param angleOffset 角度偏移 (yaw, pitch)
     * @param screenSize 屏幕尺寸
     * @param fovDegrees 视场角 (horizontal, vertical)
     * @return 像素偏移 (x, y)
     */
    static QPointF angleToPixel(const QPointF& angleOffset,
                               const QSize& screenSize,
                               const QPointF& fovDegrees)
    {
        float screen_center_x = screenSize.width() / 2.0f;
        float screen_center_y = screenSize.height() / 2.0f;
        
        // 角度转像素归一化
        float norm_x = angleOffset.x() / (fovDegrees.x() / 2.0f);
        float norm_y = -angleOffset.y() / (fovDegrees.y() / 2.0f);  // Y轴反向
        
        // 像素归一化转实际像素
        float pixel_x = norm_x * screen_center_x;
        float pixel_y = norm_y * screen_center_y;
        
        return QPointF(pixel_x, pixel_y);
    }
    
    /**
     * @brief 计算矩形中心点
     */
    static QPointF rectCenter(const QRectF& rect) {
        return QPointF(rect.x() + rect.width() / 2.0f,
                      rect.y() + rect.height() / 2.0f);
    }
    
    /**
     * @brief 计算两点之间的欧氏距离
     */
    static float distance(const QPointF& p1, const QPointF& p2) {
        float dx = p1.x() - p2.x();
        float dy = p1.y() - p2.y();
        return qSqrt(dx * dx + dy * dy);
    }
};

} // namespace RCS
