# Communication ViewModel Design Document

## Overview

本设计文档定义了通信 ViewModel 层的多设备架构重构。目标是将串口和 UDP 的 ViewModel 重构为继承 `BaseMultiDeviceViewModel`，与电机、油缸、相机、手柄等设备 ViewModel 保持架构一致性。

**设计目标：**
- 统一的多设备管理接口
- 继承 `BaseMultiDeviceViewModel` 基类
- 支持动态添加/移除连接
- 与 CommunicationService 的清晰分离
- 支持 QML 数据绑定和控制

## Architecture

```
┌─────────────────────────────────────────────────────────────────────────┐
│                           QML 界面                                       │
├─────────────────────────────────────────────────────────────────────────┤
│                                                                         │
│  SerialPortsViewModel      UdpConnectionsViewModel                      │
│  ┌─────────────────┐      ┌─────────────────┐                          │
│  │ deviceStates    │      │ deviceStates    │                          │
│  │ connectedCount  │      │ connectedCount  │                          │
│  │ availablePorts  │      │ 连接控制        │                          │
│  │ 连接控制        │      │ 数据收发        │                          │
│  │ 数据收发        │      └─────────────────┘                          │
│  └─────────────────┘                                                    │
│                                                                         │
│  CommunicationStatusViewModel    ConnectionManagerViewModel             │
│  ┌─────────────────────┐        ┌─────────────────────┐                │
│  │ serialConnectedCount│        │ serialConnectionIds │                │
│  │ udpConnectedCount   │        │ udpConnectionIds    │                │
│  │ serialConnected     │        │ createSerialConnection│               │
│  │ udpConnected        │        │ createUdpConnection  │                │
│  │ allConnections      │        │ deleteConnection     │                │
│  └─────────────────────┘        └─────────────────────┘                │
│                                                                         │
└─────────────────────────────────────────────────────────────────────────┘
                                    │
                                    │ Qt Signals/Slots
                                    ▼
┌─────────────────────────────────────────────────────────────────────────┐
│                           Service Layer                                  │
│  ┌────────────────────────────────────────────────────────────────────┐ │
│  │  CommunicationService                                               │ │
│  │  - 连接生命周期管理                                                  │ │
│  │  - 消息收发管理                                                      │ │
│  │  - 设备数据分发                                                      │ │
│  └────────────────────────────────────────────────────────────────────┘ │
└─────────────────────────────────────────────────────────────────────────┘
```

### 继承层次

```
QObject
  └── BaseViewModel
        ├── CommunicationStatusViewModel    # 多连接状态总览
        ├── ConnectionManagerViewModel      # 多连接管理
        │
        └── BaseMultiDeviceViewModel
              ├── SerialPortsViewModel      # 多串口管理
              └── UdpConnectionsViewModel   # 多UDP管理
```

## Components and Interfaces

### 1. SerialPortsViewModel

继承 `BaseMultiDeviceViewModel`，管理多个串口连接。

