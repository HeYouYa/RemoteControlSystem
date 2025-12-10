# Design Document: Software Region Tracking

## Overview

本设计实现基于OpenCV的软件区域跟踪功能，允许用户在视频画面上框选目标区域，系统自动跟踪该区域并控制云台保持目标在画面中心。该功能作为`SoftwareAITracker`集成到现有的`AITrackingService`架构中。

### 核心特性
- 使用OpenCV CSRT/KCF跟踪算法，无需训练模型
- **独立线程处理**：跟踪器运行在独立线程，25fps全帧处理，不阻塞UI
- **双模式云台控制**：角度控制 (0x0E) 优先，速度控制 (0x07) 作为回退
- 像素→角度映射，支持变焦FOV标定
- 支持云台硬件角度限位保护
- ACK闭环反馈，实现精确居中
- 与现有UI框选功能无缝集成

### 设备参数（A8mini）
- **云台限位**：Yaw ±135°, Pitch -90°~+25°
- **FOV（1倍变焦）**：对角93°, 水平81°
- **通信协议**：UDP，端口37260

## Build System Integration (OpenCV)

### CMake配置

```cmake
# 在 src/CMakeLists.txt 中添加
find_package(OpenCV 4.0 REQUIRED COMPONENTS core imgproc video tracking)

if(NOT OpenCV_FOUND)
    message(FATAL_ERROR "OpenCV 4.x not found. Please install OpenCV:\n"
                        "  Ubuntu: sudo apt install libopencv-dev\n"
                        "  macOS: brew install opencv")
endif()

target_link_libraries(${PROJECT_NAME} PRIVATE
    ${OpenCV_LIBS}
)

target_include_directories(${PROJECT_NAME} PRIVATE
    ${OpenCV_INCLUDE_DIRS}
)
```

### qmake配置（备选）

```pro
# 在 .pro 文件中添加
CONFIG += link_pkgconfig
PKGCONFIG += opencv4

# 或手动指定
INCLUDEPATH += /usr/include/opencv4
LIBS += -lopencv_core -lopencv_imgproc -lopencv_video -lopencv_tracking
```

**Requirements: 0.1, 0.2, 0.3**

## Architecture

### 整体架构

```
┌─────────────────────────────────────────────────────────────────┐
│                         QML UI Layer                             │
│  ┌─────────────────────────────────────────────────────────┐    │
│  │              CameraVideoOverlay.qml (已有)               │    │
│  │  - 框选交互 (MouseArea)                                  │    │
│  │  - 跟踪框显示                                            │    │
│  │  - AITrackingOverlay                                     │    │
│  └─────────────────────────────────────────────────────────┘    │
└─────────────────────────────────────────────────────────────────┘
                              ↓ startTracking(bbox)
┌─────────────────────────────────────────────────────────────────┐
│                       ViewModel Layer                            │
│  ┌─────────────────────────────────────────────────────────┐    │
│  │              CamerasViewModel (已有)                      │    │
│  │  - startTracking(cameraId, x, y, w, h)                   │    │
│  │  - stopTracking(cameraId)                                │    │
│  │  - 信号: trackingUpdated, trackingLost                   │    │
│  └─────────────────────────────────────────────────────────┘    │
└─────────────────────────────────────────────────────────────────┘
                              ↓
┌─────────────────────────────────────────────────────────────────┐
│                        Service Layer                             │
│  ┌─────────────────────────────────────────────────────────┐    │
│  │              CameraService (已有，需扩展)                 │    │
│  │  - startTracking() → 委托给AITrackingService             │    │
│  │  - setGimbalAttitude() → 发送0x0E角度命令 (新增)         │    │
│  │  - controlGimbal() → 发送0x07速度命令                    │    │
│  │  - onUdpDataReceived() → 解析0x0E ACK姿态 (新增)         │    │
│  │  - videoFrameReady信号 → 提供视频帧                       │    │
│  └─────────────────────────────────────────────────────────┘    │
│                              ↓                                   │
│  ┌─────────────────────────────────────────────────────────┐    │
│  │              AITrackingService (已有，需扩展)             │    │
│  │  - registerSoftwareTracker() (新增)                      │    │
│  │  - 管理HardwareAITracker和SoftwareAITracker              │    │
│  │  - 管理跟踪器线程 (m_trackerThread) (新增)               │    │
│  └─────────────────────────────────────────────────────────┘    │
└─────────────────────────────────────────────────────────────────┘
                              ↓
┌─────────────────────────────────────────────────────────────────┐
│                        Tracker Layer (新增)                      │
│  ┌─────────────────────────────────────────────────────────┐    │
│  │              SoftwareAITracker (新增)                     │    │
│  │  - OpenCV跟踪器 (CSRT/KCF)                               │    │
│  │  - 像素→角度映射                                         │    │
│  │  - 双模式云台控制：角度优先 + 速度回退                    │    │
│  │  - 比例外环 + 目标角限速 + 指数平滑                       │    │
│  │  - ACK姿态反馈闭环                                       │    │
│  │  - 角度限位检测                                          │    │
│  │  - 视频帧处理                                            │    │
│  └─────────────────────────────────────────────────────────┘    │
└─────────────────────────────────────────────────────────────────┘
```

