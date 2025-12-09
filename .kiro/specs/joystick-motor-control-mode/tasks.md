# Implementation Plan

## 手柄状态初始化修复

- [x] 1. 修复 GeneralSettings.qml 手柄状态显示
  - [x] 1.1 添加响应式属性和信号连接
    - 添加 `leftJoystickConnected` 和 `rightJoystickConnected` 属性
    - 添加 `Connections` 监听 `joysticksViewModel` 的 `onDeviceStatesChanged` 和 `onJoystickStatesChanged` 信号
    - 在 `Component.onCompleted` 中初始化手柄状态
    - _Requirements: 1.1, 1.2, 1.4, 1.5_
  - [x] 1.2 更新手柄状态显示绑定
    - 将左手柄状态文本绑定到 `root.leftJoystickConnected`
    - 将右手柄状态文本绑定到 `root.rightJoystickConnected`
    - _Requirements: 1.2, 1.3_

## 电机控制模式术语更新

- [x] 2. 更新 ManualSettings.qml 控制模式显示
  - [x] 2.1 修改控制模式下拉框文字
    - 将 `model: ["速度", "位置", "力矩"]` 改为 `model: ["点动", "长动", "力矩"]`
    - _Requirements: 2.1_
  - [x] 2.2 修改 getControlModeText 辅助函数
    - 更新返回值：0→"点动"，1→"长动"，2→"力矩"
    - _Requirements: 2.1_

## 操作界面临时控制模式切换

- [x] 3. 扩展 MotorsViewModel 支持临时控制模式
  - [x] 3.1 添加临时控制模式存储和方法
    - 添加 `m_temporaryControlModes` QMap 成员变量
    - 实现 `getCurrentControlMode(int motorId)` 方法
    - 实现 `setCurrentControlMode(int motorId, int mode)` 方法
    - 实现 `resetAllControlModes()` 方法
    - 添加 `controlModeChanged(int motorId, int mode)` 信号
    - _Requirements: 4.1, 4.3, 4.4_
  - [ ]* 3.2 Write property test for control mode separation
    - **Property 5: 临时控制模式与配置模式分离**
    - **Validates: Requirements 4.4**
  - [ ]* 3.3 Write property test for initial mode sync
    - **Property 7: 初始化时模式同步**
    - **Validates: Requirements 4.3**

- [x] 4. 修改 ParameterDisplayPanel.qml 添加控制模式切换按钮
  - [x] 4.1 添加控制模式切换按钮
    - 在曲线/数值切换按钮旁边添加控制模式按钮
    - 显示当前模式文字（点动/长动/力矩）
    - 点击时循环切换模式
    - _Requirements: 3.1, 3.2, 3.3_
  - [x] 4.2 添加 getModeText 辅助函数
    - 实现模式值到显示文字的映射
    - _Requirements: 2.1_
  - [ ]* 4.3 Write property test for mode cycle
    - **Property 3: 控制模式循环切换**
    - **Validates: Requirements 3.3**

- [x] 5. 修改 ManualModeViewModel 使用临时控制模式
  - [x] 5.1 更新电机控制命令发送逻辑
    - 从 `MotorsViewModel.getCurrentControlMode()` 获取当前模式
    - 使用临时模式而非配置模式发送控制命令
    - _Requirements: 3.4, 4.2_
  - [ ]* 5.2 Write property test for command mode usage
    - **Property 6: 控制命令使用临时模式**
    - **Validates: Requirements 4.2**

- [x] 6. 添加登出时重置临时控制模式
  - [x] 6.1 在 ViewModelFactory.cleanupViewModels 中重置
    - 调用 `MotorsViewModel.resetAllControlModes()` 重置所有临时模式
    - _Requirements: 3.7_

- [x] 7. Checkpoint - 确保所有测试通过
  - Ensure all tests pass, ask the user if questions arise.
