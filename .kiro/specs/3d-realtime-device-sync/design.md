# Design Document: 3D Realtime Device Sync

## Overview

本设计实现3D模型与实际设备（电机、油缸）反馈数据的实时同步。通过将 `ThreeDViewModel` 直接与 `MotorService`/`CylinderService` 的信号连接，实现设备状态变化时自动更新3D模型的Transform。

### 设计决策

**为什么选择直接连接 Service 而不是 ViewModel？**

1. **低延迟**: 直接从 Service 获取数据，减少中间层，降低延迟
2. **职责清晰**: ThreeDViewModel 的职责是"监听设备状态并更新3D模型"，直接从 Service 获取数据更符合这个职责
3. **独立性**: 不依赖其他 ViewModel 的实现，更容易测试和维护
4. **数据直接**: MotorService 的信号直接携带 MotorInfo 数据，无需额外查询

### 设计目标

1. **低延迟**: 设备状态变化到3D模型更新的延迟 < 50ms
2. **高性能**: 使用事件合帧机制，避免过度渲染，保持60FPS
3. **松耦合**: 通过依赖注入实现组件解耦，便于测试和维护
4. **可靠性**: 支持 Service 不可用时的降级运行（手动模式）

## Architecture

```
┌─────────────────────────────────────────────────────────────────┐
│                        QML Layer                                 │
│  ┌─────────────────┐                                            │
│  │  ThreeDView.qml │ ◄─── threeDViewModel (context property)    │
│  └────────┬────────┘                                            │
└───────────┼─────────────────────────────────────────────────────┘
            │
┌───────────▼─────────────────────────────────────────────────────┐
│                     ViewModel Layer                              │
│                                                                  │
│  ┌──────────────────────────────────────────────────────────┐   │
│  │                   ThreeDViewModel                         │   │
│  │  ┌───────────────┐  ┌─────────────────┐  ┌────────────┐  │   │
│  │  │m_motorService │  │m_cylinderService│  │m_sceneAdapter│ │   │
│  │  └───────┬───────┘  └────────┬────────┘  └──────┬─────┘  │   │
│  │          │                   │                   │        │   │
│  │  ┌───────▼───────────────────▼───────┐          │        │   │
│  │  │      Pending Position Queue       │          │        │   │
│  │  │  m_pendingMotorPositions          │          │        │   │
│  │  │  m_pendingCylinderPositions       │          │        │   │
│  │  └───────────────┬───────────────────┘          │        │   │
│  │                  │ (16ms flush timer)           │        │   │
│  │                  └──────────────────────────────┘        │   │
│  └──────────────────────────────────────────────────────────┘   │
└─────────────────────────────────────────────────────────────────┘
            ▲                           ▲
            │ signals                   │
┌───────────┴───────────┐   ┌──────────┴──────────┐
│     MotorService      │   │   CylinderService   │
│  motorStateChanged()  │   │cylinderPositionChanged()│
└───────────────────────┘   └─────────────────────┘
```

### 数据流

1. **设备数据接收**: `MotorService`/`CylinderService` 从串口接收设备反馈数据
2. **Service信号**: 服务发射 `motorStateChanged(quint8, MotorInfo)`/`cylinderPositionChanged(quint8, float)` 信号
3. **事件缓存**: `ThreeDViewModel` 直接接收信号，从信号参数提取位置数据存入 pending queue
4. **批量刷新**: 16ms定时器触发，批量更新所有 pending 位置到 `ThreeDSceneAdapter`
5. **Transform应用**: `ThreeDSceneAdapter` 根据映射配置计算并应用Transform

## Components and Interfaces

### ThreeDViewModel (修改)