### 数据流（角度控制模式）

```
VideoDecoderWorker                    SoftwareAITracker
      │                                      │
      │ frameReady(QImage)                   │
      ├─────────────────────────────────────→│
      │                                      │ QImage → cv::Mat
      │                                      │ tracker->update()
      │                                      │ 计算目标bbox
      │                                      │
      │                               (云台控制计算)
      │                                      │
      │                                      │ 1. 计算像素偏差
      │                                      │    offsetX = target.cx - frame.width/2
      │                                      │    offsetY = target.cy - frame.height/2
      │                                      │
      │                                      │ 2. 死区检测
      │                                      │    if (|offset| < deadZonePx) → 不调整
      │                                      │
      │                                      │ 3. 像素→角度映射
      │                                      │    ex = offsetX / (frame.width/2)  // [-1,1]
      │                                      │    errYaw = ex * HFOV(zoom) / 2
      │                                      │    errPitch = ey * VFOV(zoom) / 2
      │                                      │
      │                                      │ 4. 比例外环计算目标角
      │                                      │    yaw_set = yaw_cur + Kp * errYaw
      │                                      │    pitch_set = pitch_cur + Kp * errPitch
      │                                      │
      │                                      │ 5. 目标角限速 + 平滑 + 限位
      │                                      │
      │                                      ↓
      │                               CameraService.setGimbalAttitude()
      │                                      │
      │                               CameraCodec::buildSetGimbalAttitudePayload()
      │                                      │ pitch_set, yaw_set → int16 (0.1°/LSB)
      │                                      │
      │                               UDP发送 (CMD_SET_GIMBAL_ATTITUDE = 0x0E)
      │                                      │
      │                               云台内部闭环到位
      │                                      │
      │                               0x0E ACK (含当前姿态)
      │                                      │
      │                               onAttitudeFeedback()
      │                                      │ 更新 yaw_cur, pitch_cur
      │                                      │ 形成真闭环
```

### 控制协议说明

**A. 角度控制 (0x0E) - 首选**
- `CMD_SET_GIMBAL_ATTITUDE (0x0E)` 发送**目标角度**
- 云台内部有位置闭环，自动到位
- ACK返回当前姿态角（Pitch/Yaw/Roll），用于更新当前角度
- 优点：精度高、居中稳、无需外部PID

**B. 速度控制 (0x07) - 回退**
- `CMD_SET_GIMBAL_TURN (0x07)` 发送**速度命令** (-100~100)
- 云台按速度持续转动，直到收到新命令
- 当0x0E ACK连续超时时自动回退到此模式

## Components and Interfaces

### 线程模型

