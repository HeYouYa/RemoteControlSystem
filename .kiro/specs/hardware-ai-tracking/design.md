# Design Document

## Overview

本设计文档描述硬件AI跟踪功能的技术实现方案。该功能通过新增AITrackingService服务层和HardwareAITracker跟踪器，实现与思翼AI跟踪模块II的通信和控制。采用依赖注入方式与现有CameraService集成，最小化对现有代码的侵入。

## Architecture

```
┌─────────────────────────────────────────────────────────────┐
│                      应用层 (Application)                    │
│  - 初始化AITrackingService                                   │
│  - 注入到CameraService                                       │
└─────────────────────────────────────────────────────────────┘
                              ↓
┌─────────────────────────────────────────────────────────────┐
│                      服务层 (Service)                         │
│  ┌──────────────────────────────────────────────────────┐   │
│  │                   CameraService (扩展)                │   │
│  │  - setAITrackingService() 依赖注入                    │   │
│  │  - startTracking() 委托给AITrackingService            │   │
│  │  - stopTracking() 委托给AITrackingService             │   │
│  └──────────────────────────────────────────────────────┘   │
│                              ↓                               │
│  ┌──────────────────────────────────────────────────────┐   │
│  │              AITrackingService (新增)                 │   │
│  │  - 管理HardwareAITracker实例                          │   │
│  │  - 坐标转换（视频坐标 ↔ AI模块坐标）                  │   │
│  │  - 跟踪状态管理和事件发布                             │   │
│  └──────────────────────────────────────────────────────┘   │
└─────────────────────────────────────────────────────────────┘
                              ↓
┌─────────────────────────────────────────────────────────────┐
│                    领域层 (Domain)                            │
│  ┌──────────────────┐  ┌──────────────────┐                 │
│  │ AITrackingCodec  │  │HardwareAITracker │                 │
│  │ - 协议编解码      │  │ - UDP通信管理    │                 │
│  │ - CRC校验        │  │ - 命令发送       │                 │
│  └──────────────────┘  │ - 数据流接收     │                 │
│                        └──────────────────┘                 │
│  ┌──────────────────────────────────────────────────────┐   │
│  │              AITrackingTypes (新增)                   │   │
│  │  - AITrackingState, AITargetType                      │   │
│  │  - AITrackingTargetInfo, AITrackingConfig             │   │
│  └──────────────────────────────────────────────────────┘   │
└─────────────────────────────────────────────────────────────┘
                              ↓
┌─────────────────────────────────────────────────────────────┐
│                  基础设施层 (Infrastructure)                  │
│  ┌──────────────────────────────────────────────────────┐   │
│  │           CommunicationService (复用)                 │   │
│  │  - 创建AI模块UDP连接 (UDP_AI01)                       │   │
│  │  - 注册AI模块数据回调                                 │   │
│  └──────────────────────────────────────────────────────┘   │
└─────────────────────────────────────────────────────────────┘
```

## Components and Interfaces

### 1. AITrackingTypes (类型定义)

**文件**: `src/domain/devices/ai/types/AITrackingTypes.h`

```cpp
namespace RCS {

enum class AITrackingState {
    Idle = 0,           // 空闲
    Recognizing,        // 识别中
    Tracking,           // 跟踪中
    TrackingLost,       // 跟踪丢失
    TrackingFailed      // 跟踪失败
};

enum class AITargetType : quint8 {
    Person = 0, Car = 1, Bus = 2, Truck = 3, 
    Boat = 4, Insulator = 5, Arbitrary = 255
};

enum class AITrackStatusCode : quint8 {
    NormalAI = 0, IntermittentLost = 1, 
    Lost = 2, Cancelled = 3, NormalArbitrary = 4
};

struct AITrackingTargetInfo {
    quint16 pos_x, pos_y;           // AI模块坐标(1280x720)
    quint16 pos_width, pos_height;
    AITargetType targetType;
    AITrackStatusCode trackStatus;
    
    QRectF toVideoRect(int w, int h) const;
};

struct AITrackingConfig {
    bool enabled = false;
    QString aiModuleIp;
    quint16 aiModulePort = 37260;
};

}
```

