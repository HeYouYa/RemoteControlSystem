# ErrorManager 集成指南

## 📋 三种集成方式对比

| 特性 | 单例直接访问 | 依赖注入 | 信号槽 |
|------|-------------|----------|--------|
| **简单性** | ⭐⭐⭐⭐⭐ | ⭐⭐⭐⭐ | ⭐⭐⭐ |
| **性能** | ⭐⭐⭐⭐⭐ | ⭐⭐⭐⭐⭐ | ⭐⭐⭐⭐ |
| **解耦性** | ⭐⭐⭐ | ⭐⭐⭐⭐ | ⭐⭐⭐⭐⭐ |
| **可测试性** | ⭐⭐⭐ | ⭐⭐⭐⭐⭐ | ⭐⭐⭐⭐ |
| **维护成本** | ⭐⭐⭐⭐⭐ | ⭐⭐⭐⭐ | ⭐⭐⭐ |
| **类型安全** | ⭐⭐⭐⭐⭐ | ⭐⭐⭐⭐⭐ | ⭐⭐⭐⭐⭐ |
| **调试难度** | ⭐⭐⭐⭐⭐ | ⭐⭐⭐⭐ | ⭐⭐⭐ |

## 🎯 推荐方案：单例直接访问

### 为什么选择单例？

1. **ErrorManager 本身就是单例设计**
   - 全局唯一的错误管理器
   - 不需要多个实例
   - 符合单例模式的使用场景

2. **与现有架构一致**
   - 你的项目已经在使用依赖注入
   - ErrorManager 作为基础设施，可以例外
   - 类似于日志系统的使用方式

3. **简单高效**
   - 无需在 Bootstrap 中手动连接
   - 无需在每个服务中注入
   - 代码更简洁

4. **便于使用**
   - 提供便利宏，一行代码搞定
   - 自动捕获文件名、行号、函数名
   - 统一的错误报告方式

## 📝 使用指南

### 1. 在服务中报告错误

```cpp
// CameraService.cpp
#include "../../application/error/ErrorManager.h"
#include "../../application/error/ErrorCode.h"

void CameraService::startStream(quint8 cameraId) {
    // 业务逻辑验证（不使用 ErrorManager）
    if (!m_cameras.contains(cameraId)) {
        emit streamStartFailed(cameraId, "相机未注册");
        return;
    }
    
    // 状态检查（不使用 ErrorManager）
    if (ctx.connectionState != ConnectionState::Connected) {
        emit streamStartFailed(cameraId, "相机未连接");
        return;
    }
    
    // 运行时错误（使用 ErrorManager）
    if (!m_commandBus->execute(cmd)) {
        REPORT_DEVICE_ERROR("Camera", cameraId,
            ErrorCodes::CAMERA_STREAM_NOT_STARTED,
            "启动视频流失败");
        emit streamStartFailed(cameraId, "启动视频流失败");
        return;
    }
}
```

### 2. 可用的便利宏

```cpp
// 基础宏 - 自动捕获文件、行号、函数名
REPORT_ERROR(errorCode, message)

// 带上下文的宏
REPORT_ERROR_WITH_CONTEXT(errorCode, message, context)

// 带附加数据的宏
REPORT_ERROR_WITH_DATA(errorCode, message, context, dataMap)

// 服务层专用宏
REPORT_SERVICE_ERROR(errorCode, message)

// 设备层专用宏
REPORT_DEVICE_ERROR(deviceType, deviceId, errorCode, message)
```

### 3. 在 ApplicationBootstrap 中初始化

```cpp
bool ApplicationBootstrap::initializeServices() {
    // 1. 获取 ErrorManager 单例
    m_errorManager = ErrorManager::instance();
    
    // 2. 配置 ErrorManager
    ErrorManagerConfig config;
    config.enableAutoRecovery = true;
    config.enableErrorLogging = true;
    config.enableStatistics = false;  // 暂不需要
    config.enableCircuitBreaker = true;
    config.circuitBreakerThreshold = 10;
    
    // 3. 初始化
    if (!m_errorManager->initialize(config)) {
        return false;
    }
    
    // 4. 注入依赖
    m_errorManager->setEventBus(m_eventBus);
    
    // 5. 注册错误处理器
    registerErrorHandlers();
    
    // 6. 创建和初始化服务
    // 服务内部直接使用 ErrorManager::instance()
    m_cameraService = new CameraService(this);
    m_cameraService->initialize();
    
    return true;
}
```

