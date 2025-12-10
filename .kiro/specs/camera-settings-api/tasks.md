# Implementation Plan

## 1. CameraCodec 协议扩展

- [x] 1.1 实现 buildSystemParamsPayload 方法
  - 在 CameraCodec 类中添加静态方法 `buildSystemParamsPayload(int motionMode)`
  - 载荷格式：motionMode(1B)
  - 在头文件中声明，在cpp文件中实现
  - _Requirements: 7.1_

- [x] 1.2 实现 buildEncodingParamsPayload 方法
  - 在 CameraCodec 类中添加静态方法 `buildEncodingParamsPayload(const QString& codec, const QString& resolution, int frameRate)`
  - 载荷格式：codec(1B) + resolution(1B) + frameRate(1B)
  - codec 映射：h264=0, h265=1
  - resolution 映射：1920x1080=0, 1280x720=1
  - _Requirements: 7.2_

- [x] 1.3 实现 buildRebootPayload 方法
  - 在 CameraCodec 类中添加静态方法 `buildRebootPayload(bool rebootCamera, bool rebootGimbal)`
  - 载荷格式：rebootType(1B)，0x01=相机, 0x02=云台, 0x03=全部
  - _Requirements: 7.3_

- [x]* 1.4 编写 CameraCodec 载荷构建单元测试
  - 测试 buildSystemParamsPayload 生成正确的载荷
  - 测试 buildEncodingParamsPayload 生成正确的载荷
  - 测试 buildRebootPayload 生成正确的载荷
  - _Requirements: 7.4_

## 2. CameraService 私有方法实现

- [x] 2.1 实现 setGimbalMotionMode 私有方法
  - 在 CameraService 头文件中声明私有方法 `bool setGimbalMotionMode(quint8 cameraId, int mode)`
  - 在 CameraService.cpp 中实现：
    - 验证 mode 在 0-2 范围内
    - 使用 CameraCodec::buildSystemParamsPayload 构建载荷
    - 使用 CameraCodec::buildCommand(CMD_SET_SYSTEM_PARAMS, payload, seq) 构建命令
    - 调用 sendPtzCommand 发送命令
    - 更新 CameraInfo.motionMode 并发出 cameraStateChanged 信号
  - _Requirements: 2.1, 2.2, 2.3, 2.4, 2.5, 2.6_

- [x] 2.2 实现 setEncodingParams 私有方法
  - 在 CameraService 头文件中声明私有方法 `bool setEncodingParams(quint8 cameraId, const QString& codec, const QString& resolution, int frameRate)`
  - 在 CameraService.cpp 中实现：
    - 验证 codec 为 "h264" 或 "h265"
    - 验证 resolution 为 "1920x1080" 或 "1280x720"
    - 限制 frameRate 在 1-30 范围内
    - 使用 CameraCodec::buildEncodingParamsPayload 构建载荷
    - 使用 CameraCodec::buildCommand(CMD_SET_ENCODING_PARAMS, payload, seq) 构建命令
    - 调用 sendPtzCommand 发送命令
  - _Requirements: 3.1, 3.2, 3.3, 3.4, 3.5, 3.6_

- [x]* 2.3 编写属性测试：运动模式命令正确性
  - **Property 2: 运动模式命令正确性**
  - **Validates: Requirements 2.2, 2.3, 2.4, 2.6**

- [x]* 2.4 编写属性测试：编码参数范围限制
  - **Property 3: 编码参数范围限制**
  - **Validates: Requirements 3.4**

## 3. CameraService 公开方法实现

- [x] 3.1 实现 setManualZoom 公开方法
  - 在 CameraService 头文件中声明公开方法 `bool setManualZoom(quint8 cameraId, int direction)`
  - 在 CameraService.cpp 中实现：
    - direction: 1=放大, -1=缩小, 0=停止
    - 使用 CameraCodec::buildZoomPayload 构建载荷（已存在）
    - 使用 CameraCodec::buildCommand(CMD_SET_MANUAL_ZOOM, payload, seq) 构建命令
    - 调用 sendPtzCommand 发送命令
  - _Requirements: 4.1, 4.2, 4.3, 4.4, 4.5_

- [x] 3.2 实现 rebootCamera 公开方法
  - 在 CameraService 头文件中声明公开方法 `bool rebootCamera(quint8 cameraId)`
  - 在 CameraService.cpp 中实现：
    - 使用 CameraCodec::buildRebootPayload(true, false) 构建载荷
    - 使用 CameraCodec::buildCommand(CMD_SET_REBOOT, payload, seq) 构建命令
    - 调用 sendPtzCommand 发送命令
    - 记录日志
  - _Requirements: 5.1, 5.3, 5.4_

