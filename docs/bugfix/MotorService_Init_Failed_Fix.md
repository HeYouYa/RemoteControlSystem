# MotorService 初始化失败修复说明

## 问题描述

登录操作界面时，MotorService、CylinderService、CameraService 初始化失败，错误信息：

```
[CRITICAL] [MotorService] CommunicationService 未注入，无法初始化
[CRITICAL] [CylinderService] CommunicationService 未注入，无法初始化
[WARNING] [CameraService] CommunicationService未注入，无法初始化
```

## 问题原因

**服务注册类型错误**：

1. 在 `createServiceInstance` 中创建具体服务（如 `CommunicationService`）
2. 但返回的是 `std::shared_ptr<BaseService>` 类型
3. 在 `startSingleService` 中注册到容器时，使用的是 `BaseService` 类型
4. 导致容器中注册的类型名称是 `"N3RCS11BaseServiceE"`（BaseService 的 mangled name）
5. 而 `AUTO_INJECT` 宏查找的是具体类型名称（如 `CommunicationService`）
6. 因此依赖注入失败

## 解决方案

### 方案 1：在创建时注册具体类型（已采用）

修改 `createServiceInstance`，在创建服务时立即以**具体类型**注册到容器：

```cpp
if (serviceName == "CommunicationService") {
    auto commService = std::make_shared<CommunicationService>();
    service = commService;
    // 注册具体类型到容器（关键！）
    if (m_container) {
        m_container->registerService(commService);  // 注册 CommunicationService 类型
    }
}
```

然后在初始化之前重新注入依赖：

```cpp
// 步骤 2.6: 重新注入依赖（确保依赖服务已注册）
if (m_container) {
    m_container->injectDependencies(info.service);
}
```

## 修改内容

**文件**：`src/application/lifecycle/ServiceLifecycleManager.cpp`

### 修改 1：createServiceInstance 方法

为每个服务创建时注册具体类型：

```cpp
std::shared_ptr<BaseService> ServiceLifecycleManager::createServiceInstance(const QString& serviceName) {
    std::shared_ptr<BaseService> service;
    
    if (serviceName == "CommunicationService") {
        auto commService = std::make_shared<CommunicationService>();
        service = commService;
        if (m_container) {
            m_container->registerService(commService);  // 注册具体类型
        }
    }
    else if (serviceName == "MotorService") {
        auto motorService = std::make_shared<MotorService>();
        service = motorService;
        if (m_container) {
            m_container->registerService(motorService);  // 注册具体类型
        }
    }
    // ... 其他服务同理
    
    // 第一次注入依赖（基础服务）
    if (service && m_container) {
        m_container->injectDependencies(service);
    }
    
    return service;
}
```

### 修改 2：startSingleService 方法

在初始化之前重新注入依赖：

```cpp
// 步骤 2.5: 记录到运行服务列表
if (!m_runningServices.contains(serviceName)) {
    m_runningServices[serviceName] = info.service;
}

// 步骤 2.6: 重新注入依赖（确保依赖服务已注册）
// 现在所有依赖的服务应该已经创建并注册到容器了（以具体类型注册）
if (m_container) {
    m_container->injectDependencies(info.service);
}
```

## 技术细节

### 为什么需要注册具体类型？

`ServiceContainer` 使用 `typeid` 获取类型名称作为键：

```cpp
template<typename T>
QString getTypeName() const {
    return QString::fromStdString(typeid(T).name());
}
```

- `registerService(std::shared_ptr<BaseService>)` → 注册为 `"N3RCS11BaseServiceE"`
- `registerService(std::shared_ptr<CommunicationService>)` → 注册为 `"N3RCS21CommunicationServiceE"`

`AUTO_INJECT` 宏查找服务时使用具体类型：

```cpp
AUTO_INJECT(CommunicationService, CommunicationService);
// 展开为：
QString typeName = getTypeName<CommunicationService>();  // "N3RCS21CommunicationServiceE"
auto it = m_services.find(typeName);  // 查找具体类型
```

因此必须以具体类型注册服务。

### 为什么需要两次注入？

1. **第一次注入**（在 `createServiceInstance` 中）：
   - 注入基础服务（EventBus、LogManager 等）
   - 此时业务服务依赖可能还未创建

2. **第二次注入**（在初始化之前）：
   - 注入业务服务依赖（CommunicationService 等）
   - 此时依赖的服务已经创建并注册到容器了

---

**修复日期**：2025-11-28  
**修复状态**：✅ 已修复，待测试  
**修复版本**：V2

