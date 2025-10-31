#pragma once

#include <QObject>
#include <QString>
#include <QVariantMap>
#include <QJsonObject>
#include <QFileSystemWatcher>
#include <QTimer>
#include <QMutex>
#include <QLoggingCategory>
#include <memory>
#include "ApplicationConfig.h"
#include "../../core/event/EventBus.h"
#include "../../core/state/StateStore.h"

Q_DECLARE_LOGGING_CATEGORY(configManager)

namespace RCS {

// 前向声明
class IEventBus;
class IStateStore;

/**
 * @brief 配置文件格式
 */
enum class ConfigFormat {
    JSON = 0,          // JSON格式
    INI,               // INI格式
    XML                // XML格式
};

/**
 * @brief 配置管理器
 * 
 * 负责应用程序配置的加载、保存、监控和管理
 */
class ConfigurationManager : public QObject {
    Q_OBJECT
    
public:
    explicit ConfigurationManager(QObject* parent = nullptr);
    virtual ~ConfigurationManager();
    
    /**
     * @brief 初始化配置管理器
     * @param configPath 配置文件路径
     * @param format 配置文件格式
     * @return 初始化是否成功
     */
    bool initialize(const QString& configPath, ConfigFormat format = ConfigFormat::JSON);
    
    /**
     * @brief 关闭配置管理器
     */
    void shutdown();
    
    /**
     * @brief 获取应用程序配置
     * @return 应用程序配置实例
     */
    ApplicationConfig* getApplicationConfig() const { return m_appConfig.get(); }
    
    /**
     * @brief 加载配置文件
     * @return 加载是否成功
     */
    bool loadConfig();
    
    /**
     * @brief 保存配置文件
     * @return 保存是否成功
     */
    bool saveConfig();
    
    /**
     * @brief 重新加载配置文件
     * @return 重新加载是否成功
     */
    bool reloadConfig();
    
    /**
     * @brief 重置为默认配置
     */
    void resetToDefaults();
    
    /**
     * @brief 导出配置到指定文件
     * @param filePath 目标文件路径
     * @param format 文件格式
     * @return 导出是否成功
     */
    bool exportConfig(const QString& filePath, ConfigFormat format = ConfigFormat::JSON);
    
    /**
     * @brief 从指定文件导入配置
     * @param filePath 源文件路径
     * @param format 文件格式
     * @param merge 是否合并现有配置
     * @return 导入是否成功
     */
    bool importConfig(const QString& filePath, ConfigFormat format = ConfigFormat::JSON, bool merge = true);
    
    /**
     * @brief 启用配置文件监控
     * @param enabled 是否启用
     */
    void setFileWatchingEnabled(bool enabled);
    
    /**
     * @brief 加载设备配置文件
     * @param deviceConfigPath 设备配置文件路径
     * @return JSON格式的设备配置
     */
    QJsonObject loadDeviceConfig(const QString& deviceConfigPath);

    /**
     * @brief 获取设备配置（带缓存）。若缓存为空，将按默认路径尝试加载并回退定位
     * @param preferredPath 首选路径（可相对），默认 "config/device_config.json"
     * @return JSON格式的设备配置（可能为空）
     */
    QJsonObject getDeviceConfig(const QString& preferredPath = QString("config/device_config.json"));
    
    /**
     * @brief 保存设备配置文件
     * @param deviceConfig 设备配置JSON对象
     * @param deviceConfigPath 设备配置文件路径
     * @return 保存是否成功
     */
    bool saveDeviceConfig(const QJsonObject& deviceConfig, const QString& deviceConfigPath);
    
    /**
     * @brief 设置自动保存间隔
     * @param intervalMs 间隔时间(毫秒)，0表示禁用自动保存
     */
    void setAutoSaveInterval(int intervalMs);
    
    /**
     * @brief 获取配置文件路径
     * @return 配置文件路径
     */
    QString getConfigPath() const { return m_configPath; }
    
    /**
     * @brief 获取配置文件格式
     * @return 配置文件格式
     */
    ConfigFormat getConfigFormat() const { return m_configFormat; }
    
    /**
     * @brief 检查配置是否已修改
     * @return 如果配置已修改返回true
     */
    bool isConfigModified() const { return m_isModified; }
    
    /**
     * @brief 验证配置文件
     * @param filePath 配置文件路径
     * @param errorMessage 错误信息输出
     * @return 验证是否通过
     */
    bool validateConfigFile(const QString& filePath, QString& errorMessage);
    
    /**
     * @brief 创建配置文件备份
     * @param backupPath 备份文件路径
     * @return 备份是否成功
     */
    bool createBackup(const QString& backupPath = QString());
    
    /**
     * @brief 从备份恢复配置
     * @param backupPath 备份文件路径
     * @return 恢复是否成功
     */
    bool restoreFromBackup(const QString& backupPath);
    
    /**
     * @brief 设置事件总线（依赖注入）
     * @param eventBus 事件总线
     */
    void setEventBus(IEventBus* eventBus);
    
    /**
     * @brief 设置状态存储（依赖注入）
     * @param stateStore 状态存储
     */
    void setStateStore(IStateStore* stateStore);

signals:
    /**
     * @brief 配置加载完成信号
     * @param success 是否成功
     */
    void configLoaded(bool success);
    
    /**
     * @brief 配置保存完成信号
     * @param success 是否成功
     */
    void configSaved(bool success);
    
    /**
     * @brief 配置文件变化信号
     */
    void configFileChanged();
    
    /**
     * @brief 配置修改信号
     */
    void configModified();
    
    /**
     * @brief 配置错误信号
     * @param errorMessage 错误信息
     */
    void configError(const QString& errorMessage);

private slots:
    void onConfigFileChanged(const QString& path);
    void onAutoSaveTimer();
    void onApplicationConfigChanged();

private:
    // 配置文件操作
    bool loadFromJson(const QString& filePath);
    bool saveToJson(const QString& filePath);
    bool loadFromIni(const QString& filePath);
    bool saveToIni(const QString& filePath);
    bool loadFromXml(const QString& filePath);
    bool saveToXml(const QString& filePath);
    
    // 辅助方法
    QString getBackupPath() const;
    QString formatToString(ConfigFormat format) const;
    ConfigFormat stringToFormat(const QString& formatStr) const;
    bool ensureConfigDirectory();
    void markAsModified();
    void markAsClean();
    QString getDefaultConfigPath() const;
    
    // 配置实例
    std::unique_ptr<ApplicationConfig> m_appConfig;
    
    // 文件管理
    QString m_configPath;
    ConfigFormat m_configFormat = ConfigFormat::JSON;
    QFileSystemWatcher* m_fileWatcher = nullptr;
    bool m_fileWatchingEnabled = true;
    
    // 自动保存
    QTimer* m_autoSaveTimer = nullptr;
    int m_autoSaveInterval = 30000; // 30秒
    
    // 状态管理
    bool m_isInitialized = false;
    bool m_isModified = false;
    mutable QMutex m_mutex;
    
    // 核心架构依赖
    IEventBus* m_eventBus = nullptr;
    IStateStore* m_stateStore = nullptr;
    
    // 辅助方法
    void publishConfigChangedEvent(const QString& key, const QVariant& oldValue, const QVariant& newValue);
    void updateStateStore();
    
    // 常量
    static const QString DEFAULT_CONFIG_FILENAME;
    static const QString BACKUP_SUFFIX;

    // 设备配置缓存
    QJsonObject m_cachedDeviceConfig;
    QString m_lastDeviceConfigPath;
};

} // namespace RCS

Q_DECLARE_METATYPE(RCS::ConfigFormat)

