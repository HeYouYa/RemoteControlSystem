# 基于权限的应用架构设计 - Part 1

## 📋 核心问题

### 当前需求分析

你的应用有以下需求：

```
应用启动
    ↓
登录界面
    ├─ 管理员/开发人员登录 → 开发人员界面 
    │                       → 可以使用测试功能
    │                       → 可以启动/停止服务
    │                       → 可以管理用户
    │
    └─ 操作人员登录 → 操作界面 
                    → 可以控制电机、气缸
                    → 不能访问测试功能
                    → 不能管理用户
```

### 关键问题

1. **未登录前，哪些服务应该启动？**
   - ✅ 核心服务（EventBus, ServiceContainer, LogManager, UserService等）
   - ❌ 业务服务（MotorService, CylinderService, CameraService等）

2. **登录后，如何根据权限启动服务？**
   - 开发人员：启动所有服务（测试模式）
   - 操作人员：启动操作相关服务（操作模式）

3. **ViewModel 应该何时创建？**
   - 登录前：只创建 LoginViewModel
   - 登录后：根据角色创建对应的 ViewModel

4. **服务的生命周期如何管理？**
   - 核心服务：应用启动→应用关闭
   - 业务服务：登录成功→登出

---

## 🏗️ 架构设计原则

### 1. 分层服务管理

```
┌─────────────────────────────────────────────────────────┐
│                    核心服务层                            │
│  (应用启动时立即启动，不需要权限)                         │
│                                                          │
│  - EventBus (事件总线)                                   │
│  - ServiceContainer (服务容器)                           │
│  - ConfigurationManager (配置管理)                       │
│  - LogManager (日志管理)                                 │
│  - ErrorManager (错误管理)                               │
│  - SecurityManager (安全管理)                            │
│  - PermissionManager (权限管理)                          │
│  - UserService (用户服务 - 用于登录)                     │
│  - LogService (日志服务)                                 │
└─────────────────────────────────────────────────────────┘
                         ↓
                    登录成功
                         ↓
┌─────────────────────────────────────────────────────────┐
│                  业务服务层                              │
│  (登录后根据权限启动)                                    │
│                                                          │
│  开发人员权限 (Developer):                               │
│  ✅ CommunicationService (通信服务 - 完全控制)           │
│  ✅ MotorService (电机服务 - 测试模式)                   │
│  ✅ CylinderService (气缸服务 - 测试模式)                │
│  ✅ CameraService (相机服务 - 测试模式)                  │
│  ✅ JoystickService (手柄服务 - 测试模式)                │
│                                                          │
│  操作人员权限 (Operator):                                │
│  ✅ MotorService (电机服务 - 操作模式，限制功能)         │
│  ✅ CylinderService (气缸服务 - 操作模式，限制功能)      │
│  ✅ CameraService (相机服务 - 操作模式，限制功能)        │
│  ✅ JoystickService (手柄服务 - 操作模式)                │
│  ❌ CommunicationService (不允许直接操作通信层)          │
└─────────────────────────────────────────────────────────┘
```

### 2. ViewModel 延迟创建策略

```
应用启动
    ↓
只创建 LoginViewModel
    ↓
登录成功
    ↓
根据用户角色创建对应的 ViewModel
    ↓
┌──────────────────────────────────────────────────────┐
│  开发人员 (Developer)                                 │
│                                                       │
│  ✅ DeveloperViewModel (开发人员界面管理器)           │
│     ├─ MotorTestViewModel (电机测试)                 │
│     ├─ CylinderTestViewModel (气缸测试)              │
│     ├─ CameraTestViewModel (相机测试)                │
│     ├─ SerialTestViewModel (串口测试)                │
│     └─ UdpTestViewModel (UDP测试)                    │
│                                                       │
│  ✅ DeviceConfigTestViewModel (设备配置)              │
│  ✅ UserManagementViewModel (用户管理)                │
│  ✅ LogViewModel (日志查看)                           │
│  ✅ SystemStateViewModel (系统状态)                   │
└──────────────────────────────────────────────────────┘

┌──────────────────────────────────────────────────────┐
│  操作人员 (Operator)                                  │
│                                                       │
│  ✅ OperationViewModel (操作界面管理器)               │
│     ├─ AutoModeViewModel (自动模式)                  │
│     ├─ ManualModeViewModel (手动模式)                │
│     └─ ThreeDViewModel (3D视图)                      │
│                                                       │
│  ✅ SystemStateViewModel (系统状态 - 只读)            │
│  ✅ JoystickViewModel (手柄输入)                      │
│                                                       │
│  ❌ 测试相关 ViewModel (无权限)                       │
│  ❌ UserManagementViewModel (无权限)                  │
│  ❌ DeviceConfigTestViewModel (无权限)                │
└──────────────────────────────────────────────────────┘
```

---

## ⚙️ 服务生命周期管理

### 服务状态枚举

