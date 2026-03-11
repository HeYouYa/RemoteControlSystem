#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
软件跟踪器论文数据绘图脚本

使用方法：
    python3 plot_tracking_data.py /tmp/tracking_data_XXXXXXXX_XXXXXX.csv

生成的图表：
    1. 跟踪误差收敛曲线（证明跟踪成功）
    2. 速度控制曲线（展示控制策略）
    3. 目标轨迹图（展示跟踪效果）
    4. 综合性能统计
"""

import sys
import argparse
import pandas as pd
import numpy as np
import matplotlib.pyplot as plt
import matplotlib
from matplotlib import rcParams
from pathlib import Path

# 设置中文字体（Ubuntu/Linux兼容）
# 清除字体缓存并设置正确的字体
matplotlib.rcParams['font.sans-serif'] = ['Noto Sans CJK SC', 'Noto Serif CJK SC', 'AR PL UMing CN', 'DejaVu Sans']
matplotlib.rcParams['axes.unicode_minus'] = False
matplotlib.rcParams['font.family'] = 'sans-serif'

def load_data(csv_path):
    """加载CSV数据"""
    df = pd.read_csv(csv_path)
    # 将时间戳转换为秒
    df['time_s'] = df['timestamp_ms'] / 1000.0
    return df

def plot_error_convergence(df, ax):
    """绘制总误差收敛曲线（单图版本，保留兼容性）"""
    time = df['time_s']
    DEAD_ZONE = 0.3  # 死区大小（度）
    
    ax.plot(time, df['error_total_deg'], 'b-', linewidth=1.5, label='总误差', alpha=0.8)
    ax.axhline(y=DEAD_ZONE, color='orange', linestyle=':', linewidth=2, label=f'死区 ({DEAD_ZONE}°)')
    
    ax.set_xlabel('时间 (s)', fontsize=12)
    ax.set_ylabel('角度误差 (°)', fontsize=12)
    ax.set_title('总误差收敛曲线', fontsize=14, fontweight='bold')
    ax.legend(loc='upper right')
    ax.grid(True, alpha=0.3)
    ax.set_ylim(bottom=0)

def plot_error_three_panels(df, axes):
    """绘制三个独立的误差曲线（Yaw、Pitch、总误差）"""
    time = df['time_s']
    
    # 死区参数（与代码保持一致，Yaw/Pitch分离）
    DEAD_ZONE_YAW = 0.3    # Yaw死区（度）
    DEAD_ZONE_PITCH = 0.4  # Pitch死区（度）
    
    # 子图1: Yaw误差
    ax1 = axes[0]
    ax1.plot(time, df['error_yaw_deg'], 'b-', linewidth=1.5, alpha=0.8)
    ax1.axhline(y=DEAD_ZONE_YAW, color='orange', linestyle=':', linewidth=2, label=f'死区 (+{DEAD_ZONE_YAW}°)')
    ax1.axhline(y=-DEAD_ZONE_YAW, color='orange', linestyle=':', linewidth=2, label=f'死区 (-{DEAD_ZONE_YAW}°)')
    ax1.axhline(y=0, color='gray', linestyle='-', linewidth=0.5)
    ax1.fill_between(time, -DEAD_ZONE_YAW, DEAD_ZONE_YAW, alpha=0.1, color='orange', label='死区范围')
    ax1.set_xlabel('时间 (s)', fontsize=11)
    ax1.set_ylabel('Yaw误差 (°)', fontsize=11)
    ax1.set_title('Yaw方向跟踪误差', fontsize=12, fontweight='bold')
    ax1.grid(True, alpha=0.3)
    ax1.legend(loc='upper right', fontsize=9)
    
    # 子图2: Pitch误差（使用Pitch专属死区）
    ax2 = axes[1]
    ax2.plot(time, df['error_pitch_deg'], 'r-', linewidth=1.5, alpha=0.8)
    ax2.axhline(y=DEAD_ZONE_PITCH, color='green', linestyle=':', linewidth=2, label=f'死区 (+{DEAD_ZONE_PITCH}°)')
    ax2.axhline(y=-DEAD_ZONE_PITCH, color='green', linestyle=':', linewidth=2, label=f'死区 (-{DEAD_ZONE_PITCH}°)')
    ax2.axhline(y=0, color='gray', linestyle='-', linewidth=0.5)
    ax2.fill_between(time, -DEAD_ZONE_PITCH, DEAD_ZONE_PITCH, alpha=0.1, color='green', label='死区范围')
    ax2.set_xlabel('时间 (s)', fontsize=11)
    ax2.set_ylabel('Pitch误差 (°)', fontsize=11)
    ax2.set_title(f'Pitch方向跟踪误差（死区={DEAD_ZONE_PITCH}°）', fontsize=12, fontweight='bold')
    ax2.legend(loc='upper right', fontsize=9)
    ax2.grid(True, alpha=0.3)
    
    # 子图3: 总误差（使用较小的死区作为参考）
    ax3 = axes[2]
    ax3.plot(time, df['error_total_deg'], 'g-', linewidth=1.5, alpha=0.8)
    ax3.axhline(y=DEAD_ZONE_YAW, color='orange', linestyle=':', linewidth=2, label=f'Yaw死区 ({DEAD_ZONE_YAW}°)')
    ax3.axhline(y=DEAD_ZONE_PITCH, color='green', linestyle='--', linewidth=2, label=f'Pitch死区 ({DEAD_ZONE_PITCH}°)')
    ax3.fill_between(time, 0, DEAD_ZONE_YAW, alpha=0.1, color='orange')
    ax3.set_xlabel('时间 (s)', fontsize=11)
    ax3.set_ylabel('总误差 (°)', fontsize=11)
    ax3.set_title('总跟踪误差 √(Yaw²+Pitch²)', fontsize=12, fontweight='bold')
    ax3.grid(True, alpha=0.3)
    ax3.set_ylim(bottom=0)
    ax3.legend(loc='upper right', fontsize=9)

def plot_speed_control(df, ax):
    """绘制速度控制曲线"""
    time = df['time_s']
    
    ax.plot(time, df['speed_pan'], 'b-', linewidth=1.5, label='Pan速度', alpha=0.8)
    ax.plot(time, df['speed_tilt'], 'r-', linewidth=1.5, label='Tilt速度', alpha=0.8)
    
    ax.axhline(y=0, color='k', linestyle='-', linewidth=0.5)
    
    ax.set_xlabel('时间 (s)', fontsize=12)
    ax.set_ylabel('速度命令', fontsize=12)
    ax.set_title('云台速度控制曲线', fontsize=14, fontweight='bold')
    ax.legend(loc='upper right')
    ax.grid(True, alpha=0.3)

def plot_target_trajectory(df, ax):
    """绘制目标轨迹图（改进版：使用颜色渐变显示时间顺序）"""
    # 画面中心（假设1920x1080）
    frame_center_x = 960
    frame_center_y = 540
    
    # 使用颜色渐变表示时间顺序
    n_points = len(df)
    colors = plt.cm.viridis(np.linspace(0, 1, n_points))
    
    # 绘制散点轨迹（颜色从深到浅表示时间）
    scatter = ax.scatter(df['target_center_x'], df['target_center_y'], 
                        c=np.arange(n_points), cmap='viridis', s=8, alpha=0.6)
    
    # 添加颜色条
    cbar = plt.colorbar(scatter, ax=ax, shrink=0.8)
    cbar.set_label('时间 (帧)', fontsize=10)
    
    # 标记起点和终点（更大更明显）
    ax.scatter(df['target_center_x'].iloc[0], df['target_center_y'].iloc[0], 
               c='lime', s=200, marker='o', edgecolors='black', linewidths=2, 
               label='起点', zorder=10)
    ax.scatter(df['target_center_x'].iloc[-1], df['target_center_y'].iloc[-1], 
               c='red', s=200, marker='s', edgecolors='black', linewidths=2,
               label='终点', zorder=10)
    
    # 绘制画面中心（更大的十字）
    ax.scatter(frame_center_x, frame_center_y, c='orange', s=300, marker='+', 
               linewidths=4, label='画面中心', zorder=8)
    
    # 绘制死区范围（更大、更明显）
    # FOV 81°对应1920像素，0.5°对应约12像素，但放大显示更清楚
    dead_zone_radius = 12
    circle = plt.Circle((frame_center_x, frame_center_y), dead_zone_radius, 
                        fill=True, facecolor='orange', alpha=0.2,
                        edgecolor='orange', linestyle='-', linewidth=3)
    ax.add_patch(circle)
    
    # 绘制2°误差范围（约47像素）作为参考
    reference_radius = 47
    circle2 = plt.Circle((frame_center_x, frame_center_y), reference_radius, 
                         fill=False, edgecolor='gray', linestyle='--', linewidth=2, label='2°范围')
    ax.add_patch(circle2)
    
    ax.set_xlabel('X (像素)', fontsize=12)
    ax.set_ylabel('Y (像素)', fontsize=12)
    ax.set_title('目标位置轨迹（颜色=时间顺序）', fontsize=14, fontweight='bold')
    ax.legend(loc='upper left', fontsize=9)
    ax.set_aspect('equal')
    ax.grid(True, alpha=0.3)
    ax.invert_yaxis()  # Y轴反转（图像坐标系）
    
    # 调整坐标轴范围，确保中心可见
    x_range = max(abs(df['target_center_x'].max() - frame_center_x), 
                  abs(df['target_center_x'].min() - frame_center_x)) + 100
    y_range = max(abs(df['target_center_y'].max() - frame_center_y), 
                  abs(df['target_center_y'].min() - frame_center_y)) + 100
    margin = max(x_range, y_range)
    ax.set_xlim(frame_center_x - margin, frame_center_x + margin)
    ax.set_ylim(frame_center_y + margin, frame_center_y - margin)  # 注意Y轴反转

def plot_error_speed_relation(df, ax):
    """绘制误差-速度关系图（展示非线性映射，支持分离死区）"""
    # 使用实际数据点
    ax.scatter(df['error_yaw_deg'], df['speed_pan'], alpha=0.3, s=10, c='blue', label='Yaw')
    ax.scatter(df['error_pitch_deg'], df['speed_tilt'], alpha=0.3, s=10, c='red', label='Pitch')
    
    # 死区参数（与代码保持一致）
    DEAD_ZONE_YAW = 0.3
    DEAD_ZONE_PITCH = 0.4
    
    # 绘制Yaw理论曲线
    error_range = np.linspace(-20, 20, 1000)
    dead_zone = DEAD_ZONE_YAW  # 使用Yaw死区绘制主曲线
    saturation = 12.0
    max_speed = 20.0
    
    speed_theoretical = []
    for e in error_range:
        abs_e = abs(e)
        if abs_e <= dead_zone:
            s = 0
        elif abs_e >= saturation:
            s = max_speed
        else:
            normalized = (abs_e - dead_zone) / (saturation - dead_zone)
            s = np.sqrt(normalized) * max_speed
        speed_theoretical.append(s if e > 0 else -s)
    
    ax.plot(error_range, speed_theoretical, 'k-', linewidth=2, label='理论曲线（平方根）')
    
    ax.axhline(y=0, color='gray', linestyle='-', linewidth=0.5)
    ax.axvline(x=0, color='gray', linestyle='-', linewidth=0.5)
    ax.axvline(x=DEAD_ZONE_YAW, color='orange', linestyle=':', linewidth=1.5, label=f'Yaw死区 (±{DEAD_ZONE_YAW}°)')
    ax.axvline(x=-DEAD_ZONE_YAW, color='orange', linestyle=':', linewidth=1.5)
    ax.axvline(x=DEAD_ZONE_PITCH, color='green', linestyle='--', linewidth=1.5, alpha=0.7)
    ax.axvline(x=-DEAD_ZONE_PITCH, color='green', linestyle='--', linewidth=1.5, alpha=0.7)
    
    ax.set_xlabel('角度误差 (°)', fontsize=12)
    ax.set_ylabel('速度命令', fontsize=12)
    ax.set_title('误差-速度映射关系', fontsize=14, fontweight='bold')
    ax.legend(loc='upper left')
    ax.grid(True, alpha=0.3)

def calculate_statistics(df):
    """计算性能统计指标（支持分离死区）"""
    stats = {}
    DEAD_ZONE_YAW = 0.3    # Yaw死区（度）
    DEAD_ZONE_PITCH = 0.4  # Pitch死区（度）
    
    # 基本统计
    stats['总数据点'] = len(df)
    stats['记录时长(s)'] = df['time_s'].max()
    
    # 误差统计
    stats['平均误差(°)'] = df['error_total_deg'].mean()
    stats['最大误差(°)'] = df['error_total_deg'].max()
    stats['最小误差(°)'] = df['error_total_deg'].min()
    stats['误差标准差(°)'] = df['error_total_deg'].std()
    
    # 分轴统计
    stats['Yaw平均误差(°)'] = np.abs(df['error_yaw_deg']).mean()
    stats['Pitch平均误差(°)'] = np.abs(df['error_pitch_deg']).mean()
    
    # 稳态误差（最后20%数据的平均值）
    steady_start = int(len(df) * 0.8)
    stats['稳态误差(°)'] = df['error_total_deg'].iloc[steady_start:].mean()
    stats['Yaw稳态误差(°)'] = np.abs(df['error_yaw_deg'].iloc[steady_start:]).mean()
    stats['Pitch稳态误差(°)'] = np.abs(df['error_pitch_deg'].iloc[steady_start:]).mean()
    
    # 死区内比例（分轴计算）
    yaw_in_dead = (np.abs(df['error_yaw_deg']) < DEAD_ZONE_YAW).sum() / len(df) * 100
    pitch_in_dead = (np.abs(df['error_pitch_deg']) < DEAD_ZONE_PITCH).sum() / len(df) * 100
    stats['Yaw死区内比例(%)'] = yaw_in_dead
    stats['Pitch死区内比例(%)'] = pitch_in_dead
    
    # 收敛时间（Yaw首次进入死区的时间）
    dead_zone = DEAD_ZONE_YAW
    in_dead_zone = df['error_total_deg'] < dead_zone
    if in_dead_zone.any():
        first_in_dead_zone = df[in_dead_zone].index[0]
        stats['收敛时间(s)'] = df.loc[first_in_dead_zone, 'time_s']
    else:
        stats['收敛时间(s)'] = 'N/A'
    
    # 在死区内的时间比例
    stats['死区内比例(%)'] = (in_dead_zone.sum() / len(df)) * 100
    
    return stats

def print_statistics(stats):
    """打印统计信息"""
    print("\n" + "="*50)
    print("           跟踪性能统计指标")
    print("="*50)
    for key, value in stats.items():
        if isinstance(value, float):
            print(f"  {key}: {value:.4f}")
        else:
            print(f"  {key}: {value}")
    print("="*50 + "\n")

def main():
    parser = argparse.ArgumentParser(description='相机软件跟踪模块实验数据图表生成工具')
    parser.add_argument('csv_file', nargs='?', default=None,
                       help='输入的CSV数据文件路径（如果不指定，自动查找experiment/camera_tracking/data/下最新的CSV文件）')
    parser.add_argument('--output-dir', '-o', default=None,
                       help='输出目录（默认：experiment/camera_tracking/charts）')
    
    args = parser.parse_args()
    
    # 获取脚本所在目录，确定项目根目录
    script_dir = Path(__file__).parent.absolute()
    project_root = script_dir.parent.parent  # scripts -> camera_tracking -> experiment -> 项目根目录
    experiment_dir = project_root / "experiment" / "camera_tracking"
    data_dir = experiment_dir / "data"
    charts_dir = experiment_dir / "charts"
    
    # 如果没有指定CSV文件，自动查找最新的
    if args.csv_file is None:
        csv_files = list(data_dir.glob("tracking_data_*.csv"))
        if not csv_files:
            print(f"错误: 在 {data_dir} 目录下未找到CSV数据文件")
            print("请指定CSV文件路径，或确保数据文件在 experiment/camera_tracking/data/ 目录下")
            sys.exit(1)
        # 按修改时间排序，取最新的
        csv_files.sort(key=lambda x: x.stat().st_mtime, reverse=True)
        csv_path = str(csv_files[0])
        print(f"自动选择最新的数据文件: {csv_path}")
    else:
        csv_path = args.csv_file
    
    # 设置输出目录
    if args.output_dir is None:
        output_dir = charts_dir
    else:
        output_dir = Path(args.output_dir)
    
    # 创建输出目录
    output_dir.mkdir(parents=True, exist_ok=True)
    
    print(f"加载数据: {csv_path}")
    
    try:
        df = load_data(csv_path)
    except Exception as e:
        print(f"加载数据失败: {e}")
        sys.exit(1)
    
    print(f"数据点数: {len(df)}")
    print(f"时间范围: 0 - {df['time_s'].max():.2f} s")
    
    # 计算统计指标
    stats = calculate_statistics(df)
    print_statistics(stats)
    
    # ========== 图1: 误差收敛曲线（3个子图） ==========
    fig1, axes1 = plt.subplots(3, 1, figsize=(12, 10))
    fig1.suptitle('跟踪误差收敛曲线', fontsize=16, fontweight='bold')
    plot_error_three_panels(df, axes1)
    plt.tight_layout()
    
    # 生成输出文件路径
    csv_file = Path(csv_path)
    output_path1 = output_dir / f"{csv_file.stem}_error_curves.png"
    fig1.savefig(str(output_path1), dpi=300, bbox_inches='tight')
    print(f"误差曲线图已保存: {output_path1}")
    
    # ========== 图2: 其他分析图表（3个子图） ==========
    fig2, axes2 = plt.subplots(1, 3, figsize=(16, 5))
    fig2.suptitle('软件跟踪器性能分析', fontsize=16, fontweight='bold')
    
    plot_speed_control(df, axes2[0])
    plot_target_trajectory(df, axes2[1])
    plot_error_speed_relation(df, axes2[2])
    
    plt.tight_layout()
    
    output_path2 = output_dir / f"{csv_file.stem}_analysis.png"
    fig2.savefig(str(output_path2), dpi=300, bbox_inches='tight')
    print(f"性能分析图已保存: {output_path2}")
    
    print(f"\n✓ 所有图表生成完成！")
    print(f"输出目录: {output_dir.absolute()}")
    
    # 不显示图表（批量生成时不需要）
    # plt.show()

if __name__ == '__main__':
    main()