- [x] 3.3 实现 rebootGimbal 公开方法
  - 在 CameraService 头文件中声明公开方法 `bool rebootGimbal(quint8 cameraId)`
  - 在 CameraService.cpp 中实现：
    - 使用 CameraCodec::buildRebootPayload(false, true) 构建载荷
    - 使用 CameraCodec::buildCommand(CMD_SET_REBOOT, payload, seq) 构建命令
    - 调用 sendPtzCommand 发送命令
    - 记录日志
  - _Requirements: 5.2, 5.3, 5.4_

- [x]* 3.4 编写属性测试：变焦命令正确性
  - **Property 5: 变焦命令正确性**
  - **Validates: Requirements 4.2, 4.3, 4.4, 4.5**

## 4. 扩展 reloadCameraConfigs 支持设备命令

- [x] 4.1 在 CameraParams 中添加 motionMode 字段
  - 在 CoreTypes.h 的 CameraParams 结构中添加 `int motionMode = 0;`
  - 注意：CameraInfo 中已有 motionMode 字段，CameraParams 中需要添加
  - _Requirements: 1.2_

- [x] 4.2 扩展 reloadCameraConfigs 解析 motionMode
  - 在 CameraService::reloadCameraConfigs() 中解析配置文件的 motion_mode 字段
  - `params.motionMode = cameraObj.value("motion_mode").toInt(0);`
  - _Requirements: 1.2_

- [x] 4.3 扩展 reloadCameraConfigs 检测 motionMode 变化
  - 在参数变更检测逻辑中添加 motionMode 变化检测
  - 如果变化，调用 setGimbalMotionMode(camId, params.motionMode)
  - _Requirements: 1.2_

- [x] 4.4 扩展 reloadCameraConfigs 检测编码参数变化
  - 在参数变更检测逻辑中添加 codec/resolution/frameRate 变化检测
  - 如果变化，调用 setEncodingParams(camId, params.codec, params.resolution, params.frameRate)
  - 注意：当前已有 needDecoderRestart 逻辑检测这些参数变化，需要在此基础上添加 setEncodingParams 调用
  - _Requirements: 1.3_

- [x]* 4.5 编写属性测试：配置变更检测正确性
  - **Property 1: 配置变更检测正确性**
  - **Validates: Requirements 1.2, 1.3, 1.4, 1.5**

- [x] 4.6 Checkpoint - 确保所有测试通过
  - Ensure all tests pass, ask the user if questions arise.

## 5. CamerasViewModel 扩展

- [x] 5.1 实现 zoomIn 方法
  - 在 CamerasViewModel 头文件中声明 `Q_INVOKABLE void zoomIn(int cameraId)`
  - 在 CamerasViewModel.cpp 中实现：调用 m_cameraService->setManualZoom(cameraId, 1)
  - _Requirements: 4.6_

- [x] 5.2 实现 zoomOut 方法
  - 在 CamerasViewModel 头文件中声明 `Q_INVOKABLE void zoomOut(int cameraId)`
  - 在 CamerasViewModel.cpp 中实现：调用 m_cameraService->setManualZoom(cameraId, -1)
  - _Requirements: 4.7_

- [x] 5.3 实现 zoomStop 方法
  - 在 CamerasViewModel 头文件中声明 `Q_INVOKABLE void zoomStop(int cameraId)`
  - 在 CamerasViewModel.cpp 中实现：调用 m_cameraService->setManualZoom(cameraId, 0)
  - _Requirements: 4.8_

- [x] 5.4 实现 rebootCamera 方法
  - 在 CamerasViewModel 头文件中声明 `Q_INVOKABLE void rebootCamera(int cameraId)`
  - 在 CamerasViewModel.cpp 中实现：调用 m_cameraService->rebootCamera(cameraId)
  - _Requirements: 5.5_

- [x] 5.5 实现 rebootGimbal 方法
  - 在 CamerasViewModel 头文件中声明 `Q_INVOKABLE void rebootGimbal(int cameraId)`
  - 在 CamerasViewModel.cpp 中实现：调用 m_cameraService->rebootGimbal(cameraId)
  - _Requirements: 5.6_

- [x] 5.6 实现 refreshDeviceInfo 方法
  - 在 CamerasViewModel 头文件中声明 `Q_INVOKABLE void refreshDeviceInfo(int cameraId)`
  - 在 CamerasViewModel.cpp 中实现：调用 m_cameraService->requestDeviceInfo(cameraId)
  - 注意：CameraService::requestDeviceInfo 已实现
  - _Requirements: 6.2_

## 6. Final Checkpoint

- [x] 6.1 Final Checkpoint - 确保所有测试通过
  - Ensure all tests pass, ask the user if questions arise.
