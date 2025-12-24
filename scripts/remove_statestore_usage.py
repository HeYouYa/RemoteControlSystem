#!/usr/bin/env python3
"""
精确移除 StateStore 相关代码
"""

import re
import sys

def process_file(file_path):
    """处理单个文件"""
    try:
        with open(file_path, 'r', encoding='utf-8') as f:
            content = f.read()
        
        original_content = content
        
        # 1. 删除 #include StateStore 的行
        content = re.sub(r'#include\s+"[^"]*StateStore\.h"\s*\n', '', content)
        
        # 2. 删除 m_stateStore 的赋值和初始化
        content = re.sub(r',\s*m_stateStore\([^)]*\)', '', content)
        content = re.sub(r'm_stateStore\s*=\s*[^;]+;?\s*\n', '', content)
        
        # 3. 删除包含 m_stateStore 的 if 语句块（保留其他代码）
        # 匹配: if (m_stateStore) { ... }
        content = re.sub(
            r'if\s*\(\s*m_stateStore\s*\)\s*\{[^}]*\}',
            '',
            content,
            flags=re.MULTILINE | re.DOTALL
        )
        
        # 4. 删除单行的 m_stateStore 调用
        content = re.sub(r'^\s*m_stateStore->[^;]+;\s*\n', '', content, flags=re.MULTILINE)
        
        # 5. 删除 getState() 调用
        content = re.sub(r'^\s*QVariantMap\s+\w+\s*=\s*m_stateStore->getState\(\);\s*\n', '', content, flags=re.MULTILINE)
        
        # 6. 删除 requestStatePublish 函数定义
        content = re.sub(
            r'void\s+\w+::requestStatePublish\(\)\s*\{[^}]*\}',
            '',
            content,
            flags=re.MULTILINE | re.DOTALL
        )
        
        # 7. 清理多余的空行（超过2个连续空行）
        content = re.sub(r'\n\n\n+', '\n\n', content)
        
        if content != original_content:
            with open(file_path, 'w', encoding='utf-8') as f:
                f.write(content)
            print(f"✅ 已处理: {file_path}")
            return True
        else:
            print(f"⏭️  跳过: {file_path} (无需修改)")
            return False
            
    except Exception as e:
        print(f"❌ 错误: {file_path} - {e}")
        return False

# 要处理的文件列表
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

modified_count = 0
for file_path in files:
    if process_file(file_path):
        modified_count += 1

print(f"\n完成！共修改了 {modified_count} 个文件。")