```
主线程 (Qt Event Loop)
├── CameraService
│   └── onUdpDataReceived() → 解析ACK，发出gimbalAttitudeUpdated信号
├── AITrackingService
│   └── 管理跟踪器生命周期和线程
│   └── m_trackerThread → 跟踪器独立线程
└── UI更新 (QML)

跟踪器线程 (由AITrackingService管理)
└── SoftwareAITracker
    └── processFrame() → 跟踪计算 + 云台控制
    └── 信号: trackingTargetUpdated → Qt::QueuedConnection → 主线程

解码器线程 (VideoDecoderWorker)
└── frameReady信号 → Qt::QueuedConnection → 跟踪器线程processFrame()
```

**线程通信：**
```
VideoDecoderWorker ──frameReady(QImage)──→ SoftwareAITracker (跟踪器线程)
                                                    │
                                                    ├──trackingTargetUpdated──→ 主线程 (UI更新)
                                                    │
                                                    └──requestSetGimbalAttitude──→ 主线程 (CameraService)
```

**线程管理职责划分：**
- **AITrackingService**：创建/销毁线程，将跟踪器移到线程
- **SoftwareAITracker**：纯跟踪逻辑，不关心线程

**独立线程优势：**
- **更高精度**：可处理每一帧，跟踪器获得更多运动信息
- **更低延迟**：不受主线程事件队列影响
- **UI流畅**：即使CSRT处理较慢（20-30ms）也不影响界面响应
- **25fps全帧处理**：无需跳帧，跟踪更平滑

**线程安全：**
- 使用 `Qt::QueuedConnection` 跨线程信号
- 共享数据（如当前姿态）使用 `QMutex` 保护
- 帧数据通过信号传递，无需共享内存

### 1. SoftwareAITracker（合并云台控制逻辑）

