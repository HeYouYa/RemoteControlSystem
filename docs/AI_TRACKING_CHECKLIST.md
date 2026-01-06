# AI 跟踪集成快速检查清单

**项目**：RemoteControlSystem_V2  
**日期**：2026年1月5日  
**相机**：A8Mini  
**AI模块**：思翼二代  
**通信**：UDP

---

## 1️⃣ 系统信息核实

### 1.1 硬件连接
- [ ] AI模块网口已连接到路由器/网关
- [ ] 相机（A8Mini）已连接
- [ ] 供电正常（AI模块指示灯亮起）

### 1.2 网络配置
- [ ] AI模块IP地址：**192.168.144.60**（默认）
- [ ] UDP端口：**37260**
- [ ] 防火墙已放行UDP 37260

### 1.3 相机参数
- [ ] 视频输出分辨率：**1920x1080**（或确认实际值）
- [ ] RTSP地址：确认并记录
- [ ] 帧率：确认（通常30fps）

---

## 2️⃣ 代码检查

### 2.1 编解码器（AITrackingCodec）
- [ ] ✅ 已添加命令ID常量（0x03, 0x04, 0x05, 0x06, 0x08, 0x09, 0x0A）
- [ ] ✅ 已实现 `buildSetAIModeCommand()`
- [ ] ✅ 已实现 `buildGetAIModeCommand()`
- [ ] ✅ 已实现 `buildGetTrackingStateCommand()`
- [ ] ✅ 已实现 `buildGetStreamStatusCommand()`
- [ ] ✅ 已实现 `buildSetTrackingTargetCommand()`
- [ ] ✅ 已实现 `buildSetCoordStreamCommand()`
- [ ] ✅ 已实现 `parseGetAIModeResponse()`
- [ ] ✅ 已实现 `parseGetTrackingStateResponse()`
- [ ] ✅ 已实现 `parseGetStreamStatusResponse()`
- [ ] ✅ 已实现 `parseTrackingCoordStream()`

### 2.2 类型定义（AITrackingTypes）
- [ ] ✅ `AITrackingState` 枚举：Idle, Recognizing, Tracking, TrackingLost, TrackingFailed
- [ ] ✅ `AITargetType` 枚举：Person, Car, Bus, Truck, Boat, Insulator, Arbitrary
- [ ] ✅ `AITrackStatusCode` 枚举：NormalAI, IntermittentLost, Lost, Cancelled, NormalArbitrary
- [ ] ✅ `AITrackingTargetInfo` 结构体：pos_x, pos_y, pos_width, pos_height, targetType, trackStatus
- [ ] ✅ `CoordinateConverter` 工具类：videoToAI(), aiToVideo()
- [ ] ✅ 已添加坐标系说明注释（AI固定1280x720）

### 2.3 服务层（AITrackingService）
- [ ] ✅ `registerHardwareTracker()` 已实现
- [ ] ✅ `startTracking()` 包含坐标转换逻辑
- [ ] ✅ `stopTracking()` 已实现
- [ ] ✅ CRC校验正确
- [ ] ✅ 信号定义完整：trackingTargetUpdated, trackingStateChanged, trackingLost, trackerError

### 2.4 通讯层集成
- [ ] CommunicationService 能否发送/接收UDP数据包
- [ ] 是否已注册处理 0x0A (CMD_AI_COORD_STREAM) 响应
- [ ] 序列号（SEQ）管理机制是否清晰

---

## 3️⃣ 协议验证

### 3.1 基础连通性
```bash
# 测试AI模块网络连接
ping 192.168.144.60
# 预期：收到回复（如果防火墙允许）

# 监听UDP端口
nc -u -l 192.168.144.60 37260
# 预期：待连接状态

# 从另一终端发送测试包
echo -ne '\x55\x66\x01\x00\x00\x00\x00\x03\x26\xe4' | nc -u 192.168.144.60 37260
# 预期：收到响应
```

- [ ] 能否ping通AI模块
- [ ] UDP端口能否成功发送/接收数据

