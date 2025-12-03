# Implementation Plan

## Settings UI Migration - 参数设置界面重构

- [x] 1. 创建可复用组件
  - [x] 1.1 创建 SettingsCard 组件
    - 创建 `resources/qml/components/settings/SettingsCard.qml`
    - 实现卡片容器，包含标题、图标、内容槽位
    - 支持自定义高度或自动填充
    - _Requirements: 5.1_
  - [x] 1.2 创建 FormField 组件
    - 创建 `resources/qml/components/settings/FormField.qml`
    - 实现标签+输入控件的水平布局
    - 支持不同类型输入（TextField、ComboBox、SpinBox、Switch）
    - _Requirements: 5.3_
  - [x] 1.3 创建 ActionButton 组件
    - 创建 `resources/qml/components/settings/ActionButton.qml`
    - 实现统一样式的按钮（支持 primary、success、danger、secondary 类型）
    - 支持填满宽度模式
    - _Requirements: 5.4_
  - [x] 1.4 创建 SettingsTable 组件
    - 创建 `resources/qml/components/settings/SettingsTable.qml`
    - 实现固定表头+可滚动数据区的表格
    - 支持可编辑单元格
    - 支持列宽按比例分配
    - _Requirements: 5.2_

- [x] 2. 重构 SettingsPage 主框架
  - [x] 2.1 重构主布局结构
    - 更新 `resources/qml/views/settings/SettingsPage.qml`
    - 实现 220px 固定宽度导航栏 + 自适应内容区
    - 实现 60px 顶部标题栏
    - _Requirements: 1.1, 1.2, 1.3_
  - [x] 2.2 实现导航切换功能
    - 使用 ListModel 管理导航项
    - 使用 StackLayout 切换内容面板
    - _Requirements: 1.4, 1.5_

- [x] 3. 重构 GeneralSettings 通用设置界面
  - [x] 3.1 实现顶部行布局
    - 更新 `resources/qml/views/settings/GeneralSettings.qml`
    - 串口设置卡片（50%宽度，140px高度）
    - 路径设置卡片（50%宽度，140px高度）
    - _Requirements: 2.1, 2.4, 2.5_
  - [x] 3.2 实现手柄设置卡片
    - 状态栏+参数栏+按钮映射表格
    - 支持左右手柄切换
    - _Requirements: 2.6_
  - [x] 3.3 实现操作按钮行
    - 三个按钮平均分配宽度
    - _Requirements: 2.7_

- [x] 4. 重构 ManualSettings 手动模式设置界面
  - [x] 4.1 实现电机参数表格卡片
    - 更新 `resources/qml/views/settings/ManualSettings.qml`
    - 占据 55% 高度
    - _Requirements: 3.1, 3.4, 3.6_
  - [x] 4.2 实现油缸参数表格卡片
    - 占据 45% 高度
    - _Requirements: 3.1, 3.5, 3.6_
  - [x] 4.3 实现表格内部滚动
    - 表头固定，数据区滚动
    - _Requirements: 3.2, 3.8_
  - [x] 4.4 实现操作按钮行
    - 三个按钮平均分配宽度
    - _Requirements: 3.7_

- [x] 5. 实现状态管理
  - [x] 5.1 实现未保存更改追踪
    - hasUnsavedChanges 属性
    - _Requirements: 6.1_
  - [x] 5.2 实现按钮状态联动
    - _Requirements: 6.2_
  - [x] 5.3 实现保存和重置功能
    - _Requirements: 6.3, 6.4, 6.5_

- [x] 6. 应用视觉规范
  - [x] 6.1 统一颜色和字体
    - _Requirements: 7.1, 7.2_
  - [x] 6.2 统一间距和圆角
    - _Requirements: 7.3, 7.4_

- [x] 7. Checkpoint
  - 确保所有测试通过，如有问题请询问用户

- [x] 8. 集成测试和验证
  - [x] 8.1 验证布局正确性
    - _Requirements: 2.2, 3.2_
  - [x] 8.2 验证功能完整性
    - _Requirements: 1.4, 6.3, 6.4_

- [x] 9. Final Checkpoint
  - 确保所有测试通过，如有问题请询问用户
