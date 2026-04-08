#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
图6.4 预减速与死区速度映射函数曲线

参数（与 SoftwareAITracker.h 保持一致）：
  - 死区阈值 deadZone = 1.5°
  - 预减速区宽度 preDecelZoneWidth = 4.5°
  - 预减速区角度范围：deadZone ~ (deadZone + preDecelZoneWidth) = 1.5° ~ 6.0°
  - k_min = 0.20（死区边缘的最小速度系数）
  - k_max = 0.70（预减速区外缘的最大速度系数）
  - 速度饱和点 = 20.0°

输出: docs/图6.4_预减速与死区速度映射函数曲线.png
"""

import numpy as np
import matplotlib.pyplot as plt
import matplotlib.font_manager as fm
import matplotlib

# ===== 中文字体设置 =====
font_path = '/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc'
zh_font = fm.FontProperties(fname=font_path, size=12)
matplotlib.rcParams['axes.unicode_minus'] = False

# ===== 参数常量（与 SoftwareAITracker.h:406-421 对齐）=====
DEAD_ZONE            = 1.5    # 死区阈值（度）
PRE_DECEL_ZONE_WIDTH = 4.5    # 预减速区宽度（度），非右边界坐标
PRE_DECEL_END        = DEAD_ZONE + PRE_DECEL_ZONE_WIDTH  # 预减速区右边界 = 6.0°
K_MIN                = 0.20   # 死区边缘最小速度系数
K_MAX                = 0.70   # 预减速区外缘最大速度系数
SATURATION_DEG       = 20.0   # 速度饱和点（度）


def speed_mapping(error_deg: np.ndarray) -> np.ndarray:
    """
    速度映射函数，与 SoftwareAITracker::calculateHybridSpeed() 逻辑完全一致。
    """
    y = np.zeros_like(error_deg, dtype=float)

    # 预减速区：k_min + (k_max - k_min) * t，t 在 [deadZone, deadZone+width] 上从 0→1
    mask_pre = (error_deg > DEAD_ZONE) & (error_deg <= PRE_DECEL_END)
    t_pre = (error_deg[mask_pre] - DEAD_ZONE) / PRE_DECEL_ZONE_WIDTH
    y[mask_pre] = K_MIN + (K_MAX - K_MIN) * t_pre

    # 常规加速区：k_max → 1.0 线性映射
    mask_linear = (error_deg > PRE_DECEL_END) & (error_deg <= SATURATION_DEG)
    t_lin = (error_deg[mask_linear] - PRE_DECEL_END) / (SATURATION_DEG - PRE_DECEL_END)
    y[mask_linear] = K_MAX + (1.0 - K_MAX) * t_lin

    # 饱和区
    y[error_deg > SATURATION_DEG] = 1.0

    return y


# ===== 生成曲线数据 =====
x = np.linspace(0, 22, 1200)
y = speed_mapping(x)

# ===== 绘图 =====
fig, ax = plt.subplots(figsize=(11, 6.5))

# 主曲线
ax.plot(x, y, color='#1f77b4', linewidth=3.0, zorder=4)

# 各区域填充
mask_dead     = x <= DEAD_ZONE
mask_pre      = (x > DEAD_ZONE) & (x <= PRE_DECEL_END)
mask_linear   = (x > PRE_DECEL_END) & (x <= SATURATION_DEG)
mask_saturate = x > SATURATION_DEG

ax.fill_between(x[mask_dead],     0, y[mask_dead],     color='#aaaaaa', alpha=0.35)
ax.fill_between(x[mask_pre],     0, y[mask_pre],      color='#ff7f0e', alpha=0.30)
ax.fill_between(x[mask_linear],  0, y[mask_linear],   color='#2ca02c', alpha=0.18)
ax.fill_between(x[mask_saturate], 0, y[mask_saturate], color='#d62728', alpha=0.18)

# ---- 四区域文字标注：统一字号、大小，统一放在最下方（y 基准线）----
LABEL_Y   = 0.025   # 统一文字基准线（贴近 x 轴）
LABEL_SIZE = 12

# 死区文字：x=0.5（区域中间），贴近 x 轴
ax.text(DEAD_ZONE / 2, LABEL_Y,
        f'死区\n(0~{DEAD_ZONE}°)',
        fontproperties=zh_font, ha='center', va='bottom',
        color='#333333', fontsize=LABEL_SIZE)

# 预减速区文字：放在区域右侧附近，避免与 k_min 标注重叠
ax.text((DEAD_ZONE + PRE_DECEL_END) / 2, LABEL_Y,
        f'预减速区\n({DEAD_ZONE}°~{PRE_DECEL_END}°)',
        fontproperties=zh_font, ha='center', va='bottom',
        color='#b35900', fontsize=LABEL_SIZE)

# 常规加速区文字：放在绿色区域中间偏下
ax.text((PRE_DECEL_END + SATURATION_DEG) / 2, LABEL_Y,
        f'常规加速区\n({PRE_DECEL_END}°~{SATURATION_DEG}°)',
        fontproperties=zh_font, ha='center', va='bottom',
        color='#1a6e1a', fontsize=LABEL_SIZE)

# 满载饱和区文字：放在红色区域中间偏下
ax.text((SATURATION_DEG + 22) / 2, LABEL_Y,
        f'满载饱和区\n(>{SATURATION_DEG}°)',
        fontproperties=zh_font, ha='center', va='bottom',
        color='#8b0000', fontsize=LABEL_SIZE)

# ---- 关键点黑点 ----
key_x = [DEAD_ZONE, PRE_DECEL_END, SATURATION_DEG]
key_y = [0.0, K_MAX, 1.0]
ax.scatter(key_x, key_y, color='black', s=55, zorder=6)

# 点1：(1.5°, 0) → 竖直向下引出
ax.annotate(
    f'({DEAD_ZONE}°, 0)',
    xy=(DEAD_ZONE, 0.0),
    fontproperties=zh_font,
    textcoords='offset points',
    xytext=(0, -22),
    ha='center', va='top',
    fontsize=10,
    bbox=dict(boxstyle='round,pad=0.3', facecolor='white', edgecolor='gray', alpha=0.85),
    arrowprops=dict(arrowstyle='->', color='gray', connectionstyle='arc3,rad=0'),
)

# 点2：预减速区右边界 (6.0°, k_max) → 向右上方引出
ax.annotate(
    f'({PRE_DECEL_END}°, {K_MAX})',
    xy=(PRE_DECEL_END, K_MAX),
    fontproperties=zh_font,
    textcoords='offset points',
    xytext=(10, 18),
    ha='left', va='bottom',
    fontsize=10,
    bbox=dict(boxstyle='round,pad=0.3', facecolor='white', edgecolor='gray', alpha=0.85),
    arrowprops=dict(arrowstyle='->', color='gray', connectionstyle='arc3,rad=0'),
)

# 点3：(20°, 1.0) → 向左上角引出
ax.annotate(
    f'({int(SATURATION_DEG)}°, 1.0)',
    xy=(SATURATION_DEG, 1.0),
    fontproperties=zh_font,
    textcoords='offset points',
    xytext=(-8, 12),
    ha='right', va='bottom',
    fontsize=10,
    bbox=dict(boxstyle='round,pad=0.3', facecolor='white', edgecolor='gray', alpha=0.85),
    arrowprops=dict(arrowstyle='->', color='gray', connectionstyle='arc3,rad=0'),
)

# ---- k_min / k_max 参数标注 ----
# k_min 标注：x=1.5° 处，从 y=0 到 y=K_MIN 画双向箭头（zorder=5 确保在曲线上方），
# 标注文字上移，彻底避开"预减速区"文字
ax.annotate('',
    xy=(DEAD_ZONE, K_MIN),
    xytext=(DEAD_ZONE, 0),
    arrowprops=dict(arrowstyle='<->', color='#333333', lw=2.0),
    zorder=5)
ax.text(DEAD_ZONE + 0.18, K_MIN / 2 + 0.025,
        'k_min = {}'.format(K_MIN),
        fontproperties=zh_font,
        ha='left', va='center',
        fontsize=11, color='#333333', zorder=6)

# k_max 标注：x=6.0°（预减速区右边界）处，从 y=0 到 y=K_MAX 画双向箭头
ax.annotate('',
    xy=(PRE_DECEL_END, K_MAX),
    xytext=(PRE_DECEL_END, 0),
    arrowprops=dict(arrowstyle='<->', color='#333333', lw=2.0),
    zorder=5)
ax.text(PRE_DECEL_END + 0.15, K_MAX / 2 + 0.01,
        'k_max = {}'.format(K_MAX),
        fontproperties=zh_font,
        ha='left', va='center',
        fontsize=11, color='#333333', zorder=6)

# 坐标轴
ax.set_xlim(0, 22)
ax.set_ylim(-0.05, 1.15)
ax.set_xlabel('角度误差 (°)', fontproperties=zh_font, fontsize=13)
ax.set_ylabel('输出速度系数', fontproperties=zh_font, fontsize=13)
ax.grid(True, linestyle='--', alpha=0.45)

plt.tight_layout()

# ===== 保存 =====
output_path = '/home/vip/Qt_project/RemoteControlSystem_V2/docs/图6.4_预减速与死区速度映射函数曲线.png'
fig.savefig(output_path, dpi=300, bbox_inches='tight')
print(f'图片已保存: {output_path}')