```cpp
class SerialPortsViewModel : public BaseMultiDeviceViewModel
{
    Q_OBJECT
    
    // ========== 可用端口 ==========
    Q_PROPERTY(QStringList availablePorts READ availablePorts NOTIFY availablePortsChanged)
    
public:
    explicit SerialPortsViewModel(int maxConnections = 4, QObject* parent = nullptr);
    ~SerialPortsViewModel() override;
    
    // 常量
    static constexpr int DEFAULT_MAX_CONNECTIONS = 4;
    
    // ========== 依赖注入 ==========
    void setCommunicationService(CommunicationService* service);
    
    // ========== 重写基类方法 ==========
    void initialize() override;
    void cleanup() override;
    void refreshDevices() override;
    
    // ========== 连接管理 ==========
    Q_INVOKABLE int addConnection(const QVariantMap& config);
    Q_INVOKABLE bool removeConnection(int index);
    Q_INVOKABLE bool setConnectionConfig(int index, const QVariantMap& config);
    Q_INVOKABLE QVariantMap getConnectionConfig(int index) const;
    
    // ========== 连接控制 ==========
    Q_INVOKABLE void connectDevice(int index);
    Q_INVOKABLE void disconnectDevice(int index);
    Q_INVOKABLE void connectAll();
    Q_INVOKABLE void disconnectAll();
    
    // ========== 数据收发 ==========
    Q_INVOKABLE bool sendData(int index, const QByteArray& data);
    Q_INVOKABLE bool sendHexString(int index, const QString& hexString);
    
    // ========== 统计管理 ==========
    Q_INVOKABLE void resetStatistics(int index);
    Q_INVOKABLE void resetAllStatistics();
    
    // ========== 端口扫描 ==========
    Q_INVOKABLE void refreshAvailablePorts();
    QStringList availablePorts() const { return m_availablePorts; }
    
    // ========== 配置序列化 ==========
    Q_INVOKABLE QJsonArray toJson() const;
    Q_INVOKABLE bool fromJson(const QJsonArray& json);
    
signals:
    void availablePortsChanged();
    void dataReceived(int index, const QByteArray& data);
    void dataSent(int index, const QByteArray& data, bool success);
    
    // 兼容信号
    void serialPortStatesChanged();
    void serialPortStateChanged(int index);
    
protected:
    QVariantMap createDefaultDeviceState(int deviceId) const override;
    
private slots:
    void onConnectionStateChanged(const QString& connectionId, int state);
    void onConnectionError(const QString& connectionId, const QString& error);
    void onMessageReceived(const QString& connectionId, const QByteArray& data);
    
private:
    void updateConnectionState(int index);
    int findIndexByConnectionId(const QString& connectionId) const;
    bool isValidIndex(int index) const;
    
    CommunicationService* m_communicationService = nullptr;
    QStringList m_availablePorts;
    QStringList m_connectionIds;  // index -> connectionId 映射
};
```

### 2. UdpConnectionsViewModel

继承 `BaseMultiDeviceViewModel`，管理多个 UDP 连接。

```cpp
class UdpConnectionsViewModel : public BaseMultiDeviceViewModel
{
    Q_OBJECT
    
public:
    explicit UdpConnectionsViewModel(int maxConnections = 4, QObject* parent = nullptr);
    ~UdpConnectionsViewModel() override;
    
    // 常量
    static constexpr int DEFAULT_MAX_CONNECTIONS = 4;
    
    // ========== 依赖注入 ==========
    void setCommunicationService(CommunicationService* service);
    
    // ========== 重写基类方法 ==========
    void initialize() override;
    void cleanup() override;
    void refreshDevices() override;
    
    // ========== 连接管理 ==========
    Q_INVOKABLE int addConnection(const QVariantMap& config);
    Q_INVOKABLE bool removeConnection(int index);
    Q_INVOKABLE bool setConnectionConfig(int index, const QVariantMap& config);
    Q_INVOKABLE QVariantMap getConnectionConfig(int index) const;
    
    // ========== 连接控制 ==========
    Q_INVOKABLE void connectDevice(int index);
    Q_INVOKABLE void disconnectDevice(int index);
    Q_INVOKABLE void connectAll();
    Q_INVOKABLE void disconnectAll();
    
    // ========== 数据收发 ==========
    Q_INVOKABLE bool sendDatagram(int index, const QByteArray& data);
    Q_INVOKABLE bool sendDatagram(int index, const QByteArray& data, 
                                   const QString& address, int port);
    
    // ========== 统计管理 ==========
    Q_INVOKABLE void resetStatistics(int index);
    Q_INVOKABLE void resetAllStatistics();
    
    // ========== 配置序列化 ==========
    Q_INVOKABLE QJsonArray toJson() const;
    Q_INVOKABLE bool fromJson(const QJsonArray& json);
    
signals:
    void datagramReceived(int index, const QByteArray& data, 
                          const QString& senderAddress, int senderPort);
    void datagramSent(int index, const QByteArray& data, bool success);
    
    // 兼容信号
    void udpConnectionStatesChanged();
    void udpConnectionStateChanged(int index);
    
protected:
    QVariantMap createDefaultDeviceState(int deviceId) const override;
    
private slots:
    void onConnectionStateChanged(const QString& connectionId, int state);
    void onConnectionError(const QString& connectionId, const QString& error);
    void onMessageReceived(const QString& connectionId, const QByteArray& data,
                           const QString& senderAddress, int senderPort);
    
private:
    void updateConnectionState(int index);
    int findIndexByConnectionId(const QString& connectionId) const;
    bool isValidIndex(int index) const;
    bool isValidPort(int port) const;
    bool isValidAddress(const QString& address) const;
    
    CommunicationService* m_communicationService = nullptr;
    QStringList m_connectionIds;  // index -> connectionId 映射
};
```

