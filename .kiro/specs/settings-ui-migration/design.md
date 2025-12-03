# Design Document: Settings UI Migration

## Overview

本设计文档描述参数设置界面(SettingsPage)的重构方案。目标是创建一个布局合理、视觉美观、支持扩展的设置界面系统。

**设计目标：**
1. 清晰的视觉层次和信息分组
2. 合理的空间利用，一页显示完全
3. 统一的视觉风格和交互模式
4. 易于扩展的组件化架构

## Architecture

### 整体架构

```
┌─────────────────────────────────────────────────────────────────────────────┐
│                              SettingsPage (1920x1050)                        │
├─────────────────────────────────────────────────────────────────────────────┤
│ ┌─────────────────────────────────────────────────────────────────────────┐ │
│ │                         Header Bar (60px)                                │ │
│ │  [← 返回]              参数设置                                          │ │
│ └─────────────────────────────────────────────────────────────────────────┘ │
├──────────────┬──────────────────────────────────────────────────────────────┤
│              │                                                              │
│  Navigation  │                    Content Area                              │
│   (220px)    │                   (1700x990px)                               │
│              │                                                              │
│ ┌──────────┐ │  ┌────────────────────────────────────────────────────────┐  │
│ │ ⚙️ 通用  │ │  │                                                        │  │
│ │   设置   │ │  │              GeneralSettings                           │  │
│ ├──────────┤ │  │                   or                                   │  │
│ │ 🔧 手动  │ │  │              ManualSettings                            │  │
│ │ 模式设置 │ │  │                   or                                   │  │
│ ├──────────┤ │  │              [Future Settings]                         │  │
│ │ [扩展]   │ │  │                                                        │  │
│ │          │ │  └────────────────────────────────────────────────────────┘  │
│ └──────────┘ │                                                              │
└──────────────┴──────────────────────────────────────────────────────────────┘
```

### 组件层次结构

```
SettingsPage.qml
├── SettingsHeader.qml          # 顶部标题栏组件
├── SettingsNavigation.qml      # 左侧导航栏组件
└── Content Area (StackLayout)
    ├── GeneralSettings.qml     # 通用设置界面
    ├── ManualSettings.qml      # 手动模式设置界面
    └── [Future Settings].qml   # 未来扩展的设置界面

Shared Components (resources/qml/components/settings/)
├── SettingsCard.qml            # 设置卡片容器
├── SettingsTable.qml           # 可编辑表格组件
├── FormField.qml               # 表单字段组件
└── ActionButton.qml            # 操作按钮组件
```

## Components and Interfaces

### 1. SettingsPage 主框架

**职责：** 管理导航状态和内容切换

**属性：**
- `currentIndex: int` - 当前选中的设置项索引
- `hasUnsavedChanges: bool` - 是否有未保存的更改

**信号：**
- `backRequested()` - 请求返回上一页

### 2. GeneralSettings 通用设置界面

**布局方案分析：**

考虑到内容量的差异，采用**一列布局**更合理：
- 串口设置 + 路径设置内容较少，放在顶部一行并排
- 手柄设置内容较多（参数+12行按钮映射表），占据剩余大部分空间
- 底部固定操作按钮栏

**布局设计 (1700x990px 可用空间)：**

