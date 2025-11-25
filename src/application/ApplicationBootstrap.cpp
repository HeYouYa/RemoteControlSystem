#include "ApplicationBootstrap.h"
#include "../core/CoreArchitecture.h"
#include "../common/types/CoreTypes.h"
#include "config/ConfigurationManager.h"
#include "log/LogManager.h"
#include "error/ErrorManager.h"
#include "security/SecurityManager.h"
#include "../services/communication/CommunicationService.h"
#include "../services/device/MotorService.h"
#include "../services/device/CylinderService.h"
#include "../services/device/CameraService.h"
#include "../handlers/SerialCommandHandler.h"
#include "../handlers/UdpCommandHandler.h"
#include "../handlers/DeviceCommandHandler.h"
#include "../infrastructure/serialport/SerialPortManager.h"
#include "../infrastructure/udp/UdpManager.h"
#include "../viewmodels/SerialTestViewModel.h"
#include "../viewmodels/MotorTestViewModel.h"
#include "../viewmodels/CylinderTestViewModel.h"
#include "../viewmodels/CameraTestViewModel.h"
#include "../viewmodels/DeviceConfigTestViewModel.h"
#include "../services/user/UserService.h"
#include "../infrastructure/database/UserRepository.h"
#include "../application/security/PermissionManager.h"
#include "../viewmodels/LoginViewModel.h"
#include "../viewmodels/UserManagementViewModel.h"
#include "../viewmodels/LogViewModel.h"
#include "../viewmodels/JoystickViewModel.h"
#include "../viewmodels/UdpTestViewModel.h"
#include "../viewmodels/SystemStateViewModel.h"
#include "../viewmodels/ThreeDViewModel.h"
#include "../viewmodels/OperationViewModel.h"
#include "../viewmodels/AutoModeViewModel.h"
#include "../viewmodels/ThreeDSceneAdapter.h"
#include "../services/log/LogService.h"
#include "../infrastructure/database/LogRepository.h"
#include "../services/input/JoystickService.h"
#include <QApplication>
#include <QLoggingCategory>
#include <QDir>
#include <QStandardPaths>
#include <QQmlApplicationEngine>
#include <QDebug>
#include <QLoggingCategory>
#include <QQmlContext>
#include <QJsonObject>
#include <QJsonDocument>
#include <QStandardPaths>

Q_LOGGING_CATEGORY(bootstrap, "RCS.Bootstrap")

