#pragma once

#include <QObject>
#include <QString>
#include <QVariant>
#include <QVariantMap>
#include <QDateTime>
#include <memory>
#include "IService.h"

namespace RCS {

/**
 * @brief 配置作用域
 */
enum class ConfigScope {
    Global = 0,      // 全局配置
    User,            // 用户配置
    Device,          // 设备配置
    Session,         // 会话配置
    Application      // 应用程序配置
};

/**
 * @brief 配置项
 */
struct ConfigItem {
    QString key;                 // 配置键
    QVariant value;              // 配置值
    QVariant defaultValue;       // 默认值
    QString description;         // 描述
    ConfigScope scope;           // 作用域
    QString category;            // 分类
    bool isReadOnly = false;     // 是否只读
    bool isEncrypted = false;    // 是否加密
    QDateTime lastModified;      // 最后修改时间
    QString modifiedBy;          // 修改者
    
    ConfigItem() : scope(ConfigScope::Global), lastModified(QDateTime::currentDateTime()) {}
};

/**
 * @brief 配置变更记录
 */
struct ConfigChange {
    QString changeId;            // 变更ID
    QString key;                 // 配置键
    QVariant oldValue;           // 旧值
    QVariant newValue;           // 新值
    QString userId;              // 操作用户ID
    QDateTime timestamp;         // 变更时间戳
    QString reason;              // 变更原因
    
    ConfigChange() : timestamp(QDateTime::currentDateTime()) {}
};

/**
 * @brief 配置操作结果
 */
struct ConfigOperationResult {
    bool success = false;        // 操作是否成功
    QString message;             // 结果消息
    QVariantMap data;            // 返回数据
    int errorCode = 0;           // 错误代码
    
    ConfigOperationResult() = default;
    ConfigOperationResult(bool success, const QString& message = QString()) 
        : success(success), message(message) {}
};

/**
 * @brief 配置验证器接口
 */
class IConfigValidator {
public:
    virtual ~IConfigValidator() = default;
    virtual bool validate(const QString& key, const QVariant& value, QString& errorMessage) const = 0;
};

/**
 * @brief 配置服务接口
 */
class IConfigService : public IService {
    Q_OBJECT
    
public:
    explicit IConfigService(QObject* parent = nullptr) : IService(parent) {}
    virtual ~IConfigService() = default;
    
    /**
     * @brief 获取配置值
     * @param key 配置键
     * @param defaultValue 默认值
     * @param scope 作用域
     * @return 配置值
     */
    virtual QVariant getValue(const QString& key, const QVariant& defaultValue = QVariant(), ConfigScope scope = ConfigScope::Global) const = 0;
    
    /**
     * @brief 设置配置值
     * @param key 配置键
     * @param value 配置值
     * @param scope 作用域
     * @param userId 操作用户ID
     * @return 操作结果
     */
    virtual ConfigOperationResult setValue(const QString& key, const QVariant& value, ConfigScope scope = ConfigScope::Global, const QString& userId = QString()) = 0;
    
    /**
     * @brief 删除配置项
     * @param key 配置键
     * @param scope 作用域
     * @param userId 操作用户ID
     * @return 操作结果
     */
    virtual ConfigOperationResult removeValue(const QString& key, ConfigScope scope = ConfigScope::Global, const QString& userId = QString()) = 0;
    
    /**
     * @brief 检查配置项是否存在
     * @param key 配置键
     * @param scope 作用域
     * @return 是否存在
     */
    virtual bool contains(const QString& key, ConfigScope scope = ConfigScope::Global) const = 0;
    
    /**
     * @brief 获取所有配置项
     * @param scope 作用域
     * @param category 分类过滤
     * @return 配置项列表
     */
    virtual QList<ConfigItem> getAllConfigs(ConfigScope scope = ConfigScope::Global, const QString& category = QString()) const = 0;
    
    /**
     * @brief 获取配置项信息
     * @param key 配置键
     * @param scope 作用域
     * @return 配置项
     */
    virtual ConfigItem getConfigItem(const QString& key, ConfigScope scope = ConfigScope::Global) const = 0;
    
    /**
     * @brief 批量设置配置
     * @param configs 配置映射
     * @param scope 作用域
     * @param userId 操作用户ID
     * @return 操作结果
     */
    virtual ConfigOperationResult setBatchValues(const QVariantMap& configs, ConfigScope scope = ConfigScope::Global, const QString& userId = QString()) = 0;
    
