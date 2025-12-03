# Design Document: DeviceStatusViewModel

## Overview

`DeviceStatusViewModel` 是一个轻量级的设备连接状态聚合 ViewModel，负责监控所有设备（电机、油缸、相机、手柄）的连接状态，为 QML 界面提供统一的设备在线状态查询接口。

**设计原则：**
- 只负责连接状态，不包含设备详细参数
- 使用 Qt 信号槽机制监听 Service 层的状态变化
- 提供便捷的汇总属性（如 `allDevicesReady`）

## Architecture

```
┌─────────────────────────────────────────────────────────────┐
│                         QML Layer                           │
│  ┌─────────────────────────────────────────────────────┐   │
│  │              DeviceStatusViewModel                   │   │
│  │  - isMotorConnected(id)                             │   │
│  │  - connectedMotorCount                              │   │
│  │  - allDevicesReady                                  │   │
│  │  - overallStatus                                    │   │
│  └─────────────────────────────────────────────────────┘   │
└─────────────────────────────────────────────────────────────┘
                              │
                              │ Qt Signals/Slots
                              ▼
┌─────────────────────────────────────────────────────────────┐
│                       Service Layer                         │
│  ┌──────────────┐ ┌──────────────┐ ┌──────────────┐        │
│  │ MotorService │ │CylinderService│ │ CameraService│        │
│  │              │ │              │ │              │        │
│  │ motorState   │ │ cylinderState│ │ cameraState  │        │
│  │ Changed()    │ │ Changed()    │ │ Changed()    │        │
│  └──────────────┘ └──────────────┘ └──────────────┘        │
│                                                             │
│  ┌──────────────┐                                          │
│  │JoystickService│                                          │
│  │              │                                          │
│  │ joystick     │                                          │
│  │ Connected()  │                                          │
│  │ Disconnected()│                                          │
│  └──────────────┘                                          │
└─────────────────────────────────────────────────────────────┘
```

## Components and Interfaces

### DeviceStatusViewModel

```cpp
class DeviceStatusViewModel : public QObject
{
    Q_OBJECT
    
    // ========== 电机连接状态 ==========
    Q_PROPERTY(int connectedMotorCount READ connectedMotorCount 
               NOTIFY connectedMotorCountChanged)
    
    // ========== 油缸连接状态 ==========
    Q_PROPERTY(int connectedCylinderCount READ connectedCylinderCount 
               NOTIFY connectedCylinderCountChanged)
    
    // ========== 相机连接状态 ==========
    Q_PROPERTY(int connectedCameraCount READ connectedCameraCount 
               NOTIFY connectedCameraCountChanged)
    
    // ========== 手柄连接状态 ==========
    Q_PROPERTY(int connectedJoystickCount READ connectedJoystickCount 
               NOTIFY connectedJoystickCountChanged)
    Q_PROPERTY(bool leftJoystickConnected READ leftJoystickConnected 
               NOTIFY joystickConnectionChanged)
    Q_PROPERTY(bool rightJoystickConnected READ rightJoystickConnected 
               NOTIFY joystickConnectionChanged)
    
    // ========== 整体状态 ==========
    Q_PROPERTY(bool allDevicesReady READ allDevicesReady 
               NOTIFY overallStatusChanged)
    Q_PROPERTY(QString overallStatus READ overallStatus 
               NOTIFY overallStatusChanged)
    Q_PROPERTY(int totalDeviceCount READ totalDeviceCount CONSTANT)
    Q_PROPERTY(int connectedDeviceCount READ connectedDeviceCount 
               NOTIFY overallStatusChanged)

public:
    explicit DeviceStatusViewModel(QObject* parent = nullptr);
    ~DeviceStatusViewModel();
    
    // ========== 自动依赖注入（ServiceContainer 自动调用）==========
    void setMotorService(MotorService* service);
    void setCylinderService(CylinderService* service);
    void setCameraService(CameraService* service);
    void setJoystickService(JoystickService* service);
    
    // ========== 初始化 ==========
    Q_INVOKABLE void initialize();
    
    // ========== 单设备连接查询 ==========
    Q_INVOKABLE bool isMotorConnected(int motorId) const;
    Q_INVOKABLE bool isCylinderConnected(int cylinderId) const;
    Q_INVOKABLE bool isCameraConnected(int cameraId) const;
    Q_INVOKABLE bool isJoystickConnected(int joystickId) const;
    
    // ========== 属性访问器 ==========
    int connectedMotorCount() const;
    int connectedCylinderCount() const;
    int connectedCameraCount() const;
    int connectedJoystickCount() const;
    bool leftJoystickConnected() const;
    bool rightJoystickConnected() const;
    bool allDevicesReady() const;
    QString overallStatus() const;
    int totalDeviceCount() const;
    int connectedDeviceCount() const;

signals:
    // ========== 连接状态变化信号 ==========
    void motorConnectionChanged(int motorId, bool connected);
    void cylinderConnectionChanged(int cylinderId, bool connected);
    void cameraConnectionChanged(int cameraId, bool connected);
    void joystickConnectionChanged(int joystickId, bool connected);
    
    // ========== 计数变化信号 ==========
    void connectedMotorCountChanged();
    void connectedCylinderCountChanged();
    void connectedCameraCountChanged();
    void connectedJoystickCountChanged();
    
    // ========== 整体状态信号 ==========
    void overallStatusChanged();

private slots:
    // ========== Service 信号处理 ==========
    void onMotorStateChanged(quint8 motorId, const MotorInfo& info);
    void onCylinderStateChanged(quint8 cylinderId, quint8 state);
    void onCameraStateChanged(quint8 cameraId, const CameraInfo& state);
    void onJoystickConnected(int joystickId);
    void onJoystickDisconnected(int joystickId);

private:
    void connectServiceSignals();
    void updateOverallStatus();
    QString generateStatusText() const;
    
    // ========== 依赖（通过自动注入设置）==========
    MotorService* m_motorService = nullptr;
    CylinderService* m_cylinderService = nullptr;
    CameraService* m_cameraService = nullptr;
    JoystickService* m_joystickService = nullptr;
    
    // ========== 连接状态缓存 ==========
    QMap<int, bool> m_motorConnections;      // motorId -> connected
    QMap<int, bool> m_cylinderConnections;   // cylinderId -> connected
    QMap<int, bool> m_cameraConnections;     // cameraId -> connected
    QMap<int, bool> m_joystickConnections;   // joystickId -> connected
    
    // ========== 常量 ==========
    static constexpr int MOTOR_COUNT = 6;
    static constexpr int CYLINDER_COUNT = 6;
    static constexpr int CAMERA_COUNT = 2;
    static constexpr int JOYSTICK_COUNT = 2;
    static constexpr int TOTAL_DEVICE_COUNT = 16;
};
```

