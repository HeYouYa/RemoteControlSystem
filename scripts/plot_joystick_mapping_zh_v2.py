import numpy as np
import matplotlib.pyplot as plt
import matplotlib.font_manager as fm
import matplotlib.ticker as ticker
import pandas as pd
import os

# ── 字体 ──────────────────────────────────────────────
font_path = None
potential_fonts = [
    '/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc',
    '/usr/share/fonts/opentype/noto/NotoSerifCJK-Regular.ttc',
    '/usr/share/fonts/truetype/wqy/wqy-microhei.ttc',
    '/usr/share/fonts/truetype/arphic/uming.ttc',
]
for p in potential_fonts:
    if os.path.exists(p):
        font_path = p
        break
if not font_path:
    import subprocess
    try:
        out = subprocess.check_output(['fc-list', ':lang=zh', 'file']).decode('utf-8')
        font_path = out.split('\n')[0].split(':')[0].strip()
    except:
        pass
my_font = fm.FontProperties(fname=font_path) if font_path else fm.FontProperties()

# ── 读取真实采集数据 ──────────────────────────────────
csv_path = 'build/debug/bin/log/joystick_mapping.csv'
df = pd.read_csv(csv_path)
df_sorted = df.drop_duplicates(subset=['Raw_Input']).sort_values('Raw_Input')
rx_norm = df_sorted['Raw_Input'].values
ry_norm = df_sorted['Normalized_Output'].values
ry_cmd  = df_sorted['Actual_Cmd'].values

RAW_MAX = 32767
rx = rx_norm * RAW_MAX   # 还原为原始摇杆值 -32767~32767

K = 15
deadzone = 0.05
deadzone_raw = int(deadzone * RAW_MAX)  # ≈1638

# ── 理论曲线（X轴为原始值）──────────────────────────
x_norm = np.linspace(-1, 1, 2000)
x = x_norm * RAW_MAX
y_linear    = x_norm
y_nonlinear = np.where(np.abs(x_norm) <= deadzone, 0.0, x_norm * np.abs(x_norm))

# ── 绘图（双Y轴）────────────────────────────────────
fig, ax1 = plt.subplots(figsize=(9, 6.5), dpi=300)
ax2 = ax1.twinx()

# 只保留死区背景
ax1.axvspan(-deadzone_raw, deadzone_raw, color='#FF6B6B', alpha=0.20, zorder=0, label=f'死区（|原始值|≤{deadzone_raw}）')

# 左轴：归一化输出
l1, = ax1.plot(x, y_linear,    'k--', lw=1.5, alpha=0.45, label='线性映射（参考）')
l2, = ax1.plot(x, y_nonlinear, color='#1971C2', lw=2.5, zorder=3, label='非线性映射理论值 $y=x|x|$')
l3  = ax1.scatter(rx, ry_norm, color='#F08C00', s=12, alpha=0.75,
                  zorder=5, marker='o', linewidths=0, label=f'实测采样点（n={len(rx)}）')

# 右轴：实际电机指令阶梯图
l4, = ax2.step(rx, ry_cmd, color='#E03131', lw=1.5, alpha=0.85, where='mid',
               label=f'实测电机速度指令（K={K}）')

ax1.axhline(0, color='black', lw=0.8)
ax1.axvline(0, color='black', lw=0.8)

ax1.set_xlabel('摇杆原始输入值（−32767 ~ 32767）', fontproperties=my_font, fontsize=13)
ax1.set_ylabel('归一化输出（−1 ~ 1）', fontproperties=my_font, fontsize=12, color='#1971C2')
ax2.set_ylabel(f'电机速度指令（−{K} ~ {K}）', fontproperties=my_font, fontsize=12, color='#E03131')
ax1.tick_params(axis='y', labelcolor='#1971C2')
ax2.tick_params(axis='y', labelcolor='#E03131')

ax1.set_xlim(-RAW_MAX * 1.05, RAW_MAX * 1.05)
ax1.set_ylim(-1.15, 1.15)
ax2.set_ylim(-1.15 * K, 1.15 * K)
ax2.yaxis.set_major_locator(ticker.MultipleLocator(3))
ax1.xaxis.set_major_locator(ticker.MultipleLocator(8192))
ax1.grid(True, linestyle=':', alpha=0.5)

handles = [ax1.patches[0], l1, l2, l3, l4]
ax1.legend(handles=handles, prop=my_font, loc='upper left', fontsize=9.5, framealpha=0.88)

out_dir = 'docs/毕业论文实验/md'
os.makedirs(out_dir, exist_ok=True)
out_path = os.path.join(out_dir, 'fig4.6_joystick_mapping.png')
plt.savefig(out_path, bbox_inches='tight')
print(f"图表已保存: {out_path}")