### 2. AITrackingCodec (协议编解码器)

**文件**: `src/domain/devices/ai/codecs/AITrackingCodec.h/cpp`

```cpp
class AITrackingCodec {
public:
    // 命令ID
    static constexpr quint8 CMD_AI_SET_TRACKING_TARGET = 0x06;
    static constexpr quint8 CMD_AI_SET_STREAM_STATUS = 0x09;
    static constexpr quint8 CMD_AI_COORD_STREAM = 0x0A;
    
    // 命令构建
    static QByteArray buildSetTrackingTargetCommand(
        const QRectF& bbox, bool enable, quint16 seq);
    static QByteArray buildSetCoordStreamCommand(bool enable, quint16 seq);
    
    // 响应解析
    static bool parseTrackingCoordStream(
        const QByteArray& payload, AITrackingTargetInfo& target);
    static bool parsePacket(
        const QByteArray& packet, quint8& cmdId, QByteArray& payload);
    
private:
    static quint16 calculateCRC16(const QByteArray& data);
    static QByteArray buildCommand(quint8 cmdId, const QByteArray& payload, quint16 seq);
};
```

### 3. HardwareAITracker (硬件AI跟踪器)

**文件**: `src/domain/devices/ai/trackers/HardwareAITracker.h/cpp`

```cpp
class HardwareAITracker : public QObject {
    Q_OBJECT
public:
    explicit HardwareAITracker(QObject* parent = nullptr);
    
    void setCommunicationService(CommunicationService* service);
    bool initialize(const QString& aiModuleIp, quint16 aiModulePort);
    void shutdown();
    
    bool startTracking(const QRectF& bbox);  // bbox为AI模块坐标
    bool stopTracking();
    bool enableTrackingStream(bool enable);
    
    AITrackingState getState() const;
    AITrackingTargetInfo getCurrentTarget() const;
    
signals:
    void trackingTargetUpdated(const AITrackingTargetInfo& target);
    void trackingStateChanged(AITrackingState state);
    void trackingLost();
    void errorOccurred(const QString& error);
    
private slots:
    void onAIModuleDataReceived(const QString& connectionId, const QByteArray& data);
    
private:
    CommunicationService* m_commService = nullptr;
    QString m_connectionId;
    quint16 m_sequenceNumber = 0;
    AITrackingState m_state = AITrackingState::Idle;
    AITrackingTargetInfo m_currentTarget;
    QString m_aiCallbackId;
};
```

### 4. AITrackingService (AI跟踪服务)

**文件**: `src/services/ai/AITrackingService.h/cpp`

```cpp
class AITrackingService : public BaseService {
    Q_OBJECT
public:
    explicit AITrackingService(QObject* parent = nullptr);
    
    void setCommunicationService(CommunicationService* service);
    
    // 跟踪器管理
    bool registerHardwareTracker(quint8 cameraId, const AITrackingConfig& config);
    void unregisterTracker(quint8 cameraId);
    bool hasTracker(quint8 cameraId) const;
    
    // 跟踪控制
    bool startTracking(quint8 cameraId, const QRectF& bbox, const QSize& videoSize);
    bool stopTracking(quint8 cameraId);
    
    AITrackingState getTrackingState(quint8 cameraId) const;
    AITrackingTargetInfo getCurrentTarget(quint8 cameraId) const;
    
signals:
    void trackingTargetUpdated(quint8 cameraId, const AITrackingTargetInfo& target);
    void trackingStateChanged(quint8 cameraId, AITrackingState state);
    void trackingLost(quint8 cameraId);
    void trackerError(quint8 cameraId, const QString& error);
    
protected:
    bool doInitialize() override;
    bool doStart() override;
    void doStop() override;
    void doShutdown() override;
    
private:
    QMap<quint8, std::unique_ptr<HardwareAITracker>> m_trackers;
    mutable QMutex m_mutex;
    CommunicationService* m_communicationService = nullptr;
};
```

