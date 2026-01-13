#pragma once


#include <QtGlobal>
#include <QtMath>

namespace RCS {

struct CameraFOV {
    float horizontal_deg = 0.0f; // 水平视场角
    float vertical_deg = 0.0f;   // 垂直视场角
    float diagonal_deg = 0.0f;   // 对角线视场角
};

} // namespace RCS

namespace RCS {

/**
 * @brief 云台限位配置（物理角度）
 *
 * 定义云台的物理运动限制，不同型号相机有不同的限位值。
 *
 * A8Mini实际反馈角度范围（实测）：
 * - 俯仰角(Pitch): -24°（向下）到 90°（向上），0°为水平。
 * - 偏航角(Yaw): -135°（最左）到 +135°（最右），0°为正前方。
 */
struct GimbalLimits {
    /**
         * @brief A8Mini 默认视场角
         */
    static CameraFOV forA8MiniFOV() {
        CameraFOV fov;
        fov.horizontal_deg = 81.0f;
        fov.vertical_deg = 39.0f; // 由对角93°、水平81°推算，16:9比例
        fov.diagonal_deg = 93.0f;
        return fov;
    }
    // ========== 物理角度限位 ==========
    float pitch_min_raw = -24.0f;    ///< Pitch最小物理值（向下-24°）
    float pitch_max_raw = 90.0f;     ///< Pitch最大物理值（向上90°）
    float yaw_min_raw = -135.0f;     ///< Yaw最小物理值（向左-135°）
    float yaw_max_raw = 135.0f;      ///< Yaw最大物理值（向右135°）

    /**
     * @brief A8Mini 默认限位
     */
    static GimbalLimits forA8Mini() {
        GimbalLimits limits;
        limits.pitch_min_raw = -24.0f;
        limits.pitch_max_raw = 90.0f;
        limits.yaw_min_raw = -135.0f;
        limits.yaw_max_raw = 135.0f;
        return limits;
    }
};

} // namespace RCS
