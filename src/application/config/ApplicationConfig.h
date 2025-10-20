#pragma once

#include <QObject>
#include <QString>
#include <QVariant>
#include <QVariantMap>
#include <QSize>
#include <QPoint>
#include <QLoggingCategory>
#include "../../common/types/CoreTypes.h"

Q_DECLARE_LOGGING_CATEGORY(appConfig)

namespace RCS {

/**
 * @brief 应用程序环境类型
 */
enum class Environment {
    Development = 0,    // 开发环境
    Testing,           // 测试环境
    Staging,           // 预发布环境
    Production         // 生产环境
};

// LogLevel 已在 CoreTypes.h 中定义

/**
 * @brief 主题类型
 */
enum class ThemeType {
    Light = 0,         // 浅色主题
    Dark,              // 深色主题
    Auto               // 自动跟随系统
};

/**
 * @brief 语言类型
 */
enum class Language {
    Chinese = 0,       // 中文
    English,           // 英文
    Auto               // 自动检测
};

/**
 * @brief 窗口配置
 */
struct WindowConfig {
    QSize size = QSize(1920, 1080);        // 窗口大小
    QPoint position = QPoint(100, 100);     // 窗口位置
    bool maximized = false;                 // 是否最大化
    bool fullscreen = false;                // 是否全屏
    bool resizable = true;                  // 是否可调整大小
    QString title = "远程控制系统 V2";       // 窗口标题
    
    WindowConfig() = default;
};

/**
 * @brief 性能配置
 */
struct PerformanceConfig {
    int maxThreads = 8;                     // 最大线程数
    int renderFPS = 60;                     // 渲染帧率
    int networkTimeout = 5000;              // 网络超时(ms)
    int cacheSize = 100;                    // 缓存大小(MB)
    bool enableGPUAcceleration = true;      // 启用GPU加速
    bool enableMultiThreading = true;       // 启用多线程
    
    PerformanceConfig() = default;
};

/**
 * @brief 模块配置
 */
struct ModuleConfig {
    bool enableCamera = true;               // 启用相机模块
    bool enableMotor = true;                // 启用电机模块
    bool enableCylinder = true;             // 启用油缸模块
    bool enableJoystick = true;             // 启用手柄模块
    bool enable3DDisplay = true;            // 启用3D显示
    bool enableSerialPort = true;           // 启用串口通信
    bool enableNetworking = true;           // 启用网络通信
    bool enableDatabase = true;             // 启用数据库
    
    ModuleConfig() = default;
};

/**
 * @brief 安全配置
 */
struct SecurityConfig {
    bool requireAuthentication = true;      // 需要身份验证
    int sessionTimeout = 3600;              // 会话超时(秒)
    int maxLoginAttempts = 3;               // 最大登录尝试次数
    bool enableAuditLog = true;             // 启用审计日志
    bool enableEncryption = true;           // 启用加密
    QString encryptionAlgorithm = "AES256"; // 加密算法
    
    SecurityConfig() = default;
};

/**
 * @brief 调试配置
 */
struct DebugConfig {
    bool enableDebugMode = false;           // 启用调试模式
    bool showFPS = false;                   // 显示FPS
    bool showMemoryUsage = false;           // 显示内存使用
    bool enableVerboseLogging = false;      // 启用详细日志
    bool enablePerformanceMonitor = false; // 启用性能监控
    QString debugOutputPath = "./debug";   // 调试输出路径
    
    DebugConfig() = default;
};

/**
 * @brief 应用程序配置
 */
class ApplicationConfig : public QObject {
    Q_OBJECT
    
    Q_PROPERTY(Environment environment READ environment WRITE setEnvironment NOTIFY environmentChanged)
    Q_PROPERTY(ThemeType theme READ theme WRITE setTheme NOTIFY themeChanged)
    Q_PROPERTY(Language language READ language WRITE setLanguage NOTIFY languageChanged)
    Q_PROPERTY(LogLevel logLevel READ logLevel WRITE setLogLevel NOTIFY logLevelChanged)
    
public:
    explicit ApplicationConfig(QObject* parent = nullptr);
    virtual ~ApplicationConfig() = default;
    
    // 基本属性
    Environment environment() const { return m_environment; }
    void setEnvironment(Environment env);
    
    ThemeType theme() const { return m_theme; }
    void setTheme(ThemeType theme);
    
    Language language() const { return m_language; }
    void setLanguage(Language lang);
    
    LogLevel logLevel() const { return m_logLevel; }
    void setLogLevel(LogLevel level);
    
    // 配置结构体访问
    const WindowConfig& windowConfig() const { return m_windowConfig; }
    void setWindowConfig(const WindowConfig& config);
    
    const PerformanceConfig& performanceConfig() const { return m_performanceConfig; }
    void setPerformanceConfig(const PerformanceConfig& config);
    
    const ModuleConfig& moduleConfig() const { return m_moduleConfig; }
    void setModuleConfig(const ModuleConfig& config);
    
    const SecurityConfig& securityConfig() const { return m_securityConfig; }
    void setSecurityConfig(const SecurityConfig& config);
    
    const DebugConfig& debugConfig() const { return m_debugConfig; }
    void setDebugConfig(const DebugConfig& config);
    
    // 配置管理
    void loadDefaults();
    QVariantMap toVariantMap() const;
    void fromVariantMap(const QVariantMap& map);
    
    // 验证
    bool validate(QString& errorMessage) const;
    
    // 便利方法
    bool isDebugMode() const { return m_debugConfig.enableDebugMode; }
    bool isDevelopment() const { return m_environment == Environment::Development; }
    bool isProduction() const { return m_environment == Environment::Production; }
    
    QString environmentString() const;
    QString themeString() const;
    QString languageString() const;
    QString logLevelString() const;

signals:
    void environmentChanged(Environment environment);
    void themeChanged(ThemeType theme);
    void languageChanged(Language language);
    void logLevelChanged(LogLevel level);
    void configChanged();

private:
    // 基本属性
    Environment m_environment = Environment::Development;
    ThemeType m_theme = ThemeType::Light;
    Language m_language = Language::Chinese;
    LogLevel m_logLevel = LogLevel::Info;
    
    // 配置结构体
    WindowConfig m_windowConfig;
    PerformanceConfig m_performanceConfig;
    ModuleConfig m_moduleConfig;
    SecurityConfig m_securityConfig;
    DebugConfig m_debugConfig;
    
    // 辅助方法
    void emitConfigChanged();
};

} // namespace RCS

Q_DECLARE_METATYPE(RCS::Environment)
// LogLevel 的 Q_DECLARE_METATYPE 已在 CoreTypes.h 中声明
Q_DECLARE_METATYPE(RCS::ThemeType)
Q_DECLARE_METATYPE(RCS::Language)
Q_DECLARE_METATYPE(RCS::WindowConfig)
Q_DECLARE_METATYPE(RCS::PerformanceConfig)
Q_DECLARE_METATYPE(RCS::ModuleConfig)
Q_DECLARE_METATYPE(RCS::SecurityConfig)
Q_DECLARE_METATYPE(RCS::DebugConfig)
