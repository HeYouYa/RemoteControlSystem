# 相机软件跟踪模块实验数据目录

本目录用于存放相机软件跟踪模块实验相关的所有数据、图表和脚本。

## 目录结构

```
camera_tracking/
├── data/                                   # 实验数据（CSV文件）
├── charts/                                 # 生成的图表（PNG文件）
├── scripts/                                # 图表生成脚本
├── 相机软件跟踪模块实验验证方案.md          # 实验方案文档
└── README.md                               # 本文件
```

## 使用方法

### 1. 数据记录

数据记录会在跟踪启动时自动启用，数据文件会自动保存到 `data/` 目录下。

文件命名格式：`tracking_data_YYYYMMDD_HHmmss.csv`

### 2. 生成图表

#### 方法1：自动模式（推荐）

```bash
# 自动查找最新的CSV文件并生成图表
cd experiment/camera_tracking/scripts
python3 plot_tracking_data.py
```

#### 方法2：指定文件

```bash
# 指定CSV文件路径
python3 plot_tracking_data.py ../data/tracking_data_20250117_143000.csv
```

#### 方法3：指定输出目录

```bash
# 指定输出目录
python3 plot_tracking_data.py --output-dir ../charts
```

### 3. 查看结果

生成的图表会保存在 `charts/` 目录下：

- `tracking_data_*_error_curves.png` - 误差收敛曲线（3个子图：Yaw、Pitch、总误差）
- `tracking_data_*_analysis.png` - 性能分析图（速度控制、目标轨迹、误差-速度映射）

## CSV数据文件格式

包含以下字段：
- `timestamp_ms`: 相对时间戳（毫秒）
- `error_yaw_deg`: Yaw角度误差（度）
- `error_pitch_deg`: Pitch角度误差（度）
- `error_total_deg`: 总角度误差（度）
- `speed_pan`: Pan速度命令
- `speed_tilt`: Tilt速度命令
- `target_center_x`: 目标中心X（像素）
- `target_center_y`: 目标中心Y（像素）
- `gimbal_yaw`: 云台Yaw角度（度）
- `gimbal_pitch`: 云台Pitch角度（度）
- `actual_yaw_vel`: 实际Yaw角速度（°/s）
- `actual_pitch_vel`: 实际Pitch角速度（°/s）

详细说明请参考：`相机软件跟踪模块实验验证方案.md`

## 依赖安装

首次使用前，请安装Python依赖：

```bash
pip3 install pandas matplotlib numpy
```

## 注意事项

1. 数据文件会在跟踪启动时自动创建
2. 每次跟踪会生成新的CSV文件
3. 图表生成脚本会自动查找最新的数据文件
4. 建议定期清理旧的数据和图表文件

## 实验方案

详细的实验方案请参考：`相机软件跟踪模块实验验证方案.md`
