# Implementation Plan

- [x] 1. 修改电机表格表头文字居中
  - 修改 ManualSettings.qml 中电机表格表头的所有 Text 元素
  - 为每个表头 Text 添加 `horizontalAlignment: Text.AlignHCenter`
  - _Requirements: 1.1_

- [x] 2. 修改油缸表格表头文字居中
  - 修改 ManualSettings.qml 中油缸表格表头的所有 Text 元素
  - 为每个表头 Text 添加 `horizontalAlignment: Text.AlignHCenter`
  - _Requirements: 1.2_

- [x] 3. 实现电机表格数据行高度自适应
  - [x] 3.1 添加行高计算属性
    - 在 motorCard 中添加 `maxVisibleRows: 6` 属性
    - 添加 `dataAreaHeight` 计算属性（卡片高度减去表头和标题高度）
    - 添加 `calculatedRowHeight` 计算属性：`dataAreaHeight / min(motorCount, 6)`
    - _Requirements: 2.1, 2.3_
  - [x] 3.2 应用计算的行高到 ListView delegate
    - 修改 motorListView delegate 的 height 使用 `calculatedRowHeight`
    - 确保 ScrollBar 在行数超过6时显示
    - _Requirements: 2.1, 2.3_

- [x] 4. 实现油缸表格数据行高度自适应
  - [x] 4.1 添加行高计算属性
    - 在 cylinderCard 中添加 `maxVisibleRows: 6` 属性
    - 添加 `dataAreaHeight` 计算属性
    - 添加 `calculatedRowHeight` 计算属性
    - _Requirements: 2.2, 2.4_
  - [x] 4.2 应用计算的行高到 ListView delegate
    - 修改 cylinderListView delegate 的 height 使用 `calculatedRowHeight`
    - 确保 ScrollBar 在行数超过6时显示
    - _Requirements: 2.2, 2.4_

- [x] 5. 统一电机卡片添加/删除按钮样式
  - 修改电机卡片 headerActions 中的添加按钮：`width: 80`, `height: 32`, `buttonType: "success"`
  - 修改电机卡片 headerActions 中的删除按钮：`width: 80`, `height: 32`, `buttonType: "danger"`
  - _Requirements: 3.1, 3.2, 3.5, 3.6_

- [x] 6. 统一油缸卡片添加/删除按钮样式
  - 修改油缸卡片 headerActions 中的添加按钮：`width: 80`, `height: 32`, `buttonType: "success"`
  - 修改油缸卡片 headerActions 中的删除按钮：`width: 80`, `height: 32`, `buttonType: "danger"`
  - _Requirements: 3.3, 3.4, 3.5, 3.6_

- [x] 7. 调整电机和油缸卡片高度为各占50%
  - 修改 motorCard 的 `Layout.preferredHeight` 为可用高度的 50%
  - 修改 cylinderCard 的 `Layout.preferredHeight` 为可用高度的 50%
  - 确保两个卡片使用相同的高度计算公式
  - _Requirements: 4.1, 4.2_

- [x] 8. 验证配置参数正确显示
  - [x] 8.1 验证电机参数绑定
    - 确认 motorConfigs 数据正确绑定到 ListView model
    - 验证 name, device_id, control_mode, 控制值, max_speed, min_speed, max_position, min_position, max_torque, max_temperature 字段正确显示
    - _Requirements: 5.1, 5.2, 5.3, 5.4, 5.5_
  - [x] 8.2 验证油缸参数绑定
    - 确认 cylinderConfigs 数据正确绑定到 ListView model
    - 验证 id(name), device_id, has_position_sensor, max_position, min_position 字段正确显示
    - _Requirements: 5.6_

- [ ]* 9. 编写属性测试
  - [ ]* 9.1 编写行高计算属性测试
    - **Property 1: Row height calculation for tables with 6 or fewer rows**
    - **Property 2: Row height capping for tables with more than 6 rows**
    - **Validates: Requirements 2.1, 2.2, 2.3, 2.4**
  - [ ]* 9.2 编写数据绑定属性测试
    - **Property 3: Motor configuration data binding consistency**
    - **Property 4: Cylinder configuration data binding consistency**
    - **Validates: Requirements 5.1, 5.2, 5.3, 5.4, 5.5, 5.6**

- [x] 10. Final Checkpoint - 确保所有修改正确
  - Ensure all tests pass, ask the user if questions arise.
