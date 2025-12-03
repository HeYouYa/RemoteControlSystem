# Implementation Plan

- [x] 1. 创建 DeviceConfigViewModel 基础结构
  - [x] 1.1 创建 src/viewmodels/configuration/DeviceConfigViewModel.h 头文件
    - 继承 BaseViewModel
    - 定义配置列表属性（motorConfigs、cylinderConfigs、joystickConfigs、cameraConfigs）
    - 定义配置读取方法（getMotorConfig、getCylinderConfig 等）
    - 定义配置修改方法（setMotorConfig、setCylinderConfig 等）
    - 定义保存和重载方法（saveConfig、reloadConfig、discardChanges）
    - _Requirements: 1.1, 2.1, 3.1, 4.1, 5.1, 6.1, 8.1_

  - [x] 1.2 创建 src/viewmodels/configuration/DeviceConfigViewModel.cpp 实现文件
    - 实现构造函数和析构函数
    - 实现依赖注入方法（setConfigurationManager、setEventBus）
    - 实现 initialize() 和 cleanup() 方法
    - _Requirements: 7.1, 8.1, 8.2_

- [x] 2. 实现配置加载功能
  - [x] 2.1 实现 loadConfigFromManager() 方法
    - 从 ConfigurationManager 获取设备配置 JSON
    - 解析电机配置到 m_motorConfigs
    - 解析油缸配置到 m_cylinderConfigs
    - 解析手柄配置到 m_joystickConfigs
    - 解析相机配置到 m_cameraConfigs
    - _Requirements: 1.1, 2.1, 3.1, 4.1_

  - [x] 2.2 实现配置列表访问器
    - 实现 motorConfigs()、cylinderConfigs()、joystickConfigs()、cameraConfigs()
    - _Requirements: 1.2, 2.2, 3.2, 4.2_

  - [x] 2.3 实现单个配置获取方法
    - 实现 getMotorConfig(motorId)
    - 实现 getCylinderConfig(cylinderId)
    - 实现 getJoystickConfig(joystickId)
    - 实现 getCameraConfig(cameraId)
    - _Requirements: 1.1, 2.1, 3.1, 4.1_

- [x] 3. 实现配置验证功能
  - [x] 3.1 实现 validateMotorConfig() 方法
    - 验证 control_mode 在 0-2 范围内
    - 验证 speed_value 在 min_speed 到 max_speed 范围内
    - 验证 position_value 在 min_position 到 max_position 范围内
    - 验证 torque_value 在 0 到 max_torque 范围内
    - _Requirements: 7.1, 7.2_

  - [x] 3.2 实现 validateCylinderConfig() 方法
    - 验证 min_position 小于等于 max_position
    - 验证 safety_margin 为非负数
    - _Requirements: 7.3_

  - [x] 3.3 实现 validateJoystickConfig() 方法
    - 验证 control_type 为 "motor" 或 "cylinder"
    - 验证 button_mappings 中的设备ID有效
    - _Requirements: 7.4_

  - [x] 3.4 实现 validateCameraConfig() 方法
    - 验证 ip 格式有效
    - 验证 port 在有效范围内
    - _Requirements: 4.3_

- [x] 4. 实现配置修改功能
  - [x] 4.1 实现 setMotorConfig() 方法
    - 调用 validateMotorConfig() 验证配置
    - 验证失败时设置错误消息并返回 false
    - 验证成功时更新 m_motorConfigs 中对应的配置
    - 设置 hasUnsavedChanges 为 true
    - 发出 motorConfigChanged 信号
    - _Requirements: 5.1, 5.5_

  - [x] 4.2 实现 setCylinderConfig() 方法
    - 调用 validateCylinderConfig() 验证配置
    - 验证失败时设置错误消息并返回 false
    - 验证成功时更新 m_cylinderConfigs 中对应的配置
    - 设置 hasUnsavedChanges 为 true
    - 发出 cylinderConfigChanged 信号
    - _Requirements: 5.2, 5.5_

  - [x] 4.3 实现 setJoystickConfig() 方法
    - 调用 validateJoystickConfig() 验证配置
    - 验证失败时设置错误消息并返回 false
    - 验证成功时更新 m_joystickConfigs 中对应的配置
    - 设置 hasUnsavedChanges 为 true
    - 发出 joystickConfigChanged 信号
    - _Requirements: 5.3, 5.5_

  - [x] 4.4 实现 setCameraConfig() 方法
    - 调用 validateCameraConfig() 验证配置
    - 验证失败时设置错误消息并返回 false
    - 验证成功时更新 m_cameraConfigs 中对应的配置
    - 设置 hasUnsavedChanges 为 true
    - 发出 cameraConfigChanged 信号
    - _Requirements: 5.4, 5.5_

- [x] 5. 实现配置保存和热加载功能
  - [x] 5.1 实现 saveConfig() 方法
    - 将内存中的配置构建为 JSON 对象
    - 调用 ConfigurationManager.saveDeviceConfig() 保存到文件
    - 保存失败时设置错误消息并发出 operationFailed 信号
    - 保存成功时调用 publishConfigReloadedEvent()
    - 设置 hasUnsavedChanges 为 false
    - 发出 configSaved 和 operationSucceeded 信号
    - _Requirements: 6.1, 6.2, 6.5_

  - [x] 5.2 实现 publishConfigReloadedEvent() 方法
    - 通过 EventBus 发布 CONFIG_RELOADED 事件
    - _Requirements: 6.3_

  - [x] 5.3 实现 reloadConfig() 方法
    - 调用 loadConfigFromManager() 重新加载配置
    - 设置 hasUnsavedChanges 为 false
    - 发出 configReloaded 信号
    - _Requirements: 6.4_

  - [x] 5.4 实现 discardChanges() 方法
    - 调用 loadConfigFromManager() 恢复原始配置
    - 设置 hasUnsavedChanges 为 false
    - _Requirements: 5.5_

- [x] 6. Checkpoint - 确保所有测试通过
  - Ensure all tests pass, ask the user if questions arise.

- [x] 7. 集成到 ViewModelFactory
  - [x] 7.1 在 ViewModelFactory 中添加 createDeviceConfigViewModel() 方法
    - 创建 DeviceConfigViewModel 实例
    - 注入 ConfigurationManager 和 EventBus
    - 调用 initialize()
    - 注册到 QML 上下文
    - _Requirements: 8.1_

  - [x] 7.2 更新 ViewModelFactory 的创建流程
    - 在 createOperatorViewModels() 中创建 DeviceConfigViewModel
    - 在 createDeveloperViewModels() 中创建 DeviceConfigViewModel
    - _Requirements: 8.1_

- [x] 8. Final Checkpoint - 确保所有测试通过
  - Ensure all tests pass, ask the user if questions arise.