### 5. CameraService扩展

**修改文件**: `src/services/device/CameraService.h/cpp`

```cpp
// 新增成员
class CameraService {
public:
    void setAITrackingService(AITrackingService* aiService);
    
private:
    AITrackingService* m_aiTrackingService = nullptr;
};

// 修改startTracking实现
bool CameraService::startTracking(quint8 cameraId, const QRectF& bbox) {
    // 检查前置条件
    // 如果有AI跟踪服务，委托处理
    if (m_aiTrackingService && m_aiTrackingService->hasTracker(cameraId)) {
        QSize videoSize = getVideoSize(cameraId);
        return m_aiTrackingService->startTracking(cameraId, bbox, videoSize);
    }
    // 否则使用占位实现
    return placeholderTracking(cameraId, bbox);
}
```

## Data Models

### 协议数据格式

**帧结构** (与CameraCodec相同):
```
STX(0x6655,LE) | CTRL(1B) | LEN(2B,LE) | SEQ(2B,LE) | CMD(1B) | DATA | CRC16(2B,LE)
```

**设置跟踪目标命令 (0x06)**:
```
DATA: center_x(2B,LE) | center_y(2B,LE) | width(2B,LE) | height(2B,LE) | enable(1B)
```

**跟踪坐标流数据 (0x0A)**:
```
DATA: pos_x(2B,LE) | pos_y(2B,LE) | width(2B,LE) | height(2B,LE) | target_id(1B) | track_status(1B)
```

### 坐标转换

```cpp
// 视频坐标 -> AI模块坐标
QRectF videoToAI(const QRectF& bbox, const QSize& videoSize) {
    float scaleX = 1280.0f / videoSize.width();
    float scaleY = 720.0f / videoSize.height();
    return QRectF(bbox.x() * scaleX, bbox.y() * scaleY,
                  bbox.width() * scaleX, bbox.height() * scaleY);
}

// AI模块坐标 -> 视频坐标
QRectF aiToVideo(const QRectF& bbox, const QSize& videoSize) {
    float scaleX = videoSize.width() / 1280.0f;
    float scaleY = videoSize.height() / 720.0f;
    return QRectF(bbox.x() * scaleX, bbox.y() * scaleY,
                  bbox.width() * scaleX, bbox.height() * scaleY);
}
```

## Correctness Properties

*A property is a characteristic or behavior that should hold true across all valid executions of a system-essentially, a formal statement about what the system should do. Properties serve as the bridge between human-readable specifications and machine-verifiable correctness guarantees.*

Based on the prework analysis, the following correctness properties have been identified:

### Property 1: Coordinate conversion round-trip consistency
*For any* valid video coordinate bbox and video size, converting from video coordinates to AI module coordinates and back should produce coordinates equivalent to the original (within floating-point tolerance).
**Validates: Requirements 1.1, 2.1**

### Property 2: Protocol encoding/decoding round-trip
*For any* valid AITrackingTargetInfo, encoding it into a protocol frame and then decoding should produce an equivalent AITrackingTargetInfo.
**Validates: Requirements 5.1, 5.2, 5.3**

### Property 3: Invalid bbox rejection
*For any* bbox that is invalid (width < 10 pixels, height < 10 pixels, or extends beyond video boundaries), startTracking should return false and not change tracking state.
**Validates: Requirements 1.4**

### Property 4: Tracking delegation with AI service
*For any* cameraId that has a registered AI tracker, calling CameraService.startTracking should delegate to AITrackingService.startTracking.
**Validates: Requirements 4.2**

### Property 5: Stop tracking restores manual mode
*For any* camera that is currently in tracking mode, calling stopTracking should set controlMode to Manual and isTracking to false.
**Validates: Requirements 1.3, 4.3**

