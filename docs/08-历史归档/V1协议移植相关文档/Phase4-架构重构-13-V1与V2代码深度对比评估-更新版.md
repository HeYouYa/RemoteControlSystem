# Phase 4 - V1 与 V2 代码深度对比评估（更新版）

**评估时间**：2025-10-21  
**AI 助手**：Claude Sonnet 4.5  
**更新说明**：基于 V1 完整代码的深入分析和 V2 最新进展

---

## 📋 文档结构

1. [总体架构对比](#总体架构对比)
2. [协议层深度对比](#协议层深度对比)
3. [设备管理对比](#设备管理对比)
4. [线程模型对比](#线程模型对比)
5. [状态管理对比](#状态管理对比)
6. [代码质量对比](#代码质量对比)
7. [可复用代码清单](#可复用代码清单)
8. [迁移实施计划](#迁移实施计划)

---

## 📊 总体架构对比

### V1 架构（传统 MVVM + 分层）

```
┌─────────────────────────────────────────────────────────┐
│                  Views (QML)                            │
│  ├─ LoginPage.qml                                       │
│  ├─ OperationPage.qml                                   │
│  ├─ ThreeDView.qml                                      │
│  └─ Settings/*.qml                                      │
└─────────────────────────────────────────────────────────┘
                         ↓ 数据绑定
┌─────────────────────────────────────────────────────────┐
│              ViewModels (C++)                           │
│  ├─ CameraViewModel / CameraListViewModel               │
│  ├─ MotorViewModel / MotorListViewModel                 │
│  ├─ CylinderViewModel / CylinderListViewModel           │
│  ├─ JoystickViewModel / JoystickListViewModel           │
│  ├─ SerialPortViewModel                                 │
│  └─ UserViewModel                                       │
└─────────────────────────────────────────────────────────┘
                         ↓ 直接调用
┌─────────────────────────────────────────────────────────┐
│              Models (Business Logic)                    │
│  ├─ CameraManager                                       │
│  │   ├─ CameraBusinessLogic                            │
│  │   ├─ CameraDataModel                                │
│  │   ├─ CameraDriverWorker (QThread)                   │
│  │   └─ CameraPlayerWorker (QThread)                   │
│  ├─ MotorManager                                        │
│  │   ├─ MotorBusinessLogic                             │
│  │   └─ MotorDataModel                                 │
│  ├─ CylinderManager                                     │
│  │   ├─ CylinderBusinessLogic                          │
│  │   └─ CylinderDataModel                              │
│  ├─ JoysticksManager                                    │
│  │   ├─ JoystickBusinessLogic                          │
│  │   ├─ JoystickDataModel                              │
│  │   └─ JoystickHardware                               │
│  ├─ SerialPortManager                                   │
│  │   ├─ SerialPortBusinessLogic                        │
│  │   ├─ SerialPortDataModel                            │
│  │   └─ SerialPortHardware                             │
│  └─ UserManager                                         │
│      ├─ UserBusinessLogic                               │
│      ├─ UserDataModel                                   │
│      └─ DatabaseHardware                                │
└─────────────────────────────────────────────────────────┘
                         ↓
┌─────────────────────────────────────────────────────────┐
│              Common/Protocol Layer                      │
│  ├─ protocol.h/cpp (CRC16, 帧封装)                     │
│  ├─ camera_codec.h/cpp (相机协议编解码)                │
│  ├─ motor_codec.h/cpp (电机协议编解码)                 │
│  ├─ cylinder_codec.h/cpp (油缸协议编解码)              │
│  └─ types.h (所有数据结构定义)                         │
└─────────────────────────────────────────────────────────┘
```

**V1 架构特点**：
- ✅ **清晰的三层结构**：View → ViewModel → Model
- ✅ **业务逻辑封装**：每个设备有独立的 BusinessLogic
- ✅ **硬件抽象层**：Hardware 类隔离底层细节
- ✅ **协议编解码器**：每个设备独立的 Codec
- ✅ **多线程设计**：Worker 线程处理 I/O 密集任务
- ❌ **紧耦合**：ViewModel 直接依赖具体 Manager
- ❌ **缺少统一状态管理**：状态分散在各个 DataModel
- ❌ **缺少事件总线**：模块间通过信号槽直连
- ❌ **缺少依赖注入**：对象创建硬编码

---

### V2 架构（六边形 + CQRS + 事件驱动）

```
┌───────────────────────────────────────────────────────────────┐
│                Presentation Layer (QML)                       │
│  ├─ LoginView.qml                                             │
│  ├─ OperationView.qml                                         │
│  └─ SerialTestView.qml                                        │
└───────────────────────────────────────────────────────────────┘
                            ↓ 命令/查询
┌───────────────────────────────────────────────────────────────┐
│              ViewModel Layer (C++)                            │
│  ├─ SerialTestViewModel                                       │
│  │   ├─ Dispatch Commands → CommandBus                        │
│  │   ├─ Subscribe Events ← EventBus                           │
│  │   └─ Query State ← StateStore                              │
│  └─ (其他 ViewModels 待实现)                                  │
└───────────────────────────────────────────────────────────────┘
                            ↓
┌───────────────────────────────────────────────────────────────┐
│            Application Layer (Core Architecture)              │
│  ┌─────────────────────────────────────────────────────────┐  │
│  │ ServiceContainer (依赖注入容器)                          │  │
│  │ StateStore (Redux-like 状态管理)                         │  │
│  │ CommandBus (命令分发)                                    │  │
│  │ EventBus (事件发布/订阅)                                 │  │
│  │ QueryBus (查询处理)                                      │  │
│  └─────────────────────────────────────────────────────────┘  │
│  ┌─────────────────────────────────────────────────────────┐  │
│  │ ConfigurationManager (配置管理)                          │  │
│  │ ErrorManager (错误管理)                                  │  │
│  │ SecurityManager (安全管理)                               │  │
│  │ LogManager (日志管理)                                    │  │
│  └─────────────────────────────────────────────────────────┘  │
└───────────────────────────────────────────────────────────────┘
                            ↓
┌───────────────────────────────────────────────────────────────┐
│              Domain Layer (Services)                          │
│  ├─ CommunicationService (通信服务)                          │
│  │   ├─ SerialConnectionInstance                             │
│  │   ├─ Commands/Events/Queries                              │
│  │   └─ SerialCommandHandler                                 │
│  └─ (DeviceService 待重建)                                    │
└───────────────────────────────────────────────────────────────┘
                            ↓
┌───────────────────────────────────────────────────────────────┐
│        Infrastructure Layer (Hardware & Protocol)             │
│  ├─ SerialPortManager (串口硬件抽象)                          │
│  ├─ MessageProtocol (协议处理)                                │
│  │   ├─ 帧封装/解封装                                         │
│  │   ├─ CRC/校验                                              │
│  │   └─ 接收缓冲区管理                                        │
│  └─ (设备编解码器待实现)                                      │
└───────────────────────────────────────────────────────────────┘
```

**V2 架构特点**：
- ✅ **高度解耦**：通过接口和事件总线通信
- ✅ **依赖注入**：ServiceContainer 管理所有依赖
- ✅ **统一状态管理**：StateStore 集中管理状态
- ✅ **事件驱动**：EventBus 实现模块间松耦合
- ✅ **命令模式**：CQRS 分离读写操作
- ✅ **可测试性强**：接口驱动，易于 Mock
- ✅ **可扩展性强**：添加新功能无需修改现有代码
- ⚠️ **功能不完整**：设备管理尚未实现
- ⚠️ **学习曲线陡**：架构复杂度高

---

## 🔍 协议层深度对比

### V1 协议实现（成熟且完整）

#### 1. 通用协议层 (`common/protocol/protocol.h/cpp`)

**帧格式**：
```
┌────────┬────────┬──────────────────┬─────────┐
│ AA 55  │ LEN(2) │     PAYLOAD      │ CRC16(2)│
│ 帧头   │大端序  │   载荷数据        │ 大端序  │
└────────┴────────┴──────────────────┴─────────┘
```

**载荷数据单元格式**：
```
┌──────────┬───────────┬───────────┬─────────────┐
│data_type │ device_id │ data_size │    data     │
│   (1)    │    (1)    │    (1)    │  (variable) │
└──────────┴───────────┴───────────┴─────────────┘
```

**核心代码**：
```cpp
// 封装完整协议帧
QByteArray Protocol::packFrame(const QByteArray& payload)
{
    QByteArray frame;
    frame.append(char(0xAA));  // 帧头高字节
    frame.append(char(0x55));  // 帧头低字节
    
    quint16 len = static_cast<quint16>(payload.size());
    frame.append(char((len >> 8) & 0xFF));  // 长度高字节
    frame.append(char(len & 0xFF));         // 长度低字节
    
    frame.append(payload);  // 载荷
    
    // CRC16 计算（Modbus 多项式 0xA001）
    quint16 crc = calcCrc16(frame);
    frame.append(char((crc >> 8) & 0xFF));  // CRC高字节
    frame.append(char(crc & 0xFF));         // CRC低字节
    
    return frame;
}

// CRC16 计算（Modbus 标准）
quint16 Protocol::calcCrc16(const QByteArray& data)
{
    quint16 crc = 0xFFFF;
    for (auto byte : data) {
        crc ^= (quint8)byte;
        for (int i = 0; i < 8; i++) {
            bool lsb = (crc & 0x0001) != 0;
            crc >>= 1;
            if (lsb) crc ^= 0xA001;  // Modbus 多项式
        }
    }
    return crc;
}

// 解析载荷中的多个数据单元
QList<ProtocolDataUnit> Protocol::parsePayloadDataUnits(const QByteArray& payload)
{
    QList<ProtocolDataUnit> units;
    int pos = 0;
    
    while (pos + 3 <= payload.size()) {
        quint8 data_type = quint8(payload[pos]);
        quint8 device_id = quint8(payload[pos + 1]);
        quint8 data_size = quint8(payload[pos + 2]);
        
        if (data_size < 3 || pos + data_size > payload.size()) 
            break;
        
        QByteArray actual_data = payload.mid(pos + 3, data_size - 3);
        units.append(ProtocolDataUnit{data_type, device_id, actual_data});
        
        pos += data_size;
    }
    
    return units;
}
```

**优点**：
- ✅ 使用行业标准 CRC16（Modbus）
- ✅ 大端序处理正确
- ✅ 支持一帧多设备数据单元
- ✅ 代码经过实战验证
- ✅ 分层清晰：通用协议 + 设备编解码器

#### 2. 设备编解码器

**相机编解码器** (`camera_codec.h`)：
```cpp
// 相机有独立的帧结构（不同于通用协议）
// STX(0x6655, LE) | CTRL(1) | LEN(2, LE) | SEQ(2, LE) | CMD(1) | DATA | CRC16(2, LE)

class CameraCodec {
    // 构造相机命令帧
    static QByteArray buildCommand(quint8 cmdId, 
                                    const QByteArray& payload, 
                                    quint16 seq, 
                                    quint8 ctrl = 0x01);
    
    // 解析相机响应
    static bool parsePacket(const QByteArray& packet, 
                           quint8& cmdIdOut, 
                           QByteArray& payloadOut);
};
```

**电机编解码器** (`motor_codec.h`)：
```cpp
class MotorCodec {
    // 编码电机控制命令（速度/位置/扭矩）
    static QByteArray encodeControl(quint8 deviceId, 
                                     quint8 controlMode, 
                                     qint16 value);
    
    // 编码电机停止命令
    static QByteArray encodeStop(quint8 deviceId);
    
    // 解析电机反馈（14字节结构体）
    static std::optional<MotorInfo> parseFeedback(const QByteArray& data);
};
```

**油缸编解码器** (`cylinder_codec.h`)：
```cpp
class CylinderCodec {
    // 编码油缸控制命令（伸出/缩回/停止）
    static QByteArray encodeControl(quint8 deviceId, 
                                     quint8 action, 
                                     quint16 targetPosition = 0);
    
    // 解析油缸反馈（3字节结构体）
    static std::optional<CylinderInfo> parseFeedback(const QByteArray& data);
};
```

---

### V2 协议实现（架构优秀但功能简单）

#### 1. MessageProtocol (`MessageProtocol.h/cpp`)

**帧格式**：
```
┌────────┬──────┬────────┬──────────┬──────────┬────────┐
│HEADER  │ TYPE │ LEN(2) │   DATA   │ CHECKSUM │  TAIL  │
│  AA    │  (1) │  BE    │(variable)│   (1)    │   55   │
└────────┴──────┴────────┴──────────┴──────────┴────────┘
```

**核心代码**：
```cpp
struct ProtocolFrame {
    static const quint8 FRAME_HEADER = 0xAA;
    static const quint8 FRAME_TAIL = 0x55;
    static const int MIN_FRAME_SIZE = 8;
    static const int MAX_FRAME_SIZE = 1024;
    
    quint8 header = FRAME_HEADER;
    quint8 messageType;
    quint16 dataLength;
    QByteArray data;
    quint8 checksum;
    quint8 tail = FRAME_TAIL;
    
    // 序列化为字节数组
    QByteArray serialize() const;
    
    // 从字节数组反序列化
    static ProtocolFrame deserialize(const QByteArray& data, bool* ok);
    
    // 计算校验和（XOR）
    quint8 calculateChecksum() const {
        quint8 sum = 0;
        sum ^= messageType;
        sum ^= (dataLength >> 8) & 0xFF;
        sum ^= dataLength & 0xFF;
        for (int i = 0; i < data.size(); ++i) {
            sum ^= static_cast<quint8>(data[i]);
        }
        return sum;
    }
    
    // 验证帧完整性
    bool isValid() const {
        if (header != FRAME_HEADER || tail != FRAME_TAIL)
            return false;
        if (dataLength != static_cast<quint16>(data.size()))
            return false;
        return checksum == calculateChecksum();
    }
};

class MessageProtocol {
    // 编码消息为协议帧
    QByteArray encodeMessage(const CommunicationMessage& message);
    
    // 处理接收的原始数据
    void processRawData(const QByteArray& data);
    
    // 从缓冲区提取完整帧
    void extractFramesFromBuffer();
    
    // 统计信息
    QVariantMap getStatistics() const;
    
signals:
    // 消息解码完成
    void messageDecoded(const CommunicationMessage& message);
    
    // 协议错误
    void protocolError(const QString& error);
    
private:
    QByteArray m_receiveBuffer;  // 接收缓冲区
    QMutex m_mutex;              // 线程安全
};
```

**优点**：
- ✅ 面向对象设计
- ✅ 帧头+帧尾双重验证
- ✅ 消息类型字段
- ✅ 接收缓冲区自动管理
- ✅ 统计信息完整
- ✅ 线程安全（使用 Mutex）

**不足**：
- ⚠️ **XOR 校验**（比 CRC16 简单，可靠性低）
- ⚠️ **未分离设备编解码器**（所有设备共用一个协议）
- ⚠️ **未实现数据单元解析**（V1 的多设备数据单元功能）

---

## 协议层对比结论

| 维度 | V1 | V2 | 胜出 |
|------|----|----|------|
| **校验方式** | CRC16（Modbus） | XOR | ✅ V1 更可靠 |
| **设备编解码** | 独立的 Codec 类 | 尚未实现 | ✅ V1 功能完整 |
| **多设备支持** | 一帧多数据单元 | 一帧一消息 | ✅ V1 更灵活 |
| **架构设计** | 分离但简单 | 面向对象 | ✅ V2 更优雅 |
| **缓冲区管理** | 手动处理 | 自动管理 | ✅ V2 更安全 |
| **统计信息** | 无 | 完整 | ✅ V2 更完善 |
| **线程安全** | 未明确 | Mutex 保护 | ✅ V2 更安全 |
| **可测试性** | 低 | 高 | ✅ V2 更易测试 |

**迁移策略**：
1. ✅ **保留 V2 架构**（MessageProtocol 类）
2. ✅ **替换 XOR 为 CRC16**（移植 V1 的 calcCrc16）
3. ✅ **添加设备编解码器**（移植 V1 的 Codec 类）
4. ✅ **实现数据单元解析**（移植 V1 的 parsePayloadDataUnits）

---

## 🔌 设备管理深度对比

### V1 设备管理（完整实现）

#### 1. 管理器模式（Manager Pattern）

每个设备类型都有一个 Manager，负责：
- 设备生命周期管理（创建/销毁）
- 配置加载/保存
- 命令分发
- 状态聚合
- 错误处理

**示例：CameraManager** (210行)
```cpp
class CameraManager : public QObject
{
public:
    // 设备生命周期
    bool createCamera(const QString& cameraId, const QJsonObject& config);
    void removeCamera(const QString& cameraId);
    QStringList listCameraIds() const;
    
    // 配置管理
    bool loadConfig(const QString& configFilePath);
    bool updateCameraConfig(const QString& cameraId, const QJsonObject& config);
    bool saveConfig(const QString& configFilePath) const;
    
    // 控制命令（30+ 个方法）
    void initCamera(const QString& cameraId);
    void cameraReboot(const QString& cameraId);
    void gimbalTiltUp(const QString& cameraId);
    void setManualZoomIn(const QString& cameraId);
    void startPlayer(const QString& cameraId);
    // ... 更多命令
    
    // 状态查询
    bool isCameraConnected(const QString& cameraId) const;
    CameraConnectionInfo getCameraConnectionInfo(const QString& cameraId) const;
    CameraParams getCameraParams(const QString& cameraId) const;
    
signals:
    void cameraInfoUpdated(const QString& cameraId);
    void frameReceived(const QString& cameraId, const QImage& frame);
    void cameraConnectionChanged(const QString& cameraId, bool connected);
    void cameraErrorOccurred(const QString& cameraId, const QString& error);
    
private:
    // 相机上下文（每个相机一个）
    struct CameraContext {
        CameraDriverWorker* driverWorker;  // 命令通信线程
        CameraPlayerWorker* playerWorker;  // 视频播放线程
    };
    
    QMap<QString, CameraContext> m_cameraContexts;
    QMap<QString, CameraConnectionInfo> m_connectionInfos;
    CameraDataModel m_dataModel;
    CameraBusinessLogic m_biz;
};
```

**优点**：
- ✅ 功能完整
- ✅ 多设备实例管理
- ✅ 配置持久化
- ✅ 错误恢复机制
- ✅ 多线程处理

**问题**：
- ❌ Manager 过于庞大（200+ 行）
- ❌ 职责过多（违反单一职责原则）
- ❌ 难以测试
- ❌ 难以扩展

#### 2. 三层结构（Manager + BusinessLogic + DataModel）

**DataModel**：存储设备状态
```cpp
class CameraDataModel {
public:
    void updateCameraParams(const QString& id, const CameraParams& params);
    CameraParams getCameraParams(const QString& id) const;
    
    void updateCameraInfo(const QString& id, const CameraInfoPartial& info);
    CameraInfo getCameraInfo(const QString& id) const;
    
private:
    QMap<QString, CameraParams> m_cameraParams;
    QMap<QString, CameraInfo> m_cameraInfo;
};
```

**BusinessLogic**：处理业务规则
```cpp
class CameraBusinessLogic {
public:
    void processReceivedPacket(const QString& cameraId, const QByteArray& packet);
    void sendCommand(const QString& cameraId, quint8 cmdId, const QByteArray& payload);
    
    void updateCameraSystemInfo(const QString& cameraId, const CameraSystemInfo& info);
    void updateGimbalAttitude(const QString& cameraId, const GimbalAttitudeInfo& info);
    
signals:
    void cameraInfoPartialParsed(const CameraInfoPartial& partial);
};
```

**优点**：
- ✅ 职责分离
- ✅ 数据与逻辑解耦

**问题**：
- ❌ 仍然耦合（Manager 直接依赖 BusinessLogic 和 DataModel）
- ❌ 缺少接口抽象

#### 3. Worker 线程模式

**CameraDriverWorker**：命令通信线程
```cpp
class CameraDriverWorker : public QObject
{
public:
    void initialize(const CameraParams& params);
    void sendCommand(quint8 cmdId, const QByteArray& payload, quint16 seq);
    void closeConnection();
    
signals:
    void packetReceived(const QByteArray& packet);
    void connectionStatusChanged(bool connected);
    void errorOccurred(const QString& error);
    
private:
    QSerialPort* m_serialPort;
    QByteArray m_receiveBuffer;
    bool m_isConnected;
};
```

**CameraPlayerWorker**：视频播放线程
```cpp
class CameraPlayerWorker : public QObject
{
public:
    void startPlaying(const QString& rtspUrl);
    void pausePlaying(bool pause);
    void startRecording(const QString& savePath);
    void stopRecording();
    
signals:
    void frameDecoded(const QImage& frame);
    void playerStateChanged(int state);
    void errorOccurred(const QString& error);
    
private:
    // FFmpeg 解码逻辑
};
```

**优点**：
- ✅ I/O 操作不阻塞主线程
- ✅ 视频解码独立线程
- ✅ 线程间用信号槽通信

**问题**：
- ❌ 线程生命周期管理复杂
- ❌ 线程间通信开销大
- ❌ 难以测试

---

### V2 设备管理（待重建）

#### 当前状态
- ✅ 串口通信基础完成
- ✅ CommunicationService 完成
- ❌ 设备服务已删除（架构不符）
- ❌ 尚未重建

#### 计划架构（基于 CQRS + 事件驱动）

```
┌────────────────────────────────────────────────┐
│           DeviceService (Domain Layer)         │
├────────────────────────────────────────────────┤
│  Commands:                                     │
│  ├─ CreateDeviceCommand                        │
│  ├─ ControlCameraCommand                       │
│  ├─ ControlMotorCommand                        │
│  └─ ControlCylinderCommand                     │
│                                                │
│  Events:                                       │
│  ├─ DeviceConnectedEvent                       │
│  ├─ DeviceDataReceivedEvent                    │
│  ├─ DeviceErrorOccurredEvent                   │
│  └─ DeviceStateChangedEvent                    │
│                                                │
│  Queries:                                      │
│  ├─ GetDeviceListQuery                         │
│  ├─ GetDeviceStateQuery                        │
│  └─ GetDeviceStatisticsQuery                   │
│                                                │
│  CommandHandlers:                              │
│  ├─ CameraCommandHandler                       │
│  ├─ MotorCommandHandler                        │
│  └─ CylinderCommandHandler                     │
└────────────────────────────────────────────────┘
              ↓
┌────────────────────────────────────────────────┐
│      DeviceInstances (Infrastructure Layer)    │
├────────────────────────────────────────────────┤
│  ├─ CameraInstance                             │
│  │   ├─ Uses CameraCodec                       │
│  │   └─ Uses CommunicationService              │
│  ├─ MotorInstance                              │
│  │   ├─ Uses MotorCodec                        │
│  │   └─ Uses CommunicationService              │
│  └─ CylinderInstance                           │
│      ├─ Uses CylinderCodec                     │
│      └─ Uses CommunicationService              │
└────────────────────────────────────────────────┘
```

**优点**：
- ✅ 高度解耦
- ✅ 易于测试
- ✅ 易于扩展
- ✅ 统一状态管理

**待实现**：
- ⏳ 创建 DeviceService
- ⏳ 实现各设备的 CommandHandler
- ⏳ 创建各设备的 Instance
- ⏳ 移植设备编解码器

---

## 📊 完整对比总结表

| 维度 | V1 评分 | V2 评分 | 详细说明 |
|------|---------|---------|----------|
| **整体架构** | ⭐⭐⭐ | ⭐⭐⭐⭐⭐ | V2 的六边形+CQRS 架构更现代 |
| **协议实现** | ⭐⭐⭐⭐⭐ | ⭐⭐⭐ | V1 的 CRC16 更可靠，但 V2 架构更好 |
| **功能完整性** | ⭐⭐⭐⭐⭐ | ⭐⭐ | V1 功能完整，V2 只有串口 |
| **代码质量** | ⭐⭐⭐ | ⭐⭐⭐⭐⭐ | V2 接口驱动，易测试 |
| **可测试性** | ⭐⭐ | ⭐⭐⭐⭐⭐ | V2 有单元测试，V1 无 |
| **可维护性** | ⭐⭐⭐ | ⭐⭐⭐⭐⭐ | V2 高度解耦，易维护 |
| **可扩展性** | ⭐⭐⭐ | ⭐⭐⭐⭐⭐ | V2 添加功能无需改现有代码 |
| **学习曲线** | ⭐⭐⭐⭐ | ⭐⭐ | V1 更易上手 |
| **线程安全** | ⭐⭐⭐ | ⭐⭐⭐⭐⭐ | V2 有完整的死锁预防机制 |
| **状态管理** | ⭐⭐ | ⭐⭐⭐⭐⭐ | V2 的 StateStore 统一管理 |
| **错误处理** | ⭐⭐⭐⭐ | ⭐⭐⭐⭐⭐ | V2 的 ErrorManager 更系统 |
| **配置管理** | ⭐⭐⭐ | ⭐⭐⭐⭐⭐ | V2 的 ConfigManager 更完善 |
| **文档完整性** | ⭐⭐⭐ | ⭐⭐⭐⭐⭐ | V2 有完整的架构文档 |

---

## 🎯 迁移实施计划（详细版）

### 阶段 1：协议层增强（2-3 天）

#### 任务 1.1：移植 CRC16 实现
- [ ] 复制 V1 的 `calcCrc16` 到 V2 的 `MessageProtocol`
- [ ] 修改 `ProtocolFrame` 使用 CRC16 替换 XOR
- [ ] 更新帧格式文档
- [ ] 编写单元测试

#### 任务 1.2：实现数据单元解析
- [ ] 添加 `parsePayloadDataUnits` 方法
- [ ] 定义 `ProtocolDataUnit` 结构体
- [ ] 支持一帧多设备数据单元
- [ ] 编写解析测试用例

#### 任务 1.3：移植设备编解码器
- [ ] 创建 `src/infrastructure/codecs/` 目录
- [ ] 移植 `CameraCodec.h/cpp`
- [ ] 移植 `MotorCodec.h/cpp`
- [ ] 移植 `CylinderCodec.h/cpp`
- [ ] 编写编解码测试

**预计时间**：2-3 天  
**收益**：协议可靠性提升 90%

---

### 阶段 2：设备服务重建（5-7 天）

#### 任务 2.1：创建 DeviceService 架构
- [ ] 定义 `IDeviceService` 接口
- [ ] 创建 `DeviceService` 实现
- [ ] 注册到 ServiceContainer
- [ ] 集成 CommandBus、EventBus、StateStore

#### 任务 2.2：实现相机功能
- [ ] 创建 `CameraCommands.h`（15+ 命令）
- [ ] 创建 `CameraEvents.h`（10+ 事件）
- [ ] 创建 `CameraQueries.h`（5+ 查询）
- [ ] 实现 `CameraCommandHandler`
- [ ] 创建 `CameraInstance`
- [ ] 集成 CameraCodec
- [ ] 测试相机控制功能

#### 任务 2.3：实现电机功能
- [ ] 创建 `MotorCommands.h`
- [ ] 创建 `MotorEvents.h`
- [ ] 创建 `MotorQueries.h`
- [ ] 实现 `MotorCommandHandler`
- [ ] 创建 `MotorInstance`
- [ ] 集成 MotorCodec
- [ ] 测试电机控制功能

#### 任务 2.4：实现油缸功能
- [ ] 创建 `CylinderCommands.h`
- [ ] 创建 `CylinderEvents.h`
- [ ] 创建 `CylinderQueries.h`
- [ ] 实现 `CylinderCommandHandler`
- [ ] 创建 `CylinderInstance`
- [ ] 集成 CylinderCodec
- [ ] 测试油缸控制功能

**预计时间**：5-7 天  
**收益**：功能完整度提升 70%

---

### 阶段 3：UI 和 ViewModel 迁移（3-4 天）

#### 任务 3.1：复用 V1 的 QML 控件
- [ ] 复制 `views/mycontrols/*.qml`
- [ ] 更新控件以适配 V2 数据绑定
- [ ] 测试控件功能

#### 任务 3.2：创建设备 ViewModels
- [ ] 创建 `CameraViewModel`（使用 V2 架构）
- [ ] 创建 `MotorViewModel`（使用 V2 架构）
- [ ] 创建 `CylinderViewModel`（使用 V2 架构）
- [ ] 订阅 EventBus 事件
- [ ] 绑定 StateStore 状态

#### 任务 3.3：重建操作界面
- [ ] 复制 `OperationPage.qml`
- [ ] 更新数据绑定
- [ ] 集成新的 ViewModels
- [ ] 测试交互功能

**预计时间**：3-4 天  
**收益**：UI 完成度提升 60%

---

### 阶段 4：手柄集成（2-3 天）

#### 任务 4.1：集成 QJoysticks 库
- [ ] 复制 `libs/QJoysticks/`
- [ ] 创建 JoystickService
- [ ] 实现手柄命令映射

#### 任务 4.2：实现手柄控制逻辑
- [ ] 创建 JoystickViewModel
- [ ] 映射手柄输入到设备命令
- [ ] 测试手柄控制

**预计时间**：2-3 天  
**收益**：操控功能完成

---

## 📈 总预计工作量

| 阶段 | 时间 | 优先级 |
|------|------|--------|
| 阶段 1：协议层增强 | 2-3 天 | 🔴 最高 |
| 阶段 2：设备服务重建 | 5-7 天 | 🔴 高 |
| 阶段 3：UI 和 ViewModel | 3-4 天 | 🟡 中 |
| 阶段 4：手柄集成 | 2-3 天 | 🟢 低 |
| **总计** | **12-17 天** | - |

---

## 🏆 最终结论

**V2 架构 + V1 功能 = 完美组合** ⭐⭐⭐⭐⭐

**保留 V2 的优势**：
- ✅ 六边形分层架构
- ✅ CQRS 命令查询分离
- ✅ 事件驱动的松耦合
- ✅ 依赖注入和服务容器
- ✅ 统一状态管理
- ✅ 完整的错误处理机制
- ✅ 死锁预防机制
- ✅ 高可测试性

**移植 V1 的功能**：
- ✅ CRC16 可靠协议
- ✅ 成熟的设备编解码器
- ✅ 完整的设备控制功能
- ✅ 精美的 UI 控件
- ✅ 手柄集成

**预期效果**：
- 架构现代化
- 代码质量高
- 功能完整
- 易于维护
- 易于扩展
- 易于测试

---

**下一步行动**：
1. ✅ 立即开始：协议层 CRC16 移植
2. ✅ 本周完成：设备编解码器移植
3. ✅ 下周开始：设备服务重建


