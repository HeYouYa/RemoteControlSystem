# Qt 多线程与信号槽死锁预防指南

## 📋 文档信息
- **创建时间**: 2025-10-21
- **适用项目**: RemoteControlSystem_V2
- **严重等级**: 🔴 极高优先级 - 必须遵守

---

## 🎯 核心原则

### ⚠️ 黄金法则
**永远不要在持有互斥锁（Mutex）的情况下发射 Qt 信号（emit）！**

**原因**：
- Qt 信号会触发连接的槽函数（Slot）
- 槽函数可能会尝试获取同一个锁
- 导致死锁（Deadlock）

---

## 🐛 常见死锁场景

### 场景 1️⃣：在持有锁时发射信号

#### ❌ 错误示例
```cpp
void MyClass::someMethod()
{
    QMutexLocker locker(&m_mutex);  // 获取锁
    
    // ... 一些操作 ...
    
    emit someSignal();  // ❌ 危险！在持有锁时发射信号
}

void MyClass::onSomeSignal()
{
    QMutexLocker locker(&m_mutex);  // ❌ 尝试获取同一个锁 -> 死锁！
    // ...
}
```

#### ✅ 正确示例
```cpp
void MyClass::someMethod()
{
    bool shouldEmit = false;
    
    {
        QMutexLocker locker(&m_mutex);  // 获取锁
        
        // ... 一些操作 ...
        
        shouldEmit = true;
    }  // 锁在这里释放
    
    // 在锁释放后发射信号
    if (shouldEmit) {
        emit someSignal();  // ✅ 安全
    }
}
```

---

### 场景 2️⃣：调用可能触发信号的方法

#### ❌ 错误示例
```cpp
void MyClass::disconnect()
{
    QMutexLocker locker(&m_mutex);  // 获取锁
    
    if (m_serialPort) {
        m_serialPort->close();  // ❌ close() 会发射信号 -> 死锁！
    }
}

void MyClass::onPortClosed()
{
    QMutexLocker locker(&m_mutex);  // ❌ 尝试获取同一个锁 -> 死锁！
    // ...
}
```

#### ✅ 正确示例
```cpp
void MyClass::disconnect()
{
    bool shouldClose = false;
    
    {
        QMutexLocker locker(&m_mutex);  // 获取锁
        
        if (m_serialPort) {
            shouldClose = true;
        }
    }  // 锁在这里释放
    
    // 在锁释放后关闭串口
    if (shouldClose && m_serialPort) {
        m_serialPort->close();  // ✅ 安全 - 锁已释放
    }
}
```

---

### 场景 3️⃣：嵌套锁与信号

#### ❌ 错误示例
```cpp
// Service 类
void CommunicationService::createConnection(const Config& config)
{
    QMutexLocker locker(&m_mutex);  // 获取锁
    
    auto connection = new Connection(config);
    m_connections.insert(id, connection);
    
    connection->connect();  // ❌ connect() 会发射信号 -> 死锁！
}

void CommunicationService::onConnectionStateChanged()
{
    QMutexLocker locker(&m_mutex);  // ❌ 尝试获取同一个锁 -> 死锁！
    // ...
}
```

#### ✅ 正确示例
```cpp
void CommunicationService::createConnection(const Config& config)
{
    Connection* connection = nullptr;
    
    {
        QMutexLocker locker(&m_mutex);  // 获取锁
        
        connection = new Connection(config);
        m_connections.insert(id, connection);
    }  // 锁在这里释放
    
    // 在锁释放后建立连接
    if (connection) {
        connection->connect();  // ✅ 安全 - 锁已释放
    }
}
```

---

## 📝 编码规范

### 规则 1：信号发射前释放锁
```cpp
void MyClass::processData(const Data& data)
{
    QString result;
    bool hasError = false;
    
    {
        QMutexLocker locker(&m_mutex);
        
        // 临界区操作
        result = doSomething(data);
        hasError = checkError();
        
    }  // 显式作用域，确保锁被释放
    
    // 在锁外发射信号
    if (hasError) {
        emit errorOccurred(result);
    } else {
        emit dataProcessed(result);
    }
}
```

### 规则 2：调用外部对象方法前释放锁
```cpp
void MyClass::sendMessage(const Message& msg)
{
    bool canSend = false;
    
    {
        QMutexLocker locker(&m_mutex);
        
        if (m_state == Connected) {
            canSend = true;
        }
    }  // 释放锁
    
    // 调用外部对象（可能会触发信号）
    if (canSend && m_device) {
        m_device->write(msg);  // ✅ 安全
    }
}
```

