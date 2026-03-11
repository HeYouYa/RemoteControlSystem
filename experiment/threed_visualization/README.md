# 3D模块实验数据目录

本目录用于存放3D模块实验相关的所有数据、图表和脚本。

## 目录结构

```
threed_visualization/
├── data/                           # 实验数据（CSV文件）
├── charts/                         # 生成的图表（PNG文件）
├── scripts/                        # 图表生成脚本
├── 3D模块实验验证方案.md            # 实验方案文档
└── README.md                       # 本文件
```

## 使用方法

### 1. 数据记录

数据记录会在程序运行时自动启用，数据文件会自动保存到 `data/` 目录下。

文件命名格式：`3d_experiment_data_YYYYMMDD_HHmmss.csv`

### 2. 生成图表

#### 方法1：自动模式（推荐）

```bash
# 自动查找最新的CSV文件并生成图表
cd experiment/threed_visualization/scripts
python3 plot_3d_experiment_data.py
```

#### 方法2：指定文件

```bash
# 指定CSV文件路径
python3 plot_3d_experiment_data.py ../data/3d_experiment_data_20250117_143000.csv
```

#### 方法3：指定输出目录

```bash
# 指定输出目录
python3 plot_3d_experiment_data.py --output-dir ../charts
```

### 3. 查看结果

生成的图表会保存在 `charts/` 目录下：

- `experiment1_2_timing_comparison_motor{N}.png` - 时序对比曲线（每个电机一张）
- `experiment1_2_error_analysis.png` - 误差分析图表
- `experiment3_realtime_performance.png` - 实时性能图表
- `experiment_comprehensive_stats.png` - 综合评估指标表
- `comprehensive_stats.csv` - 综合评估指标CSV

## 依赖安装

首次使用前，请安装Python依赖：

```bash
pip3 install pandas matplotlib numpy seaborn
```

## 注意事项

1. 数据文件会自动保存，无需手动操作
2. 每次运行实验会生成新的CSV文件
3. 图表生成脚本会自动查找最新的数据文件
4. 建议定期清理旧的数据和图表文件

## 文件说明

### CSV数据文件格式

包含以下字段：
- 时间戳（绝对时间、相对时间）
- 电机原始数据（位置、速度、温度、电压、力矩）
- 时间同步数据（各阶段时间戳）
- 3D模型显示数据（节点名称、变换类型、轴、scale、offset、应用后的值）
- 更新状态（是否被死区过滤、是否强制更新）
- 性能指标（延迟、FPS、CPU占用率）

详细的实验方案请参考：`3D模块实验验证方案.md`
