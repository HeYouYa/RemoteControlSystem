# A8Mini + AI跟踪模块 UDP 集成实现指南

**日期**：2026年1月5日  
**系统**：RemoteControlSystem_V2  
**相机**：A8Mini  
**通信**：UDP  
**AI模块**：思翼AI跟踪模块二代

---

## 1. 硬件/协议概述

### 1.1 AI 坐标系（关键）

**AI 模块内部坐标系固定为 1280x720**，与实际视频分辨率无关。

- 若相机输出 1920x1080 视频流，需要进行坐标转换
- **转换公式**：
  ```
  scaleX = 1280.0 / videoWidth      // 1280.0 / 1920 ≈ 0.667
  scaleY = 720.0 / videoHeight      // 720.0 / 1080 ≈ 0.667
  aiCoord = videoCoord * scale
  videoCoord = aiCoord / scale
  ```
- 现有 `CoordinateConverter` 已实现此转换

### 1.2 网络配置

| 参数 | 值 |
|------|-----|
| **AI模块IP** | 192.168.144.60（默认，可配置） |
| **AI模块UDP端口** | 37260 |
| **通信方式** | UDP（无连接） |

### 1.3 协议帧结构

```
[STX(2B)]  [CTRL(1B)]  [LEN(2B)]  [SEQ(2B)]  [CMD(1B)]  [DATA(nB)]  [CRC16(2B)]
  0x55 0x66     0x01     len_LE     seq_LE      cmd       payload    crc_LE
```

- **STX**：固定 0x6655（小端序发送为 0x55 0x66）
- **CTRL**：控制字节，默认 0x01（need_ack=0, ack_pack=0）
- **LEN**：数据长度（仅DATA部分），小端序
- **SEQ**：序列号，小端序（可用于调试/应答匹配）
- **CMD**：命令ID
- **CRC16**：CRC校验，覆盖STX~DATA，小端序

---

## 2. 关键命令集

### 2.1 AI模式相关

#### 2.1.1 查询 AI 模式状态（0x03）

**用途**：检查 AI 识别是否已打开

```
发送：
  CMD: 0x03
  DATA: (空)
  
响应（ACK）：
  DATA[0]: 0x00 = AI模式关闭，0x01 = AI模式开启
```

**调用**：`AITrackingCodec::buildGetAIModeCommand(seq)`

#### 2.1.2 设置 AI 模式（0x04）

**用途**：打开或关闭 AI 识别功能

```
发送：
  CMD: 0x04
  DATA[0]: 0x00 = 关闭，0x01 = 打开
  
响应（ACK）：
  DATA[0]: 0x00 = 关闭，0x01 = 打开
```

**调用**：`AITrackingCodec::buildSetAIModeCommand(enable, seq)`

#### 2.1.3 查询跟踪状态（0x05）

**用途**：检查当前是否有目标被跟踪

```
发送：
  CMD: 0x05
  DATA: (空)
  
响应（ACK）：
  DATA[0]: 0x00 = 无目标，0x01 = 正在跟踪
```

**调用**：`AITrackingCodec::buildGetTrackingStateCommand(seq)`

### 2.2 坐标流相关

#### 2.2.1 查询坐标流状态（0x08）

**用途**：检查坐标流是否已启用

```
发送：
  CMD: 0x08
  DATA: (空)
  
响应（ACK）：
  DATA[0]: 
    0 = 关闭
    1 = 正在输出坐标流
    2 = AI识别未打开
    3 = 跟踪目标未打开
```

**调用**：`AITrackingCodec::buildGetStreamStatusCommand(seq)`

#### 2.2.2 设置坐标流状态（0x09）

**用途**：开启/关闭坐标流自动输出

```
发送：
  CMD: 0x09
  DATA[0]: 0x00 = 关闭，0x01 = 打开
  
响应（ACK）：
  DATA[0]: 0x00 = 关闭，0x01 = 打开
```