### 规则 3：使用延迟信号发射（适用于复杂场景）
```cpp
void MyClass::setState(State newState)
{
    if (m_state != newState) {
        m_state = newState;
        
        // 使用 QTimer 延迟发射，避免在调用栈中的死锁
        QTimer::singleShot(0, this, [this, newState]() {
            emit stateChanged(newState);
        });
    }
}
```

---

## 🔍 本项目中已修复的死锁问题

### 修复 1：SerialPortManager::openPort()
**文件**: `src/infrastructure/serialport/SerialPortManager.cpp`

**问题**：在持有 `m_mutex` 锁时发射 `portStatusChanged` 信号

**修复**：
```cpp
// 修复前
void SerialPortManager::openPort()
{
    QMutexLocker locker(&m_mutex);
    m_serialPort->open();
    emit portStatusChanged(true);  // ❌ 死锁
}

// 修复后
void SerialPortManager::openPort()
{
    bool success = false;
    
    {
        QMutexLocker locker(&m_mutex);
        success = m_serialPort->open();
    }  // 释放锁
    
    if (success) {
        emit portStatusChanged(true);  // ✅ 安全
    }
}
```

---

### 修复 2：CommunicationService::createConnection()
**文件**: `src/services/communication/CommunicationService.cpp`

**问题**：在持有 `m_connectionsMutex` 锁时调用 `connection->connect()`

**修复**：
```cpp
// 修复前
QString CommunicationService::createConnection(const Config& config)
{
    QMutexLocker locker(&m_connectionsMutex);
    
    auto connection = createInstance(config);
    m_connections.insert(id, connection);
    
    connection->connect();  // ❌ 死锁
    return id;
}

// 修复后
QString CommunicationService::createConnection(const Config& config)
{
    std::shared_ptr<Connection> connection;
    QString connectionId;
    
    {
        QMutexLocker locker(&m_connectionsMutex);
        
        connection = createInstance(config);
        m_connections.insert(id, connection);
        connectionId = id;
    }  // 释放锁
    
    // 在锁外建立连接
    if (connection) {
        connection->connect();  // ✅ 安全
    }
    
    return connectionId;
}
```

---

### 修复 3：SerialConnectionInstance::disconnect()
**文件**: `src/services/communication/SerialConnectionInstance.cpp`

**问题**：在持有 `m_mutex` 锁时调用 `m_serialManager->closePort()`

**修复**：
```cpp
// 修复前
void SerialConnectionInstance::disconnect()
{
    QMutexLocker locker(&m_mutex);
    
    stopHeartbeat();
    m_serialManager->closePort();  // ❌ 死锁
    setState(Disconnected);
}

// 修复后
void SerialConnectionInstance::disconnect()
{
    bool shouldDisconnect = false;
    
    {
        QMutexLocker locker(&m_mutex);
        
        if (m_state != Disconnected) {
            shouldDisconnect = true;
            stopHeartbeat();
            setState(Disconnected);
        }
    }  // 释放锁
    
    // 在锁外关闭串口
    if (shouldDisconnect && m_serialManager) {
        m_serialManager->closePort();  // ✅ 安全
    }
}
```

---

### 修复 4：SerialConnectionInstance::sendMessage()
**文件**: `src/services/communication/SerialConnectionInstance.cpp`

**问题**：在持有 `m_mutex` 锁时发射 `messageSent` 和 `errorOccurred` 信号

**修复**：
```cpp
// 修复前
bool SerialConnectionInstance::sendMessage(const Message& msg)
{
    QMutexLocker locker(&m_mutex);
    
    if (m_state != Connected) {
        emit messageSent(msg.id, false);  // ❌ 死锁
        return false;
    }
    
    bool success = m_device->write(msg.data);
    emit messageSent(msg.id, success);  // ❌ 死锁
    return success;
}

// 修复后
bool SerialConnectionInstance::sendMessage(const Message& msg)
{
    QString messageId = msg.id;
    bool success = false;
    
    {
        QMutexLocker locker(&m_mutex);
        
        if (m_state == Connected) {
            success = m_device->write(msg.data);
        }
    }  // 释放锁
    
    // 在锁外发射信号
    emit messageSent(messageId, success);  // ✅ 安全
    return success;
}
```

---

