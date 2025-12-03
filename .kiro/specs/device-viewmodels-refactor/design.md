# Device ViewModel Refactor Design Document

## Overview

本设计文档定义了设备 ViewModel 层的架构重构。目标是将电机、油缸、相机的 ViewModel 重构为继承 `BaseMultiDeviceViewModel`，将设备状态 ViewModel 重构为继承 `BaseViewModel`，与通信 ViewModel 保持架构一致性。

**设计目标：**
- 统一的多设备管理接口
- 继承 `BaseMultiDeviceViewModel` 基类
- 保持向后兼容性（旧 API 仍可用）
- 符合 MVVM 架构规范
- 相机 ViewModel 保留 ImageProvider 视频流功能

## Architecture

```
┌─────────────────────────────────────────────────────────────────────────┐
│                           QML 界面                                       │
├─────────────────────────────────────────────────────────────────────────┤
│                                                                         │
│  MotorsViewModel       CylindersViewModel      CamerasViewModel         │
│  ┌─────────────────┐  ┌─────────────────┐     ┌─────────────────┐      │
│  │ deviceStates    │  │ deviceStates    │     │ deviceStates    │      │
│  │ connectedCount  │  │ connectedCount  │     │ connectedCount  │      │
│  │ motorStates     │  │ cylinderStates  │     │ cameraStates    │      │
│  │ (兼容)          │  │ (兼容)          │     │ ImageProvider   │      │
│  └─────────────────┘  └─────────────────┘     └─────────────────┘      │
│                                                                         │
│  DeviceStatusViewModel                JoysticksViewModel                │
│  ┌─────────────────────┐             ┌─────────────────┐               │
│  │ connectedMotorCount │             │ deviceStates    │ (已完成)      │
│  │ connectedCylinderCnt│             │ connectedCount  │               │
│  │ connectedCameraCount│             │ joystickStates  │               │
│  │ overallStatus       │             └─────────────────┘               │
│  └─────────────────────┘                                                │
│                                                                         │
└─────────────────────────────────────────────────────────────────────────┘
                                    │
                                    │ Qt Signals/Slots
                                    ▼
┌─────────────────────────────────────────────────────────────────────────┐
│                           Service Layer                                  │
│  ┌──────────────┐  ┌──────────────┐  ┌──────────────┐  ┌──────────────┐│
│  │ MotorService │  │CylinderService│  │ CameraService│  │JoystickService││
│  └──────────────┘  └──────────────┘  └──────────────┘  └──────────────┘│
└─────────────────────────────────────────────────────────────────────────┘
```

### 继承层次

```
QObject
  └── BaseViewModel
        ├── DeviceStatusViewModel        # 设备状态聚合（重构）
        │
        └── BaseMultiDeviceViewModel
              ├── MotorsViewModel        # 多电机管理（重构）
              ├── CylindersViewModel     # 多油缸管理（重构）
              ├── CamerasViewModel       # 多相机管理（重构）+ ImageProvider
              └── JoysticksViewModel     # 多手柄管理（已完成）
```

## Components and Interfaces

### 1. MotorsViewModel（重构）

继承 `BaseMultiDeviceViewModel`，管理 6 个电机。

```cpp
class MotorsViewModel : public BaseMultiDeviceViewModel
{
    Q_OBJECT
    
    // ========== 兼容旧属性 ==========
    Q_PROPERTY(QVariantList motorStates READ motorStates NOTIFY motorStatesChanged)
    
public:
    explicit MotorsViewModel(QObject* parent = nullptr);
    ~MotorsViewModel() override;
    
    static constexpr int MOTOR_COUNT = 6;
    
    // ========== 依赖注入 ==========
    void setMotorService(MotorService* service);
    
    // ========== 重写基类方法 ==========
    void initialize() override;
    void cleanup() override;
    void refreshDevices() override;
    
    // ========== 兼容旧 API ==========
    Q_INVOKABLE QVariantMap getMotorState(int motorId) const;
    QVariantList motorStates() const { return deviceStates(); }
    
    // ========== 控制方法 ==========
    Q_INVOKABLE void setMotorSpeed(int motorId, int speed);
    Q_INVOKABLE void setMotorPosition(int motorId, int position);
    Q_INVOKABLE void setMotorTorque(int motorId, int torque);
    Q_INVOKABLE void stopMotor(int motorId);
    Q_INVOKABLE void stopAllMotors();
    
signals:
    // 兼容旧信号
    void motorStatesChanged();
    void motorStateChanged(int motorId);
    
protected:
    QVariantMap createDefaultDeviceState(int deviceId) const override;
    
private slots:
    void onMotorStateChanged(quint8 motorId, const MotorInfo& info);
    
private:
    MotorService* m_motorService = nullptr;
};
```

