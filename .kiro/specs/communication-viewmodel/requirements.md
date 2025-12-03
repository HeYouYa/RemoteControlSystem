# Requirements Document

## Introduction

本需求文档定义了通信 ViewModel 多设备架构重构的功能需求。目标是将串口（Serial Port）和 UDP 通信的 ViewModel 重构为继承多设备基类（BaseMultiDeviceViewModel），使其能够统一管理多个通信连接的实时状态、配置信息和生命周期，与现有的电机、相机、油缸、手柄等设备 ViewModel 保持架构一致性。

**设计范围：**

| ViewModel | 操作 | 说明 |
|-----------|------|------|
| `SerialPortViewModel` → `SerialPortsViewModel` | 重构 | 继承 `BaseMultiDeviceViewModel`，管理多个串口连接（当前1个，可扩展） |
| `UdpConnectionViewModel` → `UdpConnectionsViewModel` | 重构 | 继承 `BaseMultiDeviceViewModel`，管理多个 UDP 连接（当前2个，可扩展） |
| `CommunicationStatusViewModel` | 保留 | 继承 `BaseViewModel`，提供通信状态总览 |
| `ConnectionManagerViewModel` | 保留 | 继承 `BaseViewModel`，提供连接生命周期管理 |

**文件位置：** 所有通信 ViewModel 统一放在 `src/viewmodels/communication/` 目录下。

**注意：**
- `BaseDeviceViewModel` 单设备基类已删除，需要迁移到 `BaseMultiDeviceViewModel`
- 参考 `JoysticksViewModel` 的实现模式

## Glossary

- **SerialPortsViewModel**: 串口多设备 ViewModel，继承 BaseMultiDeviceViewModel，管理多个串口连接
- **UdpConnectionsViewModel**: UDP 多设备 ViewModel，继承 BaseMultiDeviceViewModel，管理多个 UDP 连接
- **BaseMultiDeviceViewModel**: 多设备 ViewModel 基类，提供设备列表管理、状态聚合等通用功能
- **CommunicationStatusViewModel**: 通信状态总览 ViewModel，提供串口和 UDP 的连接状态便捷属性
- **ConnectionManagerViewModel**: 连接管理 ViewModel，负责连接的创建和删除
- **CommunicationService**: 通信服务层，提供底层通信功能
- **Connection_State**: 连接状态，包括已连接、已断开、连接中、错误等状态

## Requirements

### Requirement 1: SerialPortsViewModel 多设备架构

**User Story:** As a 开发者, I want to 通过统一的多设备接口管理多个串口连接, so that 我可以从单一界面监控和控制所有串口。

#### Acceptance Criteria

1. WHEN SerialPortsViewModel 初始化完成 THEN THE SerialPortsViewModel SHALL 创建包含可配置最大连接数的设备状态列表
2. WHEN 串口连接添加 THEN THE SerialPortsViewModel SHALL 更新设备状态列表并发出 deviceStatesChanged 信号
3. WHEN 串口连接状态变化 THEN THE SerialPortsViewModel SHALL 更新对应设备状态并发出 deviceStateChanged 信号
4. WHEN QML 调用 getDeviceState(index) THEN THE SerialPortsViewModel SHALL 返回指定索引的完整状态对象
5. WHEN QML 访问 deviceStates 属性 THEN THE SerialPortsViewModel SHALL 返回所有串口状态的 QVariantList
6. WHEN QML 访问 connectedCount 属性 THEN THE SerialPortsViewModel SHALL 返回当前已连接的串口数量

### Requirement 2: SerialPortsViewModel 连接控制

**User Story:** As a 开发者, I want to 独立控制每个串口连接, so that 我可以灵活管理各个通信通道。

#### Acceptance Criteria

1. WHEN QML 调用 connectDevice(index) THEN THE SerialPortsViewModel SHALL 向 CommunicationService 发送连接命令
2. WHEN QML 调用 disconnectDevice(index) THEN THE SerialPortsViewModel SHALL 向 CommunicationService 发送断开命令
3. WHEN QML 调用 connectAll() THEN THE SerialPortsViewModel SHALL 尝试连接所有已配置的串口
4. WHEN QML 调用 disconnectAll() THEN THE SerialPortsViewModel SHALL 断开所有活动连接
5. WHEN QML 调用 sendData(index, data) THEN THE SerialPortsViewModel SHALL 通过指定串口发送数据

### Requirement 3: SerialPortsViewModel 配置管理

**User Story:** As a 开发者, I want to 配置每个串口的参数, so that 我可以根据硬件需求设置正确的通信参数。

#### Acceptance Criteria

1. WHEN QML 调用 setConnectionConfig(index, config) THEN THE SerialPortsViewModel SHALL 更新指定连接的配置
2. WHEN QML 调用 getConnectionConfig(index) THEN THE SerialPortsViewModel SHALL 返回指定连接的配置 QVariantMap
3. WHEN 设置无效参数（波特率不在 300-4000000 范围内）THEN THE SerialPortsViewModel SHALL 拒绝操作并发出错误信号
4. WHEN QML 调用 addConnection(config) THEN THE SerialPortsViewModel SHALL 创建新连接并返回索引
5. WHEN QML 调用 removeConnection(index) THEN THE SerialPortsViewModel SHALL 断开并移除指定连接

### Requirement 4: UdpConnectionsViewModel 多设备架构

**User Story:** As a 开发者, I want to 通过统一的多设备接口管理多个 UDP 连接, so that 我可以从单一界面监控和控制所有 UDP 套接字。