### 3. CommunicationStatusViewModel（更新）

继承 `BaseViewModel`，提供所有通信连接的状态总览，支持多个串口和多个 UDP。

```cpp
class CommunicationStatusViewModel : public BaseViewModel
{
    Q_OBJECT
    
    // ========== 所有连接列表 ==========
    Q_PROPERTY(QVariantList allConnections READ allConnections NOTIFY allConnectionsChanged)
    Q_PROPERTY(int totalConnections READ totalConnections NOTIFY totalConnectionsChanged)
    Q_PROPERTY(int totalConnectedCount READ totalConnectedCount NOTIFY totalConnectedCountChanged)
    Q_PROPERTY(int totalErrorCount READ totalErrorCount NOTIFY totalErrorCountChanged)
    
    // ========== 串口状态（多连接）==========
    Q_PROPERTY(QVariantList serialConnections READ serialConnections NOTIFY serialConnectionsChanged)
    Q_PROPERTY(int serialCount READ serialCount NOTIFY serialCountChanged)
    Q_PROPERTY(int serialConnectedCount READ serialConnectedCount NOTIFY serialConnectedCountChanged)
    Q_PROPERTY(bool serialConnected READ serialConnected NOTIFY serialConnectedChanged)
    Q_PROPERTY(QString serialStatus READ serialStatus NOTIFY serialStatusChanged)
    
    // ========== UDP 状态（多连接）==========
    Q_PROPERTY(QVariantList udpConnections READ udpConnections NOTIFY udpConnectionsChanged)
    Q_PROPERTY(int udpCount READ udpCount NOTIFY udpCountChanged)
    Q_PROPERTY(int udpConnectedCount READ udpConnectedCount NOTIFY udpConnectedCountChanged)
    Q_PROPERTY(bool udpConnected READ udpConnected NOTIFY udpConnectedChanged)
    Q_PROPERTY(QString udpStatus READ udpStatus NOTIFY udpStatusChanged)
    
    // ========== 全局统计 ==========
    Q_PROPERTY(qint64 totalBytesSent READ totalBytesSent NOTIFY totalBytesSentChanged)
    Q_PROPERTY(qint64 totalBytesReceived READ totalBytesReceived NOTIFY totalBytesReceivedChanged)
    
public:
    explicit CommunicationStatusViewModel(QObject* parent = nullptr);
    ~CommunicationStatusViewModel() override;
    
    // ========== 依赖注入 ==========
    void setCommunicationService(CommunicationService* service);
    
    // ========== 属性访问器 ==========
    
    // 所有连接
    QVariantList allConnections() const;
    int totalConnections() const;
    int totalConnectedCount() const;
    int totalErrorCount() const;
    
    // 串口连接
    QVariantList serialConnections() const;
    int serialCount() const;
    int serialConnectedCount() const;
    bool serialConnected() const;      // 是否有任意串口已连接
    QString serialStatus() const;      // "已连接 (2/3)" / "未连接" / "错误"
    
    // UDP 连接
    QVariantList udpConnections() const;
    int udpCount() const;
    int udpConnectedCount() const;
    bool udpConnected() const;         // 是否有任意 UDP 已连接
    QString udpStatus() const;         // "已连接 (1/2)" / "未连接" / "错误"
    
    // 全局统计
    qint64 totalBytesSent() const;
    qint64 totalBytesReceived() const;
    
public slots:
    void refresh();
    QVariantMap getConnectionInfo(const QString& connectionId) const;
    QVariantMap getSerialConnectionInfo(int index) const;
    QVariantMap getUdpConnectionInfo(int index) const;
    
signals:
    // 所有连接
    void allConnectionsChanged();
    void totalConnectionsChanged();
    void totalConnectedCountChanged();
    void totalErrorCountChanged();
    
    // 串口连接
    void serialConnectionsChanged();
    void serialCountChanged();
    void serialConnectedCountChanged();
    void serialConnectedChanged();
    void serialStatusChanged();
    
    // UDP 连接
    void udpConnectionsChanged();
    void udpCountChanged();
    void udpConnectedCountChanged();
    void udpConnectedChanged();
    void udpStatusChanged();
    
    // 全局统计
    void totalBytesSentChanged();
    void totalBytesReceivedChanged();
    
    // 连接状态变化
    void connectionStateChanged(const QString& connectionId, int state);
    
private slots:
    void onConnectionStateChanged(const QString& connectionId, int state);
    void onConnectionError(const QString& connectionId, const QString& error);
    
private:
    void updateAllStats();
    void updateSerialStatus();
    void updateUdpStatus();
    QString generateStatusText(int connectedCount, int totalCount, bool hasError) const;
    
    CommunicationService* m_communicationService = nullptr;
    
    // 缓存
    QVariantList m_allConnections;
    QVariantList m_serialConnections;
    QVariantList m_udpConnections;
    
    // 统计
    int m_serialConnectedCount = 0;
    int m_udpConnectedCount = 0;
    bool m_serialHasError = false;
    bool m_udpHasError = false;
    qint64 m_totalBytesSent = 0;
    qint64 m_totalBytesReceived = 0;
};
```

