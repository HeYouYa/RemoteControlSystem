#pragma once

#include <QObject>
#include <QString>
#include <QJsonObject>
#include <QMutex>
#include <QLoggingCategory>

Q_DECLARE_LOGGING_CATEGORY(configManager)

namespace RCS {

// 前向声明
class IEventBus;
/**
 * @brief 配置管理器
 * 
 * 专注于设备配置文件（device_config.json）的加载、保存和重载
 * 通过 EventBus 发布配置更新事件
 */
class ConfigurationManager : public QObject {
    Q_OBJECT
    
public:
    explicit ConfigurationManager(QObject* parent = nullptr);
    virtual ~ConfigurationManager();
    
    /**
     * @brief 初始化配置管理器
     * @param deviceConfigPath 设备配置文件路径（默认：config/device_config.json）
     * @return 初始化是否成功
     */
    bool initialize(const QString& deviceConfigPath = "config/device_config.json");
    
    /**
     * @brief 设置 EventBus
     * @param eventBus EventBus 实例
     */
    void setEventBus(IEventBus* eventBus);
    
    /**
     * @brief 关闭配置管理器
     */
    void shutdown();
    
    /**
     * @brief 加载设备配置文件
     * @return 加载是否成功
     */
    bool loadDeviceConfig();
    
    /**
     * @brief 保存设备配置文件
     * @return 保存是否成功
     */
    bool saveDeviceConfig();
    
    /**
     * @brief 重新加载设备配置文件
     * @return 重新加载是否成功
     */
    bool reloadDeviceConfig();
    
    /**
     * @brief 获取设备配置（只读）
     * @return JSON格式的设备配置
     */
    QJsonObject getDeviceConfig() const;
    
    /**
     * @brief 更新设备配置（会标记为已修改）
     * @param deviceConfig 新的设备配置
     * @param notifyServices 是否通知各个服务（热更新）
     */
    void updateDeviceConfig(const QJsonObject& deviceConfig, bool notifyServices = false);
    
    /**
     * @brief 保存并应用配置（保存到文件 + 热更新通知）
     * @return 保存是否成功
     */
    bool saveAndApplyConfig();
    
    /**
     * @brief 获取配置文件路径
     * @return 配置文件路径
     */
    QString getConfigPath() const { return m_deviceConfigPath; }
    
    /**
     * @brief 检查配置是否已修改
     * @return 如果配置已修改返回true
     */
    bool isModified() const { return m_isModified; }
    
    /**
     * @brief 检查是否已初始化
     * @return 如果已初始化返回true
     */
    bool isInitialized() const { return m_isInitialized; }
    
    /**
     * @brief 检查配置是否已加载
     * @return 如果配置已加载返回true
     */
    bool isConfigLoaded() const { return m_isConfigLoaded; }
    
signals:
    // 保留基本的 Qt 信号用于内部状态通知
    void configModified();

private:
    /**
     * @brief 查找配置文件（支持相对路径回退）
     * @param relativePath 相对路径
     * @return 找到的绝对路径，如果未找到返回空字符串
     */
    QString findConfigFile(const QString& relativePath) const;
    
    /**
     * @brief 确保配置目录存在
     * @param filePath 文件路径
     * @return 目录是否存在或创建成功
     */
    bool ensureConfigDirectory(const QString& filePath) const;
    
    /**
     * @brief 标记配置为已修改
     */
    void markAsModified();
    
    /**
     * @brief 标记配置为干净（未修改）
     */
    void markAsClean();
    
    // 设备配置
    QJsonObject m_deviceConfig;
    QString m_deviceConfigPath;
    QString m_resolvedConfigPath;  // 实际找到的配置文件路径
    
    /**
     * @brief 发送配置更新事件到 EventBus（通知各个服务）
     */
    void publishConfigUpdateEvents();
    
    // 状态管理
    bool m_isInitialized = false;
    bool m_isConfigLoaded = false;
    bool m_isModified = false;
    mutable QMutex m_mutex;
    
    // 依赖注入的服务
    IEventBus* m_eventBus = nullptr;
};

} // namespace RCS