### 4. 注册错误处理器

```cpp
void ApplicationBootstrap::registerErrorHandlers() {
    auto errorManager = ErrorManager::instance();
    
    // 相机错误处理器
    auto cameraHandler = std::make_shared<CameraErrorHandler>(m_cameraService);
    errorManager->registerHandler(cameraHandler);
    
    // 电机错误处理器
    auto motorHandler = std::make_shared<MotorErrorHandler>(m_motorService);
    errorManager->registerHandler(motorHandler);
    
    // 通用设备错误处理器
    auto deviceHandler = std::make_shared<DeviceErrorHandler>();
    errorManager->registerHandler(deviceHandler);
}
```

## 🔍 错误报告的判断标准

### ✅ 应该使用 ErrorManager 的场景

| 场景 | 示例 | 使用方式 |
|------|------|----------|
| 设备通信失败 | 发送命令超时 | `REPORT_DEVICE_ERROR` |
| 协议解析错误 | 数据格式不正确 | `REPORT_ERROR_WITH_DATA` |
| 硬件故障 | 电机过温 | `REPORT_ERROR` |
| 资源耗尽 | 内存不足 | `REPORT_ERROR` |
| 系统异常 | 未捕获的异常 | `REPORT_ERROR` |

### ❌ 不应该使用 ErrorManager 的场景

| 场景 | 示例 | 正确做法 |
|------|------|----------|
| 用户输入验证 | 参数超出范围 | `emit operationFailed()` |
| 状态检查 | 设备未连接 | `emit operationFailed()` |
| 权限验证 | 无操作权限 | `emit operationFailed()` |
| 用户取消操作 | 点击取消按钮 | `emit operationCancelled()` |
| 正常的业务流程 | 资源不可用 | `emit resourceUnavailable()` |

## 📊 完整示例

### CameraService 错误处理示例

```cpp
// CameraService.h
class CameraService : public QObject {
    Q_OBJECT
    
signals:
    // 业务信号（不是错误）
    void streamStartFailed(quint8 cameraId, const QString& reason);
    void operationFailed(quint8 cameraId, const QString& reason);
    
    // 状态信号
    void cameraStateChanged(quint8 cameraId, const CameraState& state);
    
public:
    void startStream(quint8 cameraId);
    void setExposure(quint8 cameraId, int exposure);
    
private slots:
    void onCommunicationTimeout(quint8 cameraId);
    void onProtocolError(quint8 cameraId, const QByteArray& data);
};

// CameraService.cpp
void CameraService::startStream(quint8 cameraId) {
    // 1. 参数验证（不使用 ErrorManager）
    if (!m_cameras.contains(cameraId)) {
        qCWarning(cameraService) << "相机未注册:" << cameraId;
        emit streamStartFailed(cameraId, "相机未注册");
        return;
    }
    
    auto& ctx = m_cameras[cameraId];
    
    // 2. 状态检查（不使用 ErrorManager）
    if (ctx.connectionState != ConnectionState::Connected) {
        qCWarning(cameraService) << "相机未连接:" << cameraId;
        emit streamStartFailed(cameraId, "相机未连接，请先连接相机");
        return;
    }
    
    // 3. 执行操作（可能失败 - 使用 ErrorManager）
    try {
        auto cmd = std::make_shared<UdpSendCommand>(
            ctx.connectionId, 
            buildStartStreamPacket(cameraId)
        );
        
        if (!m_commandBus->execute(cmd)) {
            // 运行时错误
            REPORT_DEVICE_ERROR("Camera", cameraId,
                ErrorCodes::CAMERA_STREAM_NOT_STARTED,
                "启动视频流失败");
            
            emit streamStartFailed(cameraId, "启动视频流失败");
            return;
        }
        
        ctx.videoState = VideoState::Starting;
        updateCameraState(cameraId);
        emit streamStarted(cameraId);
        
    } catch (const std::exception& e) {
        // 异常错误
        REPORT_ERROR_WITH_CONTEXT(
            ErrorCodes::DEVICE_OPERATION_FAILED,
            QString("相机%1操作异常: %2").arg(cameraId).arg(e.what()),
            "CameraService::startStream"
        );
        
        emit streamStartFailed(cameraId, QString("操作异常: %1").arg(e.what()));
    }
}

void CameraService::setExposure(quint8 cameraId, int exposure) {
    // 1. 参数验证（不使用 ErrorManager）
    if (exposure < 0 || exposure > 100) {
        qCWarning(cameraService) << "曝光值超出范围:" << exposure;
        emit operationFailed(cameraId, "曝光值必须在0-100之间");
        return;
    }
    
    // 2. 状态检查（不使用 ErrorManager）
    if (!m_cameras.contains(cameraId) || 
        m_cameras[cameraId].connectionState != ConnectionState::Connected) {
        qCWarning(cameraService) << "相机未连接:" << cameraId;
        emit operationFailed(cameraId, "相机未连接");
        return;
    }
    
    // 3. 执行操作（可能失败 - 使用 ErrorManager）
    if (!sendExposureCommand(cameraId, exposure)) {
        REPORT_DEVICE_ERROR("Camera", cameraId,
            ErrorCodes::CAMERA_PTZ_CONTROL_FAILED,
            QString("设置曝光失败: %1").arg(exposure));
        
        emit operationFailed(cameraId, "设置曝光失败");
    }
}

void CameraService::onCommunicationTimeout(quint8 cameraId) {
    // 运行时错误（使用 ErrorManager）
    REPORT_DEVICE_ERROR("Camera", cameraId,
        ErrorCodes::DEVICE_COMMUNICATION_ERROR,
        "通信超时");
    
    // 更新设备状态
    if (m_cameras.contains(cameraId)) {
        m_cameras[cameraId].connectionState = ConnectionState::Error;
        updateCameraState(cameraId);
    }
}

void CameraService::onProtocolError(quint8 cameraId, const QByteArray& data) {
    // 运行时错误，带附加数据
    QVariantMap additionalData;
    additionalData["cameraId"] = cameraId;
    additionalData["dataSize"] = data.size();
    additionalData["dataHex"] = QString(data.toHex());
    
    REPORT_ERROR_WITH_DATA(
        ErrorCodes::COMM_PROTOCOL_MISMATCH,
        QString("相机%1协议解析失败").arg(cameraId),
        "CameraService::onProtocolError",
        additionalData
    );
}
```

