# 实验数据目录

本目录用于统一管理所有模块的实验数据、图表、脚本和实验方案文档。

## 目录结构

```
experiment/
├── threed_visualization/                   # 3D可视化模块实验
│   ├── data/                               # 实验数据（CSV文件）
│   ├── charts/                             # 生成的图表（PNG文件）
│   ├── scripts/                            # 图表生成脚本
│   ├── 3D模块实验验证方案.md                # 实验方案文档
│   └── README.md                           # 使用说明
│
└── camera_tracking/                        # 相机软件跟踪模块实验
    ├── data/                               # 实验数据（CSV文件）
    ├── charts/                             # 生成的图表（PNG文件）
    ├── scripts/                            # 图表生成脚本
    ├── 相机软件跟踪模块实验验证方案.md      # 实验方案文档
    └── README.md                           # 使用说明
```

## 各模块实验

### 3D模块实验

**目录**: `threed_visualization/`

**实验内容**:
- 静态精度验证
- 动态跟踪精度验证
- 实时性验证
- 长时间稳定性测试
- 边界条件测试

**数据文件**: `data/3d_experiment_data_*.csv`

**图表生成**: 
```bash
cd threed_visualization/scripts
python3 plot_3d_experiment_data.py
```

**详细说明**: 参见 `threed_visualization/README.md` 和 `threed_visualization/3D模块实验验证方案.md`

### 相机软件跟踪模块实验

**目录**: `camera_tracking/`

**实验内容**:
- 跟踪收敛性验证
- 动态目标跟踪验证
- 控制策略验证
- 鲁棒性验证
- 性能评估

**数据文件**: `data/tracking_data_*.csv`

**图表生成**: 
```bash
cd camera_tracking/scripts
python3 plot_tracking_data.py
```

**详细说明**: 参见 `camera_tracking/README.md` 和 `camera_tracking/相机软件跟踪模块实验验证方案.md`

## 通用说明

### 数据记录

- 所有模块的数据记录都会在运行时自动启用
- 数据文件自动保存到对应模块的 `data/` 目录
- 数据实时写入，避免丢失

### 图表生成

- 所有图表生成脚本都支持自动模式（自动查找最新数据文件）
- 图表默认输出到对应模块的 `charts/` 目录
- 图表分辨率：300 DPI，适合论文使用

### 依赖安装

```bash
# 安装Python依赖（所有模块通用）
pip3 install pandas matplotlib numpy seaborn
```

## 注意事项

1. 每个模块的实验数据、图表、脚本和方案文档都集中在对应目录下
2. 建议定期清理旧的数据和图表文件
3. 实验方案文档包含详细的实验步骤和图表设计说明
4. 所有路径都是相对于项目根目录的
