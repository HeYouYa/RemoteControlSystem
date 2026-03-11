import numpy as np
import matplotlib.pyplot as plt
import matplotlib.font_manager as fm
import os

# Find a valid Chinese font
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

if font_path:
    my_font = fm.FontProperties(fname=font_path)
else:
    my_font = fm.FontProperties() # fallback

# Define the input range
x = np.linspace(-1, 1, 1000)
y_linear = x

# 2. Non-linear mapping with deadzone
deadzone = 0.05
y_nonlinear = np.zeros_like(x)
for i in range(len(x)):
    if abs(x[i]) <= deadzone:
        y_nonlinear[i] = 0
    else:
        y_nonlinear[i] = x[i] * abs(x[i])

# Plotting
fig, ax = plt.subplots(figsize=(8.5, 6.5), dpi=300)

ax.plot(x, y_linear, 'k--', alpha=0.7, label='传统线性映射')
ax.plot(x, y_nonlinear, 'b-', linewidth=2.5, label='非线性指数映射 (本系统策略)')

# Deadzone (-0.05 to 0.05)
ax.axvspan(-0.05, 0.05, color='red', alpha=0.15, label='基准防抖死区 (|x|≤0.05)')

# Fine-tuning zone (0.05 to 0.45 and -0.45 to -0.05)
ax.axvspan(0.05, 0.45, color='green', alpha=0.1, label='近距寻位微调区')
# ax.axvspan(-0.45, -0.05, color='green', alpha=0.1) # optionally don't clutter the negative side

# Fast transfer zone (0.55 to 1.0 and -1.0 to -0.55)
ax.axvspan(0.55, 1.0, color='orange', alpha=0.1, label='大范围快速转移区')

# Annotations
ax.annotate('大范围快速转移区\n(斜率陡峭，电机转速大幅拉升)', xy=(0.75, 0.56), xytext=(0.3, 0.75),
             fontproperties=my_font, fontsize=10,
             arrowprops=dict(facecolor='black', shrink=0.05, width=1, headwidth=6))

ax.annotate('近距寻位微调区\n(斜率平缓，保障寻位精度)', xy=(0.25, 0.06), xytext=(0.4, -0.2),
             fontproperties=my_font, fontsize=10,
             arrowprops=dict(facecolor='black', shrink=0.05, width=1, headwidth=6))

ax.set_xlabel('摇杆输入指令 (Input = -1.0 ~ 1.0)', fontproperties=my_font, fontsize=13)
ax.set_ylabel('电机驱动输出 (Output = -1.0 ~ 1.0)', fontproperties=my_font, fontsize=13)
ax.set_title('死区切除与非线性指数映射的分区策略分析', fontproperties=my_font, fontsize=15, pad=15)

ax.grid(True, linestyle=':', alpha=0.6)
ax.axhline(0, color='black', linewidth=1)
ax.axvline(0, color='black', linewidth=1)

ax.set_xlim(-1.05, 1.05)
ax.set_ylim(-1.05, 1.05)

ax.legend(prop=my_font, loc='upper left', fontsize=10)

plt.tight_layout()
plt.savefig('docs/图4.4_非线性平滑映射曲线_分区版.png')
print("Plot saved to docs/图4.4_非线性平滑映射曲线_分区版.png")