## 🧪 单元测试支持

虽然使用单例，但仍然可以测试：

```cpp
// CameraServiceTest.cpp
class CameraServiceTest : public QObject {
    Q_OBJECT
    
private slots:
    void testStartStreamWithDisconnectedCamera() {
        // 准备
        CameraService service;
        service.initialize();
        
        QSignalSpy spy(&service, &CameraService::streamStartFailed);
        
        // 执行
        service.startStream(1);  // 未连接的相机
        
        // 验证
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.at(0).at(0).toUInt(), 1);
        QVERIFY(spy.at(0).at(1).toString().contains("未连接"));
        
        // ErrorManager 不会被调用（因为这不是错误）
    }
    
    void testCommunicationTimeout() {
        // 准备
        CameraService service;
        service.initialize();
        
        // 监听 ErrorManager 的信号
        QSignalSpy errorSpy(ErrorManager::instance(), 
                           &ErrorManager::errorReported);
        
        // 执行
        service.simulateCommunicationTimeout(1);
        
        // 验证
        QCOMPARE(errorSpy.count(), 1);
        auto errorInfo = errorSpy.at(0).at(0).value<ErrorInfo>();
        QCOMPARE(errorInfo.errorCode.code(), 
                ErrorCodes::DEVICE_COMMUNICATION_ERROR.code());
    }
};
```

## 📌 总结

### 推荐做法

1. **服务层直接使用 ErrorManager::instance()**
   - 简单直接
   - 无需依赖注入
   - 无需信号连接

2. **使用便利宏报告错误**
   - `REPORT_DEVICE_ERROR` - 设备错误
   - `REPORT_SERVICE_ERROR` - 服务错误
   - `REPORT_ERROR` - 通用错误

3. **只在运行时异常时使用 ErrorManager**
   - 通信失败
   - 协议错误
   - 硬件故障
   - 系统异常

4. **业务验证使用信号通知**
   - 参数验证失败
   - 状态检查失败
   - 权限验证失败

### 不推荐做法

1. ❌ 在 Bootstrap 中手动连接每个服务的错误信号
2. ❌ 将业务验证失败当作错误报告
3. ❌ 将正常的状态反馈当作错误
4. ❌ 在每个服务中注入 ErrorManager

### 优势

- ✅ 代码简洁，易于维护
- ✅ 统一的错误报告方式
- ✅ 自动错误恢复
- ✅ 熔断器保护
- ✅ 便于调试和追踪