### 自动依赖注入配置

需要在 `ServiceContainer_impl.h` 中添加 CameraService 的 SFINAE 检测：

```cpp
// 在 ServiceContainer_impl.h 中添加
HAS_SETTER(CameraService);

// 在 injectCommonDependencies 中添加
AUTO_INJECT(CameraService, CameraService);
```

### 信号槽连接

```cpp
void DeviceStatusViewModel::connectServiceSignals()
{
    // 电机状态变化 -> 更新连接状态
    connect(m_motorService, &MotorService::motorStateChanged,
            this, &DeviceStatusViewModel::onMotorStateChanged);
    
    // 油缸状态变化 -> 更新连接状态
    connect(m_cylinderService, &CylinderService::cylinderStateChanged,
            this, &DeviceStatusViewModel::onCylinderStateChanged);
    
    // 相机状态变化 -> 更新连接状态
    connect(m_cameraService, &CameraService::cameraStateChanged,
            this, &DeviceStatusViewModel::onCameraStateChanged);
    
    // 手柄连接/断开
    connect(m_joystickService, &JoystickService::joystickConnected,
            this, &DeviceStatusViewModel::onJoystickConnected);
    connect(m_joystickService, &JoystickService::joystickDisconnected,
            this, &DeviceStatusViewModel::onJoystickDisconnected);
}
```

## Data Models

### 连接状态判断逻辑

| 设备类型 | 连接判断依据 |
|---------|-------------|
| 电机 | `MotorInfo` 中的状态位或超时检测 |
| 油缸 | `CylinderStateEnum` 不为 DISCONNECTED |
| 相机 | `CameraInfo.connectionState` 不为 Offline |
| 手柄 | `JoystickService::joystickConnected/Disconnected` 信号 |

### 整体状态文本

| 条件 | overallStatus 文本 |
|------|-------------------|
| 所有设备在线 | "全部就绪" |
| 部分设备在线 | "部分离线 (X/16)" |
| 所有设备离线 | "全部离线" |

## Correctness Properties

*A property is a characteristic or behavior that should hold true across all valid executions of a system-essentially, a formal statement about what the system should do. Properties serve as the bridge between human-readable specifications and machine-verifiable correctness guarantees.*

### Property 1: 连接计数一致性

*For any* 设备类型（电机/油缸/相机/手柄），`connectedXxxCount` 属性值应该等于所有 `isXxxConnected(id)` 返回 true 的设备数量之和。

**Validates: Requirements 1.4, 2.4, 3.4, 4.4**

### Property 2: 聚合状态一致性

*For any* 设备连接状态组合，`connectedDeviceCount` 应该等于 `connectedMotorCount + connectedCylinderCount + connectedCameraCount + connectedJoystickCount`。

**Validates: Requirements 5.5**

### Property 3: allDevicesReady 一致性

*For any* 设备连接状态组合，`allDevicesReady` 应该等于 `connectedDeviceCount == totalDeviceCount`。

**Validates: Requirements 5.1**

### Property 4: 状态变化信号触发

*For any* 设备连接状态变化，对应的 `xxxConnectionChanged` 信号应该被发出，且 `overallStatusChanged` 信号也应该被发出。

**Validates: Requirements 1.5, 2.5, 3.5, 4.7, 5.3**

### Property 5: 手柄便捷属性一致性

*For any* 手柄连接状态，`leftJoystickConnected` 应该等于 `isJoystickConnected(0)`，`rightJoystickConnected` 应该等于 `isJoystickConnected(1)`。

**Validates: Requirements 4.5, 4.6**

## Error Handling

| 错误场景 | 处理方式 |
|---------|---------|
| Service 未注入 | `initialize()` 时记录警告日志，相关功能不可用 |
| 无效设备 ID | `isXxxConnected()` 返回 false |
| Service 信号断开 | 状态保持最后已知值 |

## Testing Strategy

### 单元测试

使用 Qt Test 框架：

1. **属性测试**：验证各属性的初始值和更新逻辑
2. **信号测试**：验证状态变化时信号正确发出
3. **边界测试**：验证无效 ID 的处理

### 属性测试（Property-Based Testing）

使用 RapidCheck 库：

1. **连接计数一致性**：生成随机连接状态，验证计数属性
2. **聚合状态一致性**：生成随机连接状态，验证聚合属性
3. **信号触发**：生成随机状态变化序列，验证信号发出

**测试框架配置：**
- 每个属性测试运行至少 100 次迭代
- 使用 `rc::gen::inRange<int>(1, 6)` 生成有效电机/油缸 ID
- 使用 `rc::gen::inRange<int>(1, 2)` 生成有效相机/手柄 ID