**调用**：`AITrackingCodec::buildSetCoordStreamCommand(enable, seq)`

#### 2.2.3 设置跟踪目标（0x06）

**用途**：指定目标，启动或停止跟踪

```
发送：
  CMD: 0x06
  DATA:
    [0:1]  center_x (uint16_t, LE) - 目标中心X（AI坐标1280x720）
    [2:3]  center_y (uint16_t, LE) - 目标中心Y
    [4:5]  width    (uint16_t, LE) - 目标宽度
    [6:7]  height   (uint16_t, LE) - 目标高度
    [8]    enable   (uint8_t)      - 1=启动，0=停止
  
响应（ACK）：(无额外数据或与DATA对应)
```

**调用**：`AITrackingCodec::buildSetTrackingTargetCommand(bbox, enable, seq)`

#### 2.2.4 坐标流数据（0x0A）

**用途**：AI模块连续输出的跟踪目标坐标

```
接收（无需请求，自动输出，频率=视频帧率）：
  CMD: 0x0A
  DATA:
    [0:1]  pos_x       (uint16_t, LE) - 目标中心X（AI坐标）
    [2:3]  pos_y       (uint16_t, LE) - 目标中心Y
    [4:5]  pos_width   (uint16_t, LE) - 目标宽度
    [6:7]  pos_height  (uint16_t, LE) - 目标高度
    [8]    target_id   (uint8_t)      - 目标类型(0=人,1=车,2=巴士,3=卡车,255=任意)
    [9]    track_status(uint8_t)      - 跟踪状态
                                        0=正常AI跟踪
                                        1=间歇丢失（短暂遮挡）
                                        2=完全丢失
                                        3=用户取消
                                        4=正常任意物体跟踪
```

**解析**：`AITrackingCodec::parseTrackingCoordStream(payload, targetOut)`

---

## 3. 端到端流程

### 3.1 初始化阶段

```
1. 配置 AITrackingConfig（IP、端口等）
2. 在 AITrackingService 中注册硬件跟踪器
   → registerHardwareTracker(cameraId, config)
3. 可选：发送查询命令验证AI模块
   a. 查询AI模式状态 (0x03)
   b. 如果AI模式关闭，可尝试打开 (0x04, enable=1)
   c. 查询坐标流状态 (0x08)
```

### 3.2 启动跟踪

```
用户在UI上框选目标 bbox（视频坐标，如1920x1080）
  ↓
1. 调用 AITrackingService::startTracking(cameraId, bbox, videoSize)
   或 startTrackingWithFrame(cameraId, bbox, videoSize, initFrame)
  ↓
2. Service内部处理：
   a. 验证边界框有效性 (大小>10px, 在视频范围内)
   b. 坐标转换：videoCoord → AICoord
      using CoordinateConverter::videoToAI(bbox, videoSize)
   c. 发送 0x09 (打开坐标流, track_action=1)
   d. 发送 0x06 (设置跟踪目标, enable=1, bbox转为中心+宽高)
  ↓
3. 等待或处理回包
   a. 0x09响应ACK (坐标流已启用)
   b. 0x06响应ACK (跟踪目标已设置)
   c. 0x0A数据流开始输出 (自动推送坐标)
  ↓
4. Service 解析 0x0A：
   a. 检查CRC、STX、长度
   b. parseTrackingCoordStream(payload, targetOut)
   c. 将 AICoord 转换回 VideoCoord（用于UI显示）
      using AITrackingTargetInfo::toVideoRect(videoW, videoH)
   d. 发射信号 trackingTargetUpdated(cameraId, targetOut)
  ↓
5. UI 层接收信号并更新：
   a. 在视频画面上叠加跟踪矩形
   b. 根据 track_status 决定颜色（绿=正常，黄=间歇，红=丢失）
   c. 可选：驱动云台跟随（通过 CameraService::setGimbalSpeed()）
```

