import numpy as np
import matplotlib.pyplot as plt
import matplotlib.font_manager as fm
import os

# 使用系统中确定的中文字体路径，防止乱码
font_path = '/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc'
zh_font = fm.FontProperties(fname=font_path, size=12)

plt.rcParams['axes.unicode_minus'] = False

def dead_zone_speed(x):
    y = np.zeros_like(x)
    for i, val in enumerate(x):
        if val <= 0.5:
            y[i] = 0.0
        elif val <= 3.5:
            # 预减速区：0.5°到3.5° 平滑映射至 0.1 到 0.4
            # 引入指数 1.2 模拟平滑的制动衰减过程
            t = (val - 0.5) / 3.0
            y[i] = 0.1 + 0.3 * (t ** 1.2)
        elif val <= 20.0:
            # 常规加速区：线性映射
            t = (val - 3.5) / 16.5
            y[i] = 0.4 + 0.6 * t
        else:
            y[i] = 1.0
    return y

x = np.linspace(0, 22, 1000)
y = dead_zone_speed(x)

plt.figure(figsize=(10, 6))
# 绘制速度曲线
plt.plot(x, y, color='#1f77b4', linewidth=3) # 不带图题和图例，更加学术

# 填充不同区域
plt.fill_between(x[x<=0.5], 0, y[x<=0.5], color='#7f7f7f', alpha=0.3)
plt.fill_between(x[(x>0.5) & (x<=3.5)], 0, y[(x>0.5) & (x<=3.5)], color='#ff7f0e', alpha=0.3)
plt.fill_between(x[(x>3.5) & (x<=20)], 0, y[(x>3.5) & (x<=20)], color='#2ca02c', alpha=0.2)
plt.fill_between(x[x>20.0], 0, y[x>20.0], color='#d62728', alpha=0.2)

# 添加区域文字标注
plt.text(0.25, 0.08, '死区\n(0~0.5°)', fontproperties=zh_font, ha='center', va='bottom', color='#333333')
plt.text(2.0, 0.15, '预减速区\n(0.5~3.5°)', fontproperties=zh_font, ha='center', va='bottom', color='#cc5500')
plt.text(11.75, 0.5, '常规加速区\n(3.5~20.0°)', fontproperties=zh_font, ha='center', va='bottom', color='#2ca02c')
plt.text(21.0, 0.5, '满载饱和区\n(>20.0°)', fontproperties=zh_font, ha='center', va='bottom', color='#d62728')

# 添加拐点坐标标注
key_points_x = [0.5, 3.5, 20.0]
key_points_y = [0.0, 0.4, 1.0]
plt.scatter(key_points_x, key_points_y, color='black', zorder=5)

plt.annotate('(0.5°, 0)', (0.5, 0), fontproperties=zh_font, textcoords="offset points", xytext=(15,-15), ha='center')
plt.annotate('(3.5°, 0.4)', (3.5, 0.4), fontproperties=zh_font, textcoords="offset points", xytext=(-25, 10), ha='center')
plt.annotate('(20.0°, 1.0)', (20.0, 1.0), fontproperties=zh_font, textcoords="offset points", xytext=(-35, -15), ha='center')

plt.xlim(0, 22)
plt.ylim(-0.05, 1.1)

# 设置轴标签
plt.xlabel('角度误差 (°)', fontproperties=zh_font, fontsize=12)
plt.ylabel('输出速度系数', fontproperties=zh_font, fontsize=12)
plt.grid(True, linestyle='--', alpha=0.5)

# 保存文件
output_path = '/home/vip/Qt_project/RemoteControlSystem_V2/docs/图6.4_预减速与死区速度映射函数曲线.png'
plt.savefig(output_path, dpi=300, bbox_inches='tight')
print(f"Success! Saved to {output_path}")