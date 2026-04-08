import serial
import time
import random

PORT = '/dev/pts/14'
BAUDRATE = 115200

def build_valid_frame():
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
        while frames_sent < total_frames_target:
            scenario = random.choices([0, 1, 2], weights=[20, 40, 40])[0]
            
            if scenario == 1:
                split_point = random.randint(1, frame_len - 1)
                ser.write(base_frame[:split_point])
                time.sleep(random.uniform(0.01, 0.05))
                ser.write(base_frame[split_point:])
                frames_sent += 1
                
            elif scenario == 2:
                stick_count = random.randint(2, 5)
                if frames_sent + stick_count > total_frames_target:
                    stick_count = total_frames_target - frames_sent
                ser.write(base_frame * stick_count)
                frames_sent += stick_count
                
            else:
                ser.write(base_frame)
                frames_sent += 1
                
            time.sleep(0.005)
            
            if frames_sent % 100 == 0:
                print(f"[进度] 已发送 {frames_sent}/{total_frames_target} 帧...")

        print("\n🚀 干扰数据注入完毕！")
        print("请运行：python3 scripts/plot_buffer_analysis.py 查看统计表和制图。")
        ser.close()
    except Exception as e:
        print(f"❌ 错误: {e}")

if __name__ == "__main__":
    run_reliability_test(1000)