```cpp
// src/services/ai/SoftwareAITracker.h

#ifndef RCS_SOFTWARE_AI_TRACKER_H
#define RCS_SOFTWARE_AI_TRACKER_H

#include <QObject>
#include <QMutex>
#include <QImage>
#include <QRectF>
#include <QSize>
#include <QVector>
#include <QElapsedTimer>
#include "../../common/types/AITrackingTypes.h"

namespace cv {
    class Tracker;
    class Mat;
}

namespace RCS {

class CameraService;

/**
 * @brief FOV标定点
 */
struct FovCalibrationPoint {
    float zoom;     ///< 变焦倍数
    float hfov;     ///< 水平FOV (度)
    float vfov;     ///< 垂直FOV (度)
};

/**
 * @brief 云台控制模式
 */
enum class GimbalControlMode {
    AnglePreferred,     ///< 角度控制优先（0x0E）
    VelocityFallback,   ///< 已回退到速度控制（0x07）
    VelocityOnly        ///< 仅速度控制
};

/**
 * @brief 软件AI跟踪器
 * 
 * 集成OpenCV跟踪和云台控制：
 * - OpenCV CSRT/KCF跟踪算法
 * - 像素→角度映射（支持变焦FOV标定）
 * - 双模式云台控制：角度优先 + 速度回退
 * - 比例外环 + 目标角限速 + 指数平滑
 * - ACK姿态反馈闭环
 * 
 * Requirements: 2.1, 2.2, 2.3, 2.4, 2.5, 3.1, 3.2, 3.3, 3.4, 3.5
 */
class SoftwareAITracker : public QObject
{
    Q_OBJECT
    
public:
    enum class TrackerType {
        CSRT,   ///< 判别式相关滤波跟踪器（精度高）
        KCF     ///< 核相关滤波跟踪器（速度快）
    };
    
    struct LimitStatus {
        bool yawAtMin = false;
        bool yawAtMax = false;
        bool pitchAtMin = false;
        bool pitchAtMax = false;
        bool isLimited() const { return yawAtMin || yawAtMax || pitchAtMin || pitchAtMax; }
    };
    
    explicit SoftwareAITracker(QObject* parent = nullptr);
    ~SoftwareAITracker() override;
    
    // ========== 依赖注入 ==========
    void setCameraService(CameraService* service);
    
    // ========== 跟踪配置 ==========
    void setTrackerType(TrackerType type);
    void setVideoSize(const QSize& size);
    void setCameraId(quint8 cameraId);
    void setCurrentZoom(float zoom);
    
    // ========== 云台控制配置 ==========
    void setControlMode(GimbalControlMode mode);
    void setAngleLimits(float minYaw, float maxYaw, float minPitch, float maxPitch);
    void setFovTable(const QVector<FovCalibrationPoint>& table);
    void setDeadZonePixels(int pixels);
    void setSlewRateLimit(float degPerFrame);
    void setSmoothingFactor(float alpha);
    void setProportionalGain(float kpYaw, float kpPitch);
    void setAckTimeoutMs(int ms);
    void setAckFailFallbackCount(int count);
    
    // ========== 生命周期 ==========
    bool initialize();
    void shutdown();
    bool startTracking(const QRectF& bbox);
    bool stopTracking();
    
    // ========== 状态查询 ==========
    AITrackingState getState() const;
    bool isTracking() const;
    GimbalControlMode currentControlMode() const { return m_controlMode; }
    float currentYaw() const { return m_yawCur; }
    float currentPitch() const { return m_pitchCur; }
    
public slots:
    /**
     * @brief 处理视频帧（跟踪器线程，由frameReady信号触发）
     */
    void processFrame(const QImage& frame);
    
    /**
     * @brief 姿态反馈（从0x0E ACK或0x0D查询）
     */
    void onAttitudeFeedback(float pitch, float yaw, float roll);
    
    /**
     * @brief ACK超时处理
     */
    void onAckTimeout();
    
signals:
    void trackingTargetUpdated(const RCS::AITrackingTargetInfo& target);
    void trackingStateChanged(RCS::AITrackingState state);
    void trackingLost();
    void errorOccurred(const QString& error);
    void gimbalLimitReached(bool yawLimit, bool pitchLimit);
    void controlModeChanged(GimbalControlMode newMode);
    
    // 云台控制请求（发给CameraService）
    void requestSetGimbalAttitude(quint8 cameraId, float pitch, float yaw);
    void requestSetGimbalSpeed(quint8 cameraId, float panSpeed, float tiltSpeed);
    
private:
    // ========== 跟踪相关 ==========
    void setState(AITrackingState newState);
    void resetTracker();
    cv::Mat qImageToMat(const QImage& image);
    
    // ========== 云台控制相关 ==========
    void calculateAndSendGimbalCommand(const QRectF& targetBox);
    float interpolateFov(float zoom, bool horizontal) const;
    bool isInDeadZone(const QPointF& targetCenter) const;
    void applyAngleLimits(float& yaw, float& pitch, LimitStatus& status);
    void switchToVelocityMode();
    void switchToAngleMode();
    
    // OpenCV跟踪器
    cv::Ptr<cv::Tracker> m_tracker;
    TrackerType m_trackerType = TrackerType::CSRT;
    
    // 依赖
    CameraService* m_cameraService = nullptr;
    quint8 m_cameraId = 0;
    
    // 跟踪状态
    AITrackingState m_state = AITrackingState::Idle;
    QSize m_videoSize;
    int m_lostFrameCount = 0;
    static constexpr int MAX_LOST_FRAMES = 10;
    
    // 云台控制模式
    GimbalControlMode m_controlMode = GimbalControlMode::AnglePreferred;
    
    // 当前姿态（从ACK更新）
    float m_yawCur = 0.0f;
    float m_pitchCur = 0.0f;
    float m_rollCur = 0.0f;
    float m_currentZoom = 1.0f;
    
    // 上一帧目标角（用于限速和平滑）
    float m_yawPrev = 0.0f;
    float m_pitchPrev = 0.0f;
    
    // 角度限位 (A8mini: Yaw ±135°, Pitch -90°~+25°)
    float m_minYaw = -135.0f;
    float m_maxYaw = 135.0f;
    float m_minPitch = -90.0f;
    float m_maxPitch = 25.0f;
    float m_softMargin = 5.0f;
    
    // FOV标定表 (A8mini 1倍: 水平81°, 垂直~52°)
    QVector<FovCalibrationPoint> m_fovTable = {
        {1.0f, 81.0f, 52.0f},
        {5.0f, 16.2f, 10.4f},
        {10.0f, 8.1f, 5.2f}
    };
    
    // 控制参数
    int m_deadZonePx = 50;
    float m_slewRate = 3.0f;
    float m_smoothAlpha = 0.7f;
    float m_kpYaw = 0.8f;
    float m_kpPitch = 0.8f;
    
    // ACK超时与回退
    int m_ackTimeoutMs = 120;
    int m_ackFailFallbackCount = 5;
    int m_lostAckCount = 0;
    QElapsedTimer m_lastAckTimer;
    
    // 速度模式（回退用）
    float m_lastPanSpeed = 0.0f;
    float m_lastTiltSpeed = 0.0f;
    
    mutable QMutex m_mutex;
};

} // namespace RCS

#endif
```


