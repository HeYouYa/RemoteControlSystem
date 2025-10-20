#include "ApplicationConfig.h"
#include <QDebug>

Q_LOGGING_CATEGORY(appConfig, "RCS.ApplicationConfig")

namespace RCS {

ApplicationConfig::ApplicationConfig(QObject* parent)
    : QObject(parent)
{
    qCDebug(appConfig) << "创建应用程序配置";
    loadDefaults();
}

void ApplicationConfig::setEnvironment(Environment env)
{
    if (m_environment != env) {
        m_environment = env;
        qCInfo(appConfig) << "环境变更为:" << environmentString();
        emit environmentChanged(env);
        emitConfigChanged();
    }
}

void ApplicationConfig::setTheme(ThemeType theme)
{
    if (m_theme != theme) {
        m_theme = theme;
        qCInfo(appConfig) << "主题变更为:" << themeString();
        emit themeChanged(theme);
        emitConfigChanged();
    }
}

void ApplicationConfig::setLanguage(Language lang)
{
    if (m_language != lang) {
        m_language = lang;
        qCInfo(appConfig) << "语言变更为:" << languageString();
        emit languageChanged(lang);
        emitConfigChanged();
    }
}

void ApplicationConfig::setLogLevel(LogLevel level)
{
    if (m_logLevel != level) {
        m_logLevel = level;
        qCInfo(appConfig) << "日志级别变更为:" << logLevelString();
        emit logLevelChanged(level);
        emitConfigChanged();
    }
}

void ApplicationConfig::setWindowConfig(const WindowConfig& config)
{
    m_windowConfig = config;
    qCDebug(appConfig) << "窗口配置已更新";
    emitConfigChanged();
}

void ApplicationConfig::setPerformanceConfig(const PerformanceConfig& config)
{
    m_performanceConfig = config;
    qCDebug(appConfig) << "性能配置已更新";
    emitConfigChanged();
}

void ApplicationConfig::setModuleConfig(const ModuleConfig& config)
{
    m_moduleConfig = config;
    qCDebug(appConfig) << "模块配置已更新";
    emitConfigChanged();
}

void ApplicationConfig::setSecurityConfig(const SecurityConfig& config)
{
    m_securityConfig = config;
    qCDebug(appConfig) << "安全配置已更新";
    emitConfigChanged();
}

void ApplicationConfig::setDebugConfig(const DebugConfig& config)
{
    m_debugConfig = config;
    qCDebug(appConfig) << "调试配置已更新";
    emitConfigChanged();
}

void ApplicationConfig::loadDefaults()
{
    qCDebug(appConfig) << "加载默认配置";
    
    // 基本属性默认值
    m_environment = Environment::Development;
    m_theme = ThemeType::Light;
    m_language = Language::Chinese;
    m_logLevel = LogLevel::Info;
    
    // 窗口配置默认值
    m_windowConfig = WindowConfig();
    
    // 性能配置默认值
    m_performanceConfig = PerformanceConfig();
    
    // 模块配置默认值
    m_moduleConfig = ModuleConfig();
    
    // 安全配置默认值
    m_securityConfig = SecurityConfig();
    
    // 调试配置默认值
    m_debugConfig = DebugConfig();
    
    qCDebug(appConfig) << "默认配置加载完成";
}

QVariantMap ApplicationConfig::toVariantMap() const
{
    QVariantMap map;
    
    // 基本属性
    map["environment"] = static_cast<int>(m_environment);
    map["theme"] = static_cast<int>(m_theme);
    map["language"] = static_cast<int>(m_language);
    map["logLevel"] = static_cast<int>(m_logLevel);
    
    // 窗口配置
    QVariantMap windowMap;
    windowMap["size"] = m_windowConfig.size;
    windowMap["position"] = m_windowConfig.position;
    windowMap["maximized"] = m_windowConfig.maximized;
    windowMap["fullscreen"] = m_windowConfig.fullscreen;
    windowMap["resizable"] = m_windowConfig.resizable;
    windowMap["title"] = m_windowConfig.title;
    map["window"] = windowMap;
    
    // 性能配置
    QVariantMap perfMap;
    perfMap["maxThreads"] = m_performanceConfig.maxThreads;
    perfMap["renderFPS"] = m_performanceConfig.renderFPS;
    perfMap["networkTimeout"] = m_performanceConfig.networkTimeout;
    perfMap["cacheSize"] = m_performanceConfig.cacheSize;
    perfMap["enableGPUAcceleration"] = m_performanceConfig.enableGPUAcceleration;
    perfMap["enableMultiThreading"] = m_performanceConfig.enableMultiThreading;
    map["performance"] = perfMap;
    
    // 模块配置
    QVariantMap moduleMap;
    moduleMap["enableCamera"] = m_moduleConfig.enableCamera;
    moduleMap["enableMotor"] = m_moduleConfig.enableMotor;
    moduleMap["enableCylinder"] = m_moduleConfig.enableCylinder;
    moduleMap["enableJoystick"] = m_moduleConfig.enableJoystick;
    moduleMap["enable3DDisplay"] = m_moduleConfig.enable3DDisplay;
    moduleMap["enableSerialPort"] = m_moduleConfig.enableSerialPort;
    moduleMap["enableNetworking"] = m_moduleConfig.enableNetworking;
    moduleMap["enableDatabase"] = m_moduleConfig.enableDatabase;
    map["modules"] = moduleMap;
    
    // 安全配置
    QVariantMap secMap;
    secMap["requireAuthentication"] = m_securityConfig.requireAuthentication;
    secMap["sessionTimeout"] = m_securityConfig.sessionTimeout;
    secMap["maxLoginAttempts"] = m_securityConfig.maxLoginAttempts;
    secMap["enableAuditLog"] = m_securityConfig.enableAuditLog;
    secMap["enableEncryption"] = m_securityConfig.enableEncryption;
    secMap["encryptionAlgorithm"] = m_securityConfig.encryptionAlgorithm;
    map["security"] = secMap;
    
    // 调试配置
    QVariantMap debugMap;
    debugMap["enableDebugMode"] = m_debugConfig.enableDebugMode;
    debugMap["showFPS"] = m_debugConfig.showFPS;
    debugMap["showMemoryUsage"] = m_debugConfig.showMemoryUsage;
    debugMap["enableVerboseLogging"] = m_debugConfig.enableVerboseLogging;
    debugMap["enablePerformanceMonitor"] = m_debugConfig.enablePerformanceMonitor;
    debugMap["debugOutputPath"] = m_debugConfig.debugOutputPath;
    map["debug"] = debugMap;
    
    return map;
}

void ApplicationConfig::fromVariantMap(const QVariantMap& map)
{
    qCDebug(appConfig) << "从VariantMap加载配置";
    
    // 基本属性
    if (map.contains("environment")) {
        m_environment = static_cast<Environment>(map["environment"].toInt());
    }
    if (map.contains("theme")) {
        m_theme = static_cast<ThemeType>(map["theme"].toInt());
    }
    if (map.contains("language")) {
        m_language = static_cast<Language>(map["language"].toInt());
    }
    if (map.contains("logLevel")) {
        m_logLevel = static_cast<LogLevel>(map["logLevel"].toInt());
    }
    
    // 窗口配置
    if (map.contains("window")) {
        QVariantMap windowMap = map["window"].toMap();
        if (windowMap.contains("size")) {
            m_windowConfig.size = windowMap["size"].toSize();
        }
        if (windowMap.contains("position")) {
            m_windowConfig.position = windowMap["position"].toPoint();
        }
        if (windowMap.contains("maximized")) {
            m_windowConfig.maximized = windowMap["maximized"].toBool();
        }
        if (windowMap.contains("fullscreen")) {
            m_windowConfig.fullscreen = windowMap["fullscreen"].toBool();
        }
        if (windowMap.contains("resizable")) {
            m_windowConfig.resizable = windowMap["resizable"].toBool();
        }
        if (windowMap.contains("title")) {
            m_windowConfig.title = windowMap["title"].toString();
        }
    }
    
    // 性能配置
    if (map.contains("performance")) {
        QVariantMap perfMap = map["performance"].toMap();
        if (perfMap.contains("maxThreads")) {
            m_performanceConfig.maxThreads = perfMap["maxThreads"].toInt();
        }
        if (perfMap.contains("renderFPS")) {
            m_performanceConfig.renderFPS = perfMap["renderFPS"].toInt();
        }
        if (perfMap.contains("networkTimeout")) {
            m_performanceConfig.networkTimeout = perfMap["networkTimeout"].toInt();
        }
        if (perfMap.contains("cacheSize")) {
            m_performanceConfig.cacheSize = perfMap["cacheSize"].toInt();
        }
        if (perfMap.contains("enableGPUAcceleration")) {
            m_performanceConfig.enableGPUAcceleration = perfMap["enableGPUAcceleration"].toBool();
        }
        if (perfMap.contains("enableMultiThreading")) {
            m_performanceConfig.enableMultiThreading = perfMap["enableMultiThreading"].toBool();
        }
    }
    
    // 模块配置
    if (map.contains("modules")) {
        QVariantMap moduleMap = map["modules"].toMap();
        if (moduleMap.contains("enableCamera")) {
            m_moduleConfig.enableCamera = moduleMap["enableCamera"].toBool();
        }
        if (moduleMap.contains("enableMotor")) {
            m_moduleConfig.enableMotor = moduleMap["enableMotor"].toBool();
        }
        if (moduleMap.contains("enableCylinder")) {
            m_moduleConfig.enableCylinder = moduleMap["enableCylinder"].toBool();
        }
        if (moduleMap.contains("enableJoystick")) {
            m_moduleConfig.enableJoystick = moduleMap["enableJoystick"].toBool();
        }
        if (moduleMap.contains("enable3DDisplay")) {
            m_moduleConfig.enable3DDisplay = moduleMap["enable3DDisplay"].toBool();
        }
        if (moduleMap.contains("enableSerialPort")) {
            m_moduleConfig.enableSerialPort = moduleMap["enableSerialPort"].toBool();
        }
        if (moduleMap.contains("enableNetworking")) {
            m_moduleConfig.enableNetworking = moduleMap["enableNetworking"].toBool();
        }
        if (moduleMap.contains("enableDatabase")) {
            m_moduleConfig.enableDatabase = moduleMap["enableDatabase"].toBool();
        }
    }
    
    // 安全配置
    if (map.contains("security")) {
        QVariantMap secMap = map["security"].toMap();
        if (secMap.contains("requireAuthentication")) {
            m_securityConfig.requireAuthentication = secMap["requireAuthentication"].toBool();
        }
        if (secMap.contains("sessionTimeout")) {
            m_securityConfig.sessionTimeout = secMap["sessionTimeout"].toInt();
        }
        if (secMap.contains("maxLoginAttempts")) {
            m_securityConfig.maxLoginAttempts = secMap["maxLoginAttempts"].toInt();
        }
        if (secMap.contains("enableAuditLog")) {
            m_securityConfig.enableAuditLog = secMap["enableAuditLog"].toBool();
        }
        if (secMap.contains("enableEncryption")) {
            m_securityConfig.enableEncryption = secMap["enableEncryption"].toBool();
        }
        if (secMap.contains("encryptionAlgorithm")) {
            m_securityConfig.encryptionAlgorithm = secMap["encryptionAlgorithm"].toString();
        }
    }
    
    // 调试配置
    if (map.contains("debug")) {
        QVariantMap debugMap = map["debug"].toMap();
        if (debugMap.contains("enableDebugMode")) {
            m_debugConfig.enableDebugMode = debugMap["enableDebugMode"].toBool();
        }
        if (debugMap.contains("showFPS")) {
            m_debugConfig.showFPS = debugMap["showFPS"].toBool();
        }
        if (debugMap.contains("showMemoryUsage")) {
            m_debugConfig.showMemoryUsage = debugMap["showMemoryUsage"].toBool();
        }
        if (debugMap.contains("enableVerboseLogging")) {
            m_debugConfig.enableVerboseLogging = debugMap["enableVerboseLogging"].toBool();
        }
        if (debugMap.contains("enablePerformanceMonitor")) {
            m_debugConfig.enablePerformanceMonitor = debugMap["enablePerformanceMonitor"].toBool();
        }
        if (debugMap.contains("debugOutputPath")) {
            m_debugConfig.debugOutputPath = debugMap["debugOutputPath"].toString();
        }
    }
    
    qCDebug(appConfig) << "配置加载完成";
    emitConfigChanged();
}

bool ApplicationConfig::validate(QString& errorMessage) const
{
    // 验证窗口配置
    if (m_windowConfig.size.width() <= 0 || m_windowConfig.size.height() <= 0) {
        errorMessage = "窗口大小必须大于0";
        return false;
    }
    
    // 验证性能配置
    if (m_performanceConfig.maxThreads <= 0) {
        errorMessage = "最大线程数必须大于0";
        return false;
    }
    
    if (m_performanceConfig.renderFPS <= 0 || m_performanceConfig.renderFPS > 240) {
        errorMessage = "渲染帧率必须在1-240之间";
        return false;
    }
    
    if (m_performanceConfig.networkTimeout <= 0) {
        errorMessage = "网络超时必须大于0";
        return false;
    }
    
    if (m_performanceConfig.cacheSize <= 0) {
        errorMessage = "缓存大小必须大于0";
        return false;
    }
    
    // 验证安全配置
    if (m_securityConfig.sessionTimeout <= 0) {
        errorMessage = "会话超时必须大于0";
        return false;
    }
    
    if (m_securityConfig.maxLoginAttempts <= 0) {
        errorMessage = "最大登录尝试次数必须大于0";
        return false;
    }
    
    if (m_securityConfig.encryptionAlgorithm.isEmpty()) {
        errorMessage = "加密算法不能为空";
        return false;
    }
    
    return true;
}

QString ApplicationConfig::environmentString() const
{
    switch (m_environment) {
    case Environment::Development: return "Development";
    case Environment::Testing: return "Testing";
    case Environment::Staging: return "Staging";
    case Environment::Production: return "Production";
    default: return "Unknown";
    }
}

QString ApplicationConfig::themeString() const
{
    switch (m_theme) {
    case ThemeType::Light: return "Light";
    case ThemeType::Dark: return "Dark";
    case ThemeType::Auto: return "Auto";
    default: return "Unknown";
    }
}

QString ApplicationConfig::languageString() const
{
    switch (m_language) {
    case Language::Chinese: return "Chinese";
    case Language::English: return "English";
    case Language::Auto: return "Auto";
    default: return "Unknown";
    }
}

QString ApplicationConfig::logLevelString() const
{
    switch (m_logLevel) {
    case LogLevel::Debug: return "Debug";
    case LogLevel::Info: return "Info";
    case LogLevel::Warning: return "Warning";
    case LogLevel::Critical: return "Critical";
    case LogLevel::Fatal: return "Fatal";
    default: return "Unknown";
    }
}

void ApplicationConfig::emitConfigChanged()
{
    emit configChanged();
}

} // namespace RCS