#### Acceptance Criteria

1. WHEN UdpConnectionsViewModel 初始化完成 THEN THE UdpConnectionsViewModel SHALL 创建包含可配置最大连接数的设备状态列表
2. WHEN UDP 连接添加 THEN THE UdpConnectionsViewModel SHALL 更新设备状态列表并发出 deviceStatesChanged 信号
3. WHEN UDP 连接状态变化 THEN THE UdpConnectionsViewModel SHALL 更新对应设备状态并发出 deviceStateChanged 信号
4. WHEN QML 调用 getDeviceState(index) THEN THE UdpConnectionsViewModel SHALL 返回指定索引的完整状态对象
5. WHEN QML 访问 deviceStates 属性 THEN THE UdpConnectionsViewModel SHALL 返回所有 UDP 状态的 QVariantList
6. WHEN QML 访问 connectedCount 属性 THEN THE UdpConnectionsViewModel SHALL 返回当前已绑定的 UDP 数量

### Requirement 5: UdpConnectionsViewModel 连接控制

**User Story:** As a 开发者, I want to 独立控制每个 UDP 连接, so that 我可以灵活管理各个通信通道。

#### Acceptance Criteria

1. WHEN QML 调用 connectDevice(index) THEN THE UdpConnectionsViewModel SHALL 向 CommunicationService 发送绑定端口命令
2. WHEN QML 调用 disconnectDevice(index) THEN THE UdpConnectionsViewModel SHALL 向 CommunicationService 发送关闭套接字命令
3. WHEN QML 调用 connectAll() THEN THE UdpConnectionsViewModel SHALL 尝试绑定所有已配置的 UDP 端口
4. WHEN QML 调用 disconnectAll() THEN THE UdpConnectionsViewModel SHALL 关闭所有活动连接
5. WHEN QML 调用 sendDatagram(index, data) THEN THE UdpConnectionsViewModel SHALL 通过指定 UDP 发送数据报
6. WHEN QML 调用 sendDatagram(index, data, address, port) THEN THE UdpConnectionsViewModel SHALL 向指定地址发送数据报

### Requirement 6: UdpConnectionsViewModel 配置管理

**User Story:** As a 开发者, I want to 配置每个 UDP 连接的参数, so that 我可以根据网络需求设置正确的地址和端口。

#### Acceptance Criteria

1. WHEN QML 调用 setConnectionConfig(index, config) THEN THE UdpConnectionsViewModel SHALL 更新指定连接的配置
2. WHEN QML 调用 getConnectionConfig(index) THEN THE UdpConnectionsViewModel SHALL 返回指定连接的配置 QVariantMap
3. WHEN 设置无效参数（端口不在 0-65535 范围内）THEN THE UdpConnectionsViewModel SHALL 拒绝操作并发出错误信号
4. WHEN QML 调用 addConnection(config) THEN THE UdpConnectionsViewModel SHALL 创建新连接并返回索引
5. WHEN QML 调用 removeConnection(index) THEN THE UdpConnectionsViewModel SHALL 断开并移除指定连接

### Requirement 7: 通信统计

**User Story:** As a 开发者, I want to 访问每个连接的通信统计, so that 我可以监控数据吞吐量和错误。

#### Acceptance Criteria

1. WHEN 数据通过连接发送 THEN THE ViewModel SHALL 更新 bytesSent 和 packetsSent 统计
2. WHEN 数据通过连接接收 THEN THE ViewModel SHALL 更新 bytesReceived 和 packetsReceived 统计
3. WHEN 发生错误 THEN THE ViewModel SHALL 递增 errorCount 并更新 lastError
4. WHEN QML 调用 resetStatistics(index) THEN THE ViewModel SHALL 将指定连接的所有统计计数器归零

### Requirement 8: 配置持久化

**User Story:** As a 开发者, I want to 保存和加载连接配置, so that 我可以在应用重启后恢复设置。

#### Acceptance Criteria

1. WHEN QML 调用 toJson() THEN THE ViewModel SHALL 将所有连接配置序列化为 JSON 数组
2. WHEN QML 调用 fromJson(json) THEN THE ViewModel SHALL 从 JSON 数组恢复所有连接配置
3. WHEN fromJson 接收无效 JSON THEN THE ViewModel SHALL 拒绝操作并保持当前状态

### Requirement 9: 可用端口扫描

**User Story:** As a 开发者, I want to 扫描可用的串口, so that 我可以发现已连接的硬件。

#### Acceptance Criteria

1. WHEN QML 调用 refreshAvailablePorts() THEN THE SerialPortsViewModel SHALL 扫描系统并更新 availablePorts 列表
2. WHEN availablePorts 变化 THEN THE SerialPortsViewModel SHALL 发出 availablePortsChanged 信号

### Requirement 10: CommunicationStatusViewModel 状态总览

**User Story:** As a 操作员, I want to 在状态栏查看通信连接状态, so that 我可以快速了解系统通信状况。

#### Acceptance Criteria

1. WHEN 操作界面加载 THEN THE CommunicationStatusViewModel SHALL 提供 serialConnected 和 udpConnected 便捷属性
2. WHEN 任意串口连接状态变化 THEN THE CommunicationStatusViewModel SHALL 更新 serialStatus 属性
3. WHEN 任意 UDP 连接状态变化 THEN THE CommunicationStatusViewModel SHALL 更新 udpStatus 属性
4. WHEN QML 访问 connections 属性 THEN THE CommunicationStatusViewModel SHALL 返回所有连接的状态列表