### 3. CameraCodec扩展

```cpp
// 在CameraCodec.h中添加

class CameraCodec
{
public:
    // 现有命令...
    static constexpr quint8 CMD_SET_GIMBAL_ATTITUDE = 0x0E;  ///< 设置云台姿态（角度控制）
    static constexpr quint8 CMD_GET_GIMBAL_ATTITUDE = 0x0D;  ///< 获取云台姿态
    
    /**
     * @brief 构造云台姿态设置命令载荷
     * @param pitchDeg Pitch角度 (度)
     * @param yawDeg Yaw角度 (度)
     * @param rollDeg Roll角度 (度，通常为0)
     * @return 命令载荷
     * 
     * 协议格式：Pitch(int16) + Yaw(int16) + Roll(int16)，单位0.1°/LSB，小端序
     */
    static QByteArray buildSetGimbalAttitudePayload(float pitchDeg, float yawDeg, float rollDeg = 0.0f);
    
    /**
     * @brief 解析云台姿态ACK
     * @param payload ACK载荷
     * @param pitchOut 输出Pitch角度 (度)
     * @param yawOut 输出Yaw角度 (度)
     * @param rollOut 输出Roll角度 (度)
     * @return 解析是否成功
     */
    static bool parseGimbalAttitudeAck(const QByteArray& payload, 
                                        float& pitchOut, float& yawOut, float& rollOut);
};
```

### 4. 配置结构扩展

```cpp
// 在AITrackingTypes.h中添加

/**
 * @brief 软件跟踪配置
 */
struct SoftwareTrackingConfig {
    bool enabled = false;
    QString trackerType = "csrt";  // "csrt" 或 "kcf"
    QString controlMode = "angle_preferred";  // "angle_preferred" | "velocity_fallback" | "velocity_only"
    
    // 控制参数
    int deadZonePixels = 50;       // 死区像素
    float slewRateDegPerFrame = 3.0f;  // 目标角限速
    float smoothingAlpha = 0.7f;   // 指数平滑系数
    
    // 比例增益
    float kpYaw = 0.8f;
    float kpPitch = 0.8f;
    
    // 云台限位 (A8mini: Yaw ±135°, Pitch -90°~+25°)
    float minYaw = -135.0f;
    float maxYaw = 135.0f;
    float minPitch = -90.0f;
    float maxPitch = 25.0f;
    float softMarginDeg = 5.0f;
    
    // FOV标定表 (A8mini 1倍: 对角93°, 水平81°)
    QVector<FovCalibrationPoint> fovTable = {
        {1.0f, 81.0f, 52.0f},   // 1倍变焦：水平81°，垂直约52°
        {5.0f, 16.2f, 10.4f},  // 5倍变焦
        {10.0f, 8.1f, 5.2f}    // 10倍变焦
    };
    
    // ACK超时配置
    int ackTimeoutMs = 120;
    int ackFailFallbackCount = 5;
    
    bool isValid() const { return enabled; }
};
```

**配置参数说明：**

| 参数 | 默认值 | 说明 |
|------|--------|------|
| `controlMode` | angle_preferred | 控制模式：角度优先/速度回退/仅速度 |
| `deadZonePixels` | 50 | 死区像素，目标在此范围内不调整云台 |
| `slewRateDegPerFrame` | 3.0 | 目标角限速，防止云台突变 |
| `smoothingAlpha` | 0.7 | 指数平滑系数，0.6~0.8较佳 |
| `kpYaw/kpPitch` | 0.8 | 比例增益，控制响应速度 |
| `ackTimeoutMs` | 120 | ACK超时时间 |
| `ackFailFallbackCount` | 5 | 连续ACK失败多少次后回退到速度模式 |

