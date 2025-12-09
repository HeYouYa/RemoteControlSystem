# Design Document: Motor Curve Display

## Overview

本设计为 ParameterDisplayPanel 组件添加电机参数实时曲线显示功能。用户可以在数值显示和曲线显示两种模式之间切换。曲线模式使用 **QtCharts** 模块绘制四个参数（速度、位置、扭矩、电压）的实时折线图，采用2x2网格布局，每个曲线独立自动缩放Y轴。

## Architecture

```
┌─────────────────────────────────────────────────────────────┐
│                   ParameterDisplayPanel                      │
│  ┌─────────────────────────────────────────────────────────┐│
│  │                    Header Bar                            ││
│  │  [L] ⚙️ 电机 1  实时监控  [📊数值] [点动] [●]           ││
│  └─────────────────────────────────────────────────────────┘│
│  ┌─────────────────────────────────────────────────────────┐│
│  │              Content Area (switchable)                   ││
│  │  ┌─────────────────┐  ┌─────────────────┐               ││
│  │  │ Value Display   │  │ Curve Display   │               ││
│  │  │ (existing)      │  │ (new component) │               ││
│  │  │                 │  │                 │               ││
│  │  │ visible when    │  │ visible when    │               ││
│  │  │ showCurve=false │  │ showCurve=true  │               ││
│  │  └─────────────────┘  └─────────────────┘               ││
│  └─────────────────────────────────────────────────────────┘│
└─────────────────────────────────────────────────────────────┘

┌─────────────────────────────────────────────────────────────┐
│                  MotorCurveDisplay (new)                     │
│  ┌──────────────────────┬──────────────────────┐            │
│  │   ParameterChart     │   ParameterChart     │            │
│  │   (速度/RPM)         │   (位置/度)          │            │
│  │   color: #3498db     │   color: #ffc107     │            │
│  ├──────────────────────┼──────────────────────┤            │
│  │   ParameterChart     │   ParameterChart     │            │
│  │   (扭矩/Nm)          │   (电压/V)           │            │
│  │   color: #28a745     │   color: #dc3545     │            │
│  └──────────────────────┴──────────────────────┘            │
└─────────────────────────────────────────────────────────────┘
```

## Project Configuration

需要在 `RemoteControlSystem_V2.pro` 中添加 QtCharts 模块：

```qmake
QT += charts
```

## Components and Interfaces

### 1. MotorCurveDisplay.qml (新组件)

主曲线显示容器，管理四个参数曲线的2x2网格布局和数据更新。

```qml
import QtCharts 2.15

// 属性
property var motorState: ({})           // 电机状态对象
property int motorId: -1                // 当前电机ID
property int historyDuration: 30        // 历史数据时长(秒)
property int updateInterval: 100        // 更新间隔(毫秒)
property bool isConnected: false        // 电机连接状态

// 内部数据缓冲（每个参数独立的数据点数组）
property var speedData: []              // [{x: timestamp, y: value}, ...]
property var positionData: []
property var torqueData: []
property var voltageData: []

// 方法
function addDataPoint()                 // 从 motorState 读取并添加数据点
function clearAllData()                 // 清空所有历史数据
function trimOldData(dataArray)         // 移除超过30秒的旧数据
```

### 2. ParameterChart.qml (新组件)

单个参数的图表组件，封装 QtCharts 的 ChartView + LineSeries。

```qml
import QtCharts 2.15

// 属性
property string paramName: ""           // 参数名称 "速度"
property string unit: ""                // 单位 "RPM"
property color lineColor: "#3498db"     // 曲线颜色
property real currentValue: 0           // 当前值（显示在标题）
property bool isConnected: true         // 是否连接
property int maxPoints: 300             // 最大数据点数 (30秒 * 10点/秒)

// 内部组件
ChartView {
    antialiasing: true
    legend.visible: false
    
    LineSeries {
        id: lineSeries
        color: lineColor
        width: 2
    }
    
    ValueAxis {
        id: axisX
        min: 0
        max: 30  // 30秒时间窗口
        tickCount: 4
        labelFormat: "%.0f"
    }
    
    ValueAxis {
        id: axisY
        // 自动缩放
    }
}

// 方法
function appendPoint(x, y)              // 添加数据点到 LineSeries
function updateYAxisRange()             // 根据数据自动调整Y轴范围
function clear()                        // 清空曲线数据
```