### 4. ConnectionManagerViewModel（更新）

继承 `BaseViewModel`，提供多个连接的创建和删除管理。

```cpp
class ConnectionManagerViewModel : public BaseViewModel
{
    Q_OBJECT
    
    // ========== 可用端口 ==========
    Q_PROPERTY(QStringList availablePorts READ availablePorts NOTIFY availablePortsChanged)
    
    // ========== 连接 ID 列表 ==========
    Q_PROPERTY(QStringList serialConnectionIds READ serialConnectionIds NOTIFY serialConnectionIdsChanged)
    Q_PROPERTY(QStringList udpConnectionIds READ udpConnectionIds NOTIFY udpConnectionIdsChanged)
    Q_PROPERTY(QStringList allConnectionIds READ allConnectionIds NOTIFY allConnectionIdsChanged)
    
    // ========== 连接数量 ==========
    Q_PROPERTY(int serialConnectionCount READ serialConnectionCount NOTIFY serialConnectionCountChanged)
    Q_PROPERTY(int udpConnectionCount READ udpConnectionCount NOTIFY udpConnectionCountChanged)
    Q_PROPERTY(int totalConnectionCount READ totalConnectionCount NOTIFY totalConnectionCountChanged)
    
public:
    explicit ConnectionManagerViewModel(QObject* parent = nullptr);
    ~ConnectionManagerViewModel() override;
    
    // ========== 依赖注入 ==========
    void setCommunicationService(CommunicationService* service);
    
    // ========== 属性访问器 ==========
    QStringList availablePorts() const { return m_availablePorts; }
    QStringList serialConnectionIds() const { return m_serialConnectionIds; }
    QStringList udpConnectionIds() const { return m_udpConnectionIds; }
    QStringList allConnectionIds() const;
    int serialConnectionCount() const { return m_serialConnectionIds.size(); }
    int udpConnectionCount() const { return m_udpConnectionIds.size(); }
    int totalConnectionCount() const;
    
public slots:
    // ========== 串口连接管理 ==========
    QString createSerialConnection(const QString& portName, int baudRate);
    QString createSerialConnection(const QVariantMap& config);
    
    // ========== UDP 连接管理 ==========
    QString createUdpConnection(const QString& localAddress, int localPort,
                                const QString& remoteAddress, int remotePort);
    QString createUdpConnection(const QVariantMap& config);
    
    // ========== 通用连接管理 ==========
    bool deleteConnection(const QString& connectionId);
    bool deleteAllSerialConnections();
    bool deleteAllUdpConnections();
    bool deleteAllConnections();
    bool hasConnection(const QString& connectionId) const;
    QString getConnectionType(const QString& connectionId) const;
    
    // ========== 端口扫描 ==========
    void refreshAvailablePorts();
    
signals:
    void availablePortsChanged();
    void serialConnectionIdsChanged();
    void udpConnectionIdsChanged();
    void allConnectionIdsChanged();
    void serialConnectionCountChanged();
    void udpConnectionCountChanged();
    void totalConnectionCountChanged();
    
    void connectionCreated(const QString& connectionId, const QString& type);
    void connectionDeleted(const QString& connectionId);
    void connectionError(const QString& error);
    
private:
    void updateConnectionLists();
    
    CommunicationService* m_communicationService = nullptr;
    QStringList m_availablePorts;
    QStringList m_serialConnectionIds;
    QStringList m_udpConnectionIds;
};
```

