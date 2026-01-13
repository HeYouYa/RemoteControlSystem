#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
AI跟踪模块/云台 协议命令帧生成工具

协议格式:
  STX(2B) | CTRL(1B) | LEN(2B) | SEQ(2B) | CMD(1B) | DATA(nB) | CRC16(2B)
  
  - STX: 0x6655 (小端序: 55 66)
  - CTRL: 控制字节 (默认 0x01)
  - LEN: 数据长度 (小端序)
  - SEQ: 序列号 (小端序)
  - CMD: 命令ID
  - DATA: 数据载荷
  - CRC16: 校验码 (小端序, 覆盖 STX 到 DATA)
"""

# CRC16 查找表 (CRC-CCITT)
CRC16_TABLE = [
    0x0000, 0x1021, 0x2042, 0x3063, 0x4084, 0x50a5, 0x60c6, 0x70e7,
    0x8108, 0x9129, 0xa14a, 0xb16b, 0xc18c, 0xd1ad, 0xe1ce, 0xf1ef,
    0x1231, 0x0210, 0x3273, 0x2252, 0x52b5, 0x4294, 0x72f7, 0x62d6,
    0x9339, 0x8318, 0xb37b, 0xa35a, 0xd3bd, 0xc39c, 0xf3ff, 0xe3de,
    0x2462, 0x3443, 0x0420, 0x1401, 0x64e6, 0x74c7, 0x44a4, 0x5485,
    0xa56a, 0xb54b, 0x8528, 0x9509, 0xe5ee, 0xf5cf, 0xc5ac, 0xd58d,
    0x3653, 0x2672, 0x1611, 0x0630, 0x76d7, 0x66f6, 0x5695, 0x46b4,
    0xb75b, 0xa77a, 0x9719, 0x8738, 0xf7df, 0xe7fe, 0xd79d, 0xc7bc,
    0x48c4, 0x58e5, 0x6886, 0x78a7, 0x0840, 0x1861, 0x2802, 0x3823,
    0xc9cc, 0xd9ed, 0xe98e, 0xf9af, 0x8948, 0x9969, 0xa90a, 0xb92b,
    0x5af5, 0x4ad4, 0x7ab7, 0x6a96, 0x1a71, 0x0a50, 0x3a33, 0x2a12,
    0xdbfd, 0xcbdc, 0xfbbf, 0xeb9e, 0x9b79, 0x8b58, 0xbb3b, 0xab1a,
    0x6ca6, 0x7c87, 0x4ce4, 0x5cc5, 0x2c22, 0x3c03, 0x0c60, 0x1c41,
    0xedae, 0xfd8f, 0xcdec, 0xddcd, 0xad2a, 0xbd0b, 0x8d68, 0x9d49,
    0x7e97, 0x6eb6, 0x5ed5, 0x4ef4, 0x3e13, 0x2e32, 0x1e51, 0x0e70,
    0xff9f, 0xefbe, 0xdfdd, 0xcffc, 0xbf1b, 0xaf3a, 0x9f59, 0x8f78,
    0x9188, 0x81a9, 0xb1ca, 0xa1eb, 0xd10c, 0xc12d, 0xf14e, 0xe16f,
    0x1080, 0x00a1, 0x30c2, 0x20e3, 0x5004, 0x4025, 0x7046, 0x6067,
    0x83b9, 0x9398, 0xa3fb, 0xb3da, 0xc33d, 0xd31c, 0xe37f, 0xf35e,
    0x02b1, 0x1290, 0x22f3, 0x32d2, 0x4235, 0x5214, 0x6277, 0x7256,
    0xb5ea, 0xa5cb, 0x95a8, 0x8589, 0xf56e, 0xe54f, 0xd52c, 0xc50d,
    0x34e2, 0x24c3, 0x14a0, 0x0481, 0x7466, 0x6447, 0x5424, 0x4405,
    0xa7db, 0xb7fa, 0x8799, 0x97b8, 0xe75f, 0xf77e, 0xc71d, 0xd73c,
    0x26d3, 0x36f2, 0x0691, 0x16b0, 0x6657, 0x7676, 0x4615, 0x5634,
    0xd94c, 0xc96d, 0xf90e, 0xe92f, 0x99c8, 0x89e9, 0xb98a, 0xa9ab,
    0x5844, 0x4865, 0x7806, 0x6827, 0x18c0, 0x08e1, 0x3882, 0x28a3,
    0xcb7d, 0xdb5c, 0xeb3f, 0xfb1e, 0x8bf9, 0x9bd8, 0xabbb, 0xbb9a,
    0x4a75, 0x5a54, 0x6a37, 0x7a16, 0x0af1, 0x1ad0, 0x2ab3, 0x3a92,
    0xfd2e, 0xed0f, 0xdd6c, 0xcd4d, 0xbdaa, 0xad8b, 0x9de8, 0x8dc9,
    0x7c26, 0x6c07, 0x5c64, 0x4c45, 0x3ca2, 0x2c83, 0x1ce0, 0x0cc1,
    0xef1f, 0xff3e, 0xcf5d, 0xdf7c, 0xaf9b, 0xbfba, 0x8fd9, 0x9ff8,
    0x6e17, 0x7e36, 0x4e55, 0x5e74, 0x2e93, 0x3eb2, 0x0ed1, 0x1ef0
]


def crc16_calc(data: bytes, crc_init: int = 0) -> int:
    """计算 CRC16 校验码"""
    crc = crc_init
    for byte in data:
        temp = (crc >> 8) & 0xFF
        crc = ((crc << 8) ^ CRC16_TABLE[byte ^ temp]) & 0xFFFF
    return crc


def build_command(cmd_id: int, data: bytes = b'', seq: int = 0, ctrl: int = 0x01) -> bytes:
    """
    构建完整的命令帧
    
    Args:
        cmd_id: 命令ID (0x00-0xFF)
        data: 数据载荷
        seq: 序列号 (0-65535)
        ctrl: 控制字节 (默认 0x01)
    
    Returns:
        完整的命令帧字节
    """
    packet = bytearray()
    
    # STX (0x6655, 小端序)
    packet.append(0x55)
    packet.append(0x66)
    
    # CTRL
    packet.append(ctrl & 0xFF)
    
    # LEN (小端序)
    data_len = len(data)
    packet.append(data_len & 0xFF)
    packet.append((data_len >> 8) & 0xFF)
    
    # SEQ (小端序)
    packet.append(seq & 0xFF)
    packet.append((seq >> 8) & 0xFF)
    
    # CMD
    packet.append(cmd_id & 0xFF)
    
    # DATA
    packet.extend(data)
    
    # CRC16 (小端序)
    crc = crc16_calc(bytes(packet))
    packet.append(crc & 0xFF)
    packet.append((crc >> 8) & 0xFF)
    
    return bytes(packet)


def format_hex(data: bytes) -> str:
    """格式化为十六进制字符串"""
    return ' '.join(f'{b:02X}' for b in data)


def print_command(name: str, cmd: bytes):
    """打印命令信息"""
    print(f"\n{name}:")
    print(f"  HEX: {format_hex(cmd)}")
    print(f"  长度: {len(cmd)} 字节")


# ==================== 预定义命令 ====================

def cmd_get_firmware_version(seq=0):
    """0x01: 请求固件版本号"""
    return build_command(0x01, b'', seq)


def cmd_get_ai_mode(seq=0):
    """0x03: 请求AI识别状态"""
    return build_command(0x03, b'', seq)


def cmd_set_ai_mode(enable: bool, seq=0):
    """0x04: 设置AI识别状态"""
    data = bytes([0x01 if enable else 0x00])
    return build_command(0x04, data, seq)


def cmd_get_tracking_state(seq=0):
    """0x05: 请求AI跟踪状态"""
    return build_command(0x05, b'', seq)


def cmd_set_tracking_target(lx, ly, rx, ry, enable=True, seq=0):
    """
    0x06: 设置跟踪目标
    
    Args:
        lx, ly: 左上角坐标
        rx, ry: 右下角坐标
        enable: True=启动跟踪, False=取消跟踪
    """
    data = bytearray()
    data.append(0x01 if enable else 0x00)
    data.append(lx & 0xFF)
    data.append((lx >> 8) & 0xFF)
    data.append(ly & 0xFF)
    data.append((ly >> 8) & 0xFF)
    data.append(rx & 0xFF)
    data.append((rx >> 8) & 0xFF)
    data.append(ry & 0xFF)
    data.append((ry >> 8) & 0xFF)
    return build_command(0x06, bytes(data), seq)


def cmd_get_stream_status(seq=0):
    """0x08: 获取坐标流状态"""
    return build_command(0x08, b'', seq)


def cmd_set_stream_status(enable: bool, seq=0):
    """0x09: 设置坐标流状态"""
    data = bytes([0x01 if enable else 0x00])
    return build_command(0x09, data, seq)


def cmd_request_gimbal_data_stream(data_type: int, freq: int, seq=0):
    """
    0x25: 请求云台发送数据流
    
    Args:
        data_type: 数据类型
            1: 姿态数据
            2: 激光测距数据
            3: 磁编码角度数据
            4: 电机电压数据
        freq: 输出频率
            0: 关闭发送
            1: 2Hz
            2: 4Hz
            3: 5Hz
            4: 10Hz
            5: 20Hz
            6: 50Hz
            7: 100Hz
    """
    data = bytes([data_type & 0xFF, freq & 0xFF])
    return build_command(0x25, data, seq)


# ==================== 主程序 ====================

def main():
    print("=" * 60)
    print("AI跟踪模块/云台 协议命令帧生成工具")
    print("=" * 60)
    
    # AI跟踪模块命令
    print("\n>>> AI跟踪模块命令 <<<")
    
    print_command("查询固件版本 (0x01)", cmd_get_firmware_version())
    print_command("查询AI模式 (0x03)", cmd_get_ai_mode())
    print_command("开启AI模式 (0x04)", cmd_set_ai_mode(True))
    print_command("关闭AI模式 (0x04)", cmd_set_ai_mode(False))
    print_command("查询跟踪状态 (0x05)", cmd_get_tracking_state())
    print_command("设置跟踪目标 (0x06) - 框选(100,100)-(200,200)", 
                  cmd_set_tracking_target(100, 100, 200, 200, True))
    print_command("取消跟踪 (0x06)", cmd_set_tracking_target(0, 0, 0, 0, False))
    print_command("查询坐标流状态 (0x08)", cmd_get_stream_status())
    print_command("开启坐标流 (0x09)", cmd_set_stream_status(True))
    print_command("关闭坐标流 (0x09)", cmd_set_stream_status(False))
    
    # 云台命令
    print("\n>>> 云台命令 <<<")
    
    print_command("请求姿态数据流 10Hz (0x25)", 
                  cmd_request_gimbal_data_stream(1, 4))
    print_command("请求激光测距数据流 (0x25)", 
                  cmd_request_gimbal_data_stream(2, 4))
    print_command("关闭姿态数据流 (0x25)", 
                  cmd_request_gimbal_data_stream(1, 0))
    
    # 交互模式
    print("\n" + "=" * 60)
    print("交互模式 - 输入自定义命令")
    print("=" * 60)
    
    while True:
        print("\n选项:")
        print("  1. 自定义命令 (输入 CMD_ID 和 DATA)")
        print("  2. 请求云台数据流 (0x25)")
        print("  3. 设置跟踪目标 (0x06)")
        print("  q. 退出")
        
        choice = input("\n请选择: ").strip().lower()
        
        if choice == 'q':
            break
        elif choice == '1':
            try:
                cmd_id = int(input("CMD_ID (十六进制, 如 25): "), 16)
                data_hex = input("DATA (十六进制, 如 01 04, 留空无数据): ").strip()
                if data_hex:
                    data = bytes.fromhex(data_hex.replace(' ', ''))
                else:
                    data = b''
                seq = int(input("SEQ (序列号, 默认0): ") or "0")
                
                cmd = build_command(cmd_id, data, seq)
                print_command(f"自定义命令 (0x{cmd_id:02X})", cmd)
            except Exception as e:
                print(f"错误: {e}")
        elif choice == '2':
            try:
                print("数据类型: 1=姿态 2=激光 3=磁编码 4=电机电压")
                data_type = int(input("数据类型: "))
                print("频率: 0=关闭 1=2Hz 2=4Hz 3=5Hz 4=10Hz 5=20Hz 6=50Hz 7=100Hz")
                freq = int(input("频率: "))
                
                cmd = cmd_request_gimbal_data_stream(data_type, freq)
                print_command(f"请求云台数据流 (type={data_type}, freq={freq})", cmd)
            except Exception as e:
                print(f"错误: {e}")
        elif choice == '3':
            try:
                lx = int(input("左上角 X: "))
                ly = int(input("左上角 Y: "))
                rx = int(input("右下角 X: "))
                ry = int(input("右下角 Y: "))
                enable = input("启动跟踪? (y/n): ").lower() == 'y'
                
                cmd = cmd_set_tracking_target(lx, ly, rx, ry, enable)
                print_command(f"设置跟踪目标 ({lx},{ly})-({rx},{ry})", cmd)
            except Exception as e:
                print(f"错误: {e}")


if __name__ == "__main__":
    main()