### 3.3 停止跟踪

```
用户点击停止按钮或目标丢失
  ↓
1. 调用 AITrackingService::stopTracking(cameraId)
  ↓
2. Service内部处理：
   a. 发送 0x06 (设置跟踪目标, enable=0, bbox可为0)
   b. 发送 0x09 (关闭坐标流, track_action=0)
  ↓
3. 等待或忽略响应
  ↓
4. 发射信号 trackingStateChanged(cameraId, AITrackingState::Idle)
```

---

## 4. 错误处理与状态检查

### 4.1 常见问题排查

| 现象 | 可能原因 | 排查方案 |
|------|---------|---------|
| 无法发送命令 | AI模块网络不可达、UDP防火墙阻止 | `nc -u 192.168.144.60 37260` 测试连接 |
| 0x06/0x09 无响应 | 待命令格式错误（SEQ、CRC） | 抓包验证CRC、长度 |
| 无坐标流(0x0A)输出 | AI模式未打开、坐标流未启用 | 发送0x03查询，0x04打开AI模式，0x08查询坐标流 |
| 坐标流CRC错误 | 数据损坏、缓冲区溢出 | 检查UDP缓冲大小、日志记录坏包 |
| 跟踪丢失频繁 | 光照不足、目标移动过快、遮挡 | 调整AI参数，增加画面清晰度 |

### 4.2 状态机

```
Idle
  ↓ (startTracking)
  → Recognizing (等待0x0A首包)
     ↓ (收到0x0A, track_status≠2)
     → Tracking (正常跟踪)
        ↓ (track_status==2 且持续)
        → TrackingLost (丢失)
           ↓ (stopTracking)
           → Idle
        ↓ (stopTracking)
        → Idle
```

### 4.3 关键参数校验

```cpp
// 边界框最小尺寸（像素）
static constexpr int MIN_BBOX_SIZE = 10;

// CRC校验失败：丢弃包，记录日志
if (crcReceived != crcCalculated) {
    qCWarning() << "CRC check failed, dropping packet";
    return false;
}

// 坐标流状态值
enum {
    STREAM_CLOSED = 0,
    STREAM_ACTIVE = 1,
    AI_MODE_OFF = 2,
    TRACKING_DISABLED = 3
};

// 跟踪状态分类
bool isTracking = (trackStatus == 0) || (trackStatus == 4);  // NormalAI or NormalArbitrary
bool isLost = (trackStatus == 2);                             // Lost
```

---

## 5. 代码实现对照

### 5.1 编解码器（Codec层）

**文件**：`src/domain/devices/ai/codecs/AITrackingCodec.h/cpp`

```cpp
// 命令构建
QByteArray buildGetAIModeCommand(quint16 seq);
QByteArray buildSetAIModeCommand(bool enable, quint16 seq);
QByteArray buildGetTrackingStateCommand(quint16 seq);
QByteArray buildGetStreamStatusCommand(quint16 seq);
QByteArray buildSetTrackingTargetCommand(const QRectF& bbox, bool enable, quint16 seq);
QByteArray buildSetCoordStreamCommand(bool enable, quint16 seq);

// 响应解析
bool parseGetAIModeResponse(const QByteArray& payload, quint8& statusOut);
bool parseGetTrackingStateResponse(const QByteArray& payload, quint8& statusOut);
bool parseGetStreamStatusResponse(const QByteArray& payload, quint8& statusOut);
bool parseTrackingCoordStream(const QByteArray& payload, AITrackingTargetInfo& targetOut);
bool parsePacket(const QByteArray& packet, quint8& cmdIdOut, QByteArray& payloadOut);

// CRC & 帧构建
QByteArray buildCommand(quint8 cmdId, const QByteArray& payload, quint16 seq, quint8 ctrl = 0x01);
quint16 calculateCRC16(const QByteArray& data);
```

### 5.2 服务层（Service层）

