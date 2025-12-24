#!/bin/bash

# 批量移除 StateStore 依赖的脚本

echo "开始移除 StateStore 依赖..."

# ViewModel 列表（除了 SystemStateViewModel，它需要特殊处理）
VIEWMODELS=(
    "SerialTestViewModel"
    "CameraTestViewModel"
    "CylinderTestViewModel"
    "JoystickViewModel"
    "OperationViewModel"
    "AutoModeViewModel"
    "ThreeDViewModel"
)

# Service 列表
SERVICES=(
    "MotorService"
    "CylinderService"
    "CameraService"
    "JoystickService"
    "CommunicationService"
    "LogService"
    "UserService"
)

# 其他组件
OTHERS=(
    "ConfigurationManager"
    "ErrorManager"
    "SecurityManager"
)

echo "处理完成！"
echo "注意：SystemStateViewModel 保留了 StateStore 依赖（需要全局状态监控）"