### 3.2 命令序列验证

**初始化序列**：
1. [ ] 发送 0x03（查询AI模式）→ 应收到 0x00 或 0x01
2. [ ] 如果AI模式关闭，发送 0x04(enable=1) → 应收到 ACK
3. [ ] 发送 0x09(enable=1)（开启坐标流）→ 应收到 ACK
4. [ ] 发送 0x06（设置跟踪目标）→ 应收到 ACK

**跟踪验证**：
1. [ ] 应自动接收到 0x0A 数据包（频率=视频帧率）
2. [ ] 0x0A 包的STX为 0x55 0x66
3. [ ] 0x0A 包的CRC校验通过
4. [ ] 0x0A 包的坐标在范围内（0~1280, 0~720）

**停止序列**：
1. [ ] 发送 0x06(enable=0) → 应收到 ACK
2. [ ] 发送 0x09(enable=0) → 应收到 ACK
3. [ ] 不再收到 0x0A 数据包

### 3.3 数据格式验证

**0x06 DATA 格式**（9字节）：
```
[0:1]   center_x    (uint16_t, LE)
[2:3]   center_y    (uint16_t, LE)
[4:5]   width       (uint16_t, LE)
[6:7]   height      (uint16_t, LE)
[8]     enable      (uint8_t)
```
- [ ] 已核实小端序（LE）编码
- [ ] 已核实DATA长度为9字节

**0x0A 数据格式**（10字节）：
```
[0:1]   pos_x       (uint16_t, LE)
[2:3]   pos_y       (uint16_t, LE)
[4:5]   width       (uint16_t, LE)
[6:7]   height      (uint16_t, LE)
[8]     target_id   (uint8_t)
[9]     track_status(uint8_t)
```
- [ ] 已核实小端序（LE）编码
- [ ] 已核实数据长度为10字节

---

## 4️⃣ 坐标转换验证

### 4.1 转换算法确认
```
视频分辨率：1920 x 1080
AI坐标：1280 x 720

scaleX = 1280 / 1920 = 0.667
scaleY = 720 / 1080 = 0.667
```

### 4.2 转换示例
```
视频坐标：(500, 400) 宽=200 高=150
  ↓ 转换
AI坐标：(333, 267) 宽=133 高=100
  ↓ 中心点
center_x = 333 + 133/2 = 399
center_y = 267 + 100/2 = 317
  ↓ 回转
视频坐标：(501, 400) 宽=200 高=150（误差 ≤ 1px）
```

- [ ] `CoordinateConverter::videoToAI()` 结果与预期一致
- [ ] `AITrackingTargetInfo::toVideoRect()` 逆转换无误差 ≤ 1px
- [ ] 已在代码中验证示例坐标

---

## 5️⃣ UI 集成验证

### 5.1 画面显示
- [ ] 能否正常显示视频帧
- [ ] 点击或框选视频区域是否触发跟踪启动
- [ ] UI 是否正确调用 `AITrackingService::startTracking()`

### 5.2 跟踪矩形显示
- [ ] 收到 0x0A 后是否在视频上叠加矩形
- [ ] 矩形坐标是否与目标对齐
- [ ] 矩形颜色是否随状态变化（绿=跟踪中，黄=间歇丢失，红=丢失）

### 5.3 状态提示
- [ ] 是否显示"跟踪中"状态
- [ ] 是否显示"目标丢失"状态
- [ ] 是否显示错误提示（如网络连接失败）

---

## 6️⃣ 性能与稳定性

### 6.1 帧率
- [ ] 坐标流（0x0A）的接收频率是否稳定在 ≥ 20 fps
- [ ] 是否有明显卡顿或延迟

### 6.2 内存泄漏
- [ ] 长时间运行后内存占用是否稳定
- [ ] 是否有信号/槽连接泄漏

### 6.3 错误恢复
- [ ] 网络中断后是否能自动重连
- [ ] 坏CRC包是否被正确丢弃并记录日志
- [ ] 坐标流中断后是否能重新启动

