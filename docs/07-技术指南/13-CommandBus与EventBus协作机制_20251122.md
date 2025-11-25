# CommandBus 与 EventBus 协作机制详解

**文档版本**: 1.0  
**创建日期**: 2025-11-22  
**作者**: AI Assistant

---

## 一、核心概念

### 1.1 CommandBus vs EventBus

| 特性 | CommandBus | EventBus |
|------|-----------|----------|
| **用途** | 执行命令（写操作） | 通知事件（读操作） |
| **方向** | 单向（调用者 → 执行者） | 广播（发布者 → 多个订阅者） |
| **返回值** | 同步返回执行结果 | 无返回值（异步通知） |
| **订阅者** | 1个 Handler | 0-N 个订阅者 |
| **职责** | 改变系统状态 | 通知状态变化 |

### 1.2 CQRS 模式

```
Command（命令）→ 改变状态 → Event（事件）→ 通知变化
```

---

## 二、SerialDataSentEvent 的作用

### 2.1 完整数据流

```
┌─────────────────────────────────────────────────────────────┐
│ 1. MotorService 发送控制指令                                  │
└─────────────────────────────────────────────────────────────┘
                            ↓
┌─────────────────────────────────────────────────────────────┐
│ 2. CommandBus: SendSerialDataCommand                         │
│    - 命令：发送数据                                           │
│    - 目的：改变系统状态（发送数据到串口）                      │
└─────────────────────────────────────────────────────────────┘
                            ↓
┌─────────────────────────────────────────────────────────────┐
│ 3. SerialCommandHandler 执行命令                             │
│    - 调用 CommunicationService.sendMessage()                 │
└─────────────────────────────────────────────────────────────┘
                            ↓
┌─────────────────────────────────────────────────────────────┐
│ 4. CommunicationService 发送数据                             │
│    - 调用 SerialConnectionInstance.sendMessage()             │
│    - 发布 EventBus: SerialDataSentEvent ✅                   │
└─────────────────────────────────────────────────────────────┘
                            ↓
┌─────────────────────────────────────────────────────────────┐
│ 5. EventBus 广播事件                                         │
│    - SerialTestViewModel 订阅 → 显示发送数据                 │
│    - MotorService 订阅 → 确认发送成功 ✅                     │
│    - LogService 订阅 → 记录发送日志 ✅                       │
└─────────────────────────────────────────────────────────────┘
```

### 2.2 关键点

✅ **CommandBus 和 EventBus 是互补的**：
- CommandBus: 执行命令（发送数据）
- EventBus: 通知结果（数据已发送）

✅ **SerialDataSentEvent 非常有用**：
- 让发送者知道数据是否发送成功
- 让其他模块监控发送情况
- 解耦：发送者不需要等待同步返回

---

## 三、使用 CommandBus 后的完整流程

### 3.1 MotorService 发送控制指令

**修改前**（直接调用）:
```cpp
// MotorService.cpp
bool ok = m_commService->sendMessage(m_serialConnectionId, msg);
if (ok) {
    // 发送成功，更新状态
    publishMotorStateChanged(motorId, info);
}
```

**修改后**（使用 CommandBus + EventBus）:
```cpp
// MotorService.cpp

// 1. 发送命令（通过 CommandBus）
auto cmd = std::make_shared<SendSerialDataCommand>(m_serialConnectionId, dataUnit);
m_commandBus->execute(cmd);

// 2. 订阅发送结果事件（通过 EventBus）
m_eventBus->subscribe("SERIAL_DATA_SENT", [this](std::shared_ptr<IEvent> event) {
    auto sentEvent = std::dynamic_pointer_cast<SerialDataSentEvent>(event);
    if (sentEvent && sentEvent->connectionId() == m_serialConnectionId) {
        if (sentEvent->success()) {
            // 发送成功，更新状态
            publishMotorStateChanged(motorId, info);
        } else {
            // 发送失败，记录错误
            publishMotorError(motorId, "发送控制指令失败");
        }
    }
});
```

### 3.2 数据流向图

```
MotorService
    │
    │ 1. execute(SendSerialDataCommand)
    ↓
CommandBus
    │
    │ 2. 路由到 Handler
    ↓
SerialCommandHandler
    │
    │ 3. sendMessage()
    ↓
CommunicationService
    │
    │ 4. 实际发送
    ↓
SerialConnectionInstance
    │
    │ 5. write()
    ↓
SerialPortManager
    │
    │ 6. 发送完成后
    ↓
CommunicationService
    │
    │ 7. publish(SerialDataSentEvent)
    ↓
EventBus
    │
    │ 8. 广播给所有订阅者
    ├─────────────┬─────────────┬─────────────┐
    ↓             ↓             ↓             ↓
MotorService  SerialTestVM  LogService  MonitorService
(确认发送)    (显示数据)    (记录日志)  (监控统计)
```

