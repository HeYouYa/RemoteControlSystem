#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
3D模块实验数据图表生成工具

从CSV数据文件生成论文实验所需的各种图表：
1. 时序对比曲线（实际位置 vs 模型显示位置）
2. 误差分析图表
3. 实时性能图表
4. 综合评估指标

使用方法:
    python plot_3d_experiment_data.py <csv_file> [--output-dir <dir>]
"""

import pandas as pd
import matplotlib.pyplot as plt
import matplotlib
import numpy as np
import argparse
import os
from pathlib import Path
import seaborn as sns

# 设置中文字体
matplotlib.rcParams['font.sans-serif'] = ['SimHei', 'DejaVu Sans', 'Arial Unicode MS']
matplotlib.rcParams['axes.unicode_minus'] = False

# 设置图表样式
sns.set_style("whitegrid")
plt.rcParams['figure.figsize'] = (12, 6)
plt.rcParams['figure.dpi'] = 100

def load_data(csv_file):
    """加载CSV数据"""
    print(f"正在加载数据: {csv_file}")
    df = pd.read_csv(csv_file)
    print(f"数据加载完成，共 {len(df)} 条记录")
    return df

def plot_timing_comparison(df, output_dir):
    """实验1&2: 时序对比曲线 - 实际位置 vs 模型显示位置"""
    print("生成时序对比曲线...")
    
    motors = df['motor_id'].unique()
    
    for motor_id in sorted(motors):
        motor_data = df[df['motor_id'] == motor_id].copy()
        if len(motor_data) == 0:
            continue
        
        # 转换为相对时间（秒）
        motor_data['time_s'] = motor_data['relative_time_ms'] / 1000.0
        
        fig, axes = plt.subplots(2, 1, figsize=(14, 10))
        
        # 上图：位置对比
        ax1 = axes[0]
        ax1.plot(motor_data['time_s'], motor_data['raw_position_deg'], 
                label=f'实际位置 (电机{motor_id})', linewidth=2, alpha=0.8)
        ax1.plot(motor_data['time_s'], motor_data['applied_value'], 
                label=f'模型显示位置 (电机{motor_id})', linewidth=2, alpha=0.8, linestyle='--')
        ax1.set_xlabel('时间 (秒)', fontsize=12)
        ax1.set_ylabel('位置 (度)', fontsize=12)
        ax1.set_title(f'电机{motor_id}位置时序对比', fontsize=14, fontweight='bold')
        ax1.legend(fontsize=10)
        ax1.grid(True, alpha=0.3)
        
        # 下图：误差曲线
        ax2 = axes[1]
        # 计算误差（需要考虑scale和offset）
        # 如果transform_type是rotation，直接比较
        # 如果transform_type是translation，需要转换单位
        error = motor_data['raw_position_deg'] - motor_data['applied_value']
        ax2.plot(motor_data['time_s'], error, 
                label=f'位置误差 (电机{motor_id})', linewidth=2, color='red', alpha=0.8)
        ax2.axhline(y=0, color='black', linestyle='-', linewidth=1, alpha=0.5)
        ax2.set_xlabel('时间 (秒)', fontsize=12)
        ax2.set_ylabel('误差 (度)', fontsize=12)
        ax2.set_title(f'电机{motor_id}位置误差时序', fontsize=14, fontweight='bold')
        ax2.legend(fontsize=10)
        ax2.grid(True, alpha=0.3)
        
        plt.tight_layout()
        output_file = output_dir / f'experiment1_2_timing_comparison_motor{motor_id}.png'
        plt.savefig(output_file, dpi=300, bbox_inches='tight')
        print(f"  保存: {output_file}")
        plt.close()

def plot_error_analysis(df, output_dir):
    """实验1&2: 误差分析图表"""
    print("生成误差分析图表...")
    
    motors = df['motor_id'].unique()
    
    # 计算误差
    df['position_error'] = df['raw_position_deg'] - df['applied_value']
    
    # 误差分布直方图
    fig, axes = plt.subplots(2, 2, figsize=(16, 12))
    
    # 所有电机的误差分布
    ax1 = axes[0, 0]
    for motor_id in sorted(motors):
        motor_data = df[df['motor_id'] == motor_id]
        if len(motor_data) > 0:
            ax1.hist(motor_data['position_error'], bins=50, alpha=0.6, 
                    label=f'电机{motor_id}', density=True)
    ax1.set_xlabel('误差 (度)', fontsize=12)
    ax1.set_ylabel('密度', fontsize=12)
    ax1.set_title('所有电机误差分布直方图', fontsize=14, fontweight='bold')
    ax1.legend(fontsize=10)
    ax1.grid(True, alpha=0.3)
    
    # 误差统计箱线图
    ax2 = axes[0, 1]
    error_data = [df[df['motor_id'] == mid]['position_error'].values 
                  for mid in sorted(motors) if len(df[df['motor_id'] == mid]) > 0]
    labels = [f'电机{mid}' for mid in sorted(motors) if len(df[df['motor_id'] == mid]) > 0]
    bp = ax2.boxplot(error_data, labels=labels, patch_artist=True)
    for patch in bp['boxes']:
        patch.set_facecolor('lightblue')
        patch.set_alpha(0.7)
    ax2.axhline(y=0, color='red', linestyle='--', linewidth=1)
    ax2.set_ylabel('误差 (度)', fontsize=12)
    ax2.set_title('各电机误差统计箱线图', fontsize=14, fontweight='bold')
    ax2.grid(True, alpha=0.3)
    
    # 累积误差曲线
    ax3 = axes[1, 0]
    for motor_id in sorted(motors):
        motor_data = df[df['motor_id'] == motor_id].copy()
        if len(motor_data) == 0:
            continue
        motor_data = motor_data.sort_values('relative_time_ms')
        motor_data['cumulative_error'] = motor_data['position_error'].abs().cumsum()
        motor_data['time_min'] = motor_data['relative_time_ms'] / 60000.0
        ax3.plot(motor_data['time_min'], motor_data['cumulative_error'], 
                label=f'电机{motor_id}', linewidth=2)
    ax3.set_xlabel('时间 (分钟)', fontsize=12)
    ax3.set_ylabel('累积误差 (度)', fontsize=12)
    ax3.set_title('累积误差曲线', fontsize=14, fontweight='bold')
    ax3.legend(fontsize=10)
    ax3.grid(True, alpha=0.3)
    
    # 误差统计表格
    ax4 = axes[1, 1]
    ax4.axis('off')
    stats_data = []
    for motor_id in sorted(motors):
        motor_data = df[df['motor_id'] == motor_id]
        if len(motor_data) > 0:
            errors = motor_data['position_error']
            stats_data.append({
                '电机ID': motor_id,
                '最大误差': f"{errors.max():.3f}°",
                '最小误差': f"{errors.min():.3f}°",
                '平均误差': f"{errors.mean():.3f}°",
                '标准差': f"{errors.std():.3f}°",
                'RMSE': f"{np.sqrt((errors**2).mean()):.3f}°"
            })
    
    if stats_data:
        stats_df = pd.DataFrame(stats_data)
        table = ax4.table(cellText=stats_df.values, 
                         colLabels=stats_df.columns,
                         cellLoc='center',
                         loc='center',
                         bbox=[0, 0, 1, 1])
        table.auto_set_font_size(False)
        table.set_fontsize(10)
        table.scale(1, 2)
        ax4.set_title('误差统计表', fontsize=14, fontweight='bold', pad=20)
    
    plt.tight_layout()
    output_file = output_dir / 'experiment1_2_error_analysis.png'
    plt.savefig(output_file, dpi=300, bbox_inches='tight')
    print(f"  保存: {output_file}")
    plt.close()

def plot_realtime_performance(df, output_dir):
    """实验3: 实时性能图表"""
    print("生成实时性能图表...")
    
    # 延迟分布
    fig, axes = plt.subplots(2, 2, figsize=(16, 12))
    
    # 总延迟分布
    ax1 = axes[0, 0]
    valid_latency = df[df['latency_ms'] > 0]['latency_ms']
    if len(valid_latency) > 0:
        ax1.hist(valid_latency, bins=50, alpha=0.7, color='skyblue', edgecolor='black')
        ax1.axvline(valid_latency.mean(), color='red', linestyle='--', 
                   linewidth=2, label=f'平均值: {valid_latency.mean():.2f}ms')
        ax1.axvline(valid_latency.median(), color='green', linestyle='--', 
                   linewidth=2, label=f'中位数: {valid_latency.median():.2f}ms')
        ax1.set_xlabel('延迟 (毫秒)', fontsize=12)
        ax1.set_ylabel('频次', fontsize=12)
        ax1.set_title('总延迟分布', fontsize=14, fontweight='bold')
        ax1.legend(fontsize=10)
        ax1.grid(True, alpha=0.3)
    
    # 各阶段延迟对比
    ax2 = axes[0, 1]
    latency_types = ['service_latency_ms', 'transmission_latency_ms', 'processing_latency_ms']
    latency_labels = ['服务层延迟', '传输延迟', '处理延迟']
    latency_data = []
    for lt in latency_types:
        valid = df[df[lt] > 0][lt].values
        if len(valid) > 0:
            latency_data.append(valid)
    
    if latency_data:
        bp = ax2.boxplot(latency_data, labels=latency_labels, patch_artist=True)
        for patch in bp['boxes']:
            patch.set_facecolor('lightgreen')
            patch.set_alpha(0.7)
        ax2.set_ylabel('延迟 (毫秒)', fontsize=12)
        ax2.set_title('各阶段延迟对比', fontsize=14, fontweight='bold')
        ax2.grid(True, alpha=0.3)
    
    # 帧率稳定性曲线
    ax3 = axes[1, 0]
    valid_fps = df[df['fps'] > 0].copy()
    if len(valid_fps) > 0:
        valid_fps = valid_fps.sort_values('relative_time_ms')
        valid_fps['time_s'] = valid_fps['relative_time_ms'] / 1000.0
        ax3.plot(valid_fps['time_s'], valid_fps['fps'], linewidth=2, alpha=0.8)
        ax3.axhline(30, color='red', linestyle='--', linewidth=1, label='目标: 30 FPS')
        if len(valid_fps) > 0:
            ax3.axhline(valid_fps['fps'].mean(), color='green', linestyle='--', 
                       linewidth=1, label=f'平均值: {valid_fps["fps"].mean():.2f} FPS')
        ax3.set_xlabel('时间 (秒)', fontsize=12)
        ax3.set_ylabel('帧率 (FPS)', fontsize=12)
        ax3.set_title('帧率稳定性曲线', fontsize=14, fontweight='bold')
        ax3.legend(fontsize=10)
        ax3.grid(True, alpha=0.3)
    
    # 性能统计表格
    ax4 = axes[1, 1]
    ax4.axis('off')
    perf_stats = []
    
    if len(valid_latency) > 0:
        perf_stats.append({
            '指标': '总延迟',
            '平均值': f"{valid_latency.mean():.2f} ms",
            '最大值': f"{valid_latency.max():.2f} ms",
            '最小值': f"{valid_latency.min():.2f} ms",
            '标准差': f"{valid_latency.std():.2f} ms"
        })
    
    if len(valid_fps) > 0:
        perf_stats.append({
            '指标': '帧率',
            '平均值': f"{valid_fps['fps'].mean():.2f} FPS",
            '最大值': f"{valid_fps['fps'].max():.2f} FPS",
            '最小值': f"{valid_fps['fps'].min():.2f} FPS",
            '标准差': f"{valid_fps['fps'].std():.2f} FPS"
        })
    
    if perf_stats:
        perf_df = pd.DataFrame(perf_stats)
        table = ax4.table(cellText=perf_df.values,
                         colLabels=perf_df.columns,
                         cellLoc='center',
                         loc='center',
                         bbox=[0, 0, 1, 1])
        table.auto_set_font_size(False)
        table.set_fontsize(10)
        table.scale(1, 2)
        ax4.set_title('性能统计表', fontsize=14, fontweight='bold', pad=20)
    
    plt.tight_layout()
    output_file = output_dir / 'experiment3_realtime_performance.png'
    plt.savefig(output_file, dpi=300, bbox_inches='tight')
    print(f"  保存: {output_file}")
    plt.close()

def plot_comprehensive_stats(df, output_dir):
    """生成综合评估指标表"""
    print("生成综合评估指标表...")
    
    # 计算所有统计指标
    stats = {
        '指标类别': [],
        '指标名称': [],
        '数值': [],
        '单位': [],
        '备注': []
    }
    
    # 精度指标
    df['position_error'] = df['raw_position_deg'] - df['applied_value']
    errors = df['position_error'].abs()
    
    stats['指标类别'].extend(['精度指标'] * 4)
    stats['指标名称'].extend(['最大位置误差', '平均位置误差', '均方根误差(RMSE)', '标准差'])
    stats['数值'].extend([
        f"{errors.max():.3f}",
        f"{errors.mean():.3f}",
        f"{np.sqrt((df['position_error']**2).mean()):.3f}",
        f"{df['position_error'].std():.3f}"
    ])
    stats['单位'].extend(['度'] * 4)
    stats['备注'].extend(['', '', '', ''])
    
    # 实时性指标
    valid_latency = df[df['latency_ms'] > 0]['latency_ms']
    valid_fps = df[df['fps'] > 0]['fps']
    
    if len(valid_latency) > 0:
        stats['指标类别'].extend(['实时性指标'] * 4)
        stats['指标名称'].extend(['平均延迟', '最大延迟', '平均帧率', '帧率标准差'])
        stats['数值'].extend([
            f"{valid_latency.mean():.2f}",
            f"{valid_latency.max():.2f}",
            f"{valid_fps.mean():.2f}" if len(valid_fps) > 0 else "N/A",
            f"{valid_fps.std():.2f}" if len(valid_fps) > 0 else "N/A"
        ])
        stats['单位'].extend(['ms', 'ms', 'FPS', 'FPS'])
        stats['备注'].extend(['', '', '', ''])
    
    # 稳定性指标
    deadband_count = len(df[df['is_deadband_filtered'] == True])
    force_update_count = len(df[df['is_force_update'] == True])
    total_updates = len(df)
    
    stats['指标类别'].extend(['稳定性指标'] * 3)
    stats['指标名称'].extend(['总更新次数', '死区过滤次数', '强制更新次数'])
    stats['数值'].extend([
        str(total_updates),
        str(deadband_count),
        str(force_update_count)
    ])
    stats['单位'].extend(['次', '次', '次'])
    stats['备注'].extend(['', '', ''])
    
    # 生成表格图
    fig, ax = plt.subplots(figsize=(14, 10))
    ax.axis('off')
    
    stats_df = pd.DataFrame(stats)
    table = ax.table(cellText=stats_df.values,
                    colLabels=stats_df.columns,
                    cellLoc='center',
                    loc='center',
                    bbox=[0, 0, 1, 1])
    table.auto_set_font_size(False)
    table.set_fontsize(11)
    table.scale(1, 1.5)
    
    # 设置表头样式
    for i in range(len(stats_df.columns)):
        table[(0, i)].set_facecolor('#4CAF50')
        table[(0, i)].set_text_props(weight='bold', color='white')
    
    ax.set_title('综合评估指标表', fontsize=16, fontweight='bold', pad=20)
    
    plt.tight_layout()
    output_file = output_dir / 'experiment_comprehensive_stats.png'
    plt.savefig(output_file, dpi=300, bbox_inches='tight')
    print(f"  保存: {output_file}")
    plt.close()
    
    # 同时保存为CSV
    csv_file = output_dir / 'comprehensive_stats.csv'
    stats_df.to_csv(csv_file, index=False, encoding='utf-8-sig')
    print(f"  保存统计表CSV: {csv_file}")

def main():
    parser = argparse.ArgumentParser(description='3D模块实验数据图表生成工具')
    parser.add_argument('csv_file', nargs='?', default=None,
                       help='输入的CSV数据文件路径（如果不指定，自动查找experiment/threed_visualization/data/下最新的CSV文件）')
    parser.add_argument('--output-dir', '-o', default=None,
                       help='输出目录（默认：experiment/threed_visualization/charts）')
    
    args = parser.parse_args()
    
    # 获取脚本所在目录，确定项目根目录
    script_dir = Path(__file__).parent.absolute()
    project_root = script_dir.parent.parent  # scripts -> threed_visualization -> experiment -> 项目根目录
    experiment_dir = project_root / "experiment" / "threed_visualization"
    data_dir = experiment_dir / "data"
    charts_dir = experiment_dir / "charts"
    
    # 如果没有指定CSV文件，自动查找最新的
    if args.csv_file is None:
        csv_files = list(data_dir.glob("3d_experiment_data_*.csv"))
        if not csv_files:
            print(f"错误: 在 {data_dir} 目录下未找到CSV数据文件")
            print("请指定CSV文件路径，或确保数据文件在 experiment/threed_visualization/data/ 目录下")
            return 1
        # 按修改时间排序，取最新的
        csv_files.sort(key=lambda x: x.stat().st_mtime, reverse=True)
        csv_file = csv_files[0]
        print(f"自动选择最新的数据文件: {csv_file}")
    else:
        csv_file = Path(args.csv_file)
    
    # 检查输入文件
    if not csv_file.exists():
        print(f"错误: 文件不存在: {csv_file}")
        return 1
    
    # 设置输出目录
    if args.output_dir is None:
        output_dir = charts_dir
    else:
        output_dir = Path(args.output_dir)
    
    # 创建输出目录
    output_dir.mkdir(parents=True, exist_ok=True)
    
    # 加载数据
    try:
        df = load_data(csv_file)
    except Exception as e:
        print(f"错误: 无法加载数据文件: {e}")
        return 1
    
    if len(df) == 0:
        print("错误: 数据文件为空")
        return 1
    
    print(f"\n开始生成图表，输出目录: {output_dir}\n")
    
    # 生成各种图表
    try:
        plot_timing_comparison(df, output_dir)
        plot_error_analysis(df, output_dir)
        plot_realtime_performance(df, output_dir)
        plot_comprehensive_stats(df, output_dir)
        
        print(f"\n✓ 所有图表生成完成！")
        print(f"输出目录: {output_dir.absolute()}")
        
    except Exception as e:
        print(f"错误: 生成图表时出错: {e}")
        import traceback
        traceback.print_exc()
        return 1
    
    return 0

if __name__ == '__main__':
    exit(main())
