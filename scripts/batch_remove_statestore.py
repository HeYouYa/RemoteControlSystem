#!/usr/bin/env python3
"""
批量移除 StateStore 依赖的脚本
"""

import re
import os
from pathlib import Path

# 项目根目录
PROJECT_ROOT = Path("/home/vip/Qt_project/RemoteControlSystem_V2")

# 需要处理的文件列表（排除 SystemStateViewModel）
FILES_TO_PROCESS = [
    # ViewModels
    "src/viewmodels/SerialTestViewModel",
    "src/viewmodels/CameraTestViewModel",
    "src/viewmodels/CylinderTestViewModel",
    "src/viewmodels/JoystickViewModel",
    "src/viewmodels/OperationViewModel",
    "src/viewmodels/AutoModeViewModel",
    "src/viewmodels/ThreeDViewModel",
    
    # Services
    "src/services/device/CylinderService",
    "src/services/device/CameraService",
    "src/services/input/JoystickService",
    "src/services/communication/CommunicationService",
    "src/services/log/LogService",
    "src/services/user/UserService",
    
    # Application
    "src/application/config/ConfigurationManager",
    "src/application/error/ErrorManager",
    "src/application/security/SecurityManager",
]

def remove_statestore_from_header(file_path):
    """从头文件移除 StateStore 依赖"""
    with open(file_path, 'r', encoding='utf-8') as f:
        content = f.read()
    
    original = content
    
    # 移除 include
    content = re.sub(r'#include\s+"[^"]*StateStore\.h"\s*\n', '', content)
    content = re.sub(r'#include\s+"[^"]*IStateStore\.h"\s*\n', '', content)
    
    # 移除 setStateStore 声明
    content = re.sub(r'\s*void\s+setStateStore\s*\(\s*IStateStore\s*\*\s*\w*\s*\)\s*;?\s*\n', '\n', content)
    
    # 移除成员变量声明
    content = re.sub(r'\s*IStateStore\s*\*\s*m_stateStore\s*[=;][^;]*;\s*\n', '\n', content)
    
    # 移除前向声明
    content = re.sub(r'class\s+IStateStore\s*;\s*\n', '', content)
    
    if content != original:
        with open(file_path, 'w', encoding='utf-8') as f:
            f.write(content)
        print(f"✅ 已更新: {file_path}")
        return True
    return False

def remove_statestore_from_cpp(file_path):
    """从实现文件移除 StateStore 依赖"""
    with open(file_path, 'r', encoding='utf-8') as f:
        content = f.read()
    
    original = content
    
    # 移除构造函数初始化列表中的 m_stateStore
    content = re.sub(r',\s*m_stateStore\s*\(\s*nullptr\s*\)\s*\n', '\n', content)
    
    # 移除 setStateStore 实现
    content = re.sub(
        r'void\s+\w+::setStateStore\s*\([^)]*\)\s*\{[^}]*\}\s*\n',
        '',
        content,
        flags=re.DOTALL
    )
    
    # 移除初始化检查中的 m_stateStore
    content = re.sub(r'\s*\|\|\s*!\s*m_stateStore', '', content)
    content = re.sub(r'!\s*m_stateStore\s*\|\|\s*', '', content)
    
    if content != original:
        with open(file_path, 'w', encoding='utf-8') as f:
            f.write(content)
        print(f"✅ 已更新: {file_path}")
        return True
    return False

def process_file_pair(base_path):
    """处理一对 .h 和 .cpp 文件"""
    header_file = PROJECT_ROOT / f"{base_path}.h"
    cpp_file = PROJECT_ROOT / f"{base_path}.cpp"
    
    updated = False
    
    if header_file.exists():
        if remove_statestore_from_header(header_file):
            updated = True
    else:
        print(f"⚠️  未找到: {header_file}")
    
    if cpp_file.exists():
        if remove_statestore_from_cpp(cpp_file):
            updated = True
    else:
        print(f"⚠️  未找到: {cpp_file}")
    
    return updated

def main():
    print("=" * 60)
    print("开始批量移除 StateStore 依赖")
    print("=" * 60)
    
    total = 0
    updated = 0
    
    for file_base in FILES_TO_PROCESS:
        total += 1
        print(f"\n处理 [{total}/{len(FILES_TO_PROCESS)}]: {file_base}")
        if process_file_pair(file_base):
            updated += 1
    
    print("\n" + "=" * 60)
    print(f"完成！共处理 {total} 个文件，更新了 {updated} 个")
    print("=" * 60)
    print("\n⚠️  注意：")
    print("1. 某些文件可能需要手动调整逻辑")
    print("2. 需要移除对 m_stateStore 的所有调用")
    print("3. SystemStateViewModel 已保留 StateStore 依赖")
    print("4. 请运行编译验证")

if __name__ == "__main__":
    main()








