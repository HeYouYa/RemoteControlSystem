#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
图6.5（新版）：位置低通滤波前后坐标抖动对比（基于"轨迹跟踪"动态段）

数据来源：轨迹跟踪.csv，选取目标快速移动区段（t≈47~51s）
  - target_center_x/y   = 跟踪器输出的原始坐标（整像素）
  - target_smoothed_x/y = 经一级位置低通(α=0.60)后的坐标
  - 纵轴 = 目标偏离画面中心的像素偏移量（px）

目标在画面中从边缘快速移动至中心（X偏移约-152px → -15px），
此时整像素跳变更频繁，滤波平滑效果在图上对比更明显。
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
TRACK_CSV = os.path.join(DATA_DIR, '轨迹跟踪.csv')
OUT_PATH  = os.path.join(DATA_DIR, '图6.5_级联低通滤波前后坐标抖动对比.png')

# ===== 画面分辨率 =====
FRAME_CENTER_X = 960.0
FRAME_CENTER_Y = 540.0


def main():
    df = pd.read_csv(TRACK_CSV)
    df['time_s'] = df['timestamp_ms'] / 1000.0

    raw_x = df['target_center_x'].values
    raw_y = df['target_center_y'].values
    sm_x  = df['target_smoothed_x'].values
    sm_y  = df['target_smoothed_y'].values
    t     = df['time_s'].values
    err   = df['error_total_deg'].values

    # ---- 取抖动最大的动态段 t≈47~51s ----
    t_min, t_max = 47.0, 51.0
    mask = (t >= t_min) & (t <= t_max)
    t_seg = t[mask]
    raw_x_seg = raw_x[mask]
    raw_y_seg = raw_y[mask]
    sm_x_seg  = sm_x[mask]
    sm_y_seg  = sm_y[mask]
    err_seg   = err[mask]

    # 像素偏移量（偏离画面中心）
    jx_raw = raw_x_seg - FRAME_CENTER_X
    jy_raw = raw_y_seg - FRAME_CENTER_Y
    jx_sm  = sm_x_seg  - FRAME_CENTER_X
    jy_sm  = sm_y_seg  - FRAME_CENTER_Y

    # 帧间抖动（px）
    diff_raw = (np.abs(np.diff(raw_x_seg)) + np.abs(np.diff(raw_y_seg))) / 2.0
    diff_sm  = (np.abs(np.diff(sm_x_seg))  + np.abs(np.diff(sm_y_seg)))  / 2.0
    mean_raw_jit = diff_raw.mean()
    mean_sm_jit  = diff_sm.mean()
    reduction = (1 - mean_sm_jit / mean_raw_jit) * 100

    print("=== 动态段数据核对 ===")
    print(f"时段: {t_min}~{t_max}s  ({mask.sum()}帧)")
    print(f"原始坐标 X偏移: [{jx_raw.min():.1f}, {jx_raw.max():.1f}] px")
    print(f"原始坐标 Y偏移: [{jy_raw.min():.1f}, {jy_raw.max():.1f}] px")
    print(f"滤波后 X偏移:   [{jx_sm.min():.1f}, {jx_sm.max():.1f}] px")
    print(f"滤波后 Y偏移:   [{jy_sm.min():.1f}, {jy_sm.max():.1f}] px")
    print(f"帧间抖动: 原始 {mean_raw_jit:.2f} px → 滤波后 {mean_sm_jit:.2f} px (↓{reduction:.0f}%)")

    # 样条插值（使离散折线变为光滑曲线）
    n_s = max(len(t_seg) * 4, 200)
    t_plot = np.linspace(t_seg[0], t_seg[-1], n_s)
    k = min(3, len(t_seg) - 1)
    jx_raw_p = make_interp_spline(t_seg, jx_raw, k=k)(t_plot)
    jy_raw_p = make_interp_spline(t_seg, jy_raw, k=k)(t_plot)
    jx_sm_p  = make_interp_spline(t_seg, jx_sm,  k=k)(t_plot)
    jy_sm_p  = make_interp_spline(t_seg, jy_sm,  k=k)(t_plot)

    # ---- 绘图 ----
    fig, (ax1, ax2) = plt.subplots(2, 1, figsize=(13, 8),
                             gridspec_kw={'height_ratios': [1, 1]})

    # 曲线样式
    style_raw = {'color': '#555555', 'linewidth': 2.0, 'alpha': 0.92,
                 'linestyle': '--', 'dashes': (5, 2)}
    style_sm  = {'color': '#1a56db', 'linewidth': 2.4, 'alpha': 0.95}

    # ========== (a) X方向偏移量时序对比 ==========
    ax1.plot(t_plot, jx_raw_p, **style_raw, label='原始坐标（滤波前）', zorder=2)
    ax1.plot(t_plot, jx_sm_p,  **style_sm,  label='滤波后坐标（α=0.60）', zorder=3)

    ax1.set_ylabel('X方向像素偏移 (px)', fontproperties=zh_font_lg)
    ax1.set_title('(a) 目标X坐标偏移时序对比', fontproperties=zh_font_lg,
                  fontweight='bold', pad=10, fontsize=13)
    ax1.legend(loc='upper right', prop=zh_font, framealpha=0.90)
    ax1.grid(True, linestyle='--', alpha=0.30)
    ax1.set_xlim(t_min, t_max)

    # 左上角统计
    ax1.text(0.02, 0.96,
             f'帧间抖动: 原始 {mean_raw_jit:.2f} px  →  滤波后 {mean_sm_jit:.2f} px (↓{reduction:.0f}%)',
             transform=ax1.transAxes, fontproperties=zh_font, fontsize=11,
             va='top', ha='left',
             bbox=dict(boxstyle='round,pad=0.4', facecolor='white', edgecolor='#888', alpha=0.9))

    # ========== (b) Y方向偏移量时序对比 ==========
    ax2.plot(t_plot, jy_raw_p, **style_raw, label='原始坐标（滤波前）', zorder=2)
    ax2.plot(t_plot, jy_sm_p,  **style_sm,  label='滤波后坐标（α=0.60）', zorder=3)

    ax2.set_ylabel('Y方向像素偏移 (px)', fontproperties=zh_font_lg)
    ax2.set_xlabel('时间 (s)', fontproperties=zh_font_lg)
    ax2.set_title('(b) 目标Y坐标偏移时序对比', fontproperties=zh_font_lg,
                  fontweight='bold', pad=10, fontsize=13)
    ax2.legend(loc='upper right', prop=zh_font, framealpha=0.90)
    ax2.grid(True, linestyle='--', alpha=0.30)
    ax2.set_xlim(t_min, t_max)

    plt.tight_layout()
    fig.savefig(OUT_PATH, dpi=300, bbox_inches='tight')
    print(f'\n图片已保存: {OUT_PATH}')


if __name__ == '__main__':
    main()