---

## 7️⃣ 日志检查

### 7.1 关键日志点
- [ ] 启动跟踪时记录：源坐标、目标AI坐标、SEQ、时间戳
- [ ] 接收0x0A时记录：坐标、状态码、CRC值
- [ ] 错误发生时记录：错误类型、数据长度、十六进制内容

### 7.2 日志格式示例
```
[INFO] AITrackingService: 启动跟踪 cameraId=0 bbox=(500,400,200,150) videoSize=1920x1080
[DEBUG] AITrackingCodec: 发送 CMD=0x06 SEQ=0001 DATA=9F01 3D01 8500 6400 01 CRC=1234
[DEBUG] AITrackingCodec: 接收 CMD=0x0A DATA=9F01 3D01 8500 6400 00 00 CRC=5678
[INFO] AITrackingService: 跟踪目标更新 pos=(640,360) size=133x100 status=NormalAI
[WARN] AITrackingCodec: CRC校验失败 expected=1234 actual=5678 len=20
[ERROR] AITrackingService: 跟踪器初始化失败 ip=192.168.144.60 port=37260 error=连接超时
```

- [ ] 已配置合适的日志级别
- [ ] 关键操作都有日志记录

---

## 8️⃣ 文档完成度

- [ ] ✅ 已生成 [AI_TRACKING_IMPLEMENTATION_GUIDE.md](./AI_TRACKING_IMPLEMENTATION_GUIDE.md)
- [ ] ✅ 已生成 [test_ai_tracking_codec.cpp](../services/ai/test_ai_tracking_codec.cpp) 测试代码
- [ ] ✅ 代码注释清晰，易于维护
- [ ] [ ] 用户手册已更新（可选）

---

## 9️⃣ 常见问题排查

### ❌ 无法连接AI模块
```
症状：无法发送命令，超时
排查：
  1. ping 192.168.144.60 是否有回复
  2. 检查防火墙规则（firewall-cmd --list-all）
  3. 检查网线连接、网卡状态（ifconfig）
  4. 更换IP或端口测试
```

### ❌ 收不到 0x0A 数据
```
症状：成功发送0x06，但无坐标流输出
排查：
  1. 确认AI模式已打开（发送0x03查询）
  2. 确认坐标流已启用（发送0x08查询）
  3. 检查0x06 ACK是否成功
  4. 查看AI模块日志/LED指示灯
```

### ❌ 坐标偏移
```
症状：矩形显示位置与目标不符
排查：
  1. 核实视频分辨率（1920x1080 or other）
  2. 验证坐标转换公式
  3. 检查是否有视频裁剪/缩放
  4. 对比计算示例
```

### ❌ CRC校验失败
```
症状：频繁出现"CRC check failed"日志
排查：
  1. 核对CRC-CCITT表是否完整
  2. 检查小端序转换
  3. 抓包对比实际数据与期望值
  4. 检查UDP缓冲区大小
```

---

## 🔟 最后检查清单

在部署到生产环境前，确保以下项目全部完成：

- [ ] 所有单元测试通过
- [ ] 集成测试通过（包括边界情况）
- [ ] 代码审查完成，无注释TODO
- [ ] 文档完整，包括API文档和用户手册
- [ ] 性能测试通过（内存/CPU占用在预期范围内）
- [ ] 安全审计完成（输入校验、边界检查）
- [ ] 版本控制：Tag标记release版本
- [ ] 交付清单准备（包括本检查清单）

---

## 📋 签署表

| 项目 | 责任人 | 完成日期 | 签名 |
|------|--------|---------|------|
| 代码实现 | - | 2026-01-05 | ✓ |
| 单元测试 | - | - | |
| 集成测试 | - | - | |
| 性能测试 | - | - | |
| 文档编写 | - | 2026-01-05 | ✓ |
| 最终审核 | - | - | |

---

**备注**：本清单应保存于项目根目录，定期更新状态。
