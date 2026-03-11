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

# 1. Linear Mapping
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
plt.figure(figsize=(8, 6), dpi=300)

plt.plot(x, y_linear, 'k--', label='传统线性映射')
plt.plot(x, y_nonlinear, 'b-', linewidth=2.5, label='非线性指数映射 (本系统策略)')

plt.axvspan(-deadzone, deadzone, color='red', alpha=0.15, label='基准防抖死区')

plt.annotate('大范围快速转移区\n(斜率陡峭，电机转速大幅拉升)', xy=(0.7, 0.49), xytext=(0.25, 0.7),
             fontproperties=my_font,
             arrowprops=dict(facecolor='black', shrink=0.05, width=1, headwidth=6))

plt.annotate('近距寻位微调区\n(斜率平缓，保障极高对位精度)', xy=(0.3, 0.09), xytext=(0.35, 0.2),
             fontproperties=my_font,
             arrowprops=dict(facecolor='black', shrink=0.05, width=1, headwidth=6))

plt.xlabel('摇杆输入指令 (Input = -1.0 ~ 1.0)', fontproperties=my_font, fontsize=12)
plt.ylabel('电机驱动输出 (Output = -1.0 ~ 1.0)', fontproperties=my_font, fontsize=12)
plt.title('死区切除与非线性指数映射曲线对比', fontproperties=my_font, fontsize=14, pad=15)

plt.grid(True, linestyle=':', alpha=0.6)
plt.axhline(0, color='black', linewidth=1)
plt.axvline(0, color='black', linewidth=1)

plt.xlim(-1.05, 1.05)
plt.ylim(-1.05, 1.05)

plt.legend(prop=my_font, loc='upper left', fontsize=10)

plt.tight_layout()
plt.savefig('docs/图4.4_非线性平滑映射曲线_中文版.png')
print("Plot saved to docs/图4.4_非线性平滑映射曲线_中文版.png")