## Data Models

### 串口状态对象 (QVariantMap)

```json
{
    "deviceId": 0,
    "connectionId": "serial_0",
    "isConnected": false,
    "name": "串口0",
    "portName": "COM3",
    "baudRate": 115200,
    "dataBits": 8,
    "stopBits": 1,
    "parity": "None",
    "bytesSent": 0,
    "bytesReceived": 0,
    "packetsSent": 0,
    "packetsReceived": 0,
    "errorCount": 0,
    "lastError": ""
}
```

### UDP 状态对象 (QVariantMap)

```json
{
    "deviceId": 0,
    "connectionId": "udp_0",
    "isConnected": false,
    "name": "UDP0",
    "localAddress": "0.0.0.0",
    "localPort": 8080,
    "remoteAddress": "192.168.1.100",
    "remotePort": 9090,
    "bytesSent": 0,
    "bytesReceived": 0,
    "datagramsSent": 0,
    "datagramsReceived": 0,
    "errorCount": 0,
    "lastError": ""
}
```

## Correctness Properties

*A property is a characteristic or behavior that should hold true across all valid executions of a system-essentially, a formal statement about what the system should do. Properties serve as the bridge between human-readable specifications and machine-verifiable correctness guarantees.*

### Property 1: 设备状态列表一致性

*For any* SerialPortsViewModel 或 UdpConnectionsViewModel 实例，`deviceStates` 属性应该始终包含不超过 maxConnections 个设备状态对象，且每个对象的 `deviceId` 应该唯一。

**Validates: Requirements 1.1, 1.5, 4.1, 4.5**

### Property 2: 连接计数一致性

*For any* ViewModel 实例，`connectedCount` 属性应该等于 `deviceStates` 列表中 `isConnected` 为 true 的设备数量。

**Validates: Requirements 1.6, 4.6**

### Property 3: 状态总览计数一致性

*For any* CommunicationStatusViewModel 实例，`serialConnectedCount` 应该等于 `serialConnections` 列表中已连接的数量，`udpConnectedCount` 应该等于 `udpConnections` 列表中已连接的数量。

**Validates: Requirements 10.1, 10.2, 10.3**

### Property 4: 添加连接返回有效索引

*For any* 有效的配置，通过 `addConnection()` 添加连接后，应返回非负索引，且该索引在 `deviceStates` 列表中有效。

**Validates: Requirements 3.4, 6.4**

### Property 5: 移除连接后不存在

*For any* 已存在的连接，通过 `removeConnection()` 移除后，该索引对应的设备状态应被清除或重置。

**Validates: Requirements 3.5, 6.5**

### Property 6: 连接状态同步

*For any* 连接，当调用 `connectDevice()` 成功后，对应设备状态的 `isConnected` 应为 true；当调用 `disconnectDevice()` 后，`isConnected` 应为 false。

**Validates: Requirements 2.1, 2.2, 5.1, 5.2**

### Property 7: 参数验证

*For any* 串口参数设置，波特率应在 [300, 4000000] 范围内；对于 UDP，端口应在 [0, 65535] 范围内；对于无效参数，设置操作应被拒绝且属性值不变。

**Validates: Requirements 3.3, 6.3**

### Property 8: 统计计数器递增

*For any* 数据发送或接收操作，对应的字节计数器和包计数器应增加相应的值，且增量等于实际传输的数据量。

**Validates: Requirements 7.1, 7.2**

### Property 9: 统计重置归零