```cpp
class ThreeDViewModel : public QObject
{
    Q_OBJECT
    
public:
    // 新增：依赖注入接口（直接注入 Service）
    void setMotorService(MotorService* motorService);
    void setCylinderService(CylinderService* cylinderService);
    
    // 现有接口保持不变
    Q_INVOKABLE void initialize();
    Q_INVOKABLE void startMonitoring();
    Q_INVOKABLE void stopMonitoring();
    Q_INVOKABLE void syncAllFromState();
    
private slots:
    // 新增：设备状态变化槽函数
    void onMotorStateChanged(quint8 motorId, const MotorInfo& info);
    void onCylinderPositionChanged(quint8 cylinderId, float position);
    
private:
    // 新增：Service 引用
    MotorService* m_motorService = nullptr;
    CylinderService* m_cylinderService = nullptr;
    
    // 现有成员保持不变
    ThreeDSceneAdapter* m_sceneAdapter;
    QTimer m_flushTimer;
    QMap<int, double> m_pendingMotorPositions;
    QMap<int, double> m_pendingCylinderPositions;
};
```

### ViewModelFactory (修改)

```cpp
class ViewModelFactory : public QObject
{
    // 新增：创建 ThreeDViewModel 的方法
    ThreeDViewModel* createThreeDViewModel(QQmlApplicationEngine* engine);
    
private:
    // 新增：缓存 ThreeDViewModel
    ThreeDViewModel* m_threeDViewModel = nullptr;
};
```

### ThreeDSceneAdapter (现有，无需修改)

现有的 `ThreeDSceneAdapter` 已经实现了所有需要的功能：
- `loadMappingConfig()`: 加载映射配置
- `updateMotorPosition()`: 更新电机位置
- `updateCylinderPosition()`: 更新油缸位置
- `applyTransform()`: 应用Transform变换（包含scale/offset计算和范围限制）

## Data Models

### 信号连接关系

| Source | Signal | Target | Slot |
|--------|--------|--------|------|
| MotorService | motorStateChanged(quint8, MotorInfo) | ThreeDViewModel | onMotorStateChanged |
| CylinderService | cylinderPositionChanged(quint8, float) | ThreeDViewModel | onCylinderPositionChanged |

### 数据获取方式

`ThreeDViewModel` 直接从信号参数获取位置数据，无需额外查询：

```cpp
// 电机位置获取 - 直接从信号参数提取
void ThreeDViewModel::onMotorStateChanged(quint8 motorId, const MotorInfo& info) {
    if (!m_autoUpdate) return;
    // 直接从 MotorInfo 提取 position（单位：度）
    m_pendingMotorPositions[motorId] = info.position;
}

// 油缸位置获取 - 信号直接携带位置值
void ThreeDViewModel::onCylinderPositionChanged(quint8 cylinderId, float position) {
    if (!m_autoUpdate) return;
    // 直接使用信号参数中的 position（单位：mm）
    m_pendingCylinderPositions[cylinderId] = position;
}
```

### 映射配置 (config/3d_mapping.json)

```json
{
    "motors": {
        "1": {
            "node_name": "Motor1_Joint",
            "transform_type": "rotation",
            "axis": "z",
            "scale": 1.0,
            "offset": 0.0,
            "min_value": -180,
            "max_value": 180
        }
    },
    "cylinders": {
        "1": {
            "node_name": "Cylinder1_Piston",
            "transform_type": "translation",
            "axis": "z",
            "scale": 0.001,
            "offset": 0.0,
            "min_value": 0,
            "max_value": 150
        }
    }
}
```

## Correctness Properties

*A property is a characteristic or behavior that should hold true across all valid executions of a system-essentially, a formal statement about what the system should do. Properties serve as the bridge between human-readable specifications and machine-verifiable correctness guarantees.*

### Property 1: Motor position queuing

*For any* MotorService::motorStateChanged signal with motorId (1-6) and MotorInfo, when autoUpdate is enabled, the pending motor positions queue shall contain an entry with that motorId and the position value from MotorInfo.position.

**Validates: Requirements 2.2**

### Property 2: Cylinder position queuing

*For any* CylinderService::cylinderPositionChanged signal with cylinderId (1-6) and position (float), when autoUpdate is enabled, the pending cylinder positions queue shall contain an entry with that cylinderId and position value.