### Property 6: Tracking state update on target info
*For any* valid tracking coordinate stream data received, the tracker state should be updated to reflect the new target position and tracking status.
**Validates: Requirements 2.1, 2.2**

### Property 7: CRC validation rejects corrupted data
*For any* protocol frame with incorrect CRC, parsePacket should return false.
**Validates: Requirements 5.4**

## Error Handling

### Error Codes

```cpp
namespace ErrorCodes {
    constexpr int AI_TRACKER_NOT_FOUND = 5001;
    constexpr int AI_MODULE_NOT_CONNECTED = 5002;
    constexpr int AI_TRACKING_FAILED = 5003;
    constexpr int AI_INVALID_BBOX = 5004;
    constexpr int AI_COORD_CONVERSION_FAILED = 5005;
    constexpr int AI_PROTOCOL_ERROR = 5006;
}
```

### Error Handling Strategy

1. **连接错误**: HardwareAITracker检测UDP超时，发出errorOccurred信号，状态设为Idle
2. **协议错误**: AITrackingCodec返回解析失败，记录警告日志，丢弃无效数据
3. **无效参数**: AITrackingService验证bbox有效性，无效时返回false并报告错误
4. **服务不可用**: CameraService检测AITrackingService是否存在，不存在时使用占位实现

## Testing Strategy

### Unit Testing

使用Qt Test框架进行单元测试：

1. **AITrackingCodec测试**
   - 命令构建测试（各种参数组合）
   - 响应解析测试（有效数据）
   - CRC校验测试（有效和无效CRC）

2. **坐标转换测试**
   - 视频坐标到AI坐标转换
   - AI坐标到视频坐标转换
   - 边界条件测试

3. **AITrackingService测试**
   - 跟踪器注册/注销
   - 跟踪启动/停止
   - 状态管理

### Property-Based Testing

使用**RapidCheck**库进行属性测试（Qt/C++生态中的PBT库）：

```cpp
#include <rapidcheck.h>

// Property 1: 坐标转换往返一致性
RC_GTEST_PROP(CoordinateConversion, RoundTrip, ()) {
    auto x = *rc::gen::inRange(0, 1920);
    auto y = *rc::gen::inRange(0, 1080);
    auto w = *rc::gen::inRange(10, 200);
    auto h = *rc::gen::inRange(10, 200);
    
    QRectF original(x, y, w, h);
    QSize videoSize(1920, 1080);
    
    QRectF aiCoords = CoordinateConverter::videoToAI(original, videoSize);
    QRectF backToVideo = CoordinateConverter::aiToVideo(aiCoords, videoSize);
    
    RC_ASSERT(qAbs(original.x() - backToVideo.x()) < 1.0);
    RC_ASSERT(qAbs(original.y() - backToVideo.y()) < 1.0);
}

// Property 2: 协议编解码往返
RC_GTEST_PROP(AITrackingCodec, EncodeDecode, ()) {
    auto pos_x = *rc::gen::inRange<quint16>(0, 1280);
    auto pos_y = *rc::gen::inRange<quint16>(0, 720);
    auto width = *rc::gen::inRange<quint16>(10, 200);
    auto height = *rc::gen::inRange<quint16>(10, 200);
    
    AITrackingTargetInfo original;
    original.pos_x = pos_x;
    original.pos_y = pos_y;
    original.pos_width = width;
    original.pos_height = height;
    
    QByteArray encoded = AITrackingCodec::buildCoordStreamPayload(original);
    AITrackingTargetInfo decoded;
    bool success = AITrackingCodec::parseTrackingCoordStream(encoded, decoded);
    
    RC_ASSERT(success);
    RC_ASSERT(original.pos_x == decoded.pos_x);
    RC_ASSERT(original.pos_y == decoded.pos_y);
}
```

每个属性测试配置运行**100次迭代**以确保覆盖足够的输入空间。

测试文件命名格式：`test_<component>_pbt.cpp`
属性测试注释格式：`// **Feature: hardware-ai-tracking, Property N: <property_text>**`
