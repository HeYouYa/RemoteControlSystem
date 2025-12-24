# Implementation Plan

- [x] 1. 修改 ThreeDViewModel 添加 Service 依赖注入
  - [x] 1.1 在 ThreeDViewModel.h 中添加 Service 成员和 setter 方法
    - 添加 `MotorService* m_motorService` 和 `CylinderService* m_cylinderService` 成员
    - 添加 `void setMotorService(MotorService*)` 和 `void setCylinderService(CylinderService*)` 方法
    - 添加必要的头文件包含
    - _Requirements: 1.1, 1.2_

  - [x] 1.2 在 ThreeDViewModel.h 中添加槽函数声明
    - 添加 `void onMotorStateChanged(quint8 motorId, const MotorInfo& info)` 槽函数
    - 添加 `void onCylinderPositionChanged(quint8 cylinderId, float position)` 槽函数
    - _Requirements: 2.2, 3.2_

  - [x] 1.3 在 ThreeDViewModel.cpp 中实现 setter 方法
    - 实现 `setMotorService()` 存储服务引用
    - 实现 `setCylinderService()` 存储服务引用
    - 添加空指针检查和警告日志
    - _Requirements: 1.2, 1.3_

  - [x] 1.4 在 ThreeDViewModel.cpp 中实现槽函数
    - 实现 `onMotorStateChanged()` 从 MotorInfo 提取 position 存入 pending queue
    - 实现 `onCylinderPositionChanged()` 将 position 存入 pending queue
    - 添加 autoUpdate 检查
    - _Requirements: 2.2, 3.2_

  - [x] 1.5 编写属性测试：Motor position queuing
    - **Property 1: Motor position queuing**
    - **Validates: Requirements 2.2**

  - [x] 1.6 编写属性测试：Cylinder position queuing
    - **Property 2: Cylinder position queuing**
    - **Validates: Requirements 3.2**

- [x] 2. 实现信号连接和断开逻辑
  - [x] 2.1 修改 subscribeToEvents() 实现信号连接
    - 连接 MotorService::motorStateChanged 到 onMotorStateChanged
    - 连接 CylinderService::cylinderPositionChanged 到 onCylinderPositionChanged
    - 添加服务空指针检查
    - _Requirements: 2.1, 3.1_

  - [x] 2.2 修改 unsubscribeFromEvents() 实现信号断开
    - 断开 MotorService::motorStateChanged 信号
    - 断开 CylinderService::cylinderPositionChanged 信号
    - _Requirements: 2.4, 3.4_

  - [x] 2.3 编写属性测试：Batch update completeness
    - **Property 3: Batch update completeness**
    - **Validates: Requirements 2.3, 3.3**

- [x] 3. 实现 syncAllFromState 方法
  - [x] 3.1 修改 syncAllFromState() 从 Service 获取状态
    - 调用 MotorService::getAllMotorIds() 获取所有电机ID
    - 调用 MotorService::getMotorState() 获取每个电机的状态
    - 调用 CylinderService::getAllCylinderIds() 获取所有油缸ID
    - 调用 CylinderService::getCylinderPosition() 获取每个油缸的位置
    - 将所有位置存入 pending queue 并调用 flushPending()
    - _Requirements: 5.1, 5.2, 5.3_

  - [x] 3.2 编写属性测试：Sync all devices
    - **Property 4: Sync all devices**
    - **Validates: Requirements 5.1, 5.2, 5.3**

- [x] 4. Checkpoint - 确保所有测试通过
  - Ensure all tests pass, ask the user if questions arise.

- [x] 5. 在 ViewModelFactory 中集成 ThreeDViewModel
  - [x] 5.1 在 ViewModelFactory.h 中添加 ThreeDViewModel 相关声明
    - 添加 ThreeDViewModel 前向声明
    - 添加 `ThreeDViewModel* createThreeDViewModel(QQmlApplicationEngine*)` 方法声明
    - 添加 `ThreeDViewModel* m_threeDViewModel` 成员
    - _Requirements: 4.1_

  - [x] 5.2 在 ViewModelFactory.cpp 中实现 createThreeDViewModel
    - 创建 ThreeDViewModel 实例
    - 从 ServiceContainer 获取 MotorService 和 CylinderService
    - 调用 setMotorService() 和 setCylinderService() 注入依赖
    - 注册到 QML 上下文为 "threeDViewModel"
    - _Requirements: 4.1, 4.2, 4.3_

  - [x] 5.3 在 createDeveloperViewModels() 中调用 createThreeDViewModel
    - 在创建其他 ViewModel 之后调用 createThreeDViewModel
    - 确保 ThreeDViewModel 被正确跟踪用于生命周期管理
    - _Requirements: 4.1_

  - [x] 5.4 编写单元测试：ViewModelFactory 集成
    - 验证 createThreeDViewModel 正确创建实例
    - 验证依赖注入正确执行
    - 验证 QML 上下文注册
    - _Requirements: 4.1, 4.2, 4.3_

- [x] 6. Checkpoint - 确保所有测试通过
  - Ensure all tests pass, ask the user if questions arise.

- [x] 7. 编写 ThreeDSceneAdapter 属性测试
  - [x] 7.1 编写属性测试：Transform formula application
    - **Property 5: Transform formula application**
    - **Validates: Requirements 7.1, 7.2, 7.4**

  - [x] 7.2 编写属性测试：Value clamping
    - **Property 6: Value clamping**
    - **Validates: Requirements 7.3**

  - [x] 7.3 编写属性测试：Node validation reporting
    - **Property 7: Node validation reporting**
    - **Validates: Requirements 6.1, 6.3**

  - [x] 7.4 编写属性测试：Missing node signaling
    - **Property 8: Missing node signaling**
    - **Validates: Requirements 6.2**

- [x] 8. Final Checkpoint - 确保所有测试通过
  - Ensure all tests pass, ask the user if questions arise.