namespace RCS {

ApplicationBootstrap::ApplicationBootstrap(QObject* parent)
    : QObject(parent)
{
    qCDebug(bootstrap) << "开始创建应用程序启动器";
    
    qCDebug(bootstrap) << "创建ServiceContainer";
    m_container = std::make_unique<ServiceContainer>();
    
    qCDebug(bootstrap) << "创建CoreArchitecture";
    m_coreArchitecture = std::make_unique<CoreArchitecture>();
    
    qCDebug(bootstrap) << "创建ConfigurationManager";
    m_configManager = std::make_unique<ConfigurationManager>();
    
    qCDebug(bootstrap) << "获取LogManager单例";
    m_logManager = LogManager::instance();
    
    qCDebug(bootstrap) << "获取ErrorManager单例";
    m_errorManager = ErrorManager::instance();
    
    qCDebug(bootstrap) << "获取SecurityManager单例";
    m_securityManager = SecurityManager::instance();
    
    qCDebug(bootstrap) << "应用程序启动器创建完成";
}

ApplicationBootstrap::~ApplicationBootstrap()
{
    qCDebug(bootstrap) << "销毁应用程序启动器";
    shutdown();
}

bool ApplicationBootstrap::initialize()
{
    if (m_isInitialized) {
        qCWarning(bootstrap) << "应用程序已经初始化";
        return true;
    }
    
    qCInfo(bootstrap) << "初始化远程控制系统 V2...";
    
    try {
        // 1. 设置应用程序属性
        setupApplicationProperties();
        
        // 2. 配置日志系统
        configureLogging();
        
        // 3. 注册Qt元类型
        registerMetaTypes();
        
        // 4. 注册QML类型
        registerQmlTypes();
        
        // 5. 打印系统信息
        printSystemInfo();
        
        // 6. 配置应用层管理器
        if (!configureApplicationManagers()) {
            qCCritical(bootstrap) << "应用层管理器配置失败";
            return false;
        }
        
        // 7. 配置核心架构
        if (!configureCoreArchitecture()) {
            qCCritical(bootstrap) << "核心架构配置失败";
            return false;
        }
        
        // 8. 配置基础服务
        if (!configureBaseServices()) {
            qCCritical(bootstrap) << "基础服务配置失败";
            return false;
        }
        
        // 9. 验证初始化结果
        if (!validateInitialization()) {
            qCCritical(bootstrap) << "初始化验证失败";
            return false;
        }
        
        m_isInitialized = true;
        
        // 记录系统日志：应用启动成功
        if (m_logService) {
            m_logService->logSystem(LogLevel::Info, LogCategory::System,
                                   "远程控制系统V2启动成功",
                                   QString("版本: 2.0.0, Qt: %1").arg(QT_VERSION_STR));
        }
        
        qCInfo(bootstrap) << "应用程序初始化完成";
        emit initialized();
        
        return true;
        
    } catch (const std::exception& e) {
        qCCritical(bootstrap) << "初始化异常:" << e.what();
        emit error(QString("初始化异常: %1").arg(e.what()));
        return false;
    }
}

void ApplicationBootstrap::shutdown()
{
    if (!m_isInitialized) {
        return;
    }
    
    qCInfo(bootstrap) << "关闭应用程序";
    
    try {
        // 关闭应用层管理器
        if (m_securityManager) {
            m_securityManager->shutdown();
        }
        
        if (m_errorManager) {
            m_errorManager->shutdown();
        }
        
        // LogManager是单例，不需要手动关闭
        
        // 关闭核心架构
        if (m_coreArchitecture) {
            m_coreArchitecture->shutdown();
        }
        
        m_isInitialized = false;
        
        // 记录系统日志：应用关闭
        if (m_logService) {
            m_logService->logSystem(LogLevel::Info, LogCategory::System,
                                   "远程控制系统V2正常关闭");
        }
        
        qCInfo(bootstrap) << "应用程序已关闭";
        emit shutdownSignal();
        
    } catch (const std::exception& e) {
        qCWarning(bootstrap) << "关闭异常:" << e.what();
    }
}

void ApplicationBootstrap::configureQmlEngine(QQmlApplicationEngine* engine)
{
    if (!engine) {
        qCWarning(bootstrap) << "QML引擎为空";
        return;
    }
    
    qCDebug(bootstrap) << "配置QML引擎";
    
    // 注册QML类型
    registerQmlTypes();
    
    // 设置QML上下文属性
    setupQmlContext(engine);
    
    qCDebug(bootstrap) << "QML引擎配置完成";
}

void ApplicationBootstrap::registerMetaTypes()
{
    qCDebug(bootstrap) << "注册Qt元类型";
    
    // 注册枚举类型
    qRegisterMetaType<DeviceType>("DeviceType");
    qRegisterMetaType<DeviceStatus>("DeviceStatus");
    qRegisterMetaType<ConnectionState>("ConnectionState");
    qRegisterMetaType<UserRole>("UserRole");
    qRegisterMetaType<ErrorLevel>("ErrorLevel");
    
    // 注册结构体类型
    qRegisterMetaType<DeviceInfo>("DeviceInfo");
    qRegisterMetaType<ConnectionInfo>("ConnectionInfo");
    qRegisterMetaType<UserSession>("UserSession");
    qRegisterMetaType<SystemConfig>("SystemConfig");
    qRegisterMetaType<UIState>("UIState");
    qRegisterMetaType<Scene3DState>("Scene3DState");
    qRegisterMetaType<SystemError>("SystemError");
    
    // 注册相机相关类型
    qRegisterMetaType<CameraParams>("CameraParams");
    qRegisterMetaType<GimbalControl>("GimbalControl");
    
    // 注册电机相关类型
    qRegisterMetaType<MotorState>("MotorState");
    qRegisterMetaType<MotorCommand>("MotorCommand");
    
    // 注册油缸相关类型
    qRegisterMetaType<CylinderState>("CylinderState");
    qRegisterMetaType<CylinderCommand>("CylinderCommand");
    
    // 注册手柄相关类型
    qRegisterMetaType<JoystickState>("JoystickState");
    
    // 注册通信相关类型
    qRegisterMetaType<RCS::CommunicationMessage>("CommunicationMessage");
    qRegisterMetaType<RCS::CommunicationMessage>("RCS::CommunicationMessage");
    qRegisterMetaType<RCS::ConnectionConfig>("ConnectionConfig");
    qRegisterMetaType<RCS::ConnectionConfig>("RCS::ConnectionConfig");
    qRegisterMetaType<RCS::CommunicationType>("CommunicationType");
    qRegisterMetaType<RCS::CommunicationType>("RCS::CommunicationType");
    qRegisterMetaType<RCS::ConnectionState>("ConnectionState");
    qRegisterMetaType<RCS::ConnectionState>("RCS::ConnectionState");
    
    // 注册串口配置类型
    qRegisterMetaType<RCS::SerialPortConfig>("SerialPortConfig");
    qRegisterMetaType<RCS::SerialPortConfig>("RCS::SerialPortConfig");
    
    // 注册UDP配置类型（用于跨线程信号槽）
    qRegisterMetaType<RCS::UdpConfig>("UdpConfig");
    qRegisterMetaType<RCS::UdpConfig>("RCS::UdpConfig");
    
    // 注册Qt网络类型（用于跨线程信号槽）
    qRegisterMetaType<QHostAddress>("QHostAddress");
    qRegisterMetaType<QAbstractSocket::SocketError>("QAbstractSocket::SocketError");
    
    // 注册用户相关类型
    qRegisterMetaType<RCS::UserRole>("UserRole");
    qRegisterMetaType<RCS::UserRole>("RCS::UserRole");
    qRegisterMetaType<RCS::UserInfo>("UserInfo");
    qRegisterMetaType<RCS::UserInfo>("RCS::UserInfo");
    
    qCDebug(bootstrap) << "Qt元类型注册完成";
}

bool ApplicationBootstrap::configureCoreArchitecture()
{
    qCDebug(bootstrap) << "配置核心架构";
    
    if (!m_coreArchitecture) {
        qCCritical(bootstrap) << "核心架构实例为空";
        return false;
    }
    
    // 初始化核心架构
    if (!m_coreArchitecture->initialize()) {
        qCCritical(bootstrap) << "核心架构初始化失败";
        return false;
    }
    
    // 运行自检测试（仅在调试模式下）
#ifdef QT_DEBUG
    if (!m_coreArchitecture->runSelfTest()) {
        qCCritical(bootstrap) << "核心架构自检失败";
        return false;
    }
#else
    qCInfo(bootstrap) << "发布版本跳过核心架构自检测试";
#endif
    
    // 将核心服务注册到容器
    auto stateStore = m_coreArchitecture->getStateStore();
    auto commandBus = m_coreArchitecture->getCommandBus();
    auto eventBus = m_coreArchitecture->getEventBus();
    auto queryBus = m_coreArchitecture->getQueryBus();
    
    if (stateStore && commandBus && eventBus && queryBus) {
        m_container->registerService(stateStore);
        m_container->registerService(commandBus);
        m_container->registerService(eventBus);
        m_container->registerService(queryBus);
        
        qCDebug(bootstrap) << "核心服务已注册到容器";
    } else {
        qCCritical(bootstrap) << "核心服务获取失败";
        return false;
    }
    
    qCDebug(bootstrap) << "核心架构配置完成";
    return true;
}

bool ApplicationBootstrap::configureApplicationManagers()
{
    qCDebug(bootstrap) << "配置应用层管理器";
    
    try {
        // 1. 初始化配置管理器
        if (m_configManager) {
            // 注入核心架构依赖
            if (m_coreArchitecture) {
                m_configManager->setEventBus(m_coreArchitecture->getEventBus().get());
                m_configManager->setStateStore(m_coreArchitecture->getStateStore().get());
                qCDebug(bootstrap) << "配置管理器核心架构依赖注入完成";
            }
            
            if (!m_configManager->initialize("config/application.json")) {
                qCCritical(bootstrap) << "配置管理器初始化失败";
                return false;
            }
            qCDebug(bootstrap) << "配置管理器初始化完成";
        }
        
        // 2. 初始化日志管理器
        if (m_logManager) {
            // LogManager是单例，可能已经初始化，这里只是确保配置正确
            qCDebug(bootstrap) << "日志管理器已就绪";
        }
        
        // 3. 初始化错误管理器
        if (m_errorManager) {
            // 注入核心架构依赖
            if (m_coreArchitecture) {
                m_errorManager->setEventBus(m_coreArchitecture->getEventBus().get());
                m_errorManager->setStateStore(m_coreArchitecture->getStateStore().get());
                qCDebug(bootstrap) << "错误管理器核心架构依赖注入完成";
            }
            
            ErrorManagerConfig errorConfig;
            errorConfig.enableAutoRecovery = true;
            errorConfig.enableErrorLogging = true;
            errorConfig.enableCircuitBreaker = true;
            // 恢复统计功能（保持ErrorManager内部的安全快照发信号实现）
            errorConfig.enableStatistics = true;
            errorConfig.statisticsReportInterval = 60000; // 60秒
            
            if (!m_errorManager->initialize(errorConfig)) {
                qCCritical(bootstrap) << "错误管理器初始化失败";
                return false;
            }
            qCDebug(bootstrap) << "错误管理器初始化完成";
        }
        
        // 4. 初始化安全管理器
        if (m_securityManager) {
            // 注入核心架构依赖
            if (m_coreArchitecture) {
                m_securityManager->setEventBus(m_coreArchitecture->getEventBus().get());
                m_securityManager->setStateStore(m_coreArchitecture->getStateStore().get());
                qCDebug(bootstrap) << "安全管理器核心架构依赖注入完成";
            }
            
            SecurityManagerConfig securityConfig;
            securityConfig.enableEventLogging = true;
            securityConfig.enableAuditTrail = true;
            securityConfig.enableIntrusionDetection = true;
            
            if (!m_securityManager->initialize(securityConfig)) {
                qCCritical(bootstrap) << "安全管理器初始化失败";
                return false;
            }
            qCDebug(bootstrap) << "安全管理器初始化完成";
        }
        
        qCDebug(bootstrap) << "开始注册管理器到服务容器";
        
        // 5. 将管理器注册到服务容器
        if (m_container) {
            qCDebug(bootstrap) << "注册配置管理器";
            // 注册配置管理器（非单例）
            m_container->registerService(std::shared_ptr<ConfigurationManager>(m_configManager.get(), [](ConfigurationManager*){}));
            
            qCDebug(bootstrap) << "注册单例管理器";
            // 注册单例管理器
            m_container->registerService(std::shared_ptr<LogManager>(m_logManager, [](LogManager*){}));
            m_container->registerService(std::shared_ptr<ErrorManager>(m_errorManager, [](ErrorManager*){}));
            m_container->registerService(std::shared_ptr<SecurityManager>(m_securityManager, [](SecurityManager*){}));
            
            qCDebug(bootstrap) << "应用层管理器已注册到服务容器";
        }
        
        qCDebug(bootstrap) << "应用层管理器配置完成";
        return true;
        
    } catch (const std::exception& e) {
        qCCritical(bootstrap) << "应用层管理器配置异常:" << e.what();
        return false;
    }
}

bool ApplicationBootstrap::configureBaseServices()
{
    qCDebug(bootstrap) << "配置基础服务";
    
    try {
        // 优先使用服务容器的自动依赖注入
        if (m_configManager && m_container && m_coreArchitecture && m_coreArchitecture->isInitialized()) {
            m_container->injectDependencies(std::shared_ptr<ConfigurationManager>(m_configManager.get(), [](ConfigurationManager*){}));
        }

        // 在创建领域服务之前，先尝试集中加载设备配置到 StateStore（统一路径与缓存）
        if (m_configManager) {
            qCDebug(bootstrap) << "初始化设备配置（集中加载到StateStore）";
            m_configManager->getDeviceConfig("config/device_config.json");
        }
        
        // ========== 配置领域服务 ==========
        qCDebug(bootstrap) << "创建并注册领域服务...";
        
        // 1. 创建 CommunicationService
        qCDebug(bootstrap) << "创建 CommunicationService";
        auto commService = std::make_shared<CommunicationService>(this);
        
        // 2. 注册到服务容器
        m_container->registerService<ICommunicationService>(commService);
        qCDebug(bootstrap) << "CommunicationService 已注册到容器";
        
        // 3. 自动注入核心架构依赖
        m_container->injectDependencies(commService);
        qCDebug(bootstrap) << "CommunicationService 自动依赖注入完成";
        
        // 4. 初始化服务
        if (!commService->initialize()) {
            qCCritical(bootstrap) << "CommunicationService 初始化失败";
            return false;
        }
        qCDebug(bootstrap) << "CommunicationService 初始化完成";
        
        // 5. 创建并注册 MotorService
        qCDebug(bootstrap) << "创建 MotorService";
        auto motorService = std::make_shared<MotorService>(this);
        
        // 注册到服务容器
        m_container->registerService(motorService);
        qCDebug(bootstrap) << "MotorService 已注册到容器";
        
        // 自动注入依赖（包括 ErrorManager）
        m_container->injectDependencies(motorService);
        qCDebug(bootstrap) << "MotorService 自动依赖注入完成";
        
        // 初始化服务
        if (!motorService->initialize()) {
            qCCritical(bootstrap) << "MotorService 初始化失败";
            return false;
        }
        qCDebug(bootstrap) << "MotorService 初始化完成";
        
        // 5.1 由 MotorService 自行从配置加载并注册
        motorService->reloadMotorConfigs();
        
        // 6. 创建并注册 CylinderService
        qCDebug(bootstrap) << "创建 CylinderService";
        auto cylinderService = std::make_shared<CylinderService>(this);
        
        // 注册到服务容器
        m_container->registerService(cylinderService);
        qCDebug(bootstrap) << "CylinderService 已注册到容器";
        
        // 自动注入依赖
        m_container->injectDependencies(cylinderService);
        qCDebug(bootstrap) << "CylinderService 自动依赖注入完成";
        
        // 初始化服务
        if (!cylinderService->initialize()) {
            qCCritical(bootstrap) << "CylinderService 初始化失败";
            return false;
        }
        qCDebug(bootstrap) << "CylinderService 初始化完成";
        
        // 6.1 由 CylinderService 自行从配置加载并注册
        cylinderService->reloadCylinderConfigs();
        
        // 7. 创建并注册 CameraService
        qCDebug(bootstrap) << "创建 CameraService";
        auto cameraService = std::make_shared<CameraService>(this);
        
        // 注册到服务容器
        m_container->registerService(cameraService);
        qCDebug(bootstrap) << "CameraService 已注册到容器";
        
        // 自动注入依赖
        m_container->injectDependencies(cameraService);
        qCDebug(bootstrap) << "CameraService 自动依赖注入完成";
        
        // 初始化服务
        if (!cameraService->initialize()) {
            qCCritical(bootstrap) << "CameraService 初始化失败";
            return false;
        }
        qCDebug(bootstrap) << "CameraService 初始化完成";
        
        // 6. 注册命令处理器（必须在CameraService加载配置之前）
        qCDebug(bootstrap) << "注册命令处理器...";
        auto commandBus = m_coreArchitecture->getCommandBus();
        auto eventBus = m_coreArchitecture->getEventBus();
        
        if (commandBus && eventBus) {
            // 创建串口命令处理器（使用 shared_ptr）
            auto serialCmdHandler = std::make_shared<SerialCommandHandler>(
                commService.get(),
                eventBus.get()
            );
            
            // 注册到 CommandBus
            commandBus->registerHandler("CONNECT_SERIAL", serialCmdHandler);
            commandBus->registerHandler("DISCONNECT_SERIAL", serialCmdHandler);
            commandBus->registerHandler("SEND_SERIAL_DATA", serialCmdHandler);
            
            qCDebug(bootstrap) << "串口命令处理器注册完成";
            
            // 创建UDP命令处理器（使用 shared_ptr）
            auto udpCmdHandler = std::make_shared<UdpCommandHandler>(
                commService.get(),
                eventBus.get()
            );
            
            // 注册到 CommandBus
            commandBus->registerHandler("CONNECT_UDP", udpCmdHandler);
            commandBus->registerHandler("DISCONNECT_UDP", udpCmdHandler);
            commandBus->registerHandler("SEND_UDP_DATA", udpCmdHandler);
            
            qCDebug(bootstrap) << "UDP命令处理器注册完成";
            
            // 创建设备命令处理器
            auto deviceCmdHandler = std::make_shared<DeviceCommandHandler>();
            deviceCmdHandler->setMotorService(motorService.get());
            deviceCmdHandler->setCylinderService(cylinderService.get());
            
            // 注册到 CommandBus
            commandBus->registerHandler("MOTOR_CONTROL", deviceCmdHandler);
            commandBus->registerHandler("MOTOR_STOP", deviceCmdHandler);
            commandBus->registerHandler("MOTOR_CALIBRATE", deviceCmdHandler);
            commandBus->registerHandler("EXTEND_CYLINDER", deviceCmdHandler);
            commandBus->registerHandler("RETRACT_CYLINDER", deviceCmdHandler);
            commandBus->registerHandler("CYLINDER_STOP", deviceCmdHandler);
            
            qCDebug(bootstrap) << "设备命令处理器注册完成（电机+油缸）";
        } else {
            qCWarning(bootstrap) << "CommandBus 获取失败，命令处理器注册失败";
        }
        
        // 7.1 从配置文件加载相机配置（命令处理器已注册）
        cameraService->reloadCameraConfigs();
        qCDebug(bootstrap) << "CameraService 配置加载完成";
        
        // 8. 创建 JoystickService
        qCDebug(bootstrap) << "创建 JoystickService";
        auto joystickService = std::make_shared<JoystickService>(this);
        
        // 注册到服务容器
        m_container->registerService(joystickService);
        qCDebug(bootstrap) << "JoystickService 已注册到容器";
        
        // 自动注入依赖（包括 CommandBus）
        m_container->injectDependencies(joystickService);
        qCDebug(bootstrap) << "JoystickService 自动依赖注入完成";
        
        // 初始化服务
        if (!joystickService->initialize()) {
            qCWarning(bootstrap) << "JoystickService 初始化失败（非致命）";
        } else {
            qCDebug(bootstrap) << "JoystickService 初始化完成";
        }
        
        // 5. 创建并注册 UserService
        qCDebug(bootstrap) << "创建 UserService";
        m_userService = std::make_unique<UserService>(this);
        
        // 创建UserRepository并设置数据库路径
        m_userRepository = std::make_unique<UserRepository>(this);
        
        // 确保数据库目录存在
        QString dataLocation = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        if (dataLocation.isEmpty()) {
            // 如果无法获取标准路径，使用当前目录下的data文件夹
            dataLocation = QCoreApplication::applicationDirPath() + "/data";
        }
        
        QDir dataDir(dataLocation);
        if (!dataDir.exists()) {
            if (!dataDir.mkpath(".")) {
                qCCritical(bootstrap) << "无法创建数据目录:" << dataLocation;
                return false;
            }
            qCDebug(bootstrap) << "数据目录已创建:" << dataLocation;
        }
        
        QString databasePath = dataLocation + "/users.db";
        
        // 设置UserRepository到UserService
        m_userService->setUserRepository(m_userRepository.get());
        // 注入 StateStore
        if (m_coreArchitecture && m_coreArchitecture->getStateStore()) {
            m_userService->setStateStore(m_coreArchitecture->getStateStore().get());
        }
        
        // 初始化UserRepository
        if (!m_userRepository->initialize(databasePath)) {
            qCCritical(bootstrap) << "UserRepository 初始化失败";
            return false;
        }
        qCDebug(bootstrap) << "UserRepository 初始化完成，数据库路径:" << databasePath;
        
        // 初始化服务
        if (!m_userService->initialize()) {
            qCCritical(bootstrap) << "UserService 初始化失败";
            return false;
        }
        qCDebug(bootstrap) << "UserService 初始化完成";
        
        // 注册到服务容器
        qCDebug(bootstrap) << "开始注册UserService到容器";
        m_container->registerService(std::shared_ptr<UserService>(m_userService.get(), [](UserService*){}));
        qCDebug(bootstrap) << "UserService 已注册到容器";
        
        // 6. 创建并配置 PermissionManager
        qCDebug(bootstrap) << "创建 PermissionManager";
        m_permissionManager = std::make_unique<PermissionManager>(this);
        
        // 设置用户服务
        m_permissionManager->setUserService(m_userService.get());
        
        // 初始化权限管理器
        if (!m_permissionManager->initialize()) {
            qCCritical(bootstrap) << "PermissionManager 初始化失败";
            return false;
        }
        qCDebug(bootstrap) << "PermissionManager 初始化完成";
        
        // 注册到服务容器
        m_container->registerService(std::shared_ptr<PermissionManager>(m_permissionManager.get(), [](PermissionManager*){}));
        qCDebug(bootstrap) << "PermissionManager 已注册到容器";
        
        qCDebug(bootstrap) << "用户管理服务注册完成";
        
        // 7. 创建并配置 LogService
        qCDebug(bootstrap) << "创建 LogService";
        m_logService = std::make_unique<LogService>(this);
        
        // 创建LogRepository并设置数据库路径
        m_logRepository = std::make_unique<LogRepository>(this);
        
        // 使用与UserRepository相同的数据目录
        QString logDatabasePath = dataLocation + "/logs.db";
        
        // 初始化LogRepository
        if (!m_logRepository->initialize(logDatabasePath)) {
            qCCritical(bootstrap) << "LogRepository 初始化失败";
            return false;
        }
        qCDebug(bootstrap) << "LogRepository 初始化完成，数据库路径:" << logDatabasePath;
        
        // 设置LogService的特殊依赖（Repository和PermissionManager不是通用依赖）
        m_logService->setLogRepository(m_logRepository.get());
        m_logService->setPermissionManager(m_permissionManager.get());
        if (m_coreArchitecture && m_coreArchitecture->getStateStore()) {
            m_logService->setStateStore(m_coreArchitecture->getStateStore().get());
        }
        
        // 注册到服务容器（必须在初始化前注册，以便其他服务可以获取）
        m_container->registerService(std::shared_ptr<LogService>(m_logService.get(), [](LogService*){}));
        qCDebug(bootstrap) << "LogService 已注册到容器";
        
        // 自动注入EventBus到LogService
        m_container->injectDependencies(std::shared_ptr<LogService>(m_logService.get(), [](LogService*){}));
        qCDebug(bootstrap) << "LogService 自动依赖注入完成";
        
        // 初始化LogService
        if (!m_logService->initialize()) {
            qCCritical(bootstrap) << "LogService 初始化失败";
            return false;
        }
        qCDebug(bootstrap) << "LogService 初始化完成";
        
        // 自动注入LogService到已注册的所有Service
        qCDebug(bootstrap) << "开始为所有Service注入LogService";
        m_container->injectDependencies(std::shared_ptr<UserService>(m_userService.get(), [](UserService*){}));
        m_container->injectDependencies(commService);
        m_container->injectDependencies(motorService);
        qCDebug(bootstrap) << "LogService已自动注入到所有Service";
        
        qCDebug(bootstrap) << "日志管理服务注册完成";
        
    } catch (const std::exception& e) {
        qCCritical(bootstrap) << "基础服务配置异常:" << e.what();
        return false;
    }
    
    qCDebug(bootstrap) << "基础服务配置完成";
    return true;
}

void ApplicationBootstrap::registerQmlTypes()
{
    qCDebug(bootstrap) << "注册QML类型";
    
    // 注册串口测试ViewModel
    qmlRegisterType<RCS::SerialTestViewModel>("RCS", 1, 0, "SerialTestViewModel");
    
    // 注册电机测试ViewModel
    qmlRegisterType<RCS::MotorTestViewModel>("RCS", 1, 0, "MotorTestViewModel");
    
    // 注册油缸测试ViewModel
    qmlRegisterType<RCS::CylinderTestViewModel>("RCS", 1, 0, "CylinderTestViewModel");
    
    // 注册相机测试ViewModel
    qmlRegisterType<RCS::CameraTestViewModel>("RCS", 1, 0, "CameraTestViewModel");
    
    // 注册用户管理ViewModel
    qmlRegisterType<RCS::LoginViewModel>("RCS", 1, 0, "LoginViewModel");
    qmlRegisterType<RCS::UserManagementViewModel>("RCS", 1, 0, "UserManagementViewModel");
    
    // 注册日志管理ViewModel
    qmlRegisterType<RCS::LogViewModel>("RCS", 1, 0, "LogViewModel");
    
    // TODO: 在Phase 5中注册其他ViewModel类型到QML
    // 例如:
    // qmlRegisterType<CameraViewModel>("RCS", 1, 0, "CameraViewModel");
    
    qCDebug(bootstrap) << "QML类型注册完成";
}

void ApplicationBootstrap::setupQmlContext(QQmlApplicationEngine* engine)
{
    if (!engine) {
        return;
    }
    
    qCDebug(bootstrap) << "设置QML上下文属性";
    
    auto rootContext = engine->rootContext();
    
    // 设置应用信息
    rootContext->setContextProperty("appName", "远程控制系统 V2");
    rootContext->setContextProperty("appVersion", "2.0.0");
    rootContext->setContextProperty("buildDate", __DATE__);
    rootContext->setContextProperty("buildTime", __TIME__);
    
    // 设置核心服务（用于调试）
    rootContext->setContextProperty("serviceContainer", m_container.get());
    
    // 设置应用层管理器
    rootContext->setContextProperty("configManager", m_configManager.get());
    rootContext->setContextProperty("logManager", m_logManager);
    rootContext->setContextProperty("errorManager", m_errorManager);
    rootContext->setContextProperty("securityManager", m_securityManager);
    
    // 创建并配置 SerialTestViewModel
    qCDebug(bootstrap) << "创建 SerialTestViewModel";
    auto serialTestViewModel = new SerialTestViewModel(engine);
    
    // 自动注入依赖
    m_container->injectDependencies(std::shared_ptr<SerialTestViewModel>(serialTestViewModel, [](SerialTestViewModel*){}));
    qCDebug(bootstrap) << "SerialTestViewModel 自动依赖注入完成";
    
    rootContext->setContextProperty("serialTestViewModel", serialTestViewModel);
    qCDebug(bootstrap) << "SerialTestViewModel 已设置到 QML 上下文";
    
    try {
        if (m_configManager) {
            QJsonObject devCfg = m_configManager->getDeviceConfig();
            if (!devCfg.isEmpty() && devCfg.contains("serialport")) {
                QJsonObject sp = devCfg.value("serialport").toObject();
                QString portName = sp.value("portname").toString();
                int baud = sp.value("baudrate").toInt(115200);
                if (!portName.isEmpty()) {
                    serialTestViewModel->setSelectedPort(portName);
                    serialTestViewModel->setSelectedBaudRate(baud);
                    serialTestViewModel->connectToPort();
                    qCDebug(bootstrap) << "已尝试自动连接串口:" << portName << "@" << baud;
                }
            }
        }
    } catch (...) {
        qCWarning(bootstrap) << "自动连接串口时发生异常（已忽略）";
    }
    
    // 创建并配置 MotorTestViewModel
    qCDebug(bootstrap) << "创建 MotorTestViewModel";
    auto motorTestViewModel = new MotorTestViewModel(engine);
    
    // 自动注入依赖
    m_container->injectDependencies(std::shared_ptr<MotorTestViewModel>(motorTestViewModel, [](MotorTestViewModel*){}));
    qCDebug(bootstrap) << "MotorTestViewModel 自动依赖注入完成";
    
    // 初始化 MotorTestViewModel
    motorTestViewModel->initialize();
    
    rootContext->setContextProperty("motorTestViewModel", motorTestViewModel);
    qCDebug(bootstrap) << "MotorTestViewModel 已设置到 QML 上下文";
    
    // 创建并配置 CylinderTestViewModel
    qCDebug(bootstrap) << "创建 CylinderTestViewModel";
    auto cylinderTestViewModel = new CylinderTestViewModel(engine);
    
    // 自动注入依赖
    m_container->injectDependencies(std::shared_ptr<CylinderTestViewModel>(cylinderTestViewModel, [](CylinderTestViewModel*){}));
    qCDebug(bootstrap) << "CylinderTestViewModel 自动依赖注入完成";
    
    rootContext->setContextProperty("cylinderTestViewModel", cylinderTestViewModel);
    qCDebug(bootstrap) << "CylinderTestViewModel 已设置到 QML 上下文";
    
    // 创建并配置 CameraTestViewModel
    qCDebug(bootstrap) << "创建 CameraTestViewModel";
    auto cameraTestViewModel = new CameraTestViewModel(engine);
    
    // 自动注入依赖 (EventBus, StateStore)
    m_container->injectDependencies(std::shared_ptr<CameraTestViewModel>(cameraTestViewModel, [](CameraTestViewModel*){}));
    qCDebug(bootstrap) << "CameraTestViewModel 自动依赖注入完成";
    
    // 手动注入 CameraService
    if (auto cameraService = m_container->getService<CameraService>()) {
        cameraTestViewModel->setCameraService(cameraService.get());
        qCDebug(bootstrap) << "CameraService 已注入到 CameraTestViewModel";
    } else {
        qCWarning(bootstrap) << "CameraService 未找到，CameraTestViewModel 功能受限";
    }
    
    // 初始化
    cameraTestViewModel->initialize();
    
    // 注册VideoImageProvider到QML引擎
    engine->addImageProvider("videoframe", cameraTestViewModel->videoImageProvider());
    qCDebug(bootstrap) << "VideoImageProvider 已注册到 QML 引擎";
    
    rootContext->setContextProperty("cameraTestViewModel", cameraTestViewModel);
    qCDebug(bootstrap) << "CameraTestViewModel 已设置到 QML 上下文";

    // 创建第二个 CameraTestViewModel（用于双路并发显示）
    qCDebug(bootstrap) << "创建 CameraTestViewModel (第二实例)";
    auto cameraTestViewModel2 = new CameraTestViewModel(engine);
    // 自动注入依赖 (EventBus, StateStore)
    m_container->injectDependencies(std::shared_ptr<CameraTestViewModel>(cameraTestViewModel2, [](CameraTestViewModel*){}));
    qCDebug(bootstrap) << "CameraTestViewModel(2) 自动依赖注入完成";
    // 手动注入 CameraService（共享同一个服务实现）
    if (auto cameraService2 = m_container->getService<CameraService>()) {
        cameraTestViewModel2->setCameraService(cameraService2.get());
        qCDebug(bootstrap) << "CameraService 已注入到 CameraTestViewModel(2)";
    } else {
        qCWarning(bootstrap) << "CameraService 未找到，CameraTestViewModel(2) 功能受限";
    }
    // 初始化第二实例
    cameraTestViewModel2->initialize();
    // 为第二实例注册独立的 VideoImageProvider 名称
    engine->addImageProvider("videoframe2", cameraTestViewModel2->videoImageProvider());
    qCDebug(bootstrap) << "VideoImageProvider(2) 已注册到 QML 引擎";
    // 暴露到QML上下文
    rootContext->setContextProperty("cameraTestViewModel2", cameraTestViewModel2);
    qCDebug(bootstrap) << "CameraTestViewModel(2) 已设置到 QML 上下文";
    
    // 创建并配置 UdpTestViewModel
    qCDebug(bootstrap) << "创建 UdpTestViewModel";
    auto udpTestViewModel = new UdpTestViewModel(engine);
    if (auto comm = m_coreArchitecture->getCommandBus()) {
        Q_UNUSED(comm)
    }
    if (auto commSvc = m_container->getService<ICommunicationService>()) {
        if (auto impl = dynamic_cast<CommunicationService*>(commSvc.get())) {
            udpTestViewModel->setCommunicationService(impl);
        }
    }
    rootContext->setContextProperty("udpTestViewModel", udpTestViewModel);
    qCDebug(bootstrap) << "UdpTestViewModel 已设置到 QML 上下文";
    
    // 创建并配置 DeviceConfigTestViewModel
    qCDebug(bootstrap) << "创建 DeviceConfigTestViewModel";
    auto deviceConfigTestViewModel = new DeviceConfigTestViewModel(engine);
    
    // 自动注入依赖
    m_container->injectDependencies(std::shared_ptr<DeviceConfigTestViewModel>(deviceConfigTestViewModel, [](DeviceConfigTestViewModel*){}));
    qCDebug(bootstrap) << "DeviceConfigTestViewModel 自动依赖注入完成";
    
    // 连接配置保存信号，实现配置保存后自动重载所有 Service
    connect(deviceConfigTestViewModel, &DeviceConfigTestViewModel::configSaved,
            this, [this](bool success, const QString& message) {
        if (success) {
            qCInfo(bootstrap) << "配置保存成功，开始同步所有 Service 配置...";
            
            // 重载 MotorService 配置
            if (auto motorService = m_container->getService<MotorService>()) {
                if (motorService->reloadMotorConfigs()) {
                    qCDebug(bootstrap) << "  ✓ MotorService 配置已同步";
                } else {
                    qCWarning(bootstrap) << "  ✗ MotorService 配置同步失败";
                }
            }
            
            // 重载 CylinderService 配置
            if (auto cylinderService = m_container->getService<CylinderService>()) {
                if (cylinderService->reloadCylinderConfigs()) {
                    qCDebug(bootstrap) << "  ✓ CylinderService 配置已同步";
                } else {
                    qCWarning(bootstrap) << "  ✗ CylinderService 配置同步失败";
                }
            }
            
            // 重载 CameraService 配置
            if (auto cameraService = m_container->getService<CameraService>()) {
                cameraService->reloadCameraConfigs();
                qCDebug(bootstrap) << "  ✓ CameraService 配置已同步";
            }
            
            // 重载 JoystickService 配置
            if (auto joystickService = m_container->getService<JoystickService>()) {
                if (joystickService->reloadMappingConfig()) {
                    qCDebug(bootstrap) << "  ✓ JoystickService 配置已同步";
                } else {
                    qCWarning(bootstrap) << "  ✗ JoystickService 配置同步失败";
                }
            }
            
            // 重载 CommunicationService 配置
            if (auto commService = m_container->getService<CommunicationService>()) {
                if (commService->reloadCommunicationConfigs()) {
                    qCDebug(bootstrap) << "  ✓ CommunicationService 配置已同步";
                }
            }
            
            // 重载 LogService 配置
            if (auto logService = m_container->getService<LogService>()) {
                if (logService->reloadLogConfigs()) {
                    qCDebug(bootstrap) << "  ✓ LogService 配置已同步";
                }
            }

            // 重载 UserService 配置
            if (auto userService = m_container->getService<UserService>()) {
                if (userService->reloadUserConfigs()) {
                    qCDebug(bootstrap) << "  ✓ UserService 配置已同步";
                }
            }
            
            qCInfo(bootstrap) << "所有 Service 配置同步完成";
        } else {
            qCWarning(bootstrap) << "配置保存失败:" << message;
        }
    });
    qCDebug(bootstrap) << "已连接配置保存信号，实现自动同步";
    
    rootContext->setContextProperty("deviceConfigTestViewModel", deviceConfigTestViewModel);
    qCDebug(bootstrap) << "DeviceConfigTestViewModel 已设置到 QML 上下文";
    
    // 创建并配置 LoginViewModel
    qCDebug(bootstrap) << "创建 LoginViewModel";
    auto loginViewModel = new LoginViewModel(engine);
    
    // 自动注入依赖
    m_container->injectDependencies(std::shared_ptr<LoginViewModel>(loginViewModel, [](LoginViewModel*){}));
    qCDebug(bootstrap) << "LoginViewModel 自动依赖注入完成";
    
    rootContext->setContextProperty("loginViewModel", loginViewModel);
    qCDebug(bootstrap) << "LoginViewModel 已设置到 QML 上下文";
    
    // 创建并配置 UserManagementViewModel
    qCDebug(bootstrap) << "创建 UserManagementViewModel";
    auto userManagementViewModel = new UserManagementViewModel(engine);
    
    // 自动注入依赖
    m_container->injectDependencies(std::shared_ptr<UserManagementViewModel>(userManagementViewModel, [](UserManagementViewModel*){}));
    qCDebug(bootstrap) << "UserManagementViewModel 自动依赖注入完成";
    
    rootContext->setContextProperty("userManagementViewModel", userManagementViewModel);
    qCDebug(bootstrap) << "UserManagementViewModel 已设置到 QML 上下文";
    
    // 创建并配置 LogViewModel
    qCDebug(bootstrap) << "创建 LogViewModel";
    auto logViewModel = new LogViewModel(engine);
    
    // 自动注入依赖
    m_container->injectDependencies(std::shared_ptr<LogViewModel>(logViewModel, [](LogViewModel*){}));
    qCDebug(bootstrap) << "LogViewModel 自动依赖注入完成";
    
    rootContext->setContextProperty("logViewModel", logViewModel);
    qCDebug(bootstrap) << "LogViewModel 已设置到 QML 上下文";
    
    // 创建并配置 JoystickViewModel
    qCDebug(bootstrap) << "创建 JoystickViewModel";
    auto joystickViewModel = new JoystickViewModel(engine);
    
    // 自动注入依赖
    m_container->injectDependencies(std::shared_ptr<JoystickViewModel>(joystickViewModel, [](JoystickViewModel*){}));
    qCDebug(bootstrap) << "JoystickViewModel 自动依赖注入完成";
    
    rootContext->setContextProperty("joystickViewModel", joystickViewModel);
    qCDebug(bootstrap) << "JoystickViewModel 已设置到 QML 上下文";
    
    // 创建 ThreeDViewModel（3D视图）
    qCDebug(bootstrap) << "创建 ThreeDViewModel";
    auto threeDViewModel = new ThreeDViewModel(engine);
    
    // 自动注入依赖
    m_container->injectDependencies(std::shared_ptr<ThreeDViewModel>(threeDViewModel, [](ThreeDViewModel*){}));
    qCDebug(bootstrap) << "ThreeDViewModel 自动依赖注入完成";
    
    // 注册ThreeDSceneAdapter到QML
    rootContext->setContextProperty("threeDViewModel", threeDViewModel);
    rootContext->setContextProperty("threeDSceneAdapter", threeDViewModel->sceneAdapter());
    qCDebug(bootstrap) << "ThreeDViewModel 已设置到 QML 上下文";
    
    // 创建 AutoModeViewModel（自动模式流程控制）
    qCDebug(bootstrap) << "创建 AutoModeViewModel";
    auto autoModeViewModel = new AutoModeViewModel(engine);
    
    // 注入依赖的ViewModel
    autoModeViewModel->setMotorViewModel(motorTestViewModel);
    autoModeViewModel->setCylinderViewModel(cylinderTestViewModel);
    autoModeViewModel->setPrimaryCameraViewModel(cameraTestViewModel);
    autoModeViewModel->setSecondaryCameraViewModel(cameraTestViewModel2);
    qCDebug(bootstrap) << "AutoModeViewModel 依赖ViewModel注入完成";
    
    // 自动注入核心架构依赖（StateStore, EventBus）
    m_container->injectDependencies(std::shared_ptr<AutoModeViewModel>(autoModeViewModel, [](AutoModeViewModel*){}));
    qCDebug(bootstrap) << "AutoModeViewModel 自动依赖注入完成";
    
    rootContext->setContextProperty("autoModeViewModel", autoModeViewModel);
    qCDebug(bootstrap) << "AutoModeViewModel 已设置到 QML 上下文";
    
    // 创建 OperationViewModel（操作界面门面）
    qCDebug(bootstrap) << "创建 OperationViewModel";
    auto operationViewModel = new OperationViewModel(engine);
    operationViewModel->setPrimaryCameraViewModel(cameraTestViewModel);
    operationViewModel->setSecondaryCameraViewModel(cameraTestViewModel2);
    operationViewModel->setMotorViewModel(motorTestViewModel);
    operationViewModel->setCylinderViewModel(cylinderTestViewModel);
    operationViewModel->setJoystickViewModel(joystickViewModel);
    operationViewModel->setThreeDViewModel(threeDViewModel);
    
    // 注入StateStore依赖（用于模式切换同步）
    if (m_coreArchitecture && m_coreArchitecture->getStateStore()) {
        operationViewModel->setStateStore(m_coreArchitecture->getStateStore().get());
        qCDebug(bootstrap) << "OperationViewModel StateStore依赖注入完成";
    }
    
    rootContext->setContextProperty("operationViewModel", operationViewModel);
    qCDebug(bootstrap) << "OperationViewModel 已设置到 QML 上下文";
    
    // 创建并配置 SystemStateViewModel（统一状态展示）
    qCDebug(bootstrap) << "创建 SystemStateViewModel";
    auto systemStateViewModel = new SystemStateViewModel(engine);

    m_container->injectDependencies(std::shared_ptr<SystemStateViewModel>(systemStateViewModel, [](SystemStateViewModel*){}));
    rootContext->setContextProperty("systemStateViewModel", systemStateViewModel);
    qCDebug(bootstrap) << "SystemStateViewModel 已设置到 QML 上下文";


    // 设置权限管理器到QML上下文
    if (m_permissionManager) {
        rootContext->setContextProperty("permissionManager", m_permissionManager.get());
        qCDebug(bootstrap) << "PermissionManager 已设置到 QML 上下文";
    }
    
    qCDebug(bootstrap) << "QML上下文属性设置完成";
}

bool ApplicationBootstrap::validateInitialization()
{
    qCDebug(bootstrap) << "验证初始化结果";
    
    // 验证核心架构
    if (!m_coreArchitecture || !m_coreArchitecture->isInitialized()) {
        qCCritical(bootstrap) << "核心架构未正确初始化";
        return false;
    }
    
    // 验证服务容器
    if (!m_container) {
        qCCritical(bootstrap) << "服务容器未创建";
        return false;
    }
    
    // 验证核心服务
    auto stateStore = m_container->getService<IStateStore>();
    auto commandBus = m_container->getService<ICommandBus>();
    auto eventBus = m_container->getService<IEventBus>();
    auto queryBus = m_container->getService<IQueryBus>();
    
    if (!stateStore || !commandBus || !eventBus || !queryBus) {
        qCCritical(bootstrap) << "核心服务验证失败";
        return false;
    }
    
    // 验证应用层管理器
    if (!m_configManager || !m_logManager || !m_errorManager || !m_securityManager) {
        qCCritical(bootstrap) << "应用层管理器验证失败";
        return false;
    }
    
    // 验证管理器是否已初始化
    // LogManager是单例，可能在其他地方已初始化，这里只检查关键管理器
    if (!m_errorManager->isInitialized() || !m_securityManager->isInitialized()) {
        qCCritical(bootstrap) << "应用层管理器未正确初始化";
        return false;
    }
    
    qCDebug(bootstrap) << "初始化验证通过";
    return true;
}

void ApplicationBootstrap::setupApplicationProperties()
{
    QApplication* app = qobject_cast<QApplication*>(QCoreApplication::instance());
    if (!app) {
        qCCritical(bootstrap) << "无法获取QApplication实例";
        return;
    }
    
    // 设置应用程序信息
    app->setApplicationName("RemoteControlSystem_V2");
    app->setApplicationVersion("2.0.0");
    app->setOrganizationName("RCS Development Team");
    app->setOrganizationDomain("rcs.example.com");
    
    // 设置高DPI支持
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    
    qCInfo(bootstrap) << "应用程序属性设置完成";
}

void ApplicationBootstrap::configureLogging()
{
    // 设置日志过滤规则（按构建类型）
#ifdef QT_DEBUG
    QLoggingCategory::setFilterRules(
        "RCS.*.debug=true\n"
        "RCS.*.info=true\n"
        "RCS.*.warning=true\n"
        "RCS.*.critical=true"
    );
#else
    QLoggingCategory::setFilterRules(
        "RCS.*.debug=false\n"
        "RCS.*.info=false\n"
        "RCS.*.warning=true\n"
        "RCS.*.critical=true"
    );
#endif
    
    qCInfo(bootstrap) << "日志系统配置完成";
}

void ApplicationBootstrap::printSystemInfo()
{
    QApplication* app = qobject_cast<QApplication*>(QCoreApplication::instance());
    if (!app) {
        qCCritical(bootstrap) << "无法获取QApplication实例";
        return;
    }

    // 摘要一行
    qCInfo(bootstrap) << "RCS V2 启动" 
                      << "name=" << app->applicationName()
                      << "ver=" << app->applicationVersion()
                      << "qt=" << QT_VERSION_STR
                      << "cwd=" << QDir::currentPath();

#ifdef QT_DEBUG
    // 可选详细信息（Debug下按需开启）
    bool verboseSys = false;
    if (verboseSys) {
        qCDebug(bootstrap) << "=== 系统信息(详细) ===";
        qCDebug(bootstrap) << "应用名称:" << app->applicationName();
        qCDebug(bootstrap) << "应用版本:" << app->applicationVersion();
        qCDebug(bootstrap) << "Qt版本:" << QT_VERSION_STR;
        qCDebug(bootstrap) << "编译日期:" << __DATE__ << __TIME__;
        qCDebug(bootstrap) << "工作目录:" << QDir::currentPath();
        qCDebug(bootstrap) << "数据目录:" << QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    }
#endif
}

} // namespace RCS
