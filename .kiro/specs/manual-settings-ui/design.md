# Design Document: Manual Settings UI Improvements

## Overview

本设计文档描述手动模式设置界面（ManualSettings.qml）的UI改进方案。改进目标是提升界面的专业性和一致性，包括表头居中、数据行高度自适应、按钮样式统一、卡片高度均分以及正确显示配置参数。

## Architecture

### 现有架构

ManualSettings.qml 采用以下层次结构：
- `Rectangle` (root) - 根容器
  - `ColumnLayout` - 主布局
    - `SettingsCard` (motorCard) - 电机参数卡片
      - 表头 `Rectangle`
      - `ListView` (motorListView) - 电机数据列表
    - `SettingsCard` (cylinderCard) - 油缸参数卡片
      - 表头 `Rectangle`
      - `ListView` (cylinderListView) - 油缸数据列表
    - 底部操作按钮行

### 改进方案

1. **表头文字居中**: 修改所有表头 `Text` 元素的 `horizontalAlignment` 属性为 `Text.AlignHCenter`
2. **数据行高度自适应**: 计算公式 `rowHeight = dataAreaHeight / min(rowCount, 6)`
3. **按钮样式统一**: 使用 `ActionButton` 组件，设置 `width: 80`, `height: 32`
4. **卡片高度均分**: 两个卡片的 `Layout.preferredHeight` 设置为可用高度的 50%

```
┌─────────────────────────────────────────────────────────┐
│                    ManualSettings                        │
├─────────────────────────────────────────────────────────┤
│  ┌─────────────────────────────────────────────────┐   │
│  │ 电机参数设置                    [+ 添加] [- 删除] │   │
│  ├─────────────────────────────────────────────────┤   │
│  │    名称  │ 设备ID │ 控制模式 │ ... (居中对齐)    │   │
│  ├─────────────────────────────────────────────────┤   │
│  │  motor1 │   1    │   速度   │ ...              │   │  50%
│  │  motor2 │   2    │   速度   │ ...              │   │
│  │  ...    │  ...   │   ...    │ ...              │   │
│  └─────────────────────────────────────────────────┘   │
│  ┌─────────────────────────────────────────────────┐   │
│  │ 油缸参数设置                    [+ 添加] [- 删除] │   │
│  ├─────────────────────────────────────────────────┤   │
│  │    名称  │ 设备ID │ 位移传感器 │ ... (居中对齐)  │   │
│  ├─────────────────────────────────────────────────┤   │  50%
│  │ Cylinder_1│   1   │    是     │ ...             │   │
│  │ Cylinder_2│   2   │    是     │ ...             │   │
│  └─────────────────────────────────────────────────┘   │
│  ┌─────────────────────────────────────────────────┐   │
│  │        [保存]    [应用]    [重置]               │   │
│  └─────────────────────────────────────────────────┘   │
└─────────────────────────────────────────────────────────┘
```

## Components and Interfaces

### 1. 表头组件修改

**电机表头 RowLayout**:
```qml
RowLayout {
    anchors.fill: parent
    anchors.leftMargin: 10
    anchors.rightMargin: 10
    spacing: 4
    
    Text { 
        text: "名称"
        font.pixelSize: SettingsStyle.tableHeaderSize
        font.bold: SettingsStyle.tableHeaderBold
        color: SettingsStyle.textSecondary
        horizontalAlignment: Text.AlignHCenter  // 居中对齐
        Layout.preferredWidth: parent.width * 0.12
        Layout.alignment: Qt.AlignVCenter
    }
    // ... 其他表头项同样设置 horizontalAlignment: Text.AlignHCenter
}
```

**油缸表头 RowLayout**:
```qml
RowLayout {
    anchors.fill: parent
    anchors.leftMargin: 10
    anchors.rightMargin: 10
    spacing: 10
    
    Text { 
        text: "名称"
        font.pixelSize: SettingsStyle.labelSize
        font.bold: SettingsStyle.tableHeaderBold
        color: SettingsStyle.textSecondary
        horizontalAlignment: Text.AlignHCenter  // 居中对齐
        Layout.preferredWidth: parent.width * 0.25
        Layout.alignment: Qt.AlignVCenter
    }
    // ... 其他表头项同样设置 horizontalAlignment: Text.AlignHCenter
}
```

### 2. 数据行高度计算

**计算逻辑**:
```qml
property int maxVisibleRows: 6
property int motorCount: deviceConfigViewModel ? deviceConfigViewModel.motorCount : 0
property int dataAreaHeight: cardHeight - headerHeight - cardTitleHeight
property int calculatedRowHeight: {
    if (motorCount <= 0) return 40  // 默认高度
    var visibleRows = Math.min(motorCount, maxVisibleRows)
    return Math.max(36, dataAreaHeight / visibleRows)  // 最小36px
}
```

### 3. ActionButton 配置

