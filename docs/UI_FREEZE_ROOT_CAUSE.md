# UI卡死原因分析 - 硬件AI跟踪确认流程

## 问题现象
用户在QML中点击"确认跟踪"按钮后，UI立即卡死，无法响应任何操作。

## 调用链追踪（主线程执行）

```
QML Dialog.onAccepted
  ↓ (同步调用，主线程)
CamerasViewModel::startTracking() [Line 435]
  ↓
  ├─ m_imageProviders[cameraId]->currentFrame() [Line 469] ⚠️ 获取互斥锁，拷贝1920x1080 QImage
  ↓ (同步调用，主线程)
CameraService::startTrackingWithFrame() [Line 1408]
  ↓
  ├─ 获取 m_mutex [Line 1410] ⚠️ 持有CameraService互斥锁
  ├─ 释放锁 [Line 1461]
  ↓ (同步调用，主线程)
AITrackingService::startTrackingWithFrame() [Line 394]
  ↓
  ├─ 验证bbox [Line 402-406]
  ├─ 获取 m_mutex [Line 414] 
  ├─ 释放锁 [Line 445]
  ↓ (同步调用，主线程)
AITrackingService::startTracking() [Line 303]
  ↓
  ├─ 验证bbox [Line 307-311]
  ├─ 获取 m_mutex [Line 319]
  ├─ 调用 HardwareAITracker::startTracking() [Line 376]
  ↓ (同步调用，主线程)
HardwareAITracker::startTracking() [Line 141]
  ↓
  ├─ 获取 m_mutex [Line 143]
  ├─ 释放锁 [Line 157]
  ├─ 调用 sendCommand() [Line 158]
  ↓ (同步调用，主线程)
HardwareAITracker::sendCommand() [Line 296]
  ↓
  └─ 调用 CommunicationService::sendMessage() [Line 319] → UDP发送
```

## 根本原因（三个层面）

### 1️⃣ 第一层：ImageProvider互斥锁竞争
**位置：** `CamerasViewModel::startTracking()` 第469行
```cpp
initFrame = m_imageProviders[cameraId]->currentFrame();
```

**问题：**
- `currentFrame()` 需要获取 `CameraImageProvider::m_mutex`
- 同时 **VideoDecoderWorker线程**在不断调用 `updateFrame()`，也需要这个锁
- 当QImage拷贝大图像（1920×1080）时，互斥锁被长期持有
- 导致视频解码线程被阻塞，帧更新停止

### 2️⃣ 第二层：CameraService互斥锁的死锁风险
**位置：** `CameraService::startTrackingWithFrame()` 第1410行
```cpp
QMutexLocker locker(&m_mutex);
```

**问题：**
- 主线程获取 `CameraService::m_mutex`
- 在持有锁期间，释放后又立即调用 AITrackingService
- 如果AITrackingService中的任何操作（信号、回调）需要回调CameraService获取同一把锁，会导致死锁
- 特别是当 `VideoDecoderWorker` 线程试图在此时触发 `onVideoFrameReceived()` 时

### 3️⃣ 第三层：所有调用都是同步的
**问题：**
- 从QML到HardwareAITracker的所有调用都是**同步的**，没有使用异步信号/槽
- 这意味着主线程被完全阻塞，无法处理任何UI事件
- 即使底层操作很快（UDP发送），UI事件处理也被中断

## 时序图

```
主线程                                  VideoDecoderWorker线程
   │                                            │
   ├─ startTracking() ─────────────────────────┼─── updateFrame() 
   │  获取CameraImageProvider::m_mutex        │  (等待互斥锁)
   │  拷贝1920x1080图像 (耗时)                 │
   │                                            │
   ├─ CameraService::startTrackingWithFrame()  │
   │  获取CameraService::m_mutex               │
   │                                            │
   ├─ AITrackingService::startTrackingWithFrame│
   │  (多层嵌套同步调用)                        │
   │                                            │
   ├─ HardwareAITracker::sendCommand()         │
   │  发送UDP数据包                             │
   │  (快速完成)                               │
   │                                            │
   ├─ 返回主线程...                            │
   │  (此时主线程被阻塞 ~100ms-500ms)          │
   │                                            │
   └─ 主线程开始处理事件                       │
      (VideoDecoderWorker现在可以获取锁)      │
                                               └─ 更新frame
```

## 卡死的具体症状解释

从用户的日志来看：
- ✅ 坐标转换成功
- ✅ `startTracking()` 获取init frame成功
- ✅ UDP命令成功发送到AI模块
- ✅ HardwareAITracker状态更新成功
- ⚠️ **但UI变得无响应**

这说明：
1. 整个同步调用链**完全阻塞了主线程**，通常需要 100-500ms
2. 在这期间，VideoDecoderWorker线程被阻止更新frame，无法绘制视频
3. QML/UI事件循环完全停止，用户点击无响应

## 修复方案（优先级）

### 方案A - **立即修复**（最有效）
将 `initFrame` 的获取改为**非阻塞方式**：
- 使用CameraImageProvider的读写锁而不是互斥锁
- 或者在VideoDecoderWorker中维护一个原子指针
- 避免在主线程中拷贝大图像

### 方案B - **中期修复**（推荐）
使用**异步信号槽**替代同步调用：
- 将 `CamerasViewModel::startTracking()` 改为返回void，使用信号发送结果
- 或使用Qt的async/await模式

### 方案C - **治根**（完整重构）
重新设计CameraImageProvider：
- 使用原子操作或线程安全容器
- 避免在关键路径中拷贝大图像
- 使用RAII和智能指针管理图像生命周期
