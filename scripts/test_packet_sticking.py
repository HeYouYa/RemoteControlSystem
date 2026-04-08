import serial
import time
import random

# 请修改为你的 socat 对应的端口
PORT = '/dev/pts/14'
BAUDRATE = 115200

def build_valid_frame():
    # 构建 55 AA [...] CRC16 的合法包 (总长 11 字节)
    head = b'\x55\xaa'
    payload = b'\x01\x02\x03\x04\x05'
    length = len(payload)
    len_bytes = length.to_bytes(2, byteorder='little')
    frame_without_crc = head + len_bytes + payload
    
    crc = 0xFFFF
    for byte in frame_without_crc:
        crc ^= byte
        for _ in range(8):
            lsb = (crc & 0x0001) != 0
            crc >>= 1
            if lsb:
                crc ^= 0xA001
    crc_bytes = crc.to_bytes(2, byteorder='little')
    return frame_without_crc + crc_bytes

base_frame = build_valid_frame()
frame_len = len(base_frame)

def run_reliability_test(total_frames_target=1000):
    try:
        ser = serial.Serial(PORT, BAUDRATE)
        print(f"✅ 已连接到 {PORT}，开始执行极限通信可靠性测试...\n")
        
        frames_sent = 0
        split_events = 0
        stick_events = 0
        
        # 记录开始时间
        start_time = time.time()
        
        while frames_sent < total_frames_target:
            # 随机决定当前这次发生什么干扰 (0:正常, 1:断包, 2:粘包)
            scenario = random.choices([0, 1, 2], weights=[20, 40, 40])[0]
            
            if scenario == 1:
                # 随机断包 (在 1 到 10 字节之间随机切断)
                split_point = random.randint(1, frame_len - 1)
                ser.write(base_frame[:split_point])
                time.sleep(random.uniform(0.01, 0.05)) # 模拟网络微小波动延迟
                ser.write(base_frame[split_point:])
                frames_sent += 1
                split_events += 1
                
            elif scenario == 2:
                # 随机粘包 (随机 2~5 个包无缝粘连)
                stick_count = random.randint(2, 5)
                # 确保不会超出我们要发送的总数
                if frames_sent + stick_count > total_frames_target:
                    stick_count = total_frames_target - frames_sent
                
                stuck_data = base_frame * stick_count
                ser.write(stuck_data)
                frames_sent += stick_count
                stick_events += 1
                
            else:
                # 正常发送
                ser.write(base_frame)
                frames_sent += 1
                
            time.sleep(0.005) # 基础发包间隔
            
            if frames_sent % 100 == 0:
                print(f"[进度] 已发送 {frames_sent}/{total_frames_target} 帧...")

        elapsed_time = time.time() - start_time
        
        print("\n" + "="*40)
        print("🎯 论文实验1：弱网可靠性测试报告")
        print("="*40)
        print(f"测试总计发送完整帧 : {frames_sent} 帧")
        print(f"触发随机断包境况   : {split_events} 次 (断包点完全随机)")
        print(f"触发随机粘包境况   : {stick_events} 次 (粘包数 2~5 随机)")
        print(f"发包总耗时         : {elapsed_time:.2f} 秒")
        print("\n👉 请检查 Qt 上位机的接收日志。")
        print("如果底层 C++ 接收没有挂掉，且成功重组解析的帧数正好等于 1000，")
        print("则你的协议解析层 解析成功率 = 100%！(可以填入论文 表7.1)")
        print("="*40)
        
        ser.close()
    except Exception as e:
        print(f"❌ 端口错误: {e}")

if __name__ == "__main__":
    # 发送 1000 个带各种随机畸变的包
    run_reliability_test(1000)
