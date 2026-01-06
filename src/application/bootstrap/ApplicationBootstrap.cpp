#include "ApplicationBootstrap.h"
#include "../../core/CoreArchitecture.h"
#include "../config/ConfigurationManager.h"
#include "../log/LogManager.h"
#include "../error/ErrorManager.h"
#include "../error/ErrorCode.h"
#include "../security/PermissionManager.h"
#include "../lifecycle/ServiceLifecycleManager.h"
#include "../../viewmodels/factory/ViewModelFactory.h"
#include "../../viewmodels/auth/LoginViewModel.h"
#include "../../viewmodels/root/RootViewModel.h"
#include "../../services/user/UserService.h"
#include "../../infrastructure/database/UserRepository.h"
#include "../../infrastructure/serialport/SerialPortManager.h"
#include "../../infrastructure/serialport/MessageProtocol.h"
#include "../../infrastructure/udp/UdpManager.h"
#include <QApplication>
#include <QLoggingCategory>
#include <QDir>
#include <QStandardPaths>
#include <QQmlContext>
#include <QHostAddress>
#include <QAbstractSocket>

Q_LOGGING_CATEGORY(bootstrap, "RCS.Bootstrap")

namespace RCS {

ApplicationBootstrap::ApplicationBootstrap(QObject* parent)
    : QObject(parent)
    , m_logManager(nullptr)
    , m_errorManager(nullptr)
    , m_loginViewModel(nullptr)
    , m_rootViewModel(nullptr)
    , m_qmlEngine(nullptr)
    , m_isInitialized(false)
    , m_isUserLoggedIn(false)
{
    qCInfo(bootstrap) << "========== 创建应用程序启动器 ==========";
    
    // 创建核心组件
    m_container = std::make_unique<ServiceContainer>();
    m_coreArchitecture = std::make_unique<CoreArchitecture>();
    m_configManager = std::make_unique<ConfigurationManager>();
    
    qCInfo(bootstrap) << "核心组件创建完成";
}

ApplicationBootstrap::~ApplicationBootstrap()
{
    qCInfo(bootstrap) << "========== 销毁应用程序启动器 ==========";
    shutdown();
}

// ========================================================================
// 阶段1: 应用初始化（核心服务）
// ========================================================================

bool ApplicationBootstrap::initialize()
{
    if (m_isInitialized) {
        qCWarning(bootstrap) << "应用程序已经初始化";
        return true;
    }
    
    qCInfo(bootstrap) << "========== 开始初始化应用程序 ==========";
    
    try {
        emit startupProgress(1, 8, "设置应用程序属性");
        setupApplicationProperties();
        
        emit startupProgress(2, 8, "配置日志系统");
        configureLogging();
        
        emit startupProgress(3, 8, "注册Qt元类型");
        registerMetaTypes();
        
        emit startupProgress(4, 8, "注册QML类型");
        registerQmlTypes();
        
        emit startupProgress(5, 8, "打印系统信息");
        printSystemInfo();
        
        emit startupProgress(6, 8, "配置核心架构");
        if (!configureCoreArchitecture()) {
            qCCritical(bootstrap) << "核心架构配置失败";
            return false;
        }
        
        emit startupProgress(7, 8, "配置应用层管理器");
        if (!configureApplicationManagers()) {
            qCCritical(bootstrap) << "应用层管理器配置失败";
            return false;
        }
        
        emit startupProgress(8, 8, "配置用户管理服务");
        if (!configureUserManagement()) {
            qCCritical(bootstrap) << "用户管理服务配置失败";
            return false;
        }
        
        // 验证初始化结果
        if (!validateInitialization()) {
            qCCritical(bootstrap) << "初始化验证失败";
            return false;
        }
        
        m_isInitialized = true;
        
        // 记录系统日志
        if (m_logManager) {
            m_logManager->writeLog(LogLevel::Info, LogCategory::System,
                                  "远程控制系统V2启动成功",
                                  QString("版本: 2.0.0, Qt: %1").arg(QT_VERSION_STR));
        }
        
        qCInfo(bootstrap) << "========== 应用程序初始化完成 ==========";
        emit initialized();
        
        return true;
        
    } catch (const std::exception& e) {
        qCCritical(bootstrap) << "初始化异常:" << e.what();
        emit error(QString("初始化异常: %1").arg(e.what()));
        return false;
    }
}

void ApplicationBootstrap::configureQmlEngine(QQmlApplicationEngine* engine)
{
    if (!engine) {
        qCWarning(bootstrap) << "QML引擎为空";
        return;
    }
    
    qCInfo(bootstrap) << "========== 配置QML引擎（登录前） ==========";
    
    m_qmlEngine = engine;
    
    // 1. 设置基础上下文属性
    setupBasicQmlContext(engine);
    
    // 2. 创建 RootViewModel
    qCInfo(bootstrap) << "创建 RootViewModel";
    m_rootViewModel = new RootViewModel(engine);
    m_rootViewModel->initialize();
    
    // 注册到QML上下文
    engine->rootContext()->setContextProperty("rootViewModel", m_rootViewModel);
    qCInfo(bootstrap) << "✓ RootViewModel 已注册到 QML 上下文";
    
    // 3. 创建LoginViewModel
    qCInfo(bootstrap) << "创建 LoginViewModel";
    m_loginViewModel = new LoginViewModel(engine);
    
    // 注入依赖
    m_container->injectDependencies(std::shared_ptr<LoginViewModel>(m_loginViewModel, [](LoginViewModel*){}));
    
    // 注册到QML上下文
    engine->rootContext()->setContextProperty("loginViewModel", m_loginViewModel);
    qCInfo(bootstrap) << "✓ LoginViewModel 已注册到 QML 上下文";
    
    // 4. 订阅登录/登出事件
    subscribeToAuthEvents();
    
    qCInfo(bootstrap) << "========== QML引擎配置完成 ==========";
}

void ApplicationBootstrap::shutdown()
{
    if (!m_isInitialized) {
        return;
    }
    
    qCInfo(bootstrap) << "========== 开始关闭应用程序 ==========";
    
    try {
        // 记录系统日志
        if (m_logManager) {
            m_logManager->writeLog(LogLevel::Info, LogCategory::System,
                                  "远程控制系统V2正常关闭");
        }
        
        // 1. 如果用户已登录，先执行登出流程
        if (m_isUserLoggedIn) {
            onUserLoggedOut();
        }
        
        // 2. 关闭应用层管理器
        if (m_errorManager) {
            m_errorManager->shutdown();
        }
        
        if (m_logManager) {
            m_logManager->shutdown();
        }
        
        // 3. 关闭核心架构
        if (m_coreArchitecture) {
            m_coreArchitecture->shutdown();
        }
        
        m_isInitialized = false;
        
        qCInfo(bootstrap) << "========== 应用程序已关闭 ==========";
        emit shutdownSignal();
        
    } catch (const std::exception& e) {
        qCWarning(bootstrap) << "关闭异常:" << e.what();
    }
}

// ========================================================================
// 阶段2: 用户登录后的启动流程
// ========================================================================

void ApplicationBootstrap::onUserLoggedIn(const UserInfo& userInfo)
{
    qCInfo(bootstrap) << "========== 用户登录成功，开始启动业务服务 ==========";
    qCInfo(bootstrap) << "用户:" << userInfo.username;
    qCInfo(bootstrap) << "角色:" << static_cast<int>(userInfo.role);
    qCInfo(bootstrap) << "权限:" << static_cast<int>(userInfo.permissions);
    
    try {
        // 0. 设置当前用户到权限管理器
        if (m_permissionManager) {
            m_permissionManager->setCurrentUser(userInfo);
            qCInfo(bootstrap) << "✓ 当前用户已设置到 PermissionManager";
        }
        
        // 1. 创建生命周期管理器（如果还未创建）
        if (!m_serviceLifecycleManager || !m_viewModelFactory) {
            createLifecycleManagers();
        }
        
        // 2. 启动业务服务
        qCInfo(bootstrap) << "步骤1: 启动业务服务";
        emit startupProgress(1, 3, "启动业务服务");
        
        if (!m_serviceLifecycleManager->startBusinessServices(userInfo.role, userInfo.permissions)) {
            qCWarning(bootstrap) << "部分业务服务启动失败";
            // 不中断流程，继续创建ViewModel
        }
        
        // 3. 创建角色对应的ViewModel
        qCInfo(bootstrap) << "步骤2: 创建角色ViewModel";
        emit startupProgress(2, 3, "创建界面组件");
        
        if (!m_viewModelFactory->createViewModelsForRole(userInfo.role, m_qmlEngine)) {
            qCCritical(bootstrap) << "创建ViewModel失败";
            emit error("创建界面组件失败");
            return;
        }
        
        // 4. 标记用户已登录
        m_isUserLoggedIn = true;
        
        // 5. 通过 RootViewModel 通知 View 层切换界面
        qCInfo(bootstrap) << "步骤3: 通知 RootViewModel 切换界面";
        emit startupProgress(3, 3, "准备就绪");
        
        // 通过 ViewModel 通知 View
        if (m_rootViewModel) {
            m_rootViewModel->handleRoleViewModelsReady(userInfo.username, userInfo.role);
        }
        
        // 记录系统日志
        if (m_logManager) {
            m_logManager->writeLog(LogLevel::Info, LogCategory::System,
                                  QString("用户 %1 登录成功").arg(userInfo.username),
                                  QString("角色: %1").arg(static_cast<int>(userInfo.role)));
        }
        
        qCInfo(bootstrap) << "========== 业务服务启动完成 ==========";
        
    } catch (const std::exception& e) {
        qCCritical(bootstrap) << "登录后启动流程异常:" << e.what();
        emit error(QString("启动业务服务失败: %1").arg(e.what()));
    }
}

void ApplicationBootstrap::onUserLoggedOut()
{
    qCInfo(bootstrap) << "========== 用户登出，清理业务服务 ==========";
    
    try {
        // 0. 标记用户已登出（防止后续错误通知显示）
        m_isUserLoggedIn = false;
        
        // 1. 先通过 RootViewModel 通知 View 层返回登录界面
        // 这样用户就看不到后续服务停止时可能产生的错误提示
        if (m_rootViewModel) {
            m_rootViewModel->handleUserLoggedOut();
        }
        
        // 2. 清除当前用户
        if (m_permissionManager) {
            m_permissionManager->clearCurrentUser();
            qCInfo(bootstrap) << "✓ 当前用户已从 PermissionManager 清除";
        }
        
        // 3. 处理待处理的事件，确保 QML 视图切换完成
        // 多次处理事件以确保所有延迟操作都完成
        for (int i = 0; i < 3; ++i) {
            QCoreApplication::processEvents();
        }
        
        // 4. 清理所有ViewModel（在停止服务之前，避免ViewModel访问已停止的服务）
        // cleanupViewModels 内部会先将 QML 上下文属性设置为 nullptr
        if (m_viewModelFactory) {
            qCInfo(bootstrap) << "清理所有ViewModel";
            m_viewModelFactory->cleanupViewModels();
        }
        
        // 5. 停止所有业务服务（最后执行，此时界面已切换到登录页）
        if (m_serviceLifecycleManager) {
            qCInfo(bootstrap) << "停止所有业务服务";
            m_serviceLifecycleManager->stopBusinessServices();
        }
        
        // 记录系统日志
        if (m_logManager) {
            m_logManager->writeLog(LogLevel::Info, LogCategory::System, "用户登出");
        }
        
        qCInfo(bootstrap) << "========== 业务服务清理完成 ==========";
        
    } catch (const std::exception& e) {
        qCWarning(bootstrap) << "登出清理异常:" << e.what();
    }
}

// ========================================================================
// 阶段1: 初始化辅助函数
// ========================================================================

void ApplicationBootstrap::setupApplicationProperties()
{
    QApplication* app = qobject_cast<QApplication*>(QCoreApplication::instance());
    if (!app) {
        qCCritical(bootstrap) << "无法获取QApplication实例";
        return;
    }
    
    app->setApplicationName("RemoteControlSystem_V2");
    app->setApplicationVersion("2.0.0");
    app->setOrganizationName("RCS Development Team");
    app->setOrganizationDomain("rcs.example.com");
    
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    
    qCInfo(bootstrap) << "✓ 应用程序属性设置完成";
}

void ApplicationBootstrap::configureLogging()
{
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
    
    qCInfo(bootstrap) << "✓ 日志系统配置完成";
}

void ApplicationBootstrap::printSystemInfo()
{
    QApplication* app = qobject_cast<QApplication*>(QCoreApplication::instance());
    if (!app) {
        return;
    }
    
    qCInfo(bootstrap) << "RCS V2 启动" 
                      << "name=" << app->applicationName()
                      << "ver=" << app->applicationVersion()
                      << "qt=" << QT_VERSION_STR
                      << "cwd=" << QDir::currentPath();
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
    qRegisterMetaType<SystemConfig>("SystemConfig");
    qRegisterMetaType<UIState>("UIState");
    qRegisterMetaType<Scene3DState>("Scene3DState");
    qRegisterMetaType<SystemError>("SystemError");
    
    // 注册用户相关类型
    qRegisterMetaType<RCS::UserRole>("UserRole");
    qRegisterMetaType<RCS::UserRole>("RCS::UserRole");
    qRegisterMetaType<RCS::UserInfo>("UserInfo");
    qRegisterMetaType<RCS::UserInfo>("RCS::UserInfo");
    
    // 注册通信相关类型（用于跨线程信号槽）
    qRegisterMetaType<RCS::SerialPortConfig>("SerialPortConfig");
    qRegisterMetaType<RCS::SerialPortConfig>("RCS::SerialPortConfig");
    qRegisterMetaType<RCS::UdpConfig>("UdpConfig");
    qRegisterMetaType<RCS::UdpConfig>("RCS::UdpConfig");
    qRegisterMetaType<RCS::ConnectionState>("RCS::ConnectionState");
    qRegisterMetaType<RCS::CommunicationType>("CommunicationType");
    qRegisterMetaType<RCS::CommunicationType>("RCS::CommunicationType");
    
    // 注册Qt网络相关类型（用于UDP跨线程信号槽）
    qRegisterMetaType<QHostAddress>("QHostAddress");
    qRegisterMetaType<QAbstractSocket::SocketError>("QAbstractSocket::SocketError");
    
    // 注册协议相关类型（用于串口数据跨线程传递）
    qRegisterMetaType<RCS::CommunicationMessage>("CommunicationMessage");
    qRegisterMetaType<RCS::CommunicationMessage>("RCS::CommunicationMessage");
    qRegisterMetaType<RCS::ProtocolDataUnit>("ProtocolDataUnit");
    qRegisterMetaType<RCS::ProtocolDataUnit>("RCS::ProtocolDataUnit");
    qRegisterMetaType<QList<RCS::ProtocolDataUnit>>("QList<ProtocolDataUnit>");
    qRegisterMetaType<QList<RCS::ProtocolDataUnit>>("QList<RCS::ProtocolDataUnit>");
    
    qCInfo(bootstrap) << "✓ Qt元类型注册完成";
}

void ApplicationBootstrap::registerQmlTypes()
{
    qCDebug(bootstrap) << "注册QML类型";
    
    // 只注册登录相关的ViewModel
    qmlRegisterType<RCS::LoginViewModel>("RCS", 1, 0, "LoginViewModel");
    
    // 其他ViewModel将在登录后由ViewModelFactory创建并注册到上下文
    
    qCInfo(bootstrap) << "✓ QML类型注册完成";
}

bool ApplicationBootstrap::configureCoreArchitecture()
{
    qCDebug(bootstrap) << "配置核心架构";
    
    if (!m_coreArchitecture->initialize()) {
        qCCritical(bootstrap) << "核心架构初始化失败";
        return false;
    }
    
#ifdef QT_DEBUG
    if (!m_coreArchitecture->runSelfTest()) {
        qCCritical(bootstrap) << "核心架构自检失败";
        return false;
    }
#endif
    
    // 注册EventBus到容器
    auto eventBus = m_coreArchitecture->getEventBus();
    if (eventBus) {
        m_container->registerService(eventBus);
        qCDebug(bootstrap) << "✓ EventBus 已注册到容器";
    } else {
        qCCritical(bootstrap) << "EventBus 获取失败";
        return false;
    }
    
    qCInfo(bootstrap) << "✓ 核心架构配置完成";
    return true;
}

bool ApplicationBootstrap::configureApplicationManagers()
{
    qCDebug(bootstrap) << "配置应用层管理器";
    
    try {
        // 1. 初始化配置管理器
        if (!m_configManager->initialize("config/device_config.json")) {
            qCCritical(bootstrap) << "配置管理器初始化失败";
            return false;
        }
        qCDebug(bootstrap) << "✓ ConfigurationManager 初始化完成";
        
        // 2. 从配置读取日志路径
        QString logsPath;
        QJsonObject config = m_configManager->getDeviceConfig();
        if (config.contains("paths") && config["paths"].isObject()) {
            QJsonObject paths = config["paths"].toObject();
            if (paths.contains("logs") && !paths["logs"].toString().isEmpty()) {
                logsPath = paths["logs"].toString();
                qCDebug(bootstrap) << "从配置读取日志路径:" << logsPath;
            }
        }
        
        // 如果配置中没有路径或为空，使用默认路径
        if (logsPath.isEmpty()) {
            QString appDataPath = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
            logsPath = QDir(appDataPath).filePath("logs");
            qCDebug(bootstrap) << "使用默认日志路径:" << logsPath;
        }
        
        // 3. 创建并初始化日志管理器
        auto logManager = std::make_unique<LogManager>();
        m_logManager = logManager.get();
        
        // 配置日志管理器
        LogConfig logConfig;
        logConfig.logFilePath = QDir(logsPath).filePath("app.log");
        logConfig.targets = LogTarget::File;
        logConfig.minLevel = LogLevel::Debug;
        
        if (!m_logManager->initialize(logConfig)) {
            qCCritical(bootstrap) << "日志管理器初始化失败";
            return false;
        }
        qCDebug(bootstrap) << "✓ LogManager 初始化完成，日志路径:" << logConfig.logFilePath;
        
        // 注入EventBus到LogManager
        auto eventBus = m_coreArchitecture->getEventBus();
        if (eventBus) {
            m_logManager->setEventBus(eventBus.get());
        }
        
        // 3. 创建并初始化错误管理器
        auto errorManager = std::make_unique<ErrorManager>();
        m_errorManager = errorManager.get();
        
        ErrorManagerConfig errorConfig;
        errorConfig.enableErrorLogging = true;
        errorConfig.maxErrorHistory = 100;
        
        if (!m_errorManager->initialize(errorConfig)) {
            qCCritical(bootstrap) << "错误管理器初始化失败";
            return false;
        }
        qCDebug(bootstrap) << "✓ ErrorManager 初始化完成";
        
        // 注入依赖
        m_errorManager->setLogManager(m_logManager);
        
        // 4. 注册到服务容器
        m_container->registerService(std::shared_ptr<ConfigurationManager>(m_configManager.get(), [](ConfigurationManager*){}));
        m_container->registerService(std::shared_ptr<LogManager>(std::move(logManager)));
        m_container->registerService(std::shared_ptr<ErrorManager>(std::move(errorManager)));
        
        qCInfo(bootstrap) << "✓ 应用层管理器配置完成";
        return true;
        
    } catch (const std::exception& e) {
        qCCritical(bootstrap) << "应用层管理器配置异常:" << e.what();
        return false;
    }
}

bool ApplicationBootstrap::configureUserManagement()
{
    qCDebug(bootstrap) << "配置用户管理服务";
    
    try {
        // 1. 从配置读取数据库路径
        QString databasePath;
        QJsonObject config = m_configManager->getDeviceConfig();
        if (config.contains("paths") && config["paths"].isObject()) {
            QJsonObject paths = config["paths"].toObject();
            if (paths.contains("database") && !paths["database"].toString().isEmpty()) {
                databasePath = paths["database"].toString();
                qCDebug(bootstrap) << "从配置读取数据库路径:" << databasePath;
            }
        }
        
        // 如果配置中没有路径或为空，使用默认路径
        if (databasePath.isEmpty()) {
            QString dataLocation = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
            if (dataLocation.isEmpty()) {
                dataLocation = QCoreApplication::applicationDirPath() + "/data";
            }
            databasePath = dataLocation + "/users.db";
            qCDebug(bootstrap) << "使用默认数据库路径:" << databasePath;
        }
        
        // 确保数据库目录存在
        QFileInfo dbFileInfo(databasePath);
        QDir dbDir = dbFileInfo.dir();
        if (!dbDir.exists()) {
            if (!dbDir.mkpath(".")) {
                qCCritical(bootstrap) << "无法创建数据库目录:" << dbDir.absolutePath();
                return false;
            }
            qCDebug(bootstrap) << "数据库目录已创建:" << dbDir.absolutePath();
        }
        
        // 2. 创建并初始化UserRepository
        m_userRepository = std::make_unique<UserRepository>(this);
        
        if (!m_userRepository->initialize(databasePath)) {
            qCCritical(bootstrap) << "UserRepository 初始化失败";
            return false;
        }
        qCDebug(bootstrap) << "✓ UserRepository 初始化完成，数据库:" << databasePath;
        
        // 2. 创建UserService
        m_userService = std::make_unique<UserService>(this);
        m_userService->setUserRepository(m_userRepository.get());
        
        // 注册到容器
        auto userServiceShared = std::shared_ptr<UserService>(m_userService.get(), [](UserService*){});
        m_container->registerService(userServiceShared);
        
        // 注入依赖
        m_container->injectDependencies(userServiceShared);
        
        // 初始化
        if (!m_userService->initialize()) {
            qCCritical(bootstrap) << "UserService 初始化失败";
            return false;
        }
        qCDebug(bootstrap) << "✓ UserService 初始化完成";
        
        // 3. 创建PermissionManager
        m_permissionManager = std::make_unique<PermissionManager>(this);
        m_permissionManager->setUserService(m_userService.get());
        
        if (!m_permissionManager->initialize()) {
            qCCritical(bootstrap) << "PermissionManager 初始化失败";
            return false;
        }
        qCDebug(bootstrap) << "✓ PermissionManager 初始化完成";
        
        // 注册到容器
        m_container->registerService(std::shared_ptr<PermissionManager>(m_permissionManager.get(), [](PermissionManager*){}));
        
        qCInfo(bootstrap) << "✓ 用户管理服务配置完成";
        return true;
        
    } catch (const std::exception& e) {
        qCCritical(bootstrap) << "用户管理服务配置异常:" << e.what();
        return false;
    }
}

bool ApplicationBootstrap::validateInitialization()
{
    qCDebug(bootstrap) << "验证初始化结果";
    
    if (!m_coreArchitecture || !m_coreArchitecture->isInitialized()) {
        qCCritical(bootstrap) << "核心架构未正确初始化";
        return false;
    }
    
    if (!m_container) {
        qCCritical(bootstrap) << "服务容器未创建";
        return false;
    }
    
    if (!m_configManager || !m_logManager || !m_errorManager) {
        qCCritical(bootstrap) << "应用层管理器验证失败";
        return false;
    }
    
    if (!m_userService || !m_permissionManager) {
        qCCritical(bootstrap) << "用户管理服务验证失败";
        return false;
    }
    
    qCInfo(bootstrap) << "✓ 初始化验证通过";
    return true;
}

// ========================================================================
// 阶段2: 登录后启动辅助函数
// ========================================================================

void ApplicationBootstrap::createLifecycleManagers()
{
    qCInfo(bootstrap) << "创建生命周期管理器";
    
    // 1. 创建ServiceLifecycleManager
    m_serviceLifecycleManager = std::make_unique<ServiceLifecycleManager>(
        m_container.get(),
        m_permissionManager.get(),
        this
    );
    qCDebug(bootstrap) << "✓ ServiceLifecycleManager 创建完成";
    
    // 2. 创建ViewModelFactory
    m_viewModelFactory = std::make_unique<ViewModelFactory>(
        m_container.get(),
        this
    );
    qCDebug(bootstrap) << "✓ ViewModelFactory 创建完成";
}

void ApplicationBootstrap::setupBasicQmlContext(QQmlApplicationEngine* engine)
{
    qCDebug(bootstrap) << "设置基础QML上下文属性";
    
    auto rootContext = engine->rootContext();
    
    // 应用信息
    rootContext->setContextProperty("appName", "远程控制系统 V2");
    rootContext->setContextProperty("appVersion", "2.0.0");
    rootContext->setContextProperty("buildDate", __DATE__);
    rootContext->setContextProperty("buildTime", __TIME__);
    
    // 核心服务
    rootContext->setContextProperty("serviceContainer", m_container.get());
    rootContext->setContextProperty("configManager", m_configManager.get());
    rootContext->setContextProperty("logManager", m_logManager);
    rootContext->setContextProperty("errorManager", m_errorManager);
    rootContext->setContextProperty("permissionManager", m_permissionManager.get());
    
    // 注册 ApplicationBootstrap 自身，以便 QML 监听其信号
    rootContext->setContextProperty("applicationBootstrap", this);
    
    qCInfo(bootstrap) << "✓ 基础QML上下文属性设置完成";
}

void ApplicationBootstrap::subscribeToAuthEvents()
{
    qCDebug(bootstrap) << "订阅登录/登出事件";
    
    // 使用 Qt 信号槽连接 UserService 的登录/登出信号
    if (m_userService) {
        // 订阅用户登录事件
        connect(m_userService.get(), &UserService::userLoggedIn, this, [this](const UserInfo& userInfo) {
            qCInfo(bootstrap) << "收到用户登录信号";
            onUserLoggedIn(userInfo);
        });
        
        // 订阅用户登出事件
        connect(m_userService.get(), &UserService::userLoggedOut, this, [this](const QString&) {
            qCInfo(bootstrap) << "收到用户登出信号";
            onUserLoggedOut();
        });
        
        qCInfo(bootstrap) << "✓ 登录/登出信号连接完成（使用Qt信号槽）";
    } else {
        qCWarning(bootstrap) << "UserService 为空，无法连接登录/登出信号";
    }
}

} // namespace RCS