### 2. CylindersViewModel（重构）

继承 `BaseMultiDeviceViewModel`，管理 6 个油缸。

```cpp
class CylindersViewModel : public BaseMultiDeviceViewModel
{
    Q_OBJECT
    
    // ========== 兼容旧属性 ==========
    Q_PROPERTY(QVariantList cylinderStates READ cylinderStates NOTIFY cylinderStatesChanged)
    
public:
    explicit CylindersViewModel(QObject* parent = nullptr);
    ~CylindersViewModel() override;
    
    static constexpr int CYLINDER_COUNT = 6;
    
    // ========== 依赖注入 ==========
    void setCylinderService(CylinderService* service);
    
    // ========== 重写基类方法 ==========
    void initialize() override;
    void cleanup() override;
    void refreshDevices() override;
    
    // ========== 兼容旧 API ==========
    Q_INVOKABLE QVariantMap getCylinderState(int cylinderId) const;
    QVariantList cylinderStates() const { return deviceStates(); }
    
    // ========== 控制方法 ==========
    Q_INVOKABLE void extendCylinder(int cylinderId);
    Q_INVOKABLE void retractCylinder(int cylinderId);
    Q_INVOKABLE void stopCylinder(int cylinderId);
    Q_INVOKABLE void stopAllCylinders();
    
signals:
    // 兼容旧信号
    void cylinderStatesChanged();
    void cylinderStateChanged(int cylinderId);
    
protected:
    QVariantMap createDefaultDeviceState(int deviceId) const override;
    
private slots:
    void onCylinderStateChanged(quint8 cylinderId, quint8 state);
    
private:
    CylinderService* m_cylinderService = nullptr;
};
```

### 3. CamerasViewModel（重构）

继承 `BaseMultiDeviceViewModel`，管理 2 个相机，保留 ImageProvider 功能。

```cpp
// 相机图像提供器（保持不变）
class CameraImageProvider : public QQuickImageProvider
{
public:
    explicit CameraImageProvider();
    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;
    void updateFrame(const QImage& frame);
    QImage currentFrame() const;
    
private:
    QImage m_currentFrame;
    mutable QMutex m_mutex;
};

class CamerasViewModel : public BaseMultiDeviceViewModel
{
    Q_OBJECT
    
    // ========== 兼容旧属性 ==========
    Q_PROPERTY(QVariantList cameraStates READ cameraStates NOTIFY cameraStatesChanged)
    
public:
    explicit CamerasViewModel(QObject* parent = nullptr);
    ~CamerasViewModel() override;
    
    static constexpr int CAMERA_COUNT = 2;
    
    // ========== 依赖注入 ==========
    void setCameraService(CameraService* service);
    
    // ========== 重写基类方法 ==========
    void initialize(QQmlApplicationEngine* engine = nullptr);  // 特殊：需要引擎注册 ImageProvider
    void cleanup() override;
    void refreshDevices() override;
    
    // ========== 兼容旧 API ==========
    Q_INVOKABLE QVariantMap getCameraState(int cameraId) const;
    QVariantList cameraStates() const { return deviceStates(); }
    
    // ========== 视频流控制 ==========
    Q_INVOKABLE void startVideoStream(int cameraId);
    Q_INVOKABLE void stopVideoStream(int cameraId);
    Q_INVOKABLE void pauseVideoStream(int cameraId);
    Q_INVOKABLE void resumeVideoStream(int cameraId);
    
    // ========== PTZ 云台控制 ==========
    Q_INVOKABLE void controlPTZ(int cameraId, int pan, int tilt, int zoom);
    Q_INVOKABLE void stopPTZ(int cameraId);
    Q_INVOKABLE void resetPTZ(int cameraId);
    
    // ========== 录制控制 ==========
    Q_INVOKABLE void startRecording(int cameraId);
    Q_INVOKABLE void stopRecording(int cameraId);
    
signals:
    // 兼容旧信号
    void cameraStatesChanged();
    void cameraStateChanged(int cameraId);
    void videoFrameUpdated(int cameraId);
    
protected:
    QVariantMap createDefaultDeviceState(int deviceId) const override;
    
private slots:
    void onCameraStateChanged(quint8 cameraId, const CameraInfo& info);
    void onVideoFrameReceived(quint8 cameraId, const QImage& frame);
    
private:
    CameraService* m_cameraService = nullptr;
    QMap<int, CameraImageProvider*> m_imageProviders;
    QQmlApplicationEngine* m_engine = nullptr;
};
```

