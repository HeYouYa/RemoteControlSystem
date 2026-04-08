import serial
import time
import random
import pandas as pd
import matplotlib.pyplot as plt
import os
import shutil

PORT = '/dev/pts/14'
BAUDRATE = 115200

# 修复关键点：Qt程序实际写入数据的路径是在它的 build 目录下
QT_WORK_DIR = '/home/vip/Qt_project/RemoteControlSystem_V2/build/debug/bin/'
ACTUAL_CSV_PATH = os.path.join(QT_WORK_DIR, 'log/buffer_analysis.csv')
LOCAL_CSV_PATH = 'log/buffer_analysis.csv'

plt.rcParams['font.sans-serif'] = ['SimHei', 'WenQuanYi Micro Hei']
plt.rcParams['axes.unicode_minus'] = False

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
    return frame_without_crc + crc.to_bytes(2, byteorder='little')

base_frame = build_valid_frame()
frame_len = len(base_frame)

def reset_csv():
    # 必须重置Qt正在写的那个文件
    os.makedirs(os.path.dirname(ACTUAL_CSV_PATH), exist_ok=True)
    with open(ACTUAL_CSV_PATH, 'w') as f:
        f.write("TimeOffset_ms,Buffer_Size,Event_Type,Extracted_Count\n")

def run_experiment():
    print(f"✅ 连接串口 {PORT}...")
    ser = serial.Serial(PORT, BAUDRATE)
    reset_csv()
    
    scenarios = [
        {"name": "场景A(基准正常测试)", "total": 300, "mode": "normal"},
        {"name": "场景B(极高频纯断包)", "total": 300, "mode": "split"},
        {"name": "场景C(极端堵塞粘包)", "total": 300, "mode": "stick"},
        {"name": "场景D(地狱级混合测试)", "total": 500, "mode": "chaos"}
    ]
    
    summary_results = []
    last_csv_idx = 0
    
    print("\n🚀 开始全自动化论文压测流水线...\n")
    
    for s in scenarios:
        print(f"▶ 正在执行 {s['name']} (目标注入: {s['total']} 帧)...")
        frames_sent = 0
        injected_splits = 0
        injected_sticks = 0
        
        while frames_sent < s['total']:
            mode = s['mode']
            if mode == 'chaos':
                mode = random.choices(['normal', 'split', 'stick'], weights=[20, 40, 40])[0]
                
            if mode == 'split':
                split_point = random.randint(1, frame_len - 1)
                ser.write(base_frame[:split_point])
                time.sleep(0.015) 
                ser.write(base_frame[split_point:])
                frames_sent += 1
                injected_splits += 1
            elif mode == 'stick':
                stick_count = random.randint(2, 5)
                if frames_sent + stick_count > s['total']:
                    stick_count = s['total'] - frames_sent
                ser.write(base_frame * stick_count)
                frames_sent += stick_count
                injected_sticks += 1 
            else:
                ser.write(base_frame)
                frames_sent += 1
            time.sleep(0.005)

        # 增加等待时间，让Qt C++层充分将缓存刷入磁盘
        time.sleep(2.0)
        
        # 读取上位机实际写的文件
        if os.path.exists(ACTUAL_CSV_PATH):
            df_current = pd.read_csv(ACTUAL_CSV_PATH)
            end_csv_idx = len(df_current)
            if end_csv_idx > last_csv_idx:
                df_scenario = df_current.iloc[last_csv_idx:end_csv_idx]
                last_csv_idx = end_csv_idx
                extracted = df_scenario['Extracted_Count'].sum()
                # 容错：有些数据可能是0或NaN，转成整型
                extracted = int(extracted) if not pd.isna(extracted) else 0
            else:
                extracted = 0
        else:
            extracted = 0
            
        success_rate = min((extracted / s['total']) * 100 if s['total'] > 0 else 0, 100.0)
        
        summary_results.append({
            "测试集": s['name'],
            "理论发送": s['total'],
            "注入断包次数": injected_splits,
            "注入粘包次数": injected_sticks,
            "Qt实际切分次数": extracted,
            "解析成功率": f"{success_rate:.1f}%"
        })
        time.sleep(0.5)

    ser.close()
    
    # 打印并保存最终合并的 Markdown 表格
    summary_df = pd.DataFrame(summary_results)
    md_content = summary_df.to_markdown(index=False)
    print("\n==========================================================================")
    print("📍 论文表格推荐: 表 7.2 通信子系统抗畸变重组性能验证总表 ")
    print("==========================================================================")
    print(md_content)
    print("==========================================================================\n")
    
    table_path = 'docs/毕业论文实验/md/table7.2_communication_reliability.md'
    os.makedirs(os.path.dirname(table_path), exist_ok=True)
    with open(table_path, 'w', encoding='utf-8') as f:
        f.write("### 表 7.2 通信子系统抗畸变重组性能验证总表\n\n")
        f.write(md_content)
        f.write("\n")
    print(f"✨ 论文表格已自动保存至: {table_path}\n")
    
    # 将文件拷贝回当前目录备份
    if os.path.exists(ACTUAL_CSV_PATH):
        os.makedirs(os.path.dirname(LOCAL_CSV_PATH), exist_ok=True)
        shutil.copy2(ACTUAL_CSV_PATH, LOCAL_CSV_PATH)
        df_all = pd.read_csv(ACTUAL_CSV_PATH)
    else:
        df_all = pd.DataFrame()
        
    # === 论文级高清图表美化 ===


    # 高度改回稍微紧凑的 6.5
    fig, ax = plt.subplots(figsize=(14, 6.5), facecolor='#ffffff')

    if len(df_all) > 0:
        ax.plot(range(len(df_all)), df_all['Buffer_Size'], color='#1f77b4', linewidth=0.8, alpha=0.8, label='缓冲区实际占用字节数 (Bytes)')
        ax.fill_between(range(len(df_all)), df_all['Buffer_Size'], color='#1f77b4', alpha=0.08)

        splits = df_all[df_all['Event_Type'] == 'Split']
        sticks = df_all[df_all['Event_Type'] == 'Stick']

        ax.scatter(splits.index, splits['Buffer_Size'], color='#d62728', marker='x', s=15, alpha=0.8, label='触发断包 (截断挂起)', zorder=5)
        ax.scatter(sticks.index, sticks['Buffer_Size'], color='#ff7f0e', marker='o', s=12, alpha=0.7, label='触发粘包 (连续切分)', zorder=5)

        idx_splits = splits.index
        idx_sticks = sticks.index

        b1 = 0
        b2 = idx_splits[0] if len(idx_splits) > 0 else 300
        b3 = idx_sticks[0] if len(idx_sticks) > 0 else 750
        chaos_splits = idx_splits[idx_splits > b3]
        b4 = chaos_splits[0] if len(chaos_splits) > 0 else 1200
        b5 = len(df_all)

        colors = ['#ffffff', '#fcf6f5', '#fefaf0', '#f4f6f9']
        labels_text = ['基准协议测试', '高频断包测试', '极端粘包测试', '混合环境测试']

        bounds = [b1, b2, b3, b4, b5]
        max_y = df_all['Buffer_Size'].max()

        # 文字坐标放得更低一些 (0.95倍最大值)，因为图例在更上方
        text_y = max_y * 1.1

        for i in range(4):
            ax.axvspan(bounds[i], bounds[i+1], facecolor=colors[i], alpha=1.0, zorder=0)
            if i > 0:
                ax.axvline(x=bounds[i], color='#95a5a6', linestyle='--', linewidth=1.2, alpha=0.8, zorder=2)

            center_x = (bounds[i] + bounds[i+1]) / 2
            ax.text(center_x, text_y, labels_text[i], ha='center', va='center', fontsize=13, fontweight='bold', color='#34495e', zorder=10)

        ax.set_xticks(bounds)
        ax.set_xticklabels(['0', '300', '600', '900', '1400'], fontsize=11, fontweight='bold')

        ax.spines['top'].set_visible(False)
        ax.spines['right'].set_visible(False)
        ax.spines['left'].set_color('#bdc3c7')
        ax.spines['bottom'].set_color('#bdc3c7')

        # 把上限拉到足够避开文字 (1.3倍最高峰)
        ax.set_ylim(-2, max_y * 1.35)

    ax.set_xlabel('目标发包序列累计 (Frames)', fontsize=12, labelpad=10)
    ax.set_ylabel('单周期待处理缓冲区大小 (Bytes)', fontsize=12, labelpad=10)

    ax.tick_params(axis='y', which='major', labelsize=10, colors='#555555')
    ax.tick_params(axis='x', which='major', colors='#555555')
    ax.grid(axis='y', linestyle=':', alpha=0.5) 

    if len(df_all) > 0:
        # 确保图例背景为白色并略微透明，防止挡住顶部坐标线，放在右上角
        ax.legend(loc='upper right', fontsize=11, framealpha=0.98, edgecolor='#cccccc')

    plt.tight_layout()

    img_path = 'docs/毕业论文实验/md/fig7.5_buffer_dynamics.png'
    plt.savefig(img_path, dpi=300, bbox_inches='tight')
    print(f"✨ 高度微调且文字已下移的图表已生成至: {img_path}")


if __name__ == "__main__":
    run_experiment()
