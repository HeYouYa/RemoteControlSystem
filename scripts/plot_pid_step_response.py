#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
图7.12 云台机电闭环阶跃响应误差收敛曲线对比

实验设计：
  - 对照组（红线）：纯P控制，无死区，无预减速
  - 实验组（蓝线）：非线性PID（死区+预减速+I+D+速度平滑）

使用方法：
    python3 plot_pid_step_response.py <对照组CSV> <实验组CSV> [输出文件]

示例：
    python3 plot_pid_step_response.py \
        tracking_data_control.csv \
        tracking_data_hybrid.csv \
        fig7.12_step_response.png
"""

import sys
import pandas as pd
import numpy as np
import matplotlib.pyplot as plt
import matplotlib
from pathlib import Path

# 中文字体设置
matplotlib.rcParams['font.sans-serif'] = [
    'Noto Sans CJK SC', 'WenQuanYi Micro Hei', 'AR PL UMing CN', 'DejaVu Sans'
]
matplotlib.rcParams['axes.unicode_minus'] = False
matplotlib.rcParams['font.family'] = 'sans-serif'

# ========== 常量（与SoftwareAITracker.cpp保持一致）==========
DEAD_ZONE_YAW   = 0.3   # Yaw死区（度）
DEAD_ZONE_PITCH = 0.4   # Pitch死区（度）
SPEED_SATURATION_DEG = 12.0  # 饱和点（度）


def load_and_validate(csv_path):
    """加载CSV并做基本验证"""
    df = pd.read_csv(csv_path)
    df['time_s'] = df['timestamp_ms'] / 1000.0

    required_cols = [
        'time_s', 'error_yaw_deg', 'error_pitch_deg',
        'error_total_deg', 'speed_pan', 'speed_tilt'
    ]
    missing = [c for c in required_cols if c not in df.columns]
    if missing:
        print(f"警告：缺少列 {missing}，将跳过相关绘图")

    print(f"  加载: {csv_path}")
    print(f"  数据点: {len(df)}")
    print(f"  时长: {df['time_s'].max():.2f}s")
    if 'hybrid_control_enabled' in df.columns:
        mode = df['hybrid_control_enabled'].iloc[0]
        print(f"  hybrid_control_enabled: {mode} ({'实验组' if mode else '对照组'})")
    return df


def find_step_start(df, threshold_deg=3.0):
    """从数据中找到阶跃起始点（首次大误差时刻）"""
    large_error_idx = df[df['error_total_deg'] > threshold_deg].index
    if len(large_error_idx) == 0:
        return 0
    start_idx = large_error_idx[0]
    return start_idx


def trim_to_step_region(df, start_idx=None, max_duration_s=8.0):
    """
    裁剪数据到阶跃响应区间
    - 从阶跃起始点开始
    - 最多截取 max_duration_s 秒
    """
    if start_idx is None:
        start_idx = find_step_start(df)

    trimmed = df.iloc[start_idx:].copy()
    trimmed['time_s'] = trimmed['time_s'] - trimmed['time_s'].iloc[0]
    max_time = trimmed['time_s'].max()
    if max_time > max_duration_s:
        trimmed = trimmed[trimmed['time_s'] <= max_duration_s]

    return trimmed


def calculate_step_metrics(df, dead_zone_deg=0.5):
    """计算阶跃响应关键指标"""
    metrics = {}

    # 初始误差（阶跃幅值）
    metrics['初始误差'] = df['error_total_deg'].iloc[0]

    # 找到稳态区域（最后20%数据）
    steady_start = int(len(df) * 0.8)
    steady_data = df.iloc[steady_start:]
    metrics['稳态误差'] = steady_data['error_total_deg'].mean()

    # 收敛时间：误差首次进入并保持在死区内的时刻
    settled = df[df['error_total_deg'] < dead_zone_deg]
    if len(settled) > 0:
        # 找到连续进入死区的区间
        settled_indices = settled.index.tolist()
        if len(settled_indices) > 0:
            # 从后往前找连续稳定区域
            first_stable = settled_indices[0]
            metrics['收敛时间'] = df.loc[first_stable, 'time_s']
        else:
            metrics['收敛时间'] = None
    else:
        metrics['收敛时间'] = None

    # 超调量：误差越过0轴（出现负值）的次数
    # 使用Yaw误差判断（Pitch可能一直为正/负）
    if 'error_yaw_deg' in df.columns:
        sign_changes = np.where(np.diff(np.signbit(df['error_yaw_deg'])))[0]
        metrics['超调次数'] = len(sign_changes)
    else:
        metrics['超调次数'] = 0

    # 最大误差（峰值）
    metrics['最大误差'] = df['error_total_deg'].max()

    # 到达峰值的时间
    peak_idx = df['error_total_deg'].idxmax()
    metrics['峰值时间'] = df.loc[peak_idx, 'time_s']

    return metrics


def plot_step_comparison(control_df, hybrid_df, output_path=None):
    """绘制阶跃响应对比图"""

    fig, axes = plt.subplots(2, 1, figsize=(12, 9), sharex=True)
    fig.suptitle('图7.12 云台机电闭环阶跃响应误差收敛曲线对比', fontsize=14, fontweight='bold', y=0.98)

    # 处理对照组（红线：纯P，无死区）
    ctrl_trimmed = trim_to_step_region(control_df)
    ctrl_metrics = calculate_step_metrics(ctrl_trimmed)

    # 处理实验组（蓝线：非线性PID+死区+预减速）
    hybrid_trimmed = trim_to_step_region(hybrid_df)
    hybrid_metrics = calculate_step_metrics(hybrid_trimmed)

    # ===== 上图：总误差收敛曲线 =====
    ax1 = axes[0]

    # 对照组曲线
    ax1.plot(ctrl_trimmed['time_s'], ctrl_trimmed['error_total_deg'],
             'r-', linewidth=2, alpha=0.85, label='对照组（纯P控制）')
    # 标记超调点
    if ctrl_metrics.get('超调次数', 0) > 0:
        ax1.axhline(y=0, color='r', linestyle='--', linewidth=1, alpha=0.5, label='超调基准线(0°)')
        ax1.fill_between(ctrl_trimmed['time_s'], 0, -0.5,
                         alpha=0.08, color='red', label='过冲区域')

    # 实验组曲线
    ax1.plot(hybrid_trimmed['time_s'], hybrid_trimmed['error_total_deg'],
             'b-', linewidth=2, alpha=0.85, label='实验组（非线性PID）')

    # 死区边界
    ax1.axhline(y=DEAD_ZONE_YAW, color='green', linestyle=':', linewidth=2,
                label=f'死区阈值({DEAD_ZONE_YAW}°)')
    ax1.fill_between(hybrid_trimmed['time_s'], 0, DEAD_ZONE_YAW,
                     alpha=0.12, color='green')

    # 稳态标记
    if ctrl_metrics.get('稳态误差') is not None:
        ax1.axhline(y=ctrl_metrics['稳态误差'], color='red', linestyle='-.',
                    linewidth=1.2, alpha=0.6, label=f'对照组稳态({ctrl_metrics["稳态误差"]:.2f}°)')
    if hybrid_metrics.get('稳态误差') is not None:
        ax1.axhline(y=hybrid_metrics['稳态误差'], color='blue', linestyle='-.',
                    linewidth=1.2, alpha=0.6, label=f'实验组稳态({hybrid_metrics["稳态误差"]:.2f}°)')
    ax1.axhline(y=0, color='gray', linestyle='-', linewidth=0.8)

    # 收敛时间标注
    if hybrid_metrics.get('收敛时间') is not None:
        t_settle = hybrid_metrics['收敛时间']
        ax1.axvline(x=t_settle, color='blue', linestyle=':', linewidth=1.5, alpha=0.7)
        ax1.annotate(f'收敛\n{t_settle:.2f}s',
                     xy=(t_settle, hybrid_metrics['初始误差'] * 0.5),
                     xytext=(t_settle + 0.3, hybrid_metrics['初始误差'] * 0.7),
                     fontsize=9, color='blue',
                     arrowprops=dict(arrowstyle='->', color='blue', alpha=0.6))

    ax1.set_ylabel('总角度误差 (°)', fontsize=12)
    ax1.set_title('阶跃响应：目标偏离200像素时的误差收敛过程', fontsize=12)
    ax1.legend(loc='upper right', fontsize=9, ncol=2)
    ax1.grid(True, alpha=0.3)
    ax1.set_ylim(bottom=-0.5)

    # ===== 下图：速度控制命令 =====
    ax2 = axes[1]

    ax2.plot(ctrl_trimmed['time_s'], ctrl_trimmed['speed_pan'],
             'r-', linewidth=1.5, alpha=0.8, label='对照组 Pan速度')
    ax2.plot(ctrl_trimmed['time_s'], ctrl_trimmed['speed_tilt'],
             'r--', linewidth=1.5, alpha=0.8, label='对照组 Tilt速度')
    ax2.plot(hybrid_trimmed['time_s'], hybrid_trimmed['speed_pan'],
             'b-', linewidth=1.5, alpha=0.8, label='实验组 Pan速度')
    ax2.plot(hybrid_trimmed['time_s'], hybrid_trimmed['speed_tilt'],
             'b--', linewidth=1.5, alpha=0.8, label='实验组 Tilt速度')

    ax2.axhline(y=0, color='gray', linestyle='-', linewidth=0.8)
    ax2.set_xlabel('时间 (s)', fontsize=12)
    ax2.set_ylabel('速度命令', fontsize=12)
    ax2.set_title('云台速度控制输出对比', fontsize=12)
    ax2.legend(loc='upper right', fontsize=9, ncol=2)
    ax2.grid(True, alpha=0.3)

    plt.tight_layout()

    if output_path:
        fig.savefig(output_path, dpi=300, bbox_inches='tight')
        print(f"\n图片已保存: {output_path}")
    else:
        default_out = 'fig7.12_step_response.png'
        fig.savefig(default_out, dpi=300, bbox_inches='tight')
        print(f"\n图片已保存: {default_out}")

    # ===== 打印关键指标对比表 =====
    print("\n" + "=" * 60)
    print("              阶跃响应性能指标对比")
    print("=" * 60)
    print(f"{'指标':<20} {'对照组（纯P）':<18} {'实验组（非线性PID）':<20}")
    print("-" * 60)
    print(f"{'初始误差(°)':<20} {ctrl_metrics.get('初始误差', 0):<18.2f} "
          f"{hybrid_metrics.get('初始误差', 0):<20.2f}")
    print(f"{'最大误差(°)':<20} {ctrl_metrics.get('最大误差', 0):<18.2f} "
          f"{hybrid_metrics.get('最大误差', 0):<20.2f}")
    print(f"{'稳态误差(°)':<20} {ctrl_metrics.get('稳态误差', 0):<18.3f} "
          f"{hybrid_metrics.get('稳态误差', 0):<20.3f}")
    settle_ctrl = f"{ctrl_metrics['收敛时间']:.2f}s" if ctrl_metrics.get('收敛时间') else "未收敛"
    settle_hybrid = f"{hybrid_metrics['收敛时间']:.2f}s" if hybrid_metrics.get('收敛时间') else "未收敛"
    print(f"{'收敛时间':<20} {settle_ctrl:<18} {settle_hybrid:<20}")
    print(f"{'超调次数':<20} {ctrl_metrics.get('超调次数', 0):<18d} "
          f"{hybrid_metrics.get('超调次数', 0):<20d}")
    print("=" * 60)

    plt.show()
    return fig


def main():
    if len(sys.argv) < 3:
        print(__doc__)
        print("\n提示：请先运行两组实验并保存CSV数据：")
        print("  1. 对照组（纯P）：运行程序，禁用hybrid_control，框选目标")
        print("  2. 实验组（非线性PID）：启用hybrid_control，框选目标")
        sys.exit(1)

    control_path = sys.argv[1]
    hybrid_path = sys.argv[2]
    output_path = sys.argv[3] if len(sys.argv) >= 4 else None

    print("=" * 60)
    print("         图7.12 阶跃响应对比实验绘图")
    print("=" * 60)

    # 加载数据
    control_df = load_and_validate(control_path)
    print()
    hybrid_df = load_and_validate(hybrid_path)

    # 绘图
    plot_step_comparison(control_df, hybrid_df, output_path)


if __name__ == '__main__':
    main()
