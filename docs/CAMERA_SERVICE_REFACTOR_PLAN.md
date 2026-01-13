# CameraService 渐进式重构计划

## 📊 当前状态评估

**CameraService.cpp: 2900+ 行，51个方法**

### 功能模块代码量分布：
```
事件处理            : 314 行  ⚠️ 最大，优先重构
录制控制            : 250 行  ⚠️ 次优先
相机注册/注销       : 250 行
状态判断            : 227 行
自动跟踪            : 222 行
设备参数设置        : 213 行
变焦和重启          : 201 行
PTZ控制             : 175 行  ⭐ 刚添加居中功能，需要独立
视频解码器管理      : 166 行
视频流控制          : 154 行
设备信息请求        : 124 行
PTZ协议             : 91 行
AI跟踪器注册        : 89 行
```

## 🎯 重构目标

1. **降低耦合度**：将不同职责的代码解耦
2. **提高可测试性**：独立模块易于单元测试
3. **增强可维护性**：修改一个功能不影响其他功能
4. **保持接口稳定**：外部调用不受影响

## 📋 渐进式重构阶段

### 阶段1：提取 GimbalController（PTZ控制）✅ 当前
**优先级：🔴 高**  
**原因：** 刚添加居中功能，PTZ逻辑将继续增长

**提取功能：**
- 云台姿态控制（setGimbalAttitude）
- 云台速度控制（controlGimbal）
- 变焦控制（setManualZoom）
- 目标居中（centerTarget）⭐ 新增
- 云台限位检查
- 坐标转换（像素→角度）

**新增文件：**
```
src/services/device/camera/
├── GimbalController.h         // 云台控制器接口
├── GimbalController.cpp
├── GimbalLimits.h             // 云台限位配置
└── CoordinateTransform.h      // 坐标转换工具
```

**预计收益：**
- CameraService 减少 ~400 行
- PTZ逻辑独立测试
- 便于支持不同型号云台（多态）

---

### 阶段2：提取 VideoStreamManager（视频流管理）
**优先级：🟡 中**  
**原因：** 视频流+解码器逻辑相对独立

**提取功能：**
- 视频流启动/停止/暂停
- 解码器生命周期管理
- RTSP连接管理
- 帧率统计

**新增文件：**
```
src/services/device/camera/
├── VideoStreamManager.h
├── VideoStreamManager.cpp
└── VideoStreamState.h         // 视频流状态管理
```

**预计收益：**
- CameraService 减少 ~320 行
- 视频流逻辑复用（多相机共享）
- 便于支持多种视频源（RTSP/文件/USB）

---

### 阶段3：提取 RecordingManager（录制管理）
**优先级：🟡 中**  
**原因：** 录制功能独立性强

**提取功能：**
- 录制启动/停止/暂停
- 文件管理
- 编码器任务调度
- 录制状态维护

**新增文件：**
```
src/services/device/camera/
├── RecordingManager.h
├── RecordingManager.cpp
└── RecordingConfig.h          // 录制配置
```

**预计收益：**
- CameraService 减少 ~250 行
- 录制功能独立测试
- 便于扩展多种录制格式

---

### 阶段4：提取 CameraStateMonitor（状态监测）
**优先级：🟢 低**  
**原因：** 当前工作正常，不紧急

**提取功能：**
- 心跳监测
- 连接状态判断
- UDP/Video状态维护
- 探测定时器管理

**新增文件：**
```
src/services/device/camera/
├── CameraStateMonitor.h
├── CameraStateMonitor.cpp
└── HeartbeatStrategy.h        // 心跳策略接口
```

**预计收益：**
- CameraService 减少 ~230 行
- 状态逻辑清晰
- 便于实现不同监测策略

---

### 阶段5：提取 EventDispatcher（事件处理）
**优先级：🟢 低**  
**原因：** 代码量最大，但逻辑简单（大量if-else）

**提取功能：**
- UDP数据解析
- 事件分发
- 信号发射

**新增文件：**
```
src/services/device/camera/
├── CameraEventDispatcher.h
├── CameraEventDispatcher.cpp
└── ResponseHandler.h          // 响应处理器接口
```

**预计收益：**
- CameraService 减少 ~310 行
- 事件处理可扩展（策略模式）
- 便于添加新协议命令

---

## 🏗️ 重构后的架构

```cpp
CameraService (协调者 Facade)
    ├── 职责：相机注册、依赖注入、外部接口
    ├── 代码量：~800 行（从2900行减少到800行）
    │
    ├── CameraContext (每个相机一个实例)
    │   ├── GimbalController          // PTZ控制
    │   ├── VideoStreamManager        // 视频流
    │   ├── RecordingManager          // 录制
    │   ├── CameraStateMonitor        // 状态监测
    │   └── CameraEventDispatcher     // 事件处理
    │
    └── 外部依赖
        ├── CommunicationService      // UDP通信
        └── AITrackingService         // AI跟踪
```

## 📐 设计原则

1. **单一职责原则（SRP）**：每个类只负责一个功能领域
2. **依赖注入（DI）**：通过构造函数注入依赖
3. **接口隔离（ISP）**：定义最小接口
4. **开闭原则（OCP）**：对扩展开放，对修改封闭

