#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
图6.5：位置低通滤波前后坐标抖动对比（级联滤波第一级）

仅展示级联滤波中【第一级：位置低通滤波】(α_pos=0.60) 对坐标抖动的抑制效果。
第二级速度滤波(α_vel=0.30)的效果见图6.6(b)速度曲线对比。

数据来源：静态跟踪.csv（hybrid_control_enabled=1）
  - target_center_x/y   = 原始坐标（未经过低通平滑）
  - target_smoothed_x/y  = 经一级位置低通(α=0.60)后的坐标
"""

import numpy as np
import pandas as pd
import matplotlib.pyplot as plt
import matplotlib.font_manager as fm
import matplotlib
import os
from scipy.interpolate import make_interp_spline

# ===== 中文字体设置 =====
font_path = '/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc'
zh_font    = fm.FontProperties(fname=font_path, size=10)
zh_font_lg = fm.FontProperties(fname=font_path, size=11)
matplotlib.rcParams['axes.unicode_minus'] = False

# ===== 路径 =====
DATA_DIR  = '/home/vip/Qt_project/RemoteControlSystem_V2/experiment/camera_tracking/data'
TRACK_CSV = os.path.join(DATA_DIR, '静态跟踪.csv')
OUT_PATH  = os.path.join(DATA_DIR, '图6.5_级联低通滤波前后坐标抖动对比.png')

# ===== 帧中心（画面分辨率 1920x1080）=====
FRAME_CENTER_X = 960.0
FRAME_CENTER_Y = 540.0


def main():
    df = pd.read_csv(TRACK_CSV)
    df['time_s'] = df['timestamp_ms'] / 1000.0

    # ---- 数据列（源码对照确认）----
    # target_center_x/y = 跟踪器输出的原始坐标（经过ROI裁剪和归一化降采样，未经过低通平滑）
    # target_smoothed_x/y = 经过一级指数低通平滑(α=0.60)后的目标坐标
    raw_x   = df['target_center_x'].values
    raw_y   = df['target_center_y'].values
    sm_x    = df['target_smoothed_x'].values
    sm_y    = df['target_smoothed_y'].values
    t       = df['time_s'].values
    err     = df['error_total_deg'].values

    # ---- 打印关键统计 ----
    jitter_raw_x = raw_x - FRAME_CENTER_X
    jitter_raw_y = raw_y - FRAME_CENTER_Y
    jitter_sm_x  = sm_x  - FRAME_CENTER_X
    jitter_sm_y  = sm_y  - FRAME_CENTER_Y

    # ---- 只画 2~8s 稳态段，放大抖动对比 ----
    t_min, t_max = 2.0, 8.0
    mask_t = (t >= t_min) & (t <= t_max)
    t_seg = t[mask_t]
    jitter_raw_x_seg = jitter_raw_x[mask_t]
    jitter_raw_y_seg = jitter_raw_y[mask_t]
    jitter_sm_x_seg  = jitter_sm_x[mask_t]
    jitter_sm_y_seg  = jitter_sm_y[mask_t]

    # 样条插值：离散点变连续曲线，便于对比滤波前后
    n_smooth = max(len(t_seg) * 4, 200)
    t_plot = np.linspace(t_seg[0], t_seg[-1], n_smooth)
    k = min(3, len(t_seg) - 1)
    spl_raw_x = make_interp_spline(t_seg, jitter_raw_x_seg, k=k)
    spl_raw_y = make_interp_spline(t_seg, jitter_raw_y_seg, k=k)
    spl_sm_x  = make_interp_spline(t_seg, jitter_sm_x_seg, k=k)
    spl_sm_y  = make_interp_spline(t_seg, jitter_sm_y_seg, k=k)
    jitter_raw_x_plot = spl_raw_x(t_plot)
    jitter_raw_y_plot = spl_raw_y(t_plot)
    jitter_sm_x_plot  = spl_sm_x(t_plot)
    jitter_sm_y_plot  = spl_sm_y(t_plot)

    # 帧间差分（抖动幅度 = 相邻帧坐标变化）
    diff_raw_x = np.abs(np.diff(raw_x))
    diff_raw_y = np.abs(np.diff(raw_y))
    diff_sm_x  = np.abs(np.diff(sm_x))
    diff_sm_y  = np.abs(np.diff(sm_y))

    mean_raw_jitter = (diff_raw_x.mean() + diff_raw_y.mean()) / 2.0
    mean_sm_jitter  = (diff_sm_x.mean()  + diff_sm_y.mean())  / 2.0
    reduction = (1 - mean_sm_jitter / mean_raw_jitter) * 100

    raw_range_x = jitter_raw_x.max() - jitter_raw_x.min()
    raw_range_y = jitter_raw_y.max() - jitter_raw_y.min()
    sm_range_x  = jitter_sm_x.max()  - jitter_sm_x.min()
    sm_range_y  = jitter_sm_y.max()  - jitter_sm_y.min()

    print("=== 数据核对 ===")
    print(f"帧中心: ({FRAME_CENTER_X}, {FRAME_CENTER_Y})")
    print(f"\n原始坐标 X 偏离中心范围: [{jitter_raw_x.min():.2f}, {jitter_raw_x.max():.2f}] px")
    print(f"原始坐标 Y 偏离中心范围: [{jitter_raw_y.min():.2f}, {jitter_raw_y.max():.2f}] px")
    print(f"滤波后坐标 X 偏离中心范围: [{jitter_sm_x.min():.2f}, {jitter_sm_x.max():.2f}] px")
    print(f"滤波后坐标 Y 偏离中心范围: [{jitter_sm_y.min():.2f}, {jitter_sm_y.max():.2f}] px")
    print(f"\n=== 抖动统计（帧间位移均值）===")
    print(f"原始坐标 帧间抖动均值: {mean_raw_jitter:.3f} px")
    print(f"滤波后坐标 帧间抖动均值: {mean_sm_jitter:.3f} px")
    print(f"抖动削减比例: {reduction:.1f}%")

    # ---- 绘图 ----
    fig, (ax1, ax2) = plt.subplots(2, 1, figsize=(13, 8), sharex=True,
                             gridspec_kw={'height_ratios': [1, 1]})

    # ========== (a) 目标X坐标抖动对比 ==========
    # 原始坐标：加深、加粗、虚线，便于与滤波后区分
    ax1.plot(t_plot, jitter_raw_x_plot, color='#333333', linewidth=1.8, alpha=0.92,
             linestyle='--', dashes=(4, 2), label='原始坐标（滤波前）', zorder=2)
    ax1.plot(t_plot, jitter_sm_x_plot,  'b-', linewidth=2.0, alpha=0.95,
             label='滤波后坐标（α=0.60）', zorder=3)

    ax1.axhline(y=0, color='gray', linestyle='-', linewidth=0.8, alpha=0.4)
    ax1.set_ylabel('X方向偏移量 (px)', fontproperties=zh_font_lg)
    ax1.set_title('(a) 目标X坐标抖动对比', fontproperties=zh_font_lg,
                  fontweight='bold', pad=10, fontsize=12)
    ax1.legend(loc='upper right', prop=zh_font, framealpha=0.90)
    ax1.grid(True, linestyle='--', alpha=0.30)
    ax1.set_xlim(t_min, t_max)

    # 统计框放在左上角，避免与图例重叠
    ax1.text(0.02, 0.96, f'帧间抖动: 原始 {mean_raw_jitter:.2f} px → 滤波后 {mean_sm_jitter:.2f} px (↓{reduction:.0f}%)',
             transform=ax1.transAxes, fontproperties=zh_font, fontsize=10,
             va='top', ha='left', bbox=dict(boxstyle='round,pad=0.35', facecolor='white', edgecolor='#888', alpha=0.9))

    # ========== (b) 目标Y坐标抖动对比 ==========
    ax2.plot(t_plot, jitter_raw_y_plot, color='#333333', linewidth=1.8, alpha=0.92,
             linestyle='--', dashes=(4, 2), label='原始坐标（滤波前）', zorder=2)
    ax2.plot(t_plot, jitter_sm_y_plot,  'r-', linewidth=2.0, alpha=0.95,
             label='滤波后坐标（α=0.60）', zorder=3)

    ax2.axhline(y=0, color='gray', linestyle='-', linewidth=0.8, alpha=0.4)
    ax2.set_ylabel('Y方向偏移量 (px)', fontproperties=zh_font_lg)
    ax2.set_xlabel('时间 (s)', fontproperties=zh_font_lg)
    ax2.set_title('(b) 目标Y坐标抖动对比', fontproperties=zh_font_lg,
                  fontweight='bold', pad=10, fontsize=12)
    ax2.legend(loc='upper right', prop=zh_font, framealpha=0.90)
    ax2.grid(True, linestyle='--', alpha=0.30)
    ax2.set_xlim(t_min, t_max)

    plt.tight_layout()
    fig.savefig(OUT_PATH, dpi=300, bbox_inches='tight')
    print(f'\n图片已保存: {OUT_PATH}')


if __name__ == '__main__':
    main()