**Validates: Requirements 3.2**

### Property 3: Batch update completeness

*For any* set of pending motor and cylinder positions, after flush timer fires, all pending positions shall be applied to ThreeDSceneAdapter and the pending queues shall be empty.

**Validates: Requirements 2.3, 3.3**

### Property 4: Sync all devices

*For any* set of registered motors and cylinders in the services, when syncAllFromState is called, all current positions shall be queried and applied to ThreeDSceneAdapter.

**Validates: Requirements 5.1, 5.2, 5.3**

### Property 5: Transform formula application

*For any* position value, scale, and offset in the mapping configuration, the transformed value shall equal `position * scale + offset`.

**Validates: Requirements 7.1, 7.2, 7.4**

### Property 6: Value clamping

*For any* transformed value that exceeds the configured min_value or max_value, the applied value shall be clamped to the range [min_value * scale, max_value * scale].

**Validates: Requirements 7.3**

### Property 7: Node validation reporting

*For any* mapping configuration with N motor mappings and M cylinder mappings, after validation, the reported motor count shall equal the number of successfully found motor nodes, and the reported cylinder count shall equal the number of successfully found cylinder nodes.

**Validates: Requirements 6.1, 6.3**

### Property 8: Missing node signaling

*For any* node_name in the mapping configuration that does not exist in the FBX model, the nodeNotFound signal shall be emitted with that exact node_name.

**Validates: Requirements 6.2**

## Error Handling

| Error Condition | Handling Strategy |
|-----------------|-------------------|
| MotorService is null | Log warning, continue in manual-only mode, autoUpdate disabled |
| CylinderService is null | Log warning, continue in manual-only mode, autoUpdate disabled |
| Node not found in FBX | Emit nodeNotFound signal, skip mapping for that device |
| Invalid mapping config | Log error, return false from loadMappingConfig |
| Transform component missing | Create new QTransform and attach to entity |
| Service disconnected during runtime | Gracefully handle, log warning, continue with cached data |

## Testing Strategy

### Unit Tests

1. **依赖注入测试**: 验证 setter 方法正确存储服务引用
2. **信号连接测试**: 验证 startMonitoring/stopMonitoring 正确连接/断开信号
3. **QML注册测试**: 验证 ViewModelFactory 正确注册 threeDViewModel 到 QML 上下文

### Property-Based Tests

使用 Qt Test 框架配合自定义数据生成器进行属性测试。

**测试库**: Qt Test (QTest) + 自定义随机数据生成

**测试配置**: 每个属性测试运行 100 次迭代

**测试标注格式**: `**Feature: 3d-realtime-device-sync, Property {number}: {property_text}**`

#### Property Test 1: Motor position queuing
- 生成随机 motorId (1-6) 和随机 MotorInfo
- 调用 onMotorStateChanged
- 验证 pending queue 包含正确的 motorId 和 position

#### Property Test 2: Cylinder position queuing
- 生成随机 cylinderId (1-6) 和随机 position (0-150)
- 调用 onCylinderPositionChanged
- 验证 pending queue 包含正确的 cylinderId 和 position

#### Property Test 3: Batch update completeness
- 生成随机数量的 pending positions
- 调用 flushPending
- 验证所有位置已应用且 pending queues 为空

#### Property Test 4: Transform formula application
- 生成随机 position, scale, offset
- 调用 applyTransform
- 验证结果等于 position * scale + offset

#### Property Test 5: Value clamping
- 生成超出范围的 transformed value
- 调用 applyTransform
- 验证结果被正确钳位

#### Property Test 6: Node validation reporting
- 生成包含存在和不存在节点的映射配置
- 调用 rebuildMappings
- 验证报告的计数与实际成功映射数匹配

#### Property Test 7: Missing node signaling
- 生成包含不存在节点的映射配置
- 连接 nodeNotFound 信号
- 调用 rebuildMappings
- 验证信号发射了正确的节点名称