### 4. DeviceStatusViewModel（重构）

继承 `BaseViewModel`，聚合所有设备的连接状态。

```cpp
class DeviceStatusViewModel : public BaseViewModel
{
    Q_OBJECT
    
    // ========== 电机连接状态 ==========
    Q_PROPERTY(int connectedMotorCount READ connectedMotorCount NOTIFY connectedMotorCountChanged)
    
    // ========== 油缸连接状态 ==========
    Q_PROPERTY(int connectedCylinderCount READ connectedCylinderCount NOTIFY connectedCylinderCountChanged)
    
    // ========== 相机连接状态 ==========
    Q_PROPERTY(int connectedCameraCount READ connectedCameraCount NOTIFY connectedCameraCountChanged)
    
    // ========== 手柄连接状态 ==========
    Q_PROPERTY(int connectedJoystickCount READ connectedJoystickCount NOTIFY connectedJoystickCountChanged)
    Q_PROPERTY(bool leftJoystickConnected READ leftJoystickConnected NOTIFY leftJoystickConnectedChanged)
    Q_PROPERTY(bool rightJoystickConnected READ rightJoystickConnected NOTIFY rightJoystickConnectedChanged)
    
    // ========== 整体状态 ==========
    Q_PROPERTY(bool allDevicesReady READ allDevicesReady NOTIFY overallStatusChanged)
    Q_PROPERTY(QString overallStatus READ overallStatus NOTIFY overallStatusChanged)
    Q_PROPERTY(int totalDeviceCount READ totalDeviceCount CONSTANT)
    Q_PROPERTY(int connectedDeviceCount READ connectedDeviceCount NOTIFY overallStatusChanged)

public:
    explicit DeviceStatusViewModel(QObject* parent = nullptr);
    ~DeviceStatusViewModel() override;
    
    // ========== 依赖注入 ==========
    void setMotorService(MotorService* service);
    void setCylinderService(CylinderService* service);
    void setCameraService(CameraService* service);
    void setJoystickService(JoystickService* service);
    
    // ========== 重写基类方法 ==========
    void initialize() override;
    void cleanup() override;
    
    // ========== 单设备连接查询 ==========
    Q_INVOKABLE bool isMotorConnected(int motorId) const;
    Q_INVOKABLE bool isCylinderConnected(int cylinderId) const;
    Q_INVOKABLE bool isCameraConnected(int cameraId) const;
    Q_INVOKABLE bool isJoystickConnected(int joystickId) const;
    
    // ... 属性访问器保持不变 ...
    
signals:
    // ... 信号保持不变 ...
    
private:
    // ... 实现保持不变 ...
};
```


## Data Models

### 电机状态对象 (QVariantMap)

```json
{
    "deviceId": 1,
    "isConnected": true,
    "name": "电机1",
    "speed": 0,
    "position": 0,
    "torque": 0,
    "temperature": 25,
    "voltage": 24.0,
    "current": 0.0,
    "errorCode": 0,
    "errorMessage": ""
}
```

### 油缸状态对象 (QVariantMap)

```json
{
    "deviceId": 1,
    "isConnected": true,
    "name": "油缸1",
    "state": "stopped",
    "stateText": "停止",
    "position": 0,
    "errorCode": 0,
    "errorMessage": ""
}
```

### 相机状态对象 (QVariantMap)

```json
{
    "deviceId": 1,
    "isConnected": true,
    "name": "相机1",
    "connectionState": "connected",
    "videoState": "streaming",
    "isStreaming": true,
    "isRecording": false,
    "pan": 0,
    "tilt": 0,
    "zoom": 1.0,
    "errorCode": 0,
    "errorMessage": ""
}
```

## Correctness Properties

*A property is a characteristic or behavior that should hold true across all valid executions of a system-essentially, a formal statement about what the system should do. Properties serve as the bridge between human-readable specifications and machine-verifiable correctness guarantees.*

### Property 1: 设备状态列表长度一致性

*For any* MotorsViewModel 实例，`deviceStates` 属性应该始终包含恰好 6 个设备状态对象；对于 CylindersViewModel 应该包含 6 个；对于 CamerasViewModel 应该包含 2 个。

**Validates: Requirements 1.1, 3.1, 5.1**

### Property 2: 连接计数一致性

*For any* ViewModel 实例，`connectedCount` 属性应该等于 `deviceStates` 列表中 `isConnected` 为 true 的设备数量。

**Validates: Requirements 1.5, 3.5, 5.5**

### Property 3: 设备状态查询一致性