## Data Models

### 像素→角度映射

```
像素偏差计算：
  offsetX = targetCx - (frameWidth / 2)
  offsetY = targetCy - (frameHeight / 2)

归一化：
  ex = offsetX / (frameWidth / 2)   // [-1, 1]
  ey = offsetY / (frameHeight / 2)  // [-1, 1]

角度偏差（小角度近似）：
  errYaw_deg   = ex * HFOV(zoom) / 2
  errPitch_deg = ey * VFOV(zoom) / 2

FOV插值（根据变焦倍数）：
  HFOV(zoom) = interpolate(fovTable, zoom, "hfov")
  VFOV(zoom) = interpolate(fovTable, zoom, "vfov")
```

### FOV标定表（A8mini）

| 变焦倍数 | 水平FOV | 垂直FOV | 对角FOV |
|---------|---------|---------|---------|
| 1.0x | 81° | ~52° | 93° |
| 5.0x | ~16° | ~10° | - |
| 10.0x | ~8° | ~5° | - |

注：垂直FOV根据16:9画幅比例计算

### 角度外环控制律

```cpp
// 每帧计算（在SoftwareAITracker::calculateAndSendGimbalCommand中）
void SoftwareAITracker::calculateAndSendGimbalCommand(const QRectF& targetBox) {
    // 1. 像素→角度误差
    float errYaw = ex * interpolateFov(zoom, true) / 2;
    float errPitch = ey * interpolateFov(zoom, false) / 2;
    
    // 2. 比例外环计算目标角
    float yaw_set = m_yawCur + m_kpYaw * errYaw;
    float pitch_set = m_pitchCur + m_kpPitch * errPitch;
    
    // 3. 目标角限速
    yaw_set = qBound(m_yawPrev - m_slewRate, yaw_set, m_yawPrev + m_slewRate);
    pitch_set = qBound(m_pitchPrev - m_slewRate, pitch_set, m_pitchPrev + m_slewRate);
    
    // 4. 指数平滑（可选）
    yaw_set = m_smoothAlpha * yaw_set + (1 - m_smoothAlpha) * m_yawPrev;
    pitch_set = m_smoothAlpha * pitch_set + (1 - m_smoothAlpha) * m_pitchPrev;
    
    // 5. 软件限位
    yaw_set = qBound(m_minYaw + m_softMargin, yaw_set, m_maxYaw - m_softMargin);
    pitch_set = qBound(m_minPitch + m_softMargin, pitch_set, m_maxPitch - m_softMargin);
    
    // 6. 更新历史
    m_yawPrev = yaw_set;
    m_pitchPrev = pitch_set;
}
```

### 跟踪状态机

```
                    ┌─────────────┐
                    │    Idle     │
                    └──────┬──────┘
                           │ startTracking(bbox)
                           ↓
                    ┌─────────────┐
                    │ Recognizing │ (初始化跟踪器)
                    └──────┬──────┘
                           │ 初始化成功
                           ↓
         ┌────────→┌─────────────┐←────────┐
         │         │  Tracking   │         │
         │         └──────┬──────┘         │
         │                │                │
         │    丢失<10帧   │   丢失≥10帧    │ 重新找到
         │                ↓                │
         │         ┌─────────────┐         │
         └─────────│ TrackingLost│─────────┘
                   └──────┬──────┘
                          │ stopTracking()
                          ↓
                   ┌─────────────┐
                   │    Idle     │
                   └─────────────┘
```

### 控制模式状态机

```
                    ┌─────────────────┐
                    │ AnglePreferred  │ (0x0E)
                    └────────┬────────┘
                             │ ACK连续超时 >= 5次
                             ↓
                    ┌─────────────────┐
                    │VelocityFallback │ (0x07)
                    └────────┬────────┘
                             │ 0x0E ACK恢复正常
                             ↓
                    ┌─────────────────┐
                    │ AnglePreferred  │
                    └─────────────────┘
```

