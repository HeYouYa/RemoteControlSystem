# Implementation Plan

- [x] 1. 创建AI跟踪类型定义
  - [x] 1.1 创建AITrackingTypes.h文件
    - 定义AITrackingState枚举
    - 定义AITargetType枚举
    - 定义AITrackStatusCode枚举
    - 定义AITrackingTargetInfo结构体（含toVideoRect方法）
    - 定义AITrackingConfig结构体
    - 添加Q_DECLARE_METATYPE声明
    - _Requirements: 2.1, 3.1_

- [x] 2. 实现AI跟踪协议编解码器
  - [x] 2.1 创建AITrackingCodec.h头文件
    - 定义命令ID常量
    - 声明命令构建方法
    - 声明响应解析方法
    - _Requirements: 5.1, 5.2, 5.3_
  - [x] 2.2 实现AITrackingCodec.cpp
    - 实现buildCommand基础方法（复用CameraCodec的CRC16）
    - 实现buildSetTrackingTargetCommand
    - 实现buildSetCoordStreamCommand
    - 实现parsePacket
    - 实现parseTrackingCoordStream
    - _Requirements: 5.1, 5.2, 5.3_
  - [ ]* 2.3 编写AITrackingCodec属性测试
    - **Property 2: Protocol encoding/decoding round-trip**
    - **Property 7: CRC validation rejects corrupted data**
    - **Validates: Requirements 5.1, 5.2, 5.3, 5.4**

- [x] 3. 实现坐标转换工具
  - [x] 3.1 在AITrackingTypes.h中添加CoordinateConverter类
    - 实现videoToAI静态方法
    - 实现aiToVideo静态方法
    - _Requirements: 1.1, 2.1_
  - [ ]* 3.2 编写坐标转换属性测试
    - **Property 1: Coordinate conversion round-trip consistency**
    - **Validates: Requirements 1.1, 2.1**

- [x] 4. Checkpoint - 确保协议层测试通过
  - Ensure all tests pass, ask the user if questions arise.

- [x] 5. 实现HardwareAITracker
  - [x] 5.1 创建HardwareAITracker.h头文件
    - 声明类和信号
    - 声明公共方法
    - 声明私有成员
    - _Requirements: 2.1, 6.1, 6.2_
  - [x] 5.2 实现HardwareAITracker.cpp
    - 实现initialize方法（创建UDP连接，注册回调）
    - 实现shutdown方法
    - 实现startTracking方法
    - 实现stopTracking方法
    - 实现enableTrackingStream方法
    - 实现onAIModuleDataReceived槽函数
    - _Requirements: 1.1, 1.3, 2.1, 2.2, 2.3, 2.4, 6.1_
  - [ ]* 5.3 编写HardwareAITracker属性测试
    - **Property 6: Tracking state update on target info**
    - **Validates: Requirements 2.1, 2.2**

- [x] 6. 实现AITrackingService
  - [x] 6.1 创建AITrackingService.h头文件
    - 继承BaseService
    - 声明跟踪器管理方法
    - 声明跟踪控制方法
    - 声明信号
    - _Requirements: 3.1, 4.1_
  - [x] 6.2 实现AITrackingService.cpp
    - 实现doInitialize/doStart/doStop/doShutdown
    - 实现registerHardwareTracker
    - 实现unregisterTracker
    - 实现startTracking（含坐标转换和bbox验证）
    - 实现stopTracking
    - 连接HardwareAITracker信号
    - _Requirements: 1.1, 1.3, 1.4, 3.1, 3.2, 3.3_
  - [ ]* 6.3 编写AITrackingService属性测试
    - **Property 3: Invalid bbox rejection**
    - **Validates: Requirements 1.4**

- [x] 7. Checkpoint - 确保服务层测试通过
  - Ensure all tests pass, ask the user if questions arise.

- [x] 8. 扩展CameraService集成AI跟踪
  - [x] 8.1 修改CameraService.h
    - 添加AITrackingService前向声明
    - 添加setAITrackingService方法声明
    - 添加m_aiTrackingService成员变量
    - _Requirements: 4.1_
  - [x] 8.2 修改CameraService.cpp
    - 实现setAITrackingService方法（连接信号）
    - 修改startTracking实现（委托给AITrackingService）
    - 修改stopTracking实现（委托给AITrackingService）
    - _Requirements: 4.2, 4.3, 4.4_
  - [ ]* 8.3 编写CameraService集成属性测试
    - **Property 4: Tracking delegation with AI service**
    - **Property 5: Stop tracking restores manual mode**
    - **Validates: Requirements 4.2, 4.3**

- [x] 9. 扩展配置文件支持
  - [x] 9.1 修改CameraService::reloadCameraConfigs
    - 解析ai_tracking配置节
    - 调用AITrackingService注册跟踪器
    - _Requirements: 3.1, 3.2, 3.3, 3.4_

- [x] 10. 应用层集成
  - [x] 10.1 修改Application初始化代码
    - 创建AITrackingService实例
    - 注入CommunicationService依赖
    - 注入到CameraService
    - _Requirements: 4.1_

- [x] 11. 添加错误码定义
  - [x] 11.1 在ErrorCode.h中添加AI跟踪错误码
    - AI_TRACKER_NOT_FOUND = 5001
    - AI_MODULE_NOT_CONNECTED = 5002
    - AI_TRACKING_FAILED = 5003
    - AI_INVALID_BBOX = 5004
    - _Requirements: 1.4, 6.3_

- [x] 12. Final Checkpoint - 确保所有测试通过
  - Ensure all tests pass, ask the user if questions arise.