```
┌────────────────────────────────────────────────────────────────────────────┐
│                          GeneralSettings                                    │
│  padding: 16px                                                             │
├────────────────────────────────────────────────────────────────────────────┤
│ ┌─────────────────────────────────┐ ┌────────────────────────────────────┐ │
│ │      🔌 串口设置 (140px)        │ │       📁 路径设置 (140px)          │ │
│ │         50% width               │ │          50% width                 │ │
│ │                                 │ │                                    │ │
│ │  串口:   [__________▼]  [刷新]  │ │  模型路径:  [________________][...]│ │
│ │  波特率: [____▼]  数据位: [_▼]  │ │  录制路径:  [________________][...]│ │
│ │  停止位: [____▼]  校验:   [_▼]  │ │  配置路径:  [________________][...]│ │
│ └─────────────────────────────────┘ └────────────────────────────────────┘ │
│  gap: 16px                                                                 │
├────────────────────────────────────────────────────────────────────────────┤
│ ┌────────────────────────────────────────────────────────────────────────┐ │
│ │                      🎮 手柄设置 (填满剩余高度 ~736px)                  │ │
│ │                                                                        │ │
│ │  ┌─────────────────────────────────────────────────────────────────┐   │ │
│ │  │ 启用:[开关] 左手柄:●连接 右手柄:○断开 配置:[左手柄▼] [刷新]    │   │ │
│ │  └─────────────────────────────────────────────────────────────────┘   │ │
│ │  ┌─────────────────────────────────────────────────────────────────┐   │ │
│ │  │ 死区: [0.10]   长按时间: [500]ms   需要长按: [  ]                │   │ │
│ │  └─────────────────────────────────────────────────────────────────┘   │ │
│ │  ─────────────────────────────────────────────────────────────────────  │ │
│ │  按钮映射 (当前: 左手柄)                                               │ │
│ │  ┌────────┬────────────┬────────┬──────────┬────────┐                  │ │
│ │  │  按钮  │  控制对象  │   轴   │   动作   │ 固定值 │  (表头 36px)     │ │
│ │  ├────────┼────────────┼────────┼──────────┼────────┤                  │ │
│ │  │   B0   │  [电机1▼]  │  [X▼]  │  [正转▼] │  [☑]   │  (行高 40px)     │ │
│ │  │   B1   │  [电机2▼]  │  [Y▼]  │  [反转▼] │  [☑]   │                  │ │
│ │  │   B2   │  [油缸1▼]  │  [无▼] │  [伸出▼] │  [☑]   │                  │ │
│ │  │  ...   │    ...     │  ...   │   ...    │  ...   │                  │ │
│ │  │  B11   │  [油缸6▼]  │  [无▼] │  [缩回▼] │  [☑]   │                  │ │
│ │  └────────┴────────────┴────────┴──────────┴────────┘                  │ │
│ │                    (表格内部滚动，显示当前选中手柄的映射)               │ │
│ └────────────────────────────────────────────────────────────────────────┘ │
├────────────────────────────────────────────────────────────────────────────┤
│ │                        操作按钮行 (50px)                               │ │
│ │ ┌──────────────────┐ ┌──────────────────┐ ┌──────────────────┐         │ │
│ │ │   ↩ 恢复默认     │ │     ✓ 应用       │ │     💾 保存      │         │ │
│ │ │     (33%)        │ │     (33%)        │ │     (33%)        │         │ │
│ │ └──────────────────┘ └──────────────────┘ └──────────────────┘         │ │
└────────────────────────────────────────────────────────────────────────────┘
```