**添加按钮**:
```qml
ActionButton {
    text: "+ 添加"
    buttonType: "success"  // 绿色 #28a745
    width: 80
    height: 32
    onClicked: { /* 添加逻辑 */ }
}
```

**删除按钮**:
```qml
ActionButton {
    text: "- 删除"
    buttonType: "danger"  // 红色 #dc3545
    width: 80
    height: 32
    enabled: selectedIndex >= 0
    onClicked: { /* 删除逻辑 */ }
}
```

### 4. 卡片高度分配

```qml
// 电机卡片
SettingsCard {
    id: motorCard
    Layout.fillWidth: true
    Layout.fillHeight: true
    Layout.preferredHeight: (parent.height - SettingsStyle.footerHeight - SettingsStyle.cardSpacing * 2) * 0.5
    // ...
}

// 油缸卡片
SettingsCard {
    id: cylinderCard
    Layout.fillWidth: true
    Layout.fillHeight: true
    Layout.preferredHeight: (parent.height - SettingsStyle.footerHeight - SettingsStyle.cardSpacing * 2) * 0.5
    // ...
}
```

## Data Models

### 电机配置数据结构 (来自 device_config.json)

```json
{
    "motors": {
        "motor1": {
            "id": "motor1",
            "device_id": 1,
            "control_mode": 0,
            "speed_value": 0,
            "position_value": 0,
            "torque_value": 0,
            "max_speed": 20,
            "min_speed": -20,
            "max_position": 1000,
            "min_position": -1000,
            "max_torque": 100,
            "max_temperature": 60
        }
    }
}
```

### 油缸配置数据结构 (来自 device_config.json)

```json
{
    "cylinders": {
        "cylinder1": {
            "id": "Cylinder_1",
            "device_id": 1,
            "has_position_sensor": true,
            "max_position": 150,
            "min_position": 0,
            "safety_margin": 5
        }
    }
}
```

### ViewModel 数据绑定

`deviceConfigViewModel` 提供以下属性和方法：
- `motorConfigs`: 电机配置数组，用于 ListView model
- `cylinderConfigs`: 油缸配置数组，用于 ListView model
- `motorCount`: 电机数量
- `cylinderCount`: 油缸数量
- `getMotorConfig(index)`: 获取指定索引的电机配置
- `getCylinderConfig(index)`: 获取指定索引的油缸配置

## Correctness Properties

*A property is a characteristic or behavior that should hold true across all valid executions of a system-essentially, a formal statement about what the system should do. Properties serve as the bridge between human-readable specifications and machine-verifiable correctness guarantees.*

### Property 1: Row height calculation for tables with 6 or fewer rows

*For any* table (motor or cylinder) with N rows where 1 ≤ N ≤ 6, the calculated row height should equal (available data area height) / N, ensuring rows evenly distribute the available space.

**Validates: Requirements 2.1, 2.2**

### Property 2: Row height capping for tables with more than 6 rows

*For any* table (motor or cylinder) with N rows where N > 6, the calculated row height should equal (available data area height) / 6, and vertical scrolling should be enabled.

**Validates: Requirements 2.3, 2.4**

### Property 3: Motor configuration data binding consistency

*For any* motor configuration in device_config.json, when displayed in the motor table, the displayed values (name, device_id, control_mode, control value based on mode, max_speed, min_speed, max_position, min_position, max_torque, max_temperature) should exactly match the corresponding values in the configuration file.

**Validates: Requirements 5.1, 5.2, 5.3, 5.4, 5.5**

### Property 4: Cylinder configuration data binding consistency

*For any* cylinder configuration in device_config.json, when displayed in the cylinder table, the displayed values (id as name, device_id, has_position_sensor, max_position, min_position) should exactly match the corresponding values in the configuration file.

**Validates: Requirements 5.6**

## Error Handling

1. **空数据处理**: 当 `deviceConfigViewModel` 为 null 或配置为空时，显示空表格，行高使用默认值 40px
2. **配置加载失败**: 如果配置文件读取失败，保持当前显示状态，不清空已有数据
3. **无效索引**: 删除操作时检查 `selectedIndex` 是否有效，无效时禁用删除按钮

## Testing Strategy

### 单元测试

1. **行高计算测试**: 验证不同行数下的行高计算结果
2. **数据绑定测试**: 验证 ViewModel 数据正确绑定到 UI 组件

### 属性测试 (Property-Based Testing)

使用 Qt Test 框架进行属性测试：

1. **Property 1 测试**: 生成 1-6 之间的随机行数，验证行高计算公式
2. **Property 2 测试**: 生成 7-20 之间的随机行数，验证行高固定为 availableHeight/6
3. **Property 3 测试**: 生成随机电机配置，验证 UI 显示与配置一致
4. **Property 4 测试**: 生成随机油缸配置，验证 UI 显示与配置一致

### 视觉验证

1. 表头文字居中对齐
2. 按钮颜色正确（添加绿色、删除红色）
3. 按钮尺寸一致（80x32）
4. 卡片高度各占 50%