*For any* ViewModel 实例，调用 `resetStatistics(index)` 后，指定连接的 bytesSent、bytesReceived、packetsSent/datagramsSent、packetsReceived/datagramsReceived 和 errorCount 应全部为 0。

**Validates: Requirements 7.4**

### Property 10: 配置序列化 Round-Trip

*For any* ViewModel 的有效配置，调用 `toJson()` 序列化后再调用 `fromJson()` 反序列化，应得到与原配置等价的状态。

**Validates: Requirements 8.1, 8.2**

## Error Handling

| 错误场景 | 处理方式 |
|---------|---------|
| Service 未注入 | `initialize()` 时记录警告日志，控制方法返回失败 |
| 无效索引 | `getDeviceState()` 返回空 QVariantMap，控制方法忽略 |
| 连接数已满 | `addConnection()` 返回 -1，发出错误信号 |
| 无效参数 | 拒绝操作，发出 operationFailed 信号 |
| Service 调用失败 | 记录错误日志，更新 lastError，递增 errorCount |

## Testing Strategy

### 单元测试

使用 Qt Test 框架：

1. **状态列表测试**：验证 deviceStates 列表长度和内容
2. **连接管理测试**：验证 addConnection/removeConnection 的正确性
3. **控制方法测试**：验证 connectDevice/disconnectDevice 的正确性
4. **信号测试**：验证状态变化时信号正确发出
5. **状态总览测试**：验证 CommunicationStatusViewModel 的聚合计数

### 属性测试（Property-Based Testing）

使用 RapidCheck 库：

1. **状态列表一致性**：生成随机状态，验证列表属性
2. **连接计数一致性**：生成随机连接状态，验证计数
3. **配置序列化 Round-Trip**：生成随机配置，验证序列化

**测试框架配置：**
- 每个属性测试运行至少 100 次迭代
- 使用 `rc::gen::inRange<int>(0, maxConnections-1)` 生成有效索引

## File Structure

```
src/viewmodels/communication/
├── SerialPortsViewModel.h          # 重构自 SerialPortViewModel
├── SerialPortsViewModel.cpp
├── UdpConnectionsViewModel.h       # 重构自 UdpConnectionViewModel
├── UdpConnectionsViewModel.cpp
├── CommunicationStatusViewModel.h  # 更新支持多连接
├── CommunicationStatusViewModel.cpp
├── ConnectionManagerViewModel.h    # 更新支持多连接
└── ConnectionManagerViewModel.cpp
```

## QML Context Registration

| ViewModel | QML 属性名 |
|-----------|-----------|
| SerialPortsViewModel | `serialPortsViewModel` |
| UdpConnectionsViewModel | `udpConnectionsViewModel` |
| CommunicationStatusViewModel | `communicationStatusViewModel` |
| ConnectionManagerViewModel | `connectionManagerViewModel` |

## Migration Notes

1. **SerialPortViewModel → SerialPortsViewModel**
   - 从单连接管理改为多连接管理
   - 继承 `BaseMultiDeviceViewModel` 而非 `BaseDeviceViewModel`
   - 所有方法添加 `index` 参数
   - 添加 `addConnection`/`removeConnection` 方法

2. **UdpConnectionViewModel → UdpConnectionsViewModel**
   - 从单连接管理改为多连接管理
   - 继承 `BaseMultiDeviceViewModel` 而非 `BaseDeviceViewModel`
   - 所有方法添加 `index` 参数
   - 添加 `addConnection`/`removeConnection` 方法

3. **CommunicationStatusViewModel 更新**
   - 添加 `serialConnections`/`udpConnections` 列表属性
   - 添加 `serialConnectedCount`/`udpConnectedCount` 计数属性
   - `serialConnected`/`udpConnected` 改为"是否有任意连接"的便捷属性
   - `serialStatus`/`udpStatus` 显示格式改为 "已连接 (2/3)"

4. **ConnectionManagerViewModel 更新**
   - 添加 `serialConnectionIds`/`udpConnectionIds` 列表属性
   - 添加批量删除方法 `deleteAllSerialConnections`/`deleteAllUdpConnections`
   - 支持通过 QVariantMap 配置创建连接
