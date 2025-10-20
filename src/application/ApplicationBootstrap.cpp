#include "ApplicationBootstrap.h"
#include "../core/CoreArchitecture.h"
#include "../common/types/CoreTypes.h"
#include "config/ConfigurationManager.h"
#include "log/LogManager.h"
#include "error/ErrorManager.h"
#include "security/SecurityManager.h"
#include <QDebug>
#include <QLoggingCategory>
#include <QQmlContext>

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
        // 1. 注册Qt元类型
        registerMetaTypes();
        
        // 2. 配置应用层管理器
        if (!configureApplicationManagers()) {
            qCCritical(bootstrap) << "应用层管理器配置失败";
            return false;
        }
        
        // 3. 配置核心架构
        if (!configureCoreArchitecture()) {
            qCCritical(bootstrap) << "核心架构配置失败";
            return false;
        }
        
        // 4. 配置基础服务
        if (!configureBaseServices()) {
            qCCritical(bootstrap) << "基础服务配置失败";
            return false;
        }
        
        // 5. 验证初始化结果
        if (!validateInitialization()) {
            qCCritical(bootstrap) << "初始化验证失败";
            return false;
        }
        
        m_isInitialized = true;
        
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
    
    // 运行自检测试
    if (!m_coreArchitecture->runSelfTest()) {
        qCCritical(bootstrap) << "核心架构自检失败";
        return false;
    }
    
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
            ErrorManagerConfig errorConfig;
            errorConfig.enableAutoRecovery = true;
            errorConfig.enableErrorLogging = true;
            errorConfig.enableCircuitBreaker = true;
            
            if (!m_errorManager->initialize(errorConfig)) {
                qCCritical(bootstrap) << "错误管理器初始化失败";
                return false;
            }
            qCDebug(bootstrap) << "错误管理器初始化完成";
        }
        
        // 4. 初始化安全管理器
        if (m_securityManager) {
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
    
    // TODO: 在Phase 3中实现基础服务配置
    // 这里暂时只是占位符
    
    qCDebug(bootstrap) << "基础服务配置完成";
    return true;
}

void ApplicationBootstrap::registerQmlTypes()
{
    qCDebug(bootstrap) << "注册QML类型";
    
    // TODO: 在Phase 5中注册ViewModel类型到QML
    // 例如:
    // qmlRegisterType<CameraViewModel>("RCS", 1, 0, "CameraViewModel");
    // qmlRegisterType<MotorViewModel>("RCS", 1, 0, "MotorViewModel");
    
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
    
    // TODO: 在Phase 5中设置ViewModel实例
    // auto cameraViewModel = createCameraViewModel();
    // rootContext->setContextProperty("cameraViewModel", cameraViewModel);
    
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

} // namespace RCS
