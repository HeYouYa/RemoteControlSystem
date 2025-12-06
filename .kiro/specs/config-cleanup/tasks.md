# Implementation Plan

- [-] 1. 更新配置文件结构
  - [-] 1.1 修改 device_config.json 文件
    - 移除 `version` 字段
    - 移除 `paths.recording` 和 `paths.config` 字段
    - 添加 `paths.database` 字段
    - 为每个相机添加 `recording_path` 字段
    - 移除相机配置中的 `max_retry` 字段
    - _Requirements: 1.1, 2.2, 2.3, 4.4_

- [-] 2. 修改 CameraParams 结构
  - [ ] 2.1 更新 CoreTypes.h 中的 CameraParams 结构
    - 移除 `max_retry` 成员变量
    - 确保 `recording_path` 成员存在
    - 更新默认构造函数
    - _Requirements: 1.2, 1.5, 4.1_

- [ ] 3. 修改 CameraService 配置加载
  - [ ] 3.1 更新 CameraService::reloadCameraConfigs()
    - 移除 `max_retry` 字段读取代码
    - 确保正确读取 `recording_path` 字段
    - 更新配置差异检测逻辑
    - _Requirements: 1.2, 4.1, 4.2_

- [ ] 4. 修改 DeviceConfigViewModel 路径配置
  - [ ] 4.1 更新 loadConfigFromManager() 方法
    - 修改路径配置解析，只读取 model、logs、database
    - 忽略 recording 和 config 字段
    - _Requirements: 2.1, 2.2_
  - [ ] 4.2 更新 saveConfig() 方法
    - 不写入 version 字段
    - 路径配置只写入 model、logs、database
    - _Requirements: 1.1, 2.3_
  - [ ] 4.3 更新 setPathConfig() 方法
    - 只处理 model、logs、database 字段
    - 移除对 recording 和 config 的处理
    - _Requirements: 2.3, 3.4_
  - [ ]* 4.4 编写属性测试：路径配置往返一致性
    - **Property 2: Paths configuration round-trip consistency**
    - **Validates: Requirements 2.1, 2.3, 3.4**
  - [ ]* 4.5 编写属性测试：废弃字段排除
    - **Property 1: Deprecated fields exclusion on save**
    - **Validates: Requirements 1.1, 1.4**
  - [ ]* 4.6 编写属性测试：废弃路径字段忽略
    - **Property 3: Deprecated paths fields ignored on load**
    - **Validates: Requirements 2.2**

- [ ] 5. 修改 GeneralSettings.qml 界面
  - [ ] 5.1 更新属性定义
    - 移除 `recordingPath` 和 `configPath` 属性
    - 添加 `logsPath` 和 `databasePath` 属性
    - _Requirements: 3.1_
  - [ ] 5.2 更新 loadCurrentConfig() 函数
    - 从 pathConfig 读取 model、logs、database
    - _Requirements: 3.5_
  - [ ] 5.3 更新 doSaveConfig() 函数
    - 保存 model、logs、database 到 pathConfig
    - _Requirements: 3.4_
  - [ ] 5.4 更新路径设置卡片 UI
    - 修改三个路径输入框：模型路径、日志路径、数据库路径
    - 更新文件/文件夹对话框
    - _Requirements: 3.1, 3.2, 3.3_

- [ ] 6. Checkpoint - 确保配置加载保存正常
  - Ensure all tests pass, ask the user if questions arise.

- [ ] 7. 修改 ApplicationBootstrap 数据库初始化
  - [ ] 7.1 更新 initializeUserRepository() 方法
    - 从配置读取 paths.database
    - 使用配置路径或默认路径初始化 UserRepository
    - _Requirements: 6.1, 6.3, 6.4_
  - [ ] 7.2 更新 initializeLogRepository() 方法（如存在）
    - 从配置读取 paths.database
    - 使用配置路径或默认路径初始化 LogRepository
    - _Requirements: 6.2, 6.3, 6.4_

- [ ] 8. 修改 LogManager 日志路径配置
  - [ ] 8.1 更新 LogManager 初始化逻辑
    - 从配置读取 paths.logs
    - 使用配置路径或默认路径
    - _Requirements: 5.1, 5.2, 5.3_

- [ ] 9. 修改 3D Viewer 模型路径配置
  - [ ] 9.1 更新 OperationalThreeDView.qml
    - 从配置读取 paths.model
    - 使用配置路径或默认 qrc 路径
    - _Requirements: 7.1, 7.2, 7.3_

- [ ] 10. 更新 DeviceConfigTestViewModel 默认配置
  - [ ] 10.1 更新 createDefaultCameraConfig() 方法
    - 添加 recording_path 字段
    - 移除 max_retry 字段
    - _Requirements: 8.1, 8.2_
  - [ ]* 10.2 编写属性测试：相机 recording_path 往返一致性
    - **Property 4: Camera recording_path round-trip consistency**
    - **Validates: Requirements 4.1, 4.4**
  - [ ]* 10.3 编写属性测试：相机配置验证
    - **Property 5: Camera config validation accepts valid recording_path**
    - **Validates: Requirements 8.3**

- [ ] 11. Final Checkpoint - 确保所有测试通过
  - Ensure all tests pass, ask the user if questions arise.