**文件**：`src/services/ai/AITrackingService.h/cpp`

```cpp
// 跟踪器注册
bool registerHardwareTracker(quint8 cameraId, const AITrackingConfig& config);
bool registerSoftwareTracker(quint8 cameraId, const SoftwareTrackingConfig& config);
void unregisterTracker(quint8 cameraId);

// 跟踪控制
bool startTracking(quint8 cameraId, const QRectF& bbox, const QSize& videoSize);
bool startTrackingWithFrame(quint8 cameraId, const QRectF& bbox, const QSize& videoSize, const QImage& initFrame);
bool stopTracking(quint8 cameraId);

// 状态查询
AITrackingState getTrackingState(quint8 cameraId) const;
AITrackingTargetInfo getCurrentTarget(quint8 cameraId) const;

// 信号
trackingTargetUpdated(cameraId, target)
trackingStateChanged(cameraId, state)
trackingLost(cameraId)
trackerError(cameraId, error)
```

### 5.3 类型定义

**文件**：`src/common/types/AITrackingTypes.h`

```cpp
// 枚举
enum AITrackingState { Idle, Recognizing, Tracking, TrackingLost, TrackingFailed }
enum AITargetType { Person=0, Car=1, Bus=2, Truck=3, Boat=4, Insulator=5, Arbitrary=255 }
enum AITrackStatusCode { NormalAI=0, IntermittentLost=1, Lost=2, Cancelled=3, NormalArbitrary=4 }

// 数据结构
struct AITrackingTargetInfo {
    quint16 pos_x, pos_y, pos_width, pos_height;  // AI坐标（1280x720）
    AITargetType targetType;
    AITrackStatusCode trackStatus;
    
    QRectF toVideoRect(int videoWidth, int videoHeight) const;  // 转换为视频坐标
    bool isTracking() const;
}

struct AITrackingConfig {
    bool enabled;
    QString aiModuleIp;      // 192.168.144.60
    quint16 aiModulePort;    // 37260
}

// 坐标转换工具
class CoordinateConverter {
    static QRectF videoToAI(const QRectF& bbox, const QSize& videoSize);
    static QRectF aiToVideo(const QRectF& bbox, const QSize& videoSize);
}
```

---

## 6. 验证清单

### 6.1 网络验证

- [ ] AI模块IP 192.168.144.60 可ping通
- [ ] UDP端口 37260 防火墙放行
- [ ] 使用 `nc -u 192.168.144.60 37260` 可收到响应

### 6.2 协议验证

- [ ] 发送 0x03 查询 AI 模式，正常收到响应
- [ ] 发送 0x04 打开 AI 模式，检查 ACK
- [ ] 发送 0x09 启用坐标流，检查 ACK
- [ ] 发送 0x06 设置目标，开始收到 0x0A 坐标流
- [ ] 0x0A 包的 CRC 校验无误
- [ ] 0x0A 包的坐标在 0~1280(X) 和 0~720(Y) 范围内

### 6.3 集成验证

- [ ] UIFramework 正确调用 `startTracking()` 并传入视频坐标
- [ ] Service 正确将视频坐标转换为 AI 坐标
- [ ] Service 收到 0x0A 后正确解析和转换回视频坐标
- [ ] UI 叠加层正确显示跟踪矩形
- [ ] 云台控制正确响应目标偏移（若已集成）

### 6.4 错误场景验证

- [ ] 网络中断时，Service 优雅降级（不崩溃）
- [ ] 坏CRC包被丢弃，日志记录
- [ ] 坐标越界时停止跟踪
- [ ] 目标丢失时发射 `trackingLost` 信号

---

## 7. 快速参考

### 7.1 命令序列表