```cpp
// src/application/ServiceLifecycleState.h
#pragma once

namespace RCS {

/**
 * @brief 服务生命周期状态
 */
enum class ServiceLifecycleState {
    NotCreated,      // 未创建
    Created,         // 已创建但未初始化
    Initialized,     // 已初始化但未启动
    Running,         // 运行中
    Paused,          // 暂停
    Stopped,         // 已停止
    Error            // 错误状态
};

} // namespace RCS
```

### 服务生命周期管理器

```cpp
// src/application/ServiceLifecycleManager.h
#pragma once

#include <QObject>
#include <QMap>
#include <memory>
#include "../common/types/CoreTypes.h"
#include "ServiceLifecycleState.h"

namespace RCS {

class IService;
class ServiceContainer;
class PermissionManager;

/**
 * @brief 服务生命周期管理器
 * 
 * 职责：
 * 1. 管理业务服务的创建、初始化、启动、停止
 * 2. 根据用户角色和权限决定启动哪些服务
 * 3. 跟踪服务状态
 */
class ServiceLifecycleManager : public QObject {
    Q_OBJECT
    
public:
    explicit ServiceLifecycleManager(ServiceContainer* container, 
                                    PermissionManager* permManager,
                                    QObject* parent = nullptr);
    ~ServiceLifecycleManager();
    
    /**
     * @brief 根据用户角色启动业务服务
     * @param role 用户角色
     * @param permissions 用户权限
     * @return 是否成功
     */
    bool startBusinessServices(UserRole role, Permissions permissions);
    
    /**
     * @brief 停止所有业务服务
     */
    void stopBusinessServices();
    
    /**
     * @brief 检查服务是否正在运行
     */
    bool isServiceRunning(const QString& serviceName) const;
    
    /**
     * @brief 获取服务状态
     */
    ServiceLifecycleState getServiceState(const QString& serviceName) const;
    
signals:
    void serviceStarted(const QString& serviceName);
    void serviceStopped(const QString& serviceName);
    void serviceError(const QString& serviceName, const QString& error);
    
private:
    struct ServiceInfo {
        std::shared_ptr<IService> service;
        ServiceLifecycleState state;
        bool requiresPermission;
        UserRole minimumRole;
        Permissions requiredPermissions;
        QString serviceName;
    };
    
    ServiceContainer* m_container;
    PermissionManager* m_permissionManager;
    QMap<QString, ServiceInfo> m_services;
    
    // 创建业务服务
    bool createCommunicationService();
    bool createMotorService();
    bool createCylinderService();
    bool createCameraService();
    bool createJoystickService();
    
    // 启动/停止服务
    bool startService(ServiceInfo& info);
    void stopService(ServiceInfo& info);
    
    // 权限检查
    bool checkServicePermission(const ServiceInfo& info, 
                               UserRole role, 
                               Permissions permissions) const;
};

} // namespace RCS
```

### 服务生命周期管理器实现

