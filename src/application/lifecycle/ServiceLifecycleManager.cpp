#include "ServiceLifecycleManager.h"
#include "../../core/container/ServiceContainer.h"
#include "../security/PermissionManager.h"
#include "../config/ConfigurationManager.h"
#include "../log/LogManager.h"
#include "../error/ErrorManager.h"
#include "../../services/communication/CommunicationService.h"
#include "../../services/device/MotorService.h"
#include "../../services/device/CylinderService.h"
#include "../../services/device/CameraService.h"
#include "../../services/input/JoystickService.h"
#include "../../services/ai/AITrackingService.h"
#include <QLoggingCategory>
#include <QSet>
#include <functional>

Q_LOGGING_CATEGORY(serviceLifecycleLog, "RCS.ServiceLifecycle")

namespace RCS {

ServiceLifecycleManager::ServiceLifecycleManager(
    ServiceContainer* container,
    PermissionManager* permissionManager,
    QObject* parent
)
    : QObject(parent)
    , m_container(container)
    , m_permissionManager(permissionManager)
    , m_configManager(nullptr)
{
    qCInfo(serviceLifecycleLog) << "创建服务生命周期管理器";
    
    // 从容器获取配置管理器
    if (m_container) {
        m_configManager = m_container->getService<ConfigurationManager>().get();
    }
    
    // 注册业务服务定义
    registerBusinessServiceDefinitions();
}

ServiceLifecycleManager::~ServiceLifecycleManager() {
    qCInfo(serviceLifecycleLog) << "销毁服务生命周期管理器";
    stopBusinessServices();
}

void ServiceLifecycleManager::registerBusinessServiceDefinitions() {
    qCInfo(serviceLifecycleLog) << "注册业务服务定义";
    
    // ========================================
    // 操作模式服务 (Operator 角色)
    // ========================================
    
    // 通信服务 - 所有设备控制的基础
    registerServiceDefinition(
        "CommunicationService",
        UserRole::Operator,
        Permission::OperatorLevel,
        "communication",
        QStringList()
    );
    
    // 电机服务 - 设备控制
    registerServiceDefinition(
        "MotorService",
        UserRole::Operator,
        Permission::OperatorLevel,
        "motor",
        QStringList{"CommunicationService"}
    );
    
    // 油缸服务 - 设备控制
    // 依赖 MotorService 以获取共享的串口连接ID
    registerServiceDefinition(
        "CylinderService",
        UserRole::Operator,
        Permission::OperatorLevel,
        "cylinder",
        QStringList{"CommunicationService", "MotorService"}
    );
    
    // AI跟踪服务 - AI目标跟踪
    // Requirements: 4.1 - AITrackingService需要CommunicationService依赖
    registerServiceDefinition(
        "AITrackingService",
        UserRole::Operator,
        Permission::OperatorLevel,
        "ai_tracking",
        QStringList{"CommunicationService"}  // 依赖通信服务
    );
    
    // 相机服务 - 视频监控
    // Requirements: 4.1 - CameraService需要AITrackingService依赖注入
    registerServiceDefinition(
        "CameraService",
        UserRole::Operator,
        Permission::OperatorLevel,
        "camera",
        QStringList{"CommunicationService", "AITrackingService"}  // 依赖通信服务和AI跟踪服务
    );
    
    // 手柄服务 - 设备控制输入
    registerServiceDefinition(
        "JoystickService",
        UserRole::Operator,
        Permission::OperatorLevel,
        "joystick",
        QStringList{"MotorService", "CylinderService"}
    );
    
    // ========================================
    // 配置模式服务 (Engineer 角色)
    // ========================================
    // 注意：配置模式不启动设备控制服务
    // 配置管理、日志管理、错误管理等由核心服务提供，不在这里注册
    
    // ========================================
    // 开发模式服务 (Developer 角色)
    // ========================================
    // 注意：开发模式启动所有服务（包括操作模式的设备控制服务）
    // 调试工具（串口测试、UDP测试等）不是服务，而是 ViewModel
    
    qCInfo(serviceLifecycleLog) << "业务服务定义注册完成，共" 
                                << m_serviceDefinitions.size() << "个服务";
}

void ServiceLifecycleManager::registerServiceDefinition(
    const QString& serviceName,
    UserRole minimumRole,
    Permissions requiredPermissions,
    const QString& configKey,
    const QStringList& dependencies
) {
    ServiceInfo info;
    info.service = nullptr;  // 延迟创建
    info.state = ServiceLifecycleState::NotCreated;
    info.requiresPermission = true;
    info.minimumRole = minimumRole;
    info.requiredPermissions = requiredPermissions;
    info.configKey = configKey;
    info.dependencies = dependencies;
    
    m_serviceDefinitions[serviceName] = info;
    
    qCDebug(serviceLifecycleLog) << "注册服务定义:" << serviceName
                                 << "最低角色:" << static_cast<int>(minimumRole)
                                 << "所需权限:" << static_cast<int>(requiredPermissions)
                                 << "配置键:" << configKey
                                 << "依赖:" << dependencies;
}

bool ServiceLifecycleManager::startBusinessServices(UserRole role, Permissions permissions) {
    qCInfo(serviceLifecycleLog) << "========== 开始启动业务服务 ==========";
    qCInfo(serviceLifecycleLog) << "用户角色:" << static_cast<int>(role);
    qCInfo(serviceLifecycleLog) << "用户权限:" << static_cast<int>(permissions);
    
    // ========== 步骤 1: 筛选有权限的服务 ==========
    QStringList servicesToStart;
    
    for (auto it = m_serviceDefinitions.begin(); it != m_serviceDefinitions.end(); ++it) {
        const QString& serviceName = it.key();
        const ServiceInfo& info = it.value();
        
        if (checkServicePermission(info, role, permissions)) {
            servicesToStart.append(serviceName);
            qCInfo(serviceLifecycleLog) << "✓" << serviceName << "- 有权限，将启动";
        } else {
            qCInfo(serviceLifecycleLog) << "✗" << serviceName << "- 无权限，跳过";
        }
    }
    
    if (servicesToStart.isEmpty()) {
        qCWarning(serviceLifecycleLog) << "没有可启动的服务";
        emit allServicesStarted();
        return true;  // 不算错误
    }
    
    // ========== 步骤 2: 解析依赖顺序 ==========
    QStringList orderedServices = resolveDependencyOrder(servicesToStart);
    qCInfo(serviceLifecycleLog) << "服务启动顺序:" << orderedServices;
    
    // ========== 步骤 3: 按顺序启动服务 ==========
    bool allSuccess = true;
    int current = 0;
    int total = orderedServices.size();
    
    for (const QString& serviceName : orderedServices) {
        current++;
        emit startupProgress(current, total, serviceName);
        
        ServiceInfo& info = m_serviceDefinitions[serviceName];
        
        if (!startSingleService(serviceName, info)) {
            qCCritical(serviceLifecycleLog) << "启动服务失败:" << serviceName;
            allSuccess = false;
            // 继续启动其他服务，不中断
        }
    }
    
    if (allSuccess) {
        qCInfo(serviceLifecycleLog) << "========== 所有业务服务启动成功 ==========";
        emit allServicesStarted();
    } else {
        qCWarning(serviceLifecycleLog) << "========== 部分业务服务启动失败 ==========";
    }
    
    return allSuccess;
}

bool ServiceLifecycleManager::checkServicePermission(
    const ServiceInfo& info,
    UserRole role,
    Permissions permissions
) const {
    Q_UNUSED(permissions);  
    
    // ========================================
    // 工作模式分离的权限检查
    // ========================================
    // 不是权限继承关系，而是职责分离：
    // - Operator: 只启动设备控制服务（操作模式）
    // - Engineer: 启动设备控制服务（配置模式，需要查看设备状态）
    // - Developer: 启动所有服务（开发模式，方便调试）
    
    switch (role) {
        case UserRole::Operator:
            // 操作模式：只能启动操作模式的服务
            return info.minimumRole == UserRole::Operator;
            
        case UserRole::Engineer:
            // 配置模式：启动设备控制服务，以便查看设备状态和配置
            // 工程师需要能够看到手柄连接状态、电机状态等
            return info.minimumRole == UserRole::Operator;
            
        case UserRole::Developer:
            // 开发模式：启动所有服务，方便调试
            return true;
            
        default:
            return false;
    }
}

QStringList ServiceLifecycleManager::resolveDependencyOrder(const QStringList& serviceNames) {
    QStringList result;
    QSet<QString> visited;
    QSet<QString> visiting;
    
    // 深度优先搜索解析依赖
    std::function<void(const QString&)> visit = [&](const QString& serviceName) {
        if (visited.contains(serviceName)) {
            return;
        }
        
        if (visiting.contains(serviceName)) {
            qCWarning(serviceLifecycleLog) << "检测到循环依赖:" << serviceName;
            return;
        }
        
        visiting.insert(serviceName);
        
        // 先访问依赖
        if (m_serviceDefinitions.contains(serviceName)) {
            const auto& dependencies = m_serviceDefinitions[serviceName].dependencies;
            for (const QString& dep : dependencies) {
                if (serviceNames.contains(dep)) {  // 只处理需要启动的依赖
                    visit(dep);
                } else {
                    qCWarning(serviceLifecycleLog) << "服务" << serviceName 
                                                   << "依赖的服务" << dep << "未被包含在启动列表中";
                }
            }
        }
        
        visiting.remove(serviceName);
        visited.insert(serviceName);
        result.append(serviceName);
    };
    
    for (const QString& serviceName : serviceNames) {
        visit(serviceName);
    }
    
    return result;
}

bool ServiceLifecycleManager::startSingleService(const QString& serviceName, ServiceInfo& info) {
    qCInfo(serviceLifecycleLog) << "启动服务:" << serviceName;
    
    try {
        // ========== 步骤 1: 加载配置 ==========
        if (!loadServiceConfiguration(serviceName, info.configKey)) {
            qCWarning(serviceLifecycleLog) << "加载配置失败:" << serviceName << "- 使用默认配置";
            // 继续，使用默认配置
        }
        
        // ========== 步骤 2: 创建服务实例 ==========
        if (!info.service) {
            info.service = createServiceInstance(serviceName);
            if (!info.service) {
                QString error = QString("创建服务实例失败: %1").arg(serviceName);
                qCCritical(serviceLifecycleLog) << error;
                info.state = ServiceLifecycleState::Error;
                info.errorMessage = error;
                emit serviceError(serviceName, error);
                return false;
            }
            info.state = ServiceLifecycleState::Created;
            qCDebug(serviceLifecycleLog) << "  ✓ 服务实例已创建";
        }
        
        // ========== 步骤 2.5: 记录到运行服务列表 ==========
        if (!m_runningServices.contains(serviceName)) {
            m_runningServices[serviceName] = info.service;
            qCDebug(serviceLifecycleLog) << "  ✓ 服务已记录到运行列表";
        }
        
        // 注意：依赖注入已在 createServiceInstance 中完成（使用具体类型）
        // 由于服务按依赖顺序创建，所以依赖的服务在创建时已经可用
        
        // ========== 步骤 3: 初始化服务 ==========
        if (info.state == ServiceLifecycleState::Created) {
            if (!info.service->initialize()) {
                QString error = QString("初始化服务失败: %1").arg(serviceName);
                qCCritical(serviceLifecycleLog) << error;
                info.state = ServiceLifecycleState::Error;
                info.errorMessage = error;
                emit serviceError(serviceName, error);
                return false;
            }
            info.state = ServiceLifecycleState::Initialized;
            qCDebug(serviceLifecycleLog) << "  ✓ 服务已初始化";
        }
        
        // ========== 步骤 4: 启动服务 ==========
        if (info.state == ServiceLifecycleState::Initialized || 
            info.state == ServiceLifecycleState::Stopped) {
            if (!info.service->start()) {
                QString error = QString("启动服务失败: %1").arg(serviceName);
                qCCritical(serviceLifecycleLog) << error;
                info.state = ServiceLifecycleState::Error;
                info.errorMessage = error;
                emit serviceError(serviceName, error);
                return false;
            }
            info.state = ServiceLifecycleState::Running;
            qCDebug(serviceLifecycleLog) << "  ✓ 服务已启动";
        }
        
        qCInfo(serviceLifecycleLog) << "✓ 服务启动成功:" << serviceName;
        emit serviceStarted(serviceName);
        return true;
        
    } catch (const std::exception& e) {
        QString error = QString("启动服务异常: %1 - %2").arg(serviceName, e.what());
        qCCritical(serviceLifecycleLog) << error;
        info.state = ServiceLifecycleState::Error;
        info.errorMessage = error;
        emit serviceError(serviceName, error);
        return false;
    }
}

bool ServiceLifecycleManager::loadServiceConfiguration(
    const QString& serviceName,
    const QString& configKey
) {
    qCDebug(serviceLifecycleLog) << "加载服务配置:" << serviceName << "键:" << configKey;
    
    if (!m_configManager) {
        qCWarning(serviceLifecycleLog) << "配置管理器未设置";
        return false;
    }
    
    // 从配置管理器加载配置
    // 配置会自动应用到服务实例
    // 这里只是触发加载，具体配置由 ConfigurationManager 处理
    
    // 注意：实际的配置加载由各个服务在 initialize() 中通过 ConfigurationManager 完成
    // 这里可以预加载或验证配置
    
    return true;
}

std::shared_ptr<BaseService> ServiceLifecycleManager::createServiceInstance(const QString& serviceName) {
    qCDebug(serviceLifecycleLog) << "创建服务实例:" << serviceName;
    
    std::shared_ptr<BaseService> service;
    
    if (serviceName == "CommunicationService") {
        auto commService = std::make_shared<CommunicationService>();
        service = commService;
        // 注册具体类型到容器并立即注入依赖
        if (m_container) {
            m_container->registerService(commService);
            m_container->injectDependencies(commService);  // 用具体类型注入
        }
    }
    else if (serviceName == "MotorService") {
        auto motorService = std::make_shared<MotorService>();
        service = motorService;
        // 注册具体类型到容器并立即注入依赖
        if (m_container) {
            m_container->registerService(motorService);
            m_container->injectDependencies(motorService);  // 用具体类型注入
        }
    }
    else if (serviceName == "CylinderService") {
        auto cylinderService = std::make_shared<CylinderService>();
        service = cylinderService;
        // 注册具体类型到容器并立即注入依赖
        if (m_container) {
            m_container->registerService(cylinderService);
            m_container->injectDependencies(cylinderService);  // 用具体类型注入
            
            // 连接 MotorService 的串口连接ID信号，实现共享串口连接
            auto motorService = m_container->getService<MotorService>();
            if (motorService) {
                // 使用 Qt::DirectConnection 确保信号立即处理
                QObject::connect(motorService.get(), &MotorService::serialConnectionIdAcquired,
                                cylinderService.get(), &CylinderService::setSerialConnectionId,
                                Qt::DirectConnection);
                qCInfo(serviceLifecycleLog) << "  ✓ 已连接 MotorService::serialConnectionIdAcquired -> CylinderService::setSerialConnectionId";
                
                // 如果 MotorService 已经有串口连接ID，直接设置给 CylinderService
                QString existingConnectionId = motorService->getSerialConnectionId();
                qCInfo(serviceLifecycleLog) << "  检查 MotorService 现有串口连接ID:" << (existingConnectionId.isEmpty() ? "空" : existingConnectionId);
                if (!existingConnectionId.isEmpty()) {
                    cylinderService->setSerialConnectionId(existingConnectionId);
                    qCInfo(serviceLifecycleLog) << "  ✓ 已同步现有串口连接ID到CylinderService:" << existingConnectionId;
                } else {
                    qCInfo(serviceLifecycleLog) << "  ⚠ MotorService 尚未获取串口连接ID，CylinderService 将等待信号通知";
                }
            } else {
                qCWarning(serviceLifecycleLog) << "  ✗ 无法获取 MotorService，油缸服务将无法共享串口连接";
            }
        }
    }
    else if (serviceName == "AITrackingService") {
        auto aiTrackingService = std::make_shared<AITrackingService>();
        service = aiTrackingService;
        // 注册具体类型到容器并立即注入依赖
        if (m_container) {
            m_container->registerService(aiTrackingService);
            m_container->injectDependencies(aiTrackingService);  // 用具体类型注入
            
            // Requirements: 4.1 - 注入CommunicationService依赖
            auto commService = m_container->getService<CommunicationService>();
            if (commService) {
                aiTrackingService->setCommunicationService(commService.get());
                qCDebug(serviceLifecycleLog) << "  ✓ CommunicationService已注入到AITrackingService";
            }
        }
    }
    else if (serviceName == "CameraService") {
        auto cameraService = std::make_shared<CameraService>();
        service = cameraService;
        // 注册具体类型到容器并立即注入依赖
        if (m_container) {
            m_container->registerService(cameraService);
            m_container->injectDependencies(cameraService);  // 用具体类型注入
            
            // Requirements: 4.1 - 注入AITrackingService依赖
            auto aiTrackingService = m_container->getService<AITrackingService>();
            if (aiTrackingService) {
                // CameraService -> AITrackingService（用于跟踪控制）
                cameraService->setAITrackingService(aiTrackingService.get());
                qCDebug(serviceLifecycleLog) << "  ✓ AITrackingService已注入到CameraService";
                
                // AITrackingService -> CameraService（仅用于软件跟踪器的云台状态反馈）
                // 云台控制命令通过信号解耦，在 CameraService::setAITrackingService 中连接
                aiTrackingService->setCameraServiceForSoftwareTracker(cameraService.get());
                qCDebug(serviceLifecycleLog) << "  ✓ CameraService已注入到AITrackingService（用于软件跟踪器状态反馈）";
                
                // 【性能优化】视频帧信号直接连接到跟踪器
                // 不再通过 AITrackingService 中转，避免主线程锁竞争和 QImage 深拷贝
                // 连接在 CameraService::registerCamera 中动态建立
                qCDebug(serviceLifecycleLog) << "  ✓ 视频帧信号将在相机注册时直接连接到跟踪器";
            }
        }
    }
    else if (serviceName == "JoystickService") {
        auto joystickService = std::make_shared<JoystickService>();
        service = joystickService;
        // 注册具体类型到容器并立即注入依赖
        if (m_container) {
            m_container->registerService(joystickService);
            m_container->injectDependencies(joystickService);  // 用具体类型注入
        }
    }
    else {
        qCWarning(serviceLifecycleLog) << "未知的服务类型:" << serviceName;
        return nullptr;
    }
    
    qCDebug(serviceLifecycleLog) << "  ✓ 依赖已注入";
    
    return service;
}

void ServiceLifecycleManager::stopBusinessServices() {
    qCInfo(serviceLifecycleLog) << "========== 停止所有业务服务 ==========";
    
    if (m_runningServices.isEmpty()) {
        qCInfo(serviceLifecycleLog) << "没有正在运行的服务";
        return;
    }
    
    // 按相反顺序停止服务（先停止依赖者，再停止被依赖者）
    QStringList runningServiceNames = m_runningServices.keys();
    
    for (auto it = runningServiceNames.rbegin(); it != runningServiceNames.rend(); ++it) {
        stopSingleService(*it);
    }
    
    m_runningServices.clear();
    
    qCInfo(serviceLifecycleLog) << "========== 所有业务服务已停止 ==========";
}

void ServiceLifecycleManager::stopService(const QString& serviceName) {
    if (!m_runningServices.contains(serviceName)) {
        qCWarning(serviceLifecycleLog) << "服务未运行:" << serviceName;
        return;
    }
    
    stopSingleService(serviceName);
    m_runningServices.remove(serviceName);
}

void ServiceLifecycleManager::stopSingleService(const QString& serviceName) {
    qCInfo(serviceLifecycleLog) << "停止服务:" << serviceName;
    
    if (!m_runningServices.contains(serviceName)) {
        qCWarning(serviceLifecycleLog) << "服务未运行:" << serviceName;
        return;
    }
    
    auto service = m_runningServices[serviceName];
    
    try {
        service->stop();
        
        if (m_serviceDefinitions.contains(serviceName)) {
            m_serviceDefinitions[serviceName].state = ServiceLifecycleState::Stopped;
            m_serviceDefinitions[serviceName].errorMessage.clear();
        }
        
        qCInfo(serviceLifecycleLog) << "✓ 服务已停止:" << serviceName;
        emit serviceStopped(serviceName);
        
    } catch (const std::exception& e) {
        qCCritical(serviceLifecycleLog) << "停止服务异常:" << serviceName << e.what();
    }
}

ServiceLifecycleState ServiceLifecycleManager::getServiceState(const QString& serviceName) const {
    if (m_serviceDefinitions.contains(serviceName)) {
        return m_serviceDefinitions[serviceName].state;
    }
    return ServiceLifecycleState::NotCreated;
}

bool ServiceLifecycleManager::isServiceRunning(const QString& serviceName) const {
    return m_runningServices.contains(serviceName) &&
           getServiceState(serviceName) == ServiceLifecycleState::Running;
}

QStringList ServiceLifecycleManager::getRunningServices() const {
    return m_runningServices.keys();
}

QString ServiceLifecycleManager::getServiceError(const QString& serviceName) const {
    if (m_serviceDefinitions.contains(serviceName)) {
        return m_serviceDefinitions[serviceName].errorMessage;
    }
    return QString();
}

} // namespace RCS