| 步骤 | 命令 | 数据 | 预期响应 |
|------|------|------|---------|
| 1 | 0x03 | - | 0x00/0x01 |
| 2 | 0x04 | 0x01 | 0x01 |
| 3 | 0x09 | 0x01 | 0x01 |
| 4 | 0x06 | center_x,y,w,h,enable=1 | ACK |
| 5 | - | - | 0x0A (自动) |
| 6 | 0x06 | center_x,y,w,h,enable=0 | ACK |
| 7 | 0x09 | 0x00 | 0x00 |

### 7.2 坐标转换示例

```
视频分辨率：1920x1080
用户框选：bbox = (500, 400, 200, 150)  // 像素坐标

转换到 AI：
  scaleX = 1280 / 1920 = 0.667
  scaleY = 720 / 1080 = 0.667
  aiBbox = (333, 267, 133, 100)

center_x = 333 + 133/2 = 399
center_y = 267 + 100/2 = 317

发送 0x06：data = [399, 317, 133, 100, 1]

收到 0x0A：
  pos_x=400, pos_y=320, width=135, height=102
  
转换回视频：
  scaleX_inv = 1920 / 1280 = 1.5
  scaleY_inv = 1080 / 720 = 1.5
  x = (400 - 135/2) * 1.5 = 500.6
  y = (320 - 102/2) * 1.5 = 399.9
  w = 135 * 1.5 = 202.5
  h = 102 * 1.5 = 153
  
结果：bbox = (500.6, 399.9, 202.5, 153) ≈ (501, 400, 203, 153)
```

### 7.3 调试命令（抓包验证）

```bash
# 监听本机UDP 37260端口
nc -u -l 192.168.144.60 37260

# 或使用 tcpdump
sudo tcpdump -i any udp port 37260 -XX

# 或使用 Wireshark，过滤条件
udp.port == 37260
```

---

## 8. 已完成改动

### 8.1 AITrackingCodec.h 更新

✅ 添加命令ID常量：
- `CMD_AI_TCP_HEARTBEAT = 0x00`
- `CMD_AI_GET_FIRMWARE_VERSION = 0x01`
- `CMD_AI_GET_AI_MODE = 0x03`
- `CMD_AI_SET_AI_MODE = 0x04`
- `CMD_AI_GET_TRACKING_STATE = 0x05`
- `CMD_AI_SET_TRACKING_TARGET = 0x06`
- `CMD_AI_GET_STREAM_STATUS = 0x08`
- `CMD_AI_SET_STREAM_STATUS = 0x09`
- `CMD_AI_COORD_STREAM = 0x0A`

✅ 添加新方法声明：
- `buildSetAIModeCommand(bool enable, quint16 seq)`
- `buildGetAIModeCommand(quint16 seq)`
- `buildGetTrackingStateCommand(quint16 seq)`
- `buildGetStreamStatusCommand(quint16 seq)`
- `parseGetAIModeResponse(const QByteArray& payload, quint8& statusOut)`
- `parseGetTrackingStateResponse(const QByteArray& payload, quint8& statusOut)`
- `parseGetStreamStatusResponse(const QByteArray& payload, quint8& statusOut)`

### 8.2 AITrackingCodec.cpp 更新

✅ 实现所有新方法

### 8.3 AITrackingTypes.h 更新

✅ 添加详细注释说明 AI 坐标固定为 1280x720

---

## 9. 后续可选改进

1. **增加心跳包** (0x00)：定时TCP心跳，确保连接活跃（仅适用于TCP）
2. **增加固件版本查询** (0x01)：启动时查询版本，记录日志
3. **增强状态查询**：定期查询 AI 模式、跟踪状态、坐标流状态
4. **重试机制**：命令失败时重试（带超时）
5. **性能优化**：本地缓存 ACK 响应，减少往返延迟
6. **日志完善**：记录所有发送/接收的命令，便于调试

---

## 参考文档

- 思翼 A8 mini 用户手册 v1.8
- 思翼 AI 跟踪模块二代用户手册 v1.1
- 思翼云台相机外部 SDK 协议文档 V0.1.1

