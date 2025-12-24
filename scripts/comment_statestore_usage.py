#!/usr/bin/env python3
"""
注释掉所有 m_stateStore 的使用
"""

import re
import sys

files = [
    "src/application/config/ConfigurationManager.cpp",
    "src/application/error/ErrorManager.cpp",
    "src/application/security/SecurityManager.cpp",
    "src/services/communication/CommunicationService.cpp",
    "src/services/device/CameraService.cpp",
    "src/services/device/CylinderService.cpp",
    "src/services/device/MotorService.cpp",
    "src/services/input/JoystickService.cpp",
    "src/services/log/LogService.cpp",
    "src/services/user/UserService.cpp",
    "src/viewmodels/AutoModeViewModel.cpp",
    "src/viewmodels/OperationViewModel.cpp",
    "src/viewmodels/SerialTestViewModel.cpp",
    "src/viewmodels/ThreeDViewModel.cpp",
]

for file_path in files:
    try:
        with open(file_path, 'r', encoding='utf-8') as f:
            lines = f.readlines()
        
        modified = False
        new_lines = []
        
        for line in lines:
            # 如果行包含 m_stateStore 且不是注释
            if 'm_stateStore' in line and not line.strip().startswith('//'):
                # 注释掉这一行
                indent = len(line) - len(line.lstrip())
                new_line = ' ' * indent + '// [StateStore已移除] ' + line.lstrip()
                new_lines.append(new_line)
                modified = True
            else:
                new_lines.append(line)
        
        if modified:
            with open(file_path, 'w', encoding='utf-8') as f:
                f.writelines(new_lines)
            print(f"✅ 已处理: {file_path}")
        else:
            print(f"⏭️  跳过: {file_path} (无需修改)")
            
    except Exception as e:
        print(f"❌ 错误: {file_path} - {e}")

print("\n完成！")








