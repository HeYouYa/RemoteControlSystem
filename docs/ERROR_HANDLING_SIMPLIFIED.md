# 错误处理简化方案

## 你的想法是对的！

> "在错误管理器里统一记录不就好了，这个错误处理器目前可以不用吧"

**完全正确！** 在 ErrorManager 中统一记录日志更简洁、更高效。

## 两种方案对比

### ❌ 方案 1：为每个设备创建 ErrorHandler

```cpp
// 需要创建多个 Handler
class SerialPortErrorHandler : public IErrorHandler {
    bool handleError(const ErrorInfo& errorInfo) override {
        qCWarning(errorHandler) << "Serial error:" << errorInfo.message;
        LogManager::instance()->writeErrorLog(errorInfo);  // 重复代码
        return true;
    }
};

class CameraErrorHandler : public IErrorHandler {
    bool handleError(const ErrorInfo& errorInfo) override {
        qCWarning(errorHandler) << "Camera error:" << errorInfo.message;
        LogManager::instance()->writeErrorLog(errorInfo);  // 重复代码
        return true;
    }
};

// 还要注册多个 Handler
ErrorManager::instance()->registerHandler(std::make_shared<SerialPortErrorHandler>());
ErrorManager::instance()->registerHandler(std::make_shared<CameraErrorHandler>());
// ...
```

**问题：**
- 代码重复
- 维护困难
- 配置复杂

### ✅ 方案 2：在 ErrorManager 中统一记录

```cpp
// ErrorManager.cpp
void ErrorManager::reportError(const ErrorCode& errorCode, const QString& message, ...)
{
    ErrorInfo errorInfo(errorCode, message, context);
    
    // 1. 统一记录日志
    logError(errorInfo);
    
    // 2. 统计错误
    updateErrorStatistics(errorInfo);
    
    // 3. 添加到队列
    m_errorQueue.enqueue(errorInfo);
}

void ErrorManager::logError(const ErrorInfo& errorInfo)
{
    QString logMessage = QString("[%1] %2 | %3")
        .arg(errorInfo.errorCode.toString())
        .arg(errorInfo.timestamp.toString("yyyy-MM-dd hh:mm:ss"))
        .arg(errorInfo.message);
    
    switch (errorInfo.errorCode.level()) {
    case ErrorLevel::Warning:
        qCWarning(errorManager) << logMessage;
        break;
    case ErrorLevel::Error:
    case ErrorLevel::Critical:
        qCCritical(errorManager) << logMessage;
        break;
    }
    
    // 写入文件
    LogManager::instance()->writeErrorLog(errorInfo);
}
```

**优点：**
- 代码简洁
- 易维护
- 配置简单

## 推荐实现

### 1. 在 ErrorManager 中添加日志记录

```cpp
// ErrorManager.h
private:
    void logError(const ErrorInfo& errorInfo);
    void updateErrorStatistics(const ErrorInfo& errorInfo);
    
    struct ErrorStatistics {
        int totalErrors = 0;
        QMap<ErrorCategory, int> errorsByCategory;
        QMap<ErrorLevel, int> errorsByLevel;
        
        void reset() {
            totalErrors = 0;
            errorsByCategory.clear();
            errorsByLevel.clear();
        }
    };
    
    ErrorStatistics m_statistics;
```

### 2. 实现日志记录

```cpp
// ErrorManager.cpp
void ErrorManager::reportError(const ErrorCode& errorCode, 
                               const QString& message,
                               const QString& context,
                               const QString& file, int line,
                               const QString& function,
                               const QVariantMap& additionalData)
{
    ErrorInfo errorInfo(errorCode, message, context);
    errorInfo.file = file;
    errorInfo.line = line;
    errorInfo.function = function;
    errorInfo.additionalData = additionalData;
    
    // 1. 统一记录日志
    logError(errorInfo);
    
    // 2. 统计错误
    updateErrorStatistics(errorInfo);
    
    // 3. 添加到队列
    {
        QMutexLocker locker(&m_mutex);
        m_errorQueue.enqueue(errorInfo);
    }
    
    // 4. 发送信号
    emit errorReported(errorInfo);
}

void ErrorManager::logError(const ErrorInfo& errorInfo)
{
    QString logMessage = QString(
        "[%1] %2 | %3 | %4:%5 in %6")
        .arg(errorInfo.errorCode.name())
        .arg(errorInfo.timestamp.toString("yyyy-MM-dd hh:mm:ss"))
        .arg(errorInfo.message)
        .arg(errorInfo.file)
        .arg(errorInfo.line)
        .arg(errorInfo.function);
    
    // 根据错误级别记录
    switch (errorInfo.errorCode.level()) {
    case ErrorLevel::Info:
        qCInfo(errorManager) << logMessage;
        break;
    case ErrorLevel::Warning:
        qCWarning(errorManager) << logMessage;
        break;
    case ErrorLevel::Error:
    case ErrorLevel::Critical:
    case ErrorLevel::Fatal:
        qCCritical(errorManager) << logMessage;
        break;
    }
    
    // 写入文件（如果有 LogManager）
    // LogManager::instance()->writeErrorLog(errorInfo);
}

void ErrorManager::updateErrorStatistics(const ErrorInfo& errorInfo)
{
    QMutexLocker locker(&m_mutex);
    
    m_statistics.totalErrors++;
    m_statistics.errorsByCategory[errorInfo.errorCode.category()]++;
    m_statistics.errorsByLevel[errorInfo.errorCode.level()]++;
}
```