### 修复 5：SerialConnectionInstance::onSerialErrorOccurred()
**文件**: `src/services/communication/SerialConnectionInstance.cpp`

**问题**：在持有锁时发射 `errorOccurred` 信号

**修复**：
```cpp
// 修复前
void SerialConnectionInstance::onSerialErrorOccurred(Error error)
{
    QMutexLocker locker(&m_mutex);
    
    m_stats.errorCount++;
    emit errorOccurred(errorMsg);  // ❌ 死锁
}

// 修复后
void SerialConnectionInstance::onSerialErrorOccurred(Error error)
{
    QString errorMsg;
    
    {
        QMutexLocker locker(&m_mutex);
        
        m_stats.errorCount++;
        errorMsg = formatError(error);
    }  // 释放锁
    
    // 在锁外发射信号
    emit errorOccurred(errorMsg);  // ✅ 安全
}
```

---

## 🛠️ 调试技巧

### 1. 添加调试日志
```cpp
void MyClass::someMethod()
{
    qDebug() << "[ClassName] 尝试获取 mutex...";
    QMutexLocker locker(&m_mutex);
    qDebug() << "[ClassName] mutex 已获取";
    
    // ... 操作 ...
    
    qDebug() << "[ClassName] 准备释放 mutex...";
}  // 锁被释放
qDebug() << "[ClassName] mutex 已释放，准备发射信号...";
```

### 2. 使用 GDB 检查死锁
```bash
# 程序卡住时
gdb attach <pid>
(gdb) thread apply all bt  # 查看所有线程的调用栈
(gdb) info threads         # 查看线程状态
```

### 3. Qt 信号追踪
```cpp
// 在信号连接时添加调试
connect(sender, &Sender::signal, receiver, &Receiver::slot, 
    Qt::DirectConnection);  // 明确连接类型
```

---

## ✅ 代码审查检查清单

在提交代码前，检查以下内容：

- [ ] 所有 `emit` 语句都在锁外执行
- [ ] 调用外部对象方法前已释放锁
- [ ] 使用 `{}` 作用域明确锁的生命周期
- [ ] 复杂的信号发射考虑使用 `QTimer::singleShot(0, ...)`
- [ ] 添加了必要的调试日志
- [ ] 测试了连接/断开/发送等关键操作
- [ ] 检查了所有 `QMutexLocker` 的使用

---

## 📚 相关资源

- [Qt Documentation: Thread-Support in Qt Modules](https://doc.qt.io/qt-5/threads-modules.html)
- [Qt Documentation: Threads and QObjects](https://doc.qt.io/qt-5/threads-qobject.html)
- [Qt Documentation: QMutex](https://doc.qt.io/qt-5/qmutex.html)

---

## 📊 修复历史

| 日期 | 文件 | 方法 | 问题描述 | 修复状态 |
|------|------|------|----------|----------|
| 2025-10-21 | SerialPortManager.cpp | openPort() | 持有锁时发射信号 | ✅ 已修复 |
| 2025-10-21 | SerialPortManager.cpp | closePort() | 持有锁时发射信号 | ✅ 已修复 |
| 2025-10-21 | CommunicationService.cpp | createConnection() | 持有锁时调用connect() | ✅ 已修复 |
| 2025-10-21 | CommunicationService.cpp | onConnectionStateChanged() | 持有锁时发射信号 | ✅ 已修复 |
| 2025-10-21 | SerialConnectionInstance.cpp | disconnect() | 持有锁时调用closePort() | ✅ 已修复 |
| 2025-10-21 | SerialConnectionInstance.cpp | sendMessage() | 持有锁时发射信号 | ✅ 已修复 |
| 2025-10-21 | SerialConnectionInstance.cpp | onSerialErrorOccurred() | 持有锁时发射信号 | ✅ 已修复 |
| 2025-10-21 | SerialConnectionInstance.cpp | onProtocolError() | 持有锁时发射信号 | ✅ 已修复 |

---

## 🎓 总结

**死锁预防的三个关键点**：

1. **分离临界区和信号发射**
   - 临界区内：只做必要的数据操作
   - 临界区外：发射信号、调用外部方法

2. **使用作用域限制锁的生命周期**
   - 用 `{}` 明确锁的范围
   - 避免锁的作用域过大

3. **保持警惕**
   - 任何可能触发信号的操作都要小心
   - 定期审查代码，查找潜在的死锁风险

**记住**：与其事后调试死锁，不如在编码时就遵循这些规范！🚀