## Correctness Properties

*A property is a characteristic or behavior that should hold true across all valid executions of a system-essentially, a formal statement about what the system should do. Properties serve as the bridge between human-readable specifications and machine-verifiable correctness guarantees.*

### Property 1: Bbox validation rejects invalid inputs
*For any* bounding box with width < 20 or height < 20 pixels, the system should reject the tracking request and return false.
**Validates: Requirements 1.3**

### Property 2: Bbox clipping preserves valid region
*For any* bounding box that extends beyond video frame boundaries, the clipped result should be entirely within the frame and have positive area.
**Validates: Requirements 1.4**

### Property 3: Target angle is bounded
*For any* pixel offset and zoom level, the calculated target angle should be within the gimbal limits (Yaw: ±135°, Pitch: -90°~+25°) minus soft margin.
**Validates: Requirements 3.2, 3.4**

### Property 4: Dead zone stops gimbal movement
*For any* target position within the dead zone (50 pixels from center), the gimbal control output should maintain the previous target angle.
**Validates: Requirements 3.3**

### Property 5: Tracking lost after consecutive failures
*For any* sequence of 10 or more consecutive frames where the tracker fails to locate the target, the system should transition to TrackingLost state.
**Validates: Requirements 2.3**

### Property 6: Stop tracking restores manual mode
*For any* active tracking session, calling stopTracking should result in the camera control mode being set to Manual.
**Validates: Requirements 4.2**

### Property 7: Slew rate limits angle change
*For any* two consecutive frames, the change in target angle should not exceed slewRateDegPerFrame (default 3°).
**Validates: Requirements 3.5 (smooth motion)**

### Property 8: ACK timeout triggers fallback
*For any* sequence of ackFailFallbackCount (default 5) consecutive ACK timeouts, the system should switch to velocity control mode.
**Validates: Requirements 3.6**

### Property 9: Tracking status reflects state
*For any* tracking state (Tracking, TrackingLost, Idle), the trackingStatus property should return the corresponding string ("tracking", "lost", "idle").
**Validates: Requirements 7.1, 7.2, 7.3**

## UI Components

### 跟踪状态显示

```qml
// 在 CameraVideoOverlay.qml 中扩展

Rectangle {
    id: trackingBox
    visible: cameraViewModel.isTracking
    border.width: 2
    border.color: {
        switch(cameraViewModel.trackingStatus) {
            case "tracking": return "#00FF00"  // 绿色 - 正常跟踪
            case "searching": return "#FFFF00" // 黄色 - 临时丢失
            case "lost": return "#FF0000"      // 红色 - 跟踪失败
            default: return "transparent"
        }
    }
    color: "transparent"
    
    x: cameraViewModel.trackingBox.x * parent.width
    y: cameraViewModel.trackingBox.y * parent.height
    width: cameraViewModel.trackingBox.width * parent.width
    height: cameraViewModel.trackingBox.height * parent.height
}

// 置信度显示
Text {
    visible: cameraViewModel.isTracking
    text: "Confidence: " + Math.round(cameraViewModel.trackingConfidence * 100) + "%"
    color: "white"
    font.pixelSize: 12
    anchors.top: trackingBox.bottom
    anchors.left: trackingBox.left
}

// 跟踪丢失提示
Text {
    visible: cameraViewModel.trackingStatus === "lost"
    text: "Tracking Lost"
    color: "#FF0000"
    font.pixelSize: 16
    font.bold: true
    anchors.centerIn: parent
}
```

### ViewModel扩展

```cpp
// CamerasViewModel 新增属性
Q_PROPERTY(bool isTracking READ isTracking NOTIFY trackingChanged)
Q_PROPERTY(QString trackingStatus READ trackingStatus NOTIFY trackingStatusChanged)
Q_PROPERTY(QRectF trackingBox READ trackingBox NOTIFY trackingBoxChanged)
Q_PROPERTY(float trackingConfidence READ trackingConfidence NOTIFY trackingConfidenceChanged)
```