    /**
     * @brief 批量获取配置
     * @param keys 配置键列表
     * @param scope 作用域
     * @return 配置映射
     */
    virtual QVariantMap getBatchValues(const QStringList& keys, ConfigScope scope = ConfigScope::Global) const = 0;
    
    /**
     * @brief 重置配置到默认值
     * @param key 配置键
     * @param scope 作用域
     * @param userId 操作用户ID
     * @return 操作结果
     */
    virtual ConfigOperationResult resetToDefault(const QString& key, ConfigScope scope = ConfigScope::Global, const QString& userId = QString()) = 0;
    
    /**
     * @brief 重置所有配置到默认值
     * @param scope 作用域
     * @param userId 操作用户ID
     * @return 操作结果
     */
    virtual ConfigOperationResult resetAllToDefault(ConfigScope scope = ConfigScope::Global, const QString& userId = QString()) = 0;
    
    /**
     * @brief 导出配置
     * @param filePath 文件路径
     * @param scope 作用域
     * @param category 分类过滤
     * @return 操作结果
     */
    virtual ConfigOperationResult exportConfig(const QString& filePath, ConfigScope scope = ConfigScope::Global, const QString& category = QString()) const = 0;
    
    /**
     * @brief 导入配置
     * @param filePath 文件路径
     * @param scope 作用域
     * @param userId 操作用户ID
     * @param overwrite 是否覆盖现有配置
     * @return 操作结果
     */
    virtual ConfigOperationResult importConfig(const QString& filePath, ConfigScope scope = ConfigScope::Global, const QString& userId = QString(), bool overwrite = false) = 0;
    
    /**
     * @brief 注册配置项
     * @param item 配置项
     * @return 操作结果
     */
    virtual ConfigOperationResult registerConfigItem(const ConfigItem& item) = 0;
    
    /**
     * @brief 注销配置项
     * @param key 配置键
     * @param scope 作用域
     * @return 操作结果
     */
    virtual ConfigOperationResult unregisterConfigItem(const QString& key, ConfigScope scope = ConfigScope::Global) = 0;
    
    /**
     * @brief 设置配置验证器
     * @param key 配置键
     * @param validator 验证器
     * @return 操作结果
     */
    virtual ConfigOperationResult setValidator(const QString& key, std::shared_ptr<IConfigValidator> validator) = 0;
    
    /**
     * @brief 移除配置验证器
     * @param key 配置键
     * @return 操作结果
     */
    virtual ConfigOperationResult removeValidator(const QString& key) = 0;
    
    /**
     * @brief 获取配置变更历史
     * @param key 配置键
     * @param limit 记录数量限制
     * @return 变更记录列表
     */
    virtual QList<ConfigChange> getChangeHistory(const QString& key = QString(), int limit = 100) const = 0;
    
    /**
     * @brief 监听配置变化
     * @param key 配置键（支持通配符）
     * @param callback 回调函数
     * @return 监听ID
     */
    virtual QString watchConfig(const QString& key, std::function<void(const QString&, const QVariant&, const QVariant&)> callback) = 0;
    
    /**
     * @brief 取消监听配置变化
     * @param watchId 监听ID
     * @return 操作结果
     */
    virtual ConfigOperationResult unwatchConfig(const QString& watchId) = 0;
    
    /**
     * @brief 保存配置到持久化存储
     * @return 操作结果
     */
    virtual ConfigOperationResult save() = 0;
    
    /**
     * @brief 从持久化存储加载配置
     * @return 操作结果
     */
    virtual ConfigOperationResult load() = 0;

signals:
    /**
     * @brief 配置值变化信号
     * @param key 配置键
     * @param newValue 新值
     * @param oldValue 旧值
     * @param scope 作用域
     */
    void configChanged(const QString& key, const QVariant& newValue, const QVariant& oldValue, ConfigScope scope);
    
    /**
     * @brief 配置项注册信号
     * @param item 配置项
     */
    void configItemRegistered(const ConfigItem& item);
    
    /**
     * @brief 配置项注销信号
     * @param key 配置键
     * @param scope 作用域
     */
    void configItemUnregistered(const QString& key, ConfigScope scope);
    
    /**
     * @brief 配置保存信号
     * @param success 是否成功
     */
    void configSaved(bool success);
    
    /**
     * @brief 配置加载信号
     * @param success 是否成功
     */
    void configLoaded(bool success);
};

} // namespace RCS

Q_DECLARE_METATYPE(RCS::ConfigScope)
Q_DECLARE_METATYPE(RCS::ConfigItem)
Q_DECLARE_METATYPE(RCS::ConfigChange)
Q_DECLARE_METATYPE(RCS::ConfigOperationResult)