---

## 四、SerialDataSentEvent 的订阅者

### 4.1 当前订阅者

1. ✅ **SerialTestViewModel** - 测试界面显示发送数据

### 4.2 使用 CommandBus 后的订阅者

1. ✅ **SerialTestViewModel** - 测试界面显示发送数据
2. ✅ **MotorService** - 确认控制指令发送成功/失败
3. ✅ **CylinderService** - 确认控制指令发送成功/失败
4. ✅ **LogService** - 记录所有发送的数据（审计日志）
5. ✅ **MonitorService** - 监控发送频率、失败率、重试次数

### 4.3 SerialDataSentEvent 的价值

```cpp
class SerialDataSentEvent : public BaseEvent
{
public:
    QString connectionId() const;
    QString messageId() const;
    QByteArray payload() const;
    bool success() const;           // ✅ 发送是否成功
    QString errorMessage() const;   // ✅ 失败原因
    QDateTime timestamp() const;    // ✅ 发送时间
};
```

**用途**:
- ✅ 发送确认：知道数据是否真的发送出去了
- ✅ 错误处理：如果发送失败，可以重试或报警
- ✅ 日志记录：记录所有发送的数据（审计）
- ✅ 性能监控：统计发送频率、成功率
- ✅ 调试工具：测试界面显示发送数据

---

## 五、为什么需要 EventBus 反馈

### 5.1 CommandBus 的局限性

CommandBus 是**同步执行**的：
```cpp
m_commandBus->execute(cmd);  // 同步返回
// 但是串口发送是异步的！
```

问题：
- ❌ CommandBus 返回时，数据可能还在发送队列中
- ❌ 无法知道数据是否真的发送成功
- ❌ 无法处理发送失败的情况

### 5.2 EventBus 的优势

EventBus 是**异步通知**的：
```cpp
// 发送命令（立即返回）
m_commandBus->execute(cmd);

// 稍后收到事件通知（异步）
onSerialDataSent(event) {
    if (event->success()) {
        // 真正发送成功了
    } else {
        // 发送失败，可以重试
    }
}
```

优势：
- ✅ 异步反馈：知道数据是否真的发送成功
- ✅ 错误处理：可以根据失败原因重试
- ✅ 解耦：发送者不需要阻塞等待
- ✅ 多订阅者：多个模块可以监听发送结果

---

## 六、完整示例代码

### 6.1 MotorService 发送控制指令

```cpp
// MotorService.h
class MotorService {
private:
    ICommandBus* m_commandBus;
    IEventBus* m_eventBus;
    QString m_dataSentSubscriptionId;
    
    // 待确认的发送请求
    QMap<QString, quint8> m_pendingSends;  // messageId -> motorId
    
public:
    void setCommandBus(ICommandBus* bus) { m_commandBus = bus; }
    void setEventBus(IEventBus* bus) { 
        m_eventBus = bus;
        setupEventSubscriptions();
    }
    
    void setupEventSubscriptions() {
        // 订阅发送结果事件
        m_dataSentSubscriptionId = m_eventBus->subscribe(
            "SERIAL_DATA_SENT",
            [this](std::shared_ptr<IEvent> event) {
                onSerialDataSent(event);
            }
        );
    }
    
    bool controlMotor(quint8 motorId, MotorControlType type, qint16 value);
    void onSerialDataSent(std::shared_ptr<IEvent> event);
};

// MotorService.cpp
bool MotorService::controlMotor(quint8 motorId, MotorControlType type, qint16 value)
{
    // 1. 编码控制命令
    QByteArray payload = MotorCodec::encodeControl(motorId, type, value);
    ProtocolDataUnit unit = MotorCodec::buildDataUnit(motorId, 
        MotorCodec::DATATYPE_CONTROL_MOTOR, payload);
    QByteArray dataUnit = MessageProtocol::packDataUnits({unit});
    
    // 2. 生成消息ID
    QString messageId = QUuid::createUuid().toString();
    
    // 3. 记录待确认的发送
    m_pendingSends[messageId] = motorId;
    
    // 4. 发送命令（通过 CommandBus）
    auto cmd = std::make_shared<SendSerialDataCommand>(
        m_serialConnectionId, 
        dataUnit
    );
    cmd->setMessageId(messageId);  // 设置消息ID用于追踪
    m_commandBus->execute(cmd);
    
    qDebug() << "[MotorService] 发送控制命令，等待确认:" << messageId;
    
    // 5. 返回（不等待发送结果）
    return true;
}

void MotorService::onSerialDataSent(std::shared_ptr<IEvent> event)
{
    auto sentEvent = std::dynamic_pointer_cast<SerialDataSentEvent>(event);
    if (!sentEvent || sentEvent->connectionId() != m_serialConnectionId) {
        return;
    }
    
    QString messageId = sentEvent->messageId();
    
    // 检查是否是我们发送的消息
    if (!m_pendingSends.contains(messageId)) {
        return;
    }
    
    quint8 motorId = m_pendingSends.take(messageId);
    
    if (sentEvent->success()) {
        // 发送成功
        qDebug() << "[MotorService] 电机" << motorId << "控制指令发送成功";
        
        // 更新状态
        QMutexLocker locker(&m_mutex);
        if (m_motors.contains(motorId)) {
            m_motors[motorId].lastUpdateTime = QDateTime::currentDateTime();
        }
        
        // 发布状态变化事件
        publishMotorStateChanged(motorId, m_motors[motorId].currentInfo);
        
    } else {
        // 发送失败
        QString error = QString("控制指令发送失败: %1").arg(sentEvent->errorMessage());
        qWarning() << "[MotorService] 电机" << motorId << error;
        
        // 发布错误事件
        publishMotorError(motorId, error);
        
        // 可以实现重试逻辑
        // retryControlMotor(motorId, ...);
    }
}
```

