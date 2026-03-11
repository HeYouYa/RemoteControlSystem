import numpy as np
import matplotlib.pyplot as plt
import matplotlib.font_manager as fm
import os

# 使用系统中确定的中文字体路径
font_path = '/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc'
zh_font = fm.FontProperties(fname=font_path, size=12)

plt.rcParams['axes.unicode_minus'] = False

# 模拟时间序列
t = np.linspace(0, 5, 500)

# 模拟目标阶跃输入 (如目标突然偏移画面中心30度)
target = np.ones_like(t) * 30.0
target[t < 0.2] = 0.0

# 模拟1：未优化（无死区，无合适阻尼）- 产生“秋千效应”
# 欠阻尼二阶系统响应
wo = 4.0 # 自然频率
zeta_unoptimized = 0.15 # 极小的阻尼比
response_unoptimized = np.zeros_like(t)
for i, time in enumerate(t):
    if time >= 0.2:
        dt = time - 0.2
        envelope = np.exp(-zeta_unoptimized * wo * dt)
        oscillation = np.cos(wo * np.sqrt(1 - zeta_unoptimized**2) * dt)
        response_unoptimized[i] = 30.0 * (1 - envelope * oscillation)

# 模拟2：优化后（加入 Kd 阻尼与死区/预减速限制）- 平滑逼近
zeta_optimized = 0.85 # 接近临界阻尼
response_optimized = np.zeros_like(t)
for i, time in enumerate(t):
    if time >= 0.2:
        dt = time - 0.2
        envelope = np.exp(-zeta_optimized * wo * dt)
        # 用稍微不同的形式模拟死区平滑入位
        oscillation = np.cos(wo * np.sqrt(1 - zeta_optimized**2) * dt)
        response_optimized[i] = 30.0 * (1 - envelope * oscillation - 0.1*envelope)
        
        # 强制平滑死区效果：如果误差极小，直接贴合目标
        if abs(30.0 - response_optimized[i]) < 0.5:
            response_optimized[i] = 30.0


plt.figure(figsize=(10, 6))

plt.plot(t, target, 'k--', linewidth=2, label='目标参考位置 (阶跃输入)')
plt.plot(t, response_unoptimized, color='#d62728', linewidth=2, alpha=0.8, label='优化前：明显超调与震荡')
plt.plot(t, response_optimized, color='#1f77b4', linewidth=3, label='系统实装：平滑收敛与无缝驻停')

# 标注秋千效应
plt.annotate('超调震荡\n(秋千效应)', xy=(0.8, 48), xytext=(1.5, 50),
             arrowprops=dict(facecolor='black', shrink=0.05, width=1.5, headwidth=6),
             fontproperties=zh_font, fontsize=11, color='#d62728')

# 标注平滑入位
plt.annotate('预减速与死区制动\n平滑入位', xy=(1.5, 29), xytext=(2.5, 15),
             arrowprops=dict(facecolor='black', shrink=0.05, width=1.5, headwidth=6),
             fontproperties=zh_font, fontsize=11, color='#1f77b4')

plt.xlim(0, 5)
plt.ylim(-5, 60)

plt.xlabel('时间 (s)', fontproperties=zh_font, fontsize=12)
plt.ylabel('云台角度位置 (°)', fontproperties=zh_font, fontsize=12)

# 添加图例
font_legend = fm.FontProperties(fname=font_path, size=11)
plt.legend(prop=font_legend, loc='upper right')

plt.grid(True, linestyle='--', alpha=0.6)

# 保存文件
output_path = '/home/vip/Qt_project/RemoteControlSystem_V2/docs/图6.5_云台防抖PID控制阶跃响应对比.png'
plt.savefig(output_path, dpi=300, bbox_inches='tight')
print(f"Success! Saved to {output_path}")