**Requirements: 7.1, 7.2, 7.3, 7.4**

## Error Handling

### 错误类型和处理策略

| 错误类型 | 错误码 | 处理策略 |
|---------|--------|---------|
| 跟踪器初始化失败 | AI_TRACKER_INIT_FAILED | 返回false，发出errorOccurred信号 |
| 无效边界框 | AI_INVALID_BBOX | 拒绝请求，显示错误提示 |
| 跟踪丢失 | AI_TRACKING_LOST | 发出trackingLost信号，允许重新框选 |
| 云台限位 | AI_GIMBAL_LIMIT | 发出gimbalLimitReached信号，继续跟踪但停止该方向移动 |
| ACK超时 | AI_ACK_TIMEOUT | 累计超时，达到阈值后回退到速度模式 |
| 视频帧处理失败 | AI_FRAME_PROCESS_ERROR | 跳过该帧，继续处理下一帧 |

### 错误码定义

```cpp
namespace ErrorCodes {
    // AI跟踪错误码 (5000-5099)
    constexpr int AI_TRACKER_NOT_FOUND = 5001;
    constexpr int AI_MODULE_NOT_CONNECTED = 5002;
    constexpr int AI_TRACKING_FAILED = 5003;
    constexpr int AI_INVALID_BBOX = 5004;
    constexpr int AI_TRACKER_INIT_FAILED = 5005;
    constexpr int AI_TRACKING_LOST = 5006;
    constexpr int AI_GIMBAL_LIMIT = 5007;
    constexpr int AI_FRAME_PROCESS_ERROR = 5008;
    constexpr int AI_ACK_TIMEOUT = 5009;           // 新增
    constexpr int AI_MODE_FALLBACK = 5010;         // 新增
}
```

## Testing Strategy

### 双重测试方法

本项目采用单元测试和属性测试相结合的方法：
- **单元测试**：验证特定示例和边界情况
- **属性测试**：验证在所有有效输入上都应成立的通用属性

### 属性测试框架

使用 **RapidCheck** 作为C++属性测试库（Qt项目兼容）。

### 测试用例

#### 单元测试
1. SoftwareAITracker初始化测试
2. 像素→角度映射测试
3. FOV插值测试
4. 目标角限速测试
5. ACK超时回退测试
6. 状态机转换测试

#### 属性测试
1. **Property 1**: Bbox validation - 生成随机小尺寸bbox，验证拒绝
2. **Property 2**: Bbox clipping - 生成超出边界的bbox，验证裁剪后在有效范围内
3. **Property 3**: Target angle bounded - 生成随机像素偏移和变焦，验证角度在限位内
4. **Property 4**: Dead zone behavior - 生成死区内的位置，验证不调整目标角
5. **Property 5**: Lost frame counting - 模拟连续丢失帧，验证状态转换
6. **Property 6**: Stop tracking restores manual - 停止跟踪后验证模式恢复
7. **Property 7**: Slew rate limit - 生成连续帧，验证角度变化不超过限速
8. **Property 8**: ACK timeout fallback - 模拟连续超时，验证模式切换
9. **Property 9**: Tracking status reflects state - 验证状态与UI显示一致

### 测试配置

```cpp
// 属性测试配置
// 每个属性测试运行100次迭代
RC_GTEST_PROP(SoftwareAITrackerTest, TargetAngleBounded, ()) {
    auto offsetX = *rc::gen::inRange(-960, 960);
    auto offsetY = *rc::gen::inRange(-540, 540);
    auto zoom = *rc::gen::inRange(1.0f, 10.0f);
    
    SoftwareAITracker tracker;
    tracker.setCurrentZoom(zoom);
    // 模拟计算目标角度
    // ...
    
    // 验证目标角度在限位范围内（含软件限位余量）
    RC_ASSERT(tracker.currentYaw() >= -130.0f && tracker.currentYaw() <= 130.0f);
    RC_ASSERT(tracker.currentPitch() >= -85.0f && tracker.currentPitch() <= 20.0f);
}
```