*For any* 有效的 deviceId，`getDeviceState(deviceId)` 返回的状态应该与 `deviceStates[deviceId-1]` 相同。

**Validates: Requirements 1.3, 3.3, 5.3**

### Property 4: 向后兼容 API 等价性

*For any* MotorsViewModel 实例，`motorStates` 属性应该与 `deviceStates` 属性返回相同的数据；`getMotorState(id)` 应该与 `getDeviceState(id)` 返回相同的数据。

**Validates: Requirements 7.1, 7.4**

### Property 5: 设备连接状态查询一致性

*For any* 有效的 deviceId，`isDeviceConnected(deviceId)` 返回值应该与 `getDeviceState(deviceId).isConnected` 相同。

**Validates: Requirements 1.6, 3.6, 5.6**

## Error Handling

| 错误场景 | 处理方式 |
|---------|---------|
| Service 未注入 | `initialize()` 时记录警告日志，控制方法返回失败 |
| 无效设备ID | `getDeviceState()` 返回空 QVariantMap，控制方法忽略 |
| Service 调用失败 | 记录错误日志，更新设备状态的 errorMessage |
| ImageProvider 注册失败 | 记录错误日志，视频流功能不可用 |

## Testing Strategy

### 单元测试

使用 Qt Test 框架：

1. **状态列表测试**：验证 deviceStates 列表长度和内容
2. **连接计数测试**：验证 connectedCount 与实际连接数一致
3. **向后兼容测试**：验证旧 API 与新 API 返回相同数据
4. **信号测试**：验证状态变化时信号正确发出

### 属性测试（Property-Based Testing）

使用 RapidCheck 库：

1. **状态列表长度一致性**：生成随机状态，验证列表长度
2. **连接计数一致性**：生成随机连接状态，验证计数
3. **API 等价性**：生成随机 deviceId，验证新旧 API 返回相同

**测试框架配置：**
- 每个属性测试运行至少 100 次迭代
- 使用 `rc::gen::inRange<int>(1, deviceCount)` 生成有效 deviceId

## File Structure

```
src/viewmodels/devices/
├── MotorsViewModel.h          # 重构：继承 BaseMultiDeviceViewModel
├── MotorsViewModel.cpp
├── CylindersViewModel.h       # 重构：继承 BaseMultiDeviceViewModel
├── CylindersViewModel.cpp
├── CamerasViewModel.h         # 重构：继承 BaseMultiDeviceViewModel + ImageProvider
├── CamerasViewModel.cpp
├── DeviceStatusViewModel.h    # 重构：继承 BaseViewModel
├── DeviceStatusViewModel.cpp
├── JoysticksViewModel.h       # 已完成：继承 BaseMultiDeviceViewModel
└── JoysticksViewModel.cpp
```

## Migration Notes

1. **MotorsViewModel 重构**
   - 从 `QObject` 改为继承 `BaseMultiDeviceViewModel`
   - 构造函数调用 `BaseMultiDeviceViewModel(MOTOR_COUNT, parent)`
   - 保留 `motorStates` 属性作为 `deviceStates()` 的别名
   - 保留 `getMotorState()` 方法作为 `getDeviceState()` 的别名
   - 保留 `motorStatesChanged` 和 `motorStateChanged` 信号

2. **CylindersViewModel 重构**
   - 从 `QObject` 改为继承 `BaseMultiDeviceViewModel`
   - 构造函数调用 `BaseMultiDeviceViewModel(CYLINDER_COUNT, parent)`
   - 保留 `cylinderStates` 属性作为 `deviceStates()` 的别名
   - 保留 `getCylinderState()` 方法作为 `getDeviceState()` 的别名
   - 保留 `cylinderStatesChanged` 和 `cylinderStateChanged` 信号

3. **CamerasViewModel 重构**
   - 从 `QObject` 改为继承 `BaseMultiDeviceViewModel`
   - 构造函数调用 `BaseMultiDeviceViewModel(CAMERA_COUNT, parent)`
   - 保留 `cameraStates` 属性作为 `deviceStates()` 的别名
   - 保留 `getCameraState()` 方法作为 `getDeviceState()` 的别名
   - 保留 `cameraStatesChanged` 和 `cameraStateChanged` 信号
   - **保留 ImageProvider 功能**：`CameraImageProvider` 类和 `m_imageProviders` 成员
   - **保留 `initialize(QQmlApplicationEngine*)` 特殊签名**

4. **DeviceStatusViewModel 重构**
   - 从 `QObject` 改为继承 `BaseViewModel`
   - 添加 `initialize()` 和 `cleanup()` 重写
   - 保留所有现有属性和方法