**操作按钮设计：**
- 三个按钮平均分配宽度，各占33%
- 按钮高度: 40px（留10px上下边距）
- 按钮间距: 12px
- 按钮颜色: 恢复默认(#6c757d灰色)、应用(#3498db蓝色)、保存(#28a745绿色)

**按钮说明：**
- **恢复默认**：重置为上次保存的配置值
- **应用**：将配置应用到运行时（不持久化）
- **保存**：将配置持久化到文件

**尺寸规划：**
- 总高度: 990px (1050 - 60 header)
- 内边距: 16px
- 可用高度: 958px

**高度分配：**
- 顶部行（串口+路径）: 140px
- 行间距: 16px
- 手柄设置卡片: 填满剩余 (958 - 140 - 16 - 50 - 16) = 736px
- 底部操作栏: 50px

**串口设置卡片内部布局（140px）：**
- 标题行: 32px
- 第1行（串口 + 刷新按钮）: 32px
- 第2行（波特率 + 数据位）: 32px
- 第3行（停止位 + 校验）: 32px
- 内边距: 12px × 2 = 24px
- 总计: 32 + 32 × 3 + 12 = 140px

**路径设置卡片内部布局（140px）：**
- 标题行: 32px
- 第1行（模型路径）: 32px
- 第2行（录制路径）: 32px
- 第3行（配置路径）: 32px
- 内边距: 12px × 2 = 24px
- 总计: 32 + 32 × 3 + 12 = 140px

**顶部行宽度分配：**
- 串口设置卡片: 50% - 8px = ~830px
- 路径设置卡片: 50% - 8px = ~830px
- 卡片间距: 16px

**手柄设置卡片内部布局（736px）：**
- 状态栏（启用开关+连接状态+配置选择+刷新）: 40px
- 参数栏（死区+长按时间+需要长按）: 40px
- 分隔线+标题: 24px
- 表格区域: 736 - 40 - 40 - 24 - 24(padding) = 608px
- 表头: 36px
- 数据行区域: 608 - 36 = 572px
- 可显示行数: 572 / 40 ≈ 14行，超出部分内部滚动

**手柄切换功能：**
- 状态栏中使用下拉框（ComboBox）选择配置的手柄
- 选项: "左手柄" / "右手柄"
- 切换时表格数据自动更新为对应手柄的按钮映射
- 参数设置（死区、长按时间）对两个手柄独立配置

### 3. ManualSettings 手动模式设置界面

**布局设计 (1700x990px 可用空间)：**

```
┌────────────────────────────────────────────────────────────────────────────┐
│                          ManualSettings                                     │
│  padding: 16px                                                             │
├────────────────────────────────────────────────────────────────────────────┤
│ ┌────────────────────────────────────────────────────────────────────────┐ │
│ │                    ⚙️ 电机参数设置 (55% ≈ 500px)                        │ │
│ │  标题栏: ⚙️ 电机参数设置 ─────────────────────  [+ 添加] [- 删除]      │ │
│ │  ┌──────┬──────┬──────┬──────┬──────┬──────┬──────┬──────┬──────┬────┐ │ │
│ │  │ 名称 │设备ID│控制  │控制值│最大  │最小  │最大  │最小  │最大  │最大│ │ │
│ │  │      │      │模式  │      │速度  │速度  │位置  │位置  │力矩  │温度│ │ │
│ │  ├──────┼──────┼──────┼──────┼──────┼──────┼──────┼──────┼──────┼────┤ │ │
│ │  │[____]│[___] │[__▼] │[___] │[___] │[___] │[___] │[___] │[___] │[__]│ │ │
│ │  │[____]│[___] │[__▼] │[___] │[___] │[___] │[___] │[___] │[___] │[__]│ │ │
│ │  │ ...  │ ...  │ ...  │ ...  │ ...  │ ...  │ ...  │ ...  │ ...  │... │ │ │
│ │  └──────┴──────┴──────┴──────┴──────┴──────┴──────┴──────┴──────┴────┘ │ │
│ │                    (表格数据区内部滚动，表头固定)                       │ │
│ └────────────────────────────────────────────────────────────────────────┘ │
│  gap: 12px                                                                 │
│ ┌────────────────────────────────────────────────────────────────────────┐ │
│ │                    🛢️ 油缸参数设置 (45% ≈ 408px)                        │ │
│ │  标题栏: 🛢️ 油缸参数设置 ─────────────────────  [+ 添加] [- 删除]      │ │
│ │  ┌──────────┬──────────┬──────────┬──────────┬──────────┐              │ │
│ │  │   名称   │  设备ID  │位移传感器│  最大位置 │  最小位置 │              │ │
│ │  ├──────────┼──────────┼──────────┼──────────┼──────────┤              │ │
│ │  │ [______] │  [____]  │   [ ]    │  [_____] │  [_____] │              │ │
│ │  │ [______] │  [____]  │   [ ]    │  [_____] │  [_____] │              │ │
│ │  │   ...    │   ...    │   ...    │   ...    │   ...    │              │ │
│ │  └──────────┴──────────┴──────────┴──────────┴──────────┘              │ │
│ │                    (表格数据区内部滚动，表头固定)                       │ │
│ └────────────────────────────────────────────────────────────────────────┘ │
├────────────────────────────────────────────────────────────────────────────┤
│ │                        操作按钮行 (50px)                               │ │
│ │ ┌──────────────────┐ ┌──────────────────┐ ┌──────────────────┐         │ │
│ │ │   ↩ 恢复默认     │ │     ✓ 应用       │ │     💾 保存      │         │ │
│ │ │     (33%)        │ │     (33%)        │ │     (33%)        │         │ │
│ │ └──────────────────┘ └──────────────────┘ └──────────────────┘         │ │
└────────────────────────────────────────────────────────────────────────────┘
```

**尺寸规划：**
- 总高度: 990px
- 内边距: 16px
- 可用高度: 958px
- 底部操作栏: 50px
- 表格区域高度: 908px - 12px(间距) = 896px
- 电机表格卡片: 55% ≈ 493px
- 油缸表格卡片: 45% ≈ 403px

**电机表格卡片内部布局：**
- 标题栏（含添加/删除按钮）: 40px
- 表头: 36px
- 数据区: 493 - 40 - 36 - 24(padding) = 393px
- 可显示行数: 393 / 40 ≈ 9行，超出部分内部滚动

**油缸表格卡片内部布局：**
- 标题栏（含添加/删除按钮）: 40px
- 表头: 36px
- 数据区: 403 - 40 - 36 - 24(padding) = 303px
- 可显示行数: 303 / 40 ≈ 7行，超出部分内部滚动

**表格列宽比例（电机表格）：**
| 列名 | 比例 | 最小宽度 |
|------|------|----------|
| 名称 | 12% | 80px |
| 设备ID | 8% | 60px |
| 控制模式 | 10% | 70px |
| 控制值 | 10% | 70px |
| 最大速度 | 10% | 70px |
| 最小速度 | 10% | 70px |
| 最大位置 | 10% | 70px |
| 最小位置 | 10% | 70px |
| 最大力矩 | 10% | 70px |
| 最大温度 | 10% | 70px |

**表格列宽比例（油缸表格）：**
| 列名 | 比例 | 最小宽度 |
|------|------|----------|
| 名称 | 25% | 120px |
| 设备ID | 15% | 80px |
| 位移传感器 | 20% | 100px |
| 最大位置 | 20% | 100px |
| 最小位置 | 20% | 100px |

**滚动行为：**
- 表头始终固定可见
- 仅数据行区域支持垂直滚动
- 使用 ListView 的 clip: true 实现

## Data Models

### 设置状态模型

```javascript
// SettingsPage 状态
{
    currentIndex: 0,           // 当前选中的导航项
    hasUnsavedChanges: false   // 是否有未保存更改
}

// GeneralSettings 状态
{
    // 串口配置
    serialConfig: {
        portName: "",
        baudRate: 115200,
        dataBits: 8,
        stopBits: 1,
        parity: "None"
    },
    // 路径配置
    pathConfig: {
        modelPath: "",
        recordingPath: ""
    },
    // 手柄配置
    joystickConfig: {
        enabled: true,
        deadzone: 0.1,
        longPressTime: 500,
        requireLongPress: false,
        buttonMappings: []
    }
}

// ManualSettings 状态
{
    selectedMotorIndex: -1,
    selectedCylinderIndex: -1,
    motorConfigs: [],      // 从 deviceConfigViewModel.motorConfigs 获取
    cylinderConfigs: []    // 从 deviceConfigViewModel.cylinderConfigs 获取
}
```

## Correctness Properties

*A property is a characteristic or behavior that should hold true across all valid executions of a system-essentially, a formal statement about what the system should do. Properties serve as the bridge between human-readable specifications and machine-verifiable correctness guarantees.*

### Property 1: Content area fills remaining space
*For any* window width W greater than minimum (1024px), the content area width SHALL equal W - navigation width (220px)
**Validates: Requirements 1.2**

### Property 2: Navigation selection updates content
*For any* navigation item click at index N, the StackLayout currentIndex SHALL equal N
**Validates: Requirements 1.4**

### Property 3: GeneralSettings top row card proportions
*For any* content area width W, the serial settings card width and path settings card width SHALL each be approximately 0.5 * W (within 5% tolerance)
**Validates: Requirements 2.1**

### Property 4: GeneralSettings fills available height
*For any* GeneralSettings instance, its height SHALL equal its parent container height
**Validates: Requirements 2.3**

### Property 5: ManualSettings row proportions
*For any* content area height H (minus footer), the motor section height SHALL be approximately 0.55 * H and cylinder section height SHALL be approximately 0.45 * H (within 5% tolerance)
**Validates: Requirements 3.1**

### Property 6: ManualSettings fills available space
*For any* ManualSettings instance, its width and height SHALL equal its parent container dimensions
**Validates: Requirements 3.3**

### Property 7: Table columns maintain proportions on resize
*For any* table width change from W1 to W2, each column width SHALL scale by the same ratio W2/W1
**Validates: Requirements 4.2**

### Property 8: Card sections maintain proportions on resize
*For any* resize event, the ratio of serial settings card width to path settings card width in GeneralSettings top row SHALL remain approximately 50:50
**Validates: Requirements 4.3**

### Property 9: Modification sets unsaved flag
*For any* setting value modification, hasUnsavedChanges SHALL become true
**Validates: Requirements 6.1**

### Property 10: Save clears unsaved flag
*For any* successful save operation, hasUnsavedChanges SHALL become false
**Validates: Requirements 6.3**

### Property 11: Reset restores values and clears flag
*For any* reset operation, all settings SHALL return to last saved values AND hasUnsavedChanges SHALL become false
**Validates: Requirements 6.4**

## Error Handling

### 配置加载错误
- 当 ViewModel 不可用时，显示占位符文本
- 当配置加载失败时，使用默认值

### 保存错误
- 保存失败时保持 hasUnsavedChanges 为 true
- 通过 ErrorManager 显示错误通知

### 输入验证
- 数值输入使用 SpinBox 限制范围
- 路径输入允许手动输入或通过文件对话框选择

## Testing Strategy

### 单元测试
- 测试布局计算逻辑（列宽、行高比例）
- 测试状态管理（hasUnsavedChanges 标志）
- 测试导航切换逻辑

### 属性测试
- 使用 Qt Test 框架
- 测试布局比例在不同窗口尺寸下的正确性
- 测试状态变更的一致性

### 视觉测试
- 在 1920x1080 分辨率下验证一页显示完全
- 在 1024x768 最小分辨率下验证可用性
- 验证颜色、字体、间距符合规范

## Visual Design Specification

### 颜色规范

| 用途 | 颜色值 | 说明 |
|------|--------|------|
| 导航背景 | #3d566e | 深蓝灰色 |
| 导航选中 | #2c3e50 | 更深的蓝灰色 |
| 内容背景 | #ecf0f1 | 浅灰色 |
| 卡片背景 | #ffffff | 白色 |
| 卡片边框 | #dee2e6 | 浅灰边框 |
| 表头背景 | #e9ecef | 浅灰色 |
| 主色调 | #3498db | 蓝色 |
| 成功色 | #28a745 | 绿色 |
| 危险色 | #dc3545 | 红色 |
| 次要色 | #6c757d | 灰色 |
| 文字主色 | #2c3e50 | 深色 |
| 文字次色 | #495057 | 中灰色 |
| 文字辅助 | #6c757d | 浅灰色 |

### 字体规范

| 用途 | 大小 | 粗细 | 颜色 |
|------|------|------|------|
| 页面标题 | 20px | bold | white |
| 卡片标题 | 14px | bold | #2c3e50 |
| 表头文字 | 11px | bold | #495057 |
| 标签文字 | 12px | normal | #495057 |
| 输入文字 | 11px | normal | #212529 |
| 辅助文字 | 11px | normal | #6c757d |

### 间距规范

| 用途 | 数值 |
|------|------|
| 页面内边距 | 16px |
| 卡片内边距 | 12px |
| 卡片间距 | 12px |
| 元素间距 | 8px |
| 表格行高 | 36px |
| 表头行高 | 32px |
| 按钮高度 | 32px |
| 输入框高度 | 28px |

### 圆角规范

| 用途 | 数值 |
|------|------|
| 卡片圆角 | 6px |
| 按钮圆角 | 4px |
| 输入框圆角 | 3px |
| 状态指示器 | 4px (圆形) |

## File Structure

```
resources/qml/
├── components/
│   └── settings/
│       ├── SettingsCard.qml      # 设置卡片组件
│       ├── SettingsTable.qml     # 可编辑表格组件
│       ├── FormField.qml         # 表单字段组件
│       └── ActionButton.qml      # 操作按钮组件
└── views/
    └── settings/
        ├── SettingsPage.qml      # 主框架（重构）
        ├── GeneralSettings.qml   # 通用设置（重构）
        └── ManualSettings.qml    # 手动模式设置（重构）
```
