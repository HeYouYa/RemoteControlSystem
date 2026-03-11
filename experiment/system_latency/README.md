# 系统时延实验数据目录

本目录用于存放系统时延实验相关的所有数据、图表和脚本。

## 目录结构

```
system_latency/
├── data/                                   # 实验数据（CSV文件）
├── charts/                                 # 生成的图表（PNG文件）
├── scripts/                                # 图表生成脚本
├── 系统时延实验验证方案.md                  # 实验方案文档
└── README.md                               # 本文件
```

## 实验内容

### 1. 控制时延测试
- 电机控制时延
- 云台控制时延
- 各阶段时延分解

### 2. 反馈数据时延测试
- 电机反馈时延
- 云台姿态反馈时延
- 各阶段时延分解

### 3. 视频流时延测试
- 视频流端到端时延
- 视频流处理性能
- 解码、转换、传输各阶段时延

### 4. 综合时延测试
- 多模块并发时延
- 长时间稳定性测试

## 使用方法

### 1. 数据记录

数据记录会在实验运行时自动启用，数据文件会自动保存到 `data/` 目录下。

文件命名格式：
- `control_latency_YYYYMMDD_HHmmss.csv` - 控制时延数据
- `feedback_latency_YYYYMMDD_HHmmss.csv` - 反馈时延数据
- `video_latency_YYYYMMDD_HHmmss.csv` - 视频流时延数据

### 2. 生成图表

#### 方法1：自动模式（推荐）

```bash
# 自动查找最新的CSV文件并生成图表
cd experiment/system_latency/scripts
python3 plot_latency_data.py
```

#### 方法2：指定文件

```bash
# 指定CSV文件路径
python3 plot_latency_data.py --type control --file ../data/control_latency_20250117_143000.csv
```

#### 方法3：指定输出目录

```bash
# 指定输出目录
python3 plot_latency_data.py --output-dir ../charts
```

### 3. 查看结果

生成的图表会保存在 `charts/` 目录下：

- `control_latency_*_distribution.png` - 控制时延分布图
- `control_latency_*_timeline.png` - 控制时延时序曲线
- `control_latency_*_stages.png` - 控制时延阶段分解图
- `feedback_latency_*_distribution.png` - 反馈时延分布图
- `feedback_latency_*_timeline.png` - 反馈时延时序曲线
- `feedback_latency_*_stages.png` - 反馈时延阶段分解图
- `video_latency_*_distribution.png` - 视频流时延分布图
- `video_latency_*_timeline.png` - 视频流时延时序曲线
- `video_latency_*_stages.png` - 视频流时延阶段分解图
- `latency_comprehensive_stats.png` - 综合评估指标表

## CSV数据文件格式

### 控制时延数据
包含以下字段：
- `timestamp_us`: 绝对时间戳（微秒）
- `relative_time_ms`: 相对时间（毫秒）
- `command_id`: 命令ID
- `command_type`: 命令类型
- `device_id`: 设备ID
- `command_generate_time_us`: 命令生成时间
- `command_send_time_us`: 命令发送时间
- `serial_write_time_us`: 串口写入时间
- `udp_send_time_us`: UDP发送时间
- `device_ack_time_us`: 设备ACK时间
- `total_latency_ms`: 总时延
- `network_latency_ms`: 网络传输时延
- `processing_latency_ms`: 处理时延

### 反馈时延数据
包含以下字段：
- `timestamp_us`: 绝对时间戳（微秒）
- `relative_time_ms`: 相对时间（毫秒）
- `feedback_id`: 反馈ID
- `feedback_type`: 反馈类型
- `device_id`: 设备ID
- `serial_receive_time_us`: 串口接收时间
- `udp_receive_time_us`: UDP接收时间
- `eventbus_receive_time_us`: EventBus接收时间
- `service_receive_time_us`: Service接收时间
- `service_emit_time_us`: Service发射时间
- `viewmodel_receive_time_us`: ViewModel接收时间
- `model_update_time_us`: 模型更新时间
- `render_time_us`: 渲染时间
- `total_latency_ms`: 总时延
- `transmission_latency_ms`: 传输时延
- `processing_latency_ms`: 处理时延
- `ui_update_latency_ms`: UI更新时延

### 视频流时延数据
包含以下字段：
- `timestamp_us`: 绝对时间戳（微秒）
- `relative_time_ms`: 相对时间（毫秒）
- `frame_id`: 帧ID
- `frame_sequence`: 帧序号
- `camera_id`: 相机ID
- `decoder_receive_time_us`: 解码器接收时间
- `decoder_decode_start_time_us`: 解码开始时间
- `decoder_decode_end_time_us`: 解码结束时间
- `decoder_convert_time_us`: 格式转换时间
- `controller_receive_time_us`: Controller接收时间
- `service_emit_time_us`: Service发射时间
- `qml_receive_time_us`: QML接收时间
- `qml_display_time_us`: QML显示时间
- `decode_latency_ms`: 解码时延
- `convert_latency_ms`: 转换时延
- `transmission_latency_ms`: 传输时延
- `total_latency_ms`: 总时延
- `frame_dropped`: 是否丢帧
- `frame_width`: 帧宽度
- `frame_height`: 帧高度
- `frame_rate`: 帧率

详细说明请参考：`系统时延实验验证方案.md`

## 依赖安装

首次使用前，请安装Python依赖：

```bash
pip3 install pandas matplotlib numpy seaborn
```

## 注意事项

1. 数据文件会在实验运行时自动创建
2. 每次实验会生成新的CSV文件
3. 图表生成脚本会自动查找最新的数据文件
4. 建议定期清理旧的数据和图表文件

## 实验方案

详细的实验方案请参考：`系统时延实验验证方案.md`