### 3. ParameterDisplayPanel.qml (修改)

在现有组件中添加曲线显示区域，与数值显示互斥。

```qml
// 现有属性
property bool showCurve: false          // 已存在

// 修改：电机参数显示区域添加曲线视图
Rectangle {
    visible: controlType === "motor" && !showCurve
    // ... 现有数值显示代码
}

// 新增：曲线显示区域
MotorCurveDisplay {
    visible: controlType === "motor" && showCurve
    motorState: root.motorState
    motorId: parseInt(root.controlId)
    isConnected: motorState.isConnected || false
}
```

## Data Models

### DataPoint 结构
```javascript
{
    x: Number,    // 相对时间(秒)，从0开始
    y: Number     // 数值
}
```

### ChartConfig 结构
```javascript
// 四个参数的配置
const chartConfigs = [
    { paramName: "速度", unit: "RPM", color: "#3498db", row: 0, col: 0 },
    { paramName: "位置", unit: "度",  color: "#ffc107", row: 0, col: 1 },
    { paramName: "扭矩", unit: "Nm",  color: "#28a745", row: 1, col: 0 },
    { paramName: "电压", unit: "V",   color: "#dc3545", row: 1, col: 1 }
]
```

### Y轴范围计算
```javascript
function calculateYRange(lineSeries) {
    if (lineSeries.count === 0) {
        return { min: 0, max: 100 }
    }
    
    var min = Number.MAX_VALUE
    var max = Number.MIN_VALUE
    for (var i = 0; i < lineSeries.count; i++) {
        var point = lineSeries.at(i)
        if (point.y < min) min = point.y
        if (point.y > max) max = point.y
    }
    
    // 如果所有值相同，使用默认范围
    if (min === max) {
        return { min: min - 10, max: max + 10 }
    }
    
    // 添加10%边距
    var range = max - min
    var padding = range * 0.1
    return { 
        min: min - padding, 
        max: max + padding 
    }
}
```

## Correctness Properties

*A property is a characteristic or behavior that should hold true across all valid executions of a system-essentially, a formal statement about what the system should do. Properties serve as the bridge between human-readable specifications and machine-verifiable correctness guarantees.*

### Property 1: Toggle mode round-trip
*For any* ParameterDisplayPanel in motor mode, clicking the curve toggle button twice SHALL return the display to its original mode (showCurve value unchanged after two clicks).
**Validates: Requirements 1.1, 1.2**

### Property 2: Data buffer size constraint
*For any* sequence of data points added to the curve display, the LineSeries SHALL never contain points with x-values spanning more than 30 seconds.
**Validates: Requirements 2.3**

### Property 3: Y-axis auto-scale calculation
*For any* non-empty LineSeries with varying values, the calculated Y-axis range SHALL include all data points with exactly 10% padding on both ends (minY = dataMin - 0.1*range, maxY = dataMax + 0.1*range).
**Validates: Requirements 4.1**

### Property 4: Context change clears buffer
*For any* change in motor ID or control type, all LineSeries SHALL be cleared (count becomes 0).
**Validates: Requirements 5.1, 5.3**

## Error Handling

| 场景 | 处理方式 |
|------|----------|
| 电机未连接 | 显示"未连接"提示，曲线显示为零值平线 |
| 数据为空 | 使用默认Y轴范围(0-100)，不绘制曲线 |
| 数据全部相同 | Y轴范围设为 value±10 |
| motorState 为 null | 不更新曲线，保持上一状态 |
| QtCharts 模块未加载 | 显示错误提示，建议检查项目配置 |

## Testing Strategy

### 单元测试
使用 QML TestCase 框架测试：
- Y轴范围计算函数的正确性
- 数据缓冲区的添加和清理逻辑
- 模式切换状态变化

### 属性测试
使用 fast-check 库进行属性测试：
- 生成随机数据序列验证缓冲区大小约束
- 生成随机数值验证Y轴计算公式
- 生成随机切换序列验证状态一致性

测试配置：每个属性测试运行最少100次迭代。

测试标注格式：`**Feature: motor-curve-display, Property {number}: {property_text}**`