```cpp
// src/application/ServiceLifecycleManager.cpp
#include "ServiceLifecycleManager.h"
#include "../core/container/ServiceContainer.h"
#include "../application/security/PermissionManager.h"
#include "../services/communication/CommunicationService.h"
#include "../services/device/MotorService.h"
#include "../services/device/CylinderService.h"
#include "../services/device/CameraService.h"
#include "../services/input/JoystickService.h"
#include <QLoggingCategory>

Q_LOGGING_CATEGORY(lifecycleLog, "RCS.ServiceLifecycle")

namespace RCS {

ServiceLifecycleManager::ServiceLifecycleManager(ServiceContainer* container,
                                                 PermissionManager* permManager,
                                                 QObject* parent)
    : QObject(parent)
    , m_container(container)
    , m_permissionManager(permManager)
{
}

ServiceLifecycleManager::~ServiceLifecycleManager() {
    stopBusinessServices();
}

bool ServiceLifecycleManager::startBusinessServices(UserRole role, Permissions permissions) {
    qCInfo(lifecycleLog) << "启动业务服务，角色:" << static_cast<int>(role);
    
    // 1. 创建所有业务服务
    if (!createCommunicationService()) return false;
    if (!createMotorService()) return false;
    if (!createCylinderService()) return false;
    if (!createCameraService()) return false;
    if (!createJoystickService()) return false;
    
    // 2. 根据权限启动服务
    int startedCount = 0;
    for (auto& info : m_services) {
        if (checkServicePermission(info, role, permissions)) {
            if (startService(info)) {
                startedCount++;
            }
        } else {
            qCInfo(lifecycleLog) << "服务" << info.serviceName << "无权限，跳过启动";
        }
    }
    
    qCInfo(lifecycleLog) << "成功启动" << startedCount << "个业务服务";
    return startedCount > 0;
}

void ServiceLifecycleManager::stopBusinessServices() {
    qCInfo(lifecycleLog) << "停止所有业务服务";
    
    for (auto& info : m_services) {
        if (info.state == ServiceLifecycleState::Running) {
            stopService(info);
        }
    }
    
    m_services.clear();
}

bool ServiceLifecycleManager::createCommunicationService() {
    auto service = std::make_shared<CommunicationService>();
    
    ServiceInfo info;
    info.service = service;
    info.state = ServiceLifecycleState::Created;
    info.serviceName = "CommunicationService";
    info.requiresPermission = true;
    info.minimumRole = UserRole::Developer;  // 只有开发人员可以直接操作通信层
    info.requiredPermissions = Permission::Execute | Permission::Admin;
    
    m_services.insert(info.serviceName, info);
    m_container->registerService(service);
    
    return true;
}

bool ServiceLifecycleManager::createMotorService() {
    auto service = std::make_shared<MotorService>();
    
    ServiceInfo info;
    info.service = service;
    info.state = ServiceLifecycleState::Created;
    info.serviceName = "MotorService";
    info.requiresPermission = true;
    info.minimumRole = UserRole::Operator;  // 操作人员及以上可以使用
    info.requiredPermissions = Permission::Execute;
    
    m_services.insert(info.serviceName, info);
    m_container->registerService(service);
    
    return true;
}

bool ServiceLifecycleManager::createCylinderService() {
    auto service = std::make_shared<CylinderService>();
    
    ServiceInfo info;
    info.service = service;
    info.state = ServiceLifecycleState::Created;
    info.serviceName = "CylinderService";
    info.requiresPermission = true;
    info.minimumRole = UserRole::Operator;
    info.requiredPermissions = Permission::Execute;
    
    m_services.insert(info.serviceName, info);
    m_container->registerService(service);
    
    return true;
}

bool ServiceLifecycleManager::createCameraService() {
    auto service = std::make_shared<CameraService>();
    
    ServiceInfo info;
    info.service = service;
    info.state = ServiceLifecycleState::Created;
    info.serviceName = "CameraService";
    info.requiresPermission = true;
    info.minimumRole = UserRole::Operator;
    info.requiredPermissions = Permission::Execute;
    
    m_services.insert(info.serviceName, info);
    m_container->registerService(service);
    
    return true;
}

bool ServiceLifecycleManager::createJoystickService() {
    auto service = std::make_shared<JoystickService>();
    
    ServiceInfo info;
    info.service = service;
    info.state = ServiceLifecycleState::Created;
    info.serviceName = "JoystickService";
    info.requiresPermission = true;
    info.minimumRole = UserRole::Operator;
    info.requiredPermissions = Permission::Execute;
    
    m_services.insert(info.serviceName, info);
    m_container->registerService(service);
    
    return true;
}

bool ServiceLifecycleManager::startService(ServiceInfo& info) {
    qCInfo(lifecycleLog) << "启动服务:" << info.serviceName;
    
    // 1. 依赖注入
    m_container->injectDependencies(info.service);
    
    // 2. 初始化
    if (!info.service->initialize()) {
        qCCritical(lifecycleLog) << "服务初始化失败:" << info.serviceName;
        info.state = ServiceLifecycleState::Error;
        emit serviceError(info.serviceName, "初始化失败");
        return false;
    }
    info.state = ServiceLifecycleState::Initialized;
    
    // 3. 启动
    if (!info.service->start()) {
        qCCritical(lifecycleLog) << "服务启动失败:" << info.serviceName;
        info.state = ServiceLifecycleState::Error;
        emit serviceError(info.serviceName, "启动失败");
        return false;
    }
    info.state = ServiceLifecycleState::Running;
    
    emit serviceStarted(info.serviceName);
    return true;
}

void ServiceLifecycleManager::stopService(ServiceInfo& info) {
    qCInfo(lifecycleLog) << "停止服务:" << info.serviceName;
    
    info.service->stop();
    info.state = ServiceLifecycleState::Stopped;
    
    emit serviceStopped(info.serviceName);
}

bool ServiceLifecycleManager::checkServicePermission(const ServiceInfo& info,
                                                     UserRole role,
                                                     Permissions permissions) const {
    if (!info.requiresPermission) {
        return true;
    }
    
    // 检查角色
    if (role < info.minimumRole) {
        return false;
    }
    
    // 检查权限
    if ((permissions & info.requiredPermissions) != info.requiredPermissions) {
        return false;
    }
    
    return true;
}

bool ServiceLifecycleManager::isServiceRunning(const QString& serviceName) const {
    auto it = m_services.find(serviceName);
    if (it == m_services.end()) {
        return false;
    }
    return it->state == ServiceLifecycleState::Running;
}

ServiceLifecycleState ServiceLifecycleManager::getServiceState(const QString& serviceName) const {
    auto it = m_services.find(serviceName);
    if (it == m_services.end()) {
        return ServiceLifecycleState::NotCreated;
    }
    return it->state;
}

} // namespace RCS
```

---

**版本：** 1.0  
**创建日期：** 2025-11-27