## 🔄 重构步骤（阶段1：GimbalController）

### Step 1: 创建接口和数据结构
```cpp
// src/services/device/camera/GimbalLimits.h
struct GimbalLimits {
    float pitch_min = -90.0f;
    float pitch_max = 30.0f;
    float yaw_min = -120.0f;
    float yaw_max = 120.0f;
};

struct CameraFOV {
    float horizontal_deg = 63.7f;
    float vertical_deg = 37.3f;
};
```

### Step 2: 实现 GimbalController
```cpp
class GimbalController {
public:
    explicit GimbalController(CommunicationService* commService,
                             const QString& connectionId,
                             const GimbalLimits& limits,
                             const CameraFOV& fov);
    
    // PTZ控制
    bool moveTo(float pitch, float yaw);
    bool moveBy(float deltaPitch, float deltaYaw);
    bool moveWithSpeed(float panSpeed, float tiltSpeed);
    bool stop();
    
    // 变焦控制
    bool zoom(int direction);
    
    // 目标居中
    CenterTargetResult centerTarget(const QRectF& bbox,
                                   const QSize& screenSize,
                                   bool waitForCompletion = true);
    
    // 姿态查询
    void requestAttitude();
    QPointF getCurrentAttitude() const;
    
private:
    // 辅助方法
    void applyLimits(float& pitch, float& yaw);
    QPointF pixelToAngle(const QPointF& pixel, const QSize& screen);
    QPointF angleToPixel(const QPointF& angle, const QSize& screen);
    
    CommunicationService* m_commService;
    QString m_connectionId;
    GimbalLimits m_limits;
    CameraFOV m_fov;
    QPointF m_currentAttitude;  // (pitch, yaw)
    quint16 m_sequenceNumber = 0;
};
```

### Step 3: 在 CameraService 中集成
```cpp
// CameraContext 添加成员
struct CameraContext {
    // ... 现有成员 ...
    std::unique_ptr<GimbalController> gimbalController;
};

// 在 registerCamera 中初始化
ctx.gimbalController = std::make_unique<GimbalController>(
    m_communicationService,
    ctx.udpConnectionId,
    getGimbalLimits(params.id),  // 从配置读取
    getCameraFOV(params.id)
);

// 委托实现
bool CameraService::setGimbalAttitude(quint8 cameraId, float pitch, float yaw) {
    auto& ctx = m_cameras[cameraId];
    return ctx.gimbalController->moveTo(pitch, yaw);
}

CameraService::CenterTargetResult CameraService::centerTarget(
    quint8 cameraId, const QRectF& bbox, bool waitForCompletion) {
    
    auto& ctx = m_cameras[cameraId];
    auto result = ctx.gimbalController->centerTarget(
        bbox, 
        QSize(1920, 1080),
        waitForCompletion
    );
    
    // 转换内部结果为外部格式
    CenterTargetResult externalResult;
    externalResult.success = result.success;
    // ... 填充其他字段 ...
    return externalResult;
}
```

### Step 4: 编写单元测试
```cpp
// tests/gimbal_controller_test.cpp
TEST(GimbalController, CenterTarget) {
    MockCommunicationService mockComm;
    GimbalLimits limits;
    CameraFOV fov;
    
    GimbalController controller(&mockComm, "test_conn", limits, fov);
    
    QRectF bbox(1200, 800, 200, 150);  // 目标在右下
    auto result = controller.centerTarget(bbox, QSize(1920, 1080), false);
    
    EXPECT_TRUE(result.success);
    EXPECT_GT(result.actualDeltaYaw, 0);    // 应该向右转
    EXPECT_LT(result.actualDeltaPitch, 0);   // 应该向下转
}
```

### Step 5: 验证并清理
- 运行所有测试
- 检查外部接口是否正常
- 删除 CameraService 中被提取的代码
- 更新文档

## 📅 实施时间表

| 阶段 | 预计工作量 | 时间安排 |
|------|-----------|---------|
| 阶段1: GimbalController | 2-3天 | 本周 |
| 阶段2: VideoStreamManager | 2-3天 | 下周 |
| 阶段3: RecordingManager | 1-2天 | 2周后 |
| 阶段4: CameraStateMonitor | 2天 | 3周后 |
| 阶段5: EventDispatcher | 1-2天 | 可选 |

## ✅ 验收标准

每个阶段完成后需满足：
1. ✅ 所有现有功能正常工作
2. ✅ 单元测试覆盖率 > 80%
3. ✅ CameraService 代码量减少
4. ✅ 外部接口保持兼容
5. ✅ 编译无警告

## 🚀 下一步行动

**立即开始阶段1：提取 GimbalController**
- [ ] 创建 GimbalController.h/cpp
- [ ] 创建 GimbalLimits.h
- [ ] 创建 CoordinateTransform.h
- [ ] 迁移 centerTarget 方法
- [ ] 迁移 setGimbalAttitude 方法
- [ ] 迁移 controlGimbal 方法
- [ ] 迁移 setManualZoom 方法
- [ ] 编写单元测试
- [ ] 集成到 CameraService
- [ ] 验证功能完整性

---

**文档版本：** v1.0  
**创建时间：** 2026-01-06  
**最后更新：** 2026-01-06