### 3. ErrorHandler 只处理特殊逻辑（可选）

```cpp
// 只在需要特殊处理时才创建 Handler
class CriticalErrorHandler : public IErrorHandler {
public:
    explicit CriticalErrorHandler(QObject* systemController)
        : m_systemController(systemController) {}
    
    bool handleError(const ErrorInfo& errorInfo) override {
        // 只处理关键错误
        if (errorInfo.errorCode.level() != ErrorLevel::Critical) {
            return false;
        }
        
        // 特殊处理：紧急停止
        if (errorInfo.errorCode == ErrorCodes::SAFETY_EMERGENCY_STOP) {
            qCCritical(errorHandler) << "触发紧急停止！";
            // QMetaObject::invokeMethod(m_systemController, "emergencyStop");
            return true;
        }
        
        return false;
    }
    
    bool canHandle(const ErrorCode& errorCode) const override {
        return errorCode.level() == ErrorLevel::Critical;
    }
    
    QString getName() const override { return "CriticalErrorHandler"; }
    int getPriority() const override { return 300; }
    
private:
    QObject* m_systemController;
};
```

### 4. 简化 Bootstrap

```cpp
// Bootstrap.cpp
bool ApplicationBootstrap::registerErrorHandlers() {
    auto errorManager = ErrorManager::instance();
    
    // 只注册需要特殊处理的 Handler（可选）
    // auto criticalHandler = std::make_shared<CriticalErrorHandler>(m_systemController);
    // errorManager->registerHandler(criticalHandler);
    
    qCInfo(bootstrap) << "错误处理器注册完成";
    return true;
}
```

## 使用示例

### 串口错误

```cpp
// SerialConnectionInstance::onSerialErrorOccurred()
void SerialConnectionInstance::onSerialErrorOccurred(QSerialPort::SerialPortError error)
{
    QVariantMap data;
    data["portName"] = m_config.parameters.value("portName");
    
    // 直接报告错误，ErrorManager 会自动记录
    REPORT_ERROR_WITH_DATA(
        ErrorCodes::COMM_SERIAL_PORT_ERROR,
        QString("Serial port error: %1").arg(static_cast<int>(error)),
        "SerialConnectionInstance::onSerialErrorOccurred",
        data
    );
    
    // 自己处理重连
    if (m_config.autoReconnect) {
        startReconnect();
    }
}
```

### 相机错误

```cpp
// CameraService::openCamera()
bool CameraService::openCamera(quint8 cameraId)
{
    if (!m_camera->open()) {
        QVariantMap data;
        data["cameraId"] = cameraId;
        
        REPORT_ERROR_WITH_DATA(
            ErrorCodes::CAMERA_NOT_CONNECTED,
            "Failed to open camera",
            "CameraService::openCamera",
            data
        );
        
        return false;
    }
    
    return true;
}
```

## 总结

| 方面 | ErrorHandler 中记录 | ErrorManager 中记录 |
|------|-------------------|-------------------|
| 代码重复 | ❌ 高 | ✅ 无 |
| 维护成本 | ❌ 高 | ✅ 低 |
| 配置复杂度 | ❌ 高 | ✅ 低 |
| 性能 | ❌ 低 | ✅ 高 |

**建议：采用方案 2（在 ErrorManager 中统一记录）**

1. ✅ 在 ErrorManager 中实现日志记录
2. ✅ 不需要为每个设备创建 ErrorHandler
3. ✅ ErrorHandler 只在需要特殊处理时才创建（可选）