### 6.2 SerialCommandHandler 处理命令

```cpp
// SerialCommandHandler.cpp
void SerialCommandHandler::handle(std::shared_ptr<ICommand> command)
{
    if (command->getType() == "SEND_SERIAL_DATA") {
        auto cmd = std::dynamic_pointer_cast<SendSerialDataCommand>(command);
        
        // 调用 CommunicationService 发送
        bool success = m_commService->sendMessage(
            cmd->connectionId(), 
            cmd->data()
        );
        
        // CommunicationService 会自动发布 SerialDataSentEvent
        // 所以这里不需要做任何事情
    }
}
```

### 6.3 CommunicationService 发布事件

```cpp
// CommunicationService.cpp
void CommunicationService::onConnectionMessageSent(
    const QString& connectionId,
    const QString& messageId,
    const QByteArray& payload,
    bool success)
{
    // 发布 SerialDataSentEvent
    if (m_eventBus) {
        auto event = std::make_shared<SerialDataSentEvent>(
            connectionId,
            messageId,
            payload,
            success
        );
        m_eventBus->publish(event);
    }
}
```

---

## 七、总结

### 7.1 CommandBus 和 EventBus 的关系

```
CommandBus（命令）→ 执行操作 → EventBus（事件）→ 通知结果
```

- **CommandBus**: 告诉系统"做什么"（发送数据）
- **EventBus**: 告诉系统"发生了什么"（数据已发送）

### 7.2 SerialDataSentEvent 的必要性

✅ **非常必要**，原因：

1. **异步确认** - 知道数据是否真的发送成功
2. **错误处理** - 可以根据失败原因重试
3. **解耦设计** - 发送者不需要阻塞等待
4. **多订阅者** - 测试界面、日志、监控都需要
5. **审计追踪** - 记录所有发送的数据

### 7.3 使用 CommandBus 后的优势

| 方面 | 直接调用 | CommandBus + EventBus |
|------|---------|---------------------|
| 架构一致性 | ❌ 不一致 | ✅ 统一 |
| 发送确认 | ❌ 同步阻塞 | ✅ 异步通知 |
| 错误处理 | ❌ 难以重试 | ✅ 易于重试 |
| 日志记录 | ❌ 需要手动 | ✅ 自动记录 |
| 性能监控 | ❌ 难以实现 | ✅ 易于实现 |
| 解耦程度 | ❌ 紧耦合 | ✅ 完全解耦 |

### 7.4 最终建议

✅ **使用 CommandBus 发送控制指令**
✅ **保留 SerialDataSentEvent 用于异步反馈**
✅ **MotorService 订阅 SerialDataSentEvent 确认发送结果**

这样既统一了架构，又保持了异步非阻塞的优势！

---

## 八、相关文档

- [控制指令发送架构分析与优化建议_20251122.md](./12-控制指令发送架构分析与优化建议_20251122.md)
- [串口模块完整架构分析_20251122.md](./11-串口模块完整架构分析_20251122.md)
- [EventBus架构深度分析与性能评估_20251122.md](./10-EventBus架构深度分析与性能评估_20251122.md)