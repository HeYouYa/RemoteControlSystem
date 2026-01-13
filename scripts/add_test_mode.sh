#!/bin/bash

# 添加测试模式的脚本
# 功能：1. 在居中后查询最终姿态 2. 禁用AI跟踪

echo "正在添加测试模式..."

# 备份原文件
cp src/services/device/camera/GimbalController.cpp src/services/device/camera/GimbalController.cpp.bak
cp src/services/device/camera/CameraTrackingController.cpp src/services/device/camera/CameraTrackingController.cpp.bak

# 修改GimbalController.cpp - 在等待移动后添加最终姿态查询
sed -i '/^    \/\/ 8\. 根据实际移动量反向更新跟踪框坐标/i\    \/\/ 8\. 查询移动后的最终姿态（验证是否到位）\n    qCInfo(gimbalController) << "========== 查询移动后姿态 ===========";\n    float final_pitch_raw = 0.0f;\n    float final_yaw_raw = 0.0f;\n    bool finalAttitudeReceived = waitForAttitude(final_pitch_raw, final_yaw_raw, 500, 3);\n    \n    if (finalAttitudeReceived) {\n        float final_pitch_norm, final_yaw_norm;\n        m_limits.rawToNormalized(final_pitch_raw, final_yaw_raw, final_pitch_norm, final_yaw_norm);\n        \n        qCInfo(gimbalController) << "  移动后姿态(原始): pitch=" << final_pitch_raw << "° yaw=" << final_yaw_raw << "°";\n        qCInfo(gimbalController) << "  移动后姿态(归一化): pitch=" << final_pitch_norm << "° yaw=" << final_yaw_norm << "°";\n        qCInfo(gimbalController) << "  预期姿态(归一化): pitch=" << target_pitch_norm << "° yaw=" << target_yaw_norm << "°";\n        \n        float pitch_error = qAbs(final_pitch_norm - target_pitch_norm);\n        float yaw_error = qAbs(final_yaw_norm - target_yaw_norm);\n        \n        qCInfo(gimbalController) << "  姿态误差: pitch=" << pitch_error << "° yaw=" << yaw_error << "°";\n        \n        if (pitch_error > 2.0f || yaw_error > 2.0f) {\n            qCWarning(gimbalController) << "  ⚠️ 云台未到达预期位置！";\n        } else {\n            qCInfo(gimbalController) << "  ✅ 云台已到达预期位置";\n        }\n    }\n    \n    \/\/ 9\. 根据实际移动量反向更新跟踪框坐标' src/services/device/camera/GimbalController.cpp

# 修改CameraTrackingController.cpp - 添加测试模式
sed -i '/qDebug() << TAG << "✅ 目标居中完成，调整后bbox:" << finalBbox;/a\            \n            \/\/ 🔧 测试模式：只测试居中，不启动AI跟踪\n            qWarning() << TAG << "🔧 [测试模式] 居中完成，跳过AI跟踪启动";\n            qWarning() << TAG << "    请观察相机是否正确移动到目标位置";\n            qWarning() << TAG << "    如果方向正确，请告诉我";\n            m_isTracking = false;\n            return false;' src/services/device/camera/CameraTrackingController.cpp

echo "修改完成！"
echo "请运行 'cd build && make -j4' 重新编译"
