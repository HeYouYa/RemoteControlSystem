#include "ConfigurationManager.h"
#include "DefaultConfigs.h"
#include "../../events/ConfigEvents.h"
#include "../../commands/ConfigCommands.h"
#include <QStandardPaths>
#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QSettings>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <QFileInfo>
#include <QDateTime>
#include <QMutexLocker>
#include <QLoggingCategory>
#include <memory>
#include <QCoreApplication>

Q_LOGGING_CATEGORY(configManager, "RCS.Config.Manager")

namespace RCS {

// 静态常量定义
const QString ConfigurationManager::DEFAULT_CONFIG_FILENAME = "config.json";
const QString ConfigurationManager::BACKUP_SUFFIX = ".backup";

ConfigurationManager::ConfigurationManager(QObject* parent)
    : QObject(parent)
    , m_appConfig(std::make_unique<ApplicationConfig>(this))
    , m_fileWatcher(new QFileSystemWatcher(this))
    , m_autoSaveTimer(new QTimer(this))
{
    qCDebug(configManager) << "创建配置管理器";
    
    // 连接信号
    connect(m_fileWatcher, &QFileSystemWatcher::fileChanged,
            this, &ConfigurationManager::onConfigFileChanged);
    
    connect(m_autoSaveTimer, &QTimer::timeout,
            this, &ConfigurationManager::onAutoSaveTimer);
    
    connect(m_appConfig.get(), &ApplicationConfig::configChanged,
            this, &ConfigurationManager::onApplicationConfigChanged);
    
    // 设置自动保存定时器
    m_autoSaveTimer->setSingleShot(false);
    m_autoSaveTimer->setInterval(m_autoSaveInterval);
}

ConfigurationManager::~ConfigurationManager()
{
    qCDebug(configManager) << "销毁配置管理器";
    
    if (m_isInitialized && m_isModified) {
        saveConfig();
    }
}

bool ConfigurationManager::initialize(const QString& configPath, ConfigFormat format)
{
    QMutexLocker locker(&m_mutex);
    
    if (m_isInitialized) {
        qCWarning(configManager) << "配置管理器已经初始化";
        return true;
    }
    
    qCDebug(configManager) << "初始化配置管理器，路径:" << configPath;
    
    m_configPath = configPath.isEmpty() ? getDefaultConfigPath() : configPath;
    m_configFormat = format;
    
    try {
        // 确保配置目录存在
        if (!ensureConfigDirectory()) {
            qCCritical(configManager) << "无法创建配置目录";
            return false;
        }
        
        // 加载配置
        if (!loadConfig()) {
            qCWarning(configManager) << "加载配置失败，使用默认配置";
            // 直接重置为默认配置，避免双重锁定
            if (m_appConfig) {
                m_appConfig->loadDefaults();
            }
            markAsModified();
        }
        
        // 启用文件监控
        if (m_fileWatchingEnabled && QFile::exists(m_configPath)) {
            m_fileWatcher->addPath(m_configPath);
        }
        
        // 启动自动保存定时器
        if (m_autoSaveInterval > 0) {
            m_autoSaveTimer->start();
        }
        
        m_isInitialized = true;
        markAsClean();
        
        qCDebug(configManager) << "配置管理器初始化完成";
        return true;
        
    } catch (const std::exception& e) {
        qCCritical(configManager) << "配置管理器初始化异常:" << e.what();
        return false;
    } catch (...) {
        qCCritical(configManager) << "配置管理器初始化未知异常";
        return false;
    }
}

void ConfigurationManager::shutdown()
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_isInitialized) {
        return;
    }
    
    qCDebug(configManager) << "关闭配置管理器";
    
    // 停止定时器
    m_autoSaveTimer->stop();
    
    // 保存配置
    if (m_isModified) {
        saveConfig();
    }
    
    // 停止文件监控
    if (!m_fileWatcher->files().isEmpty()) {
        m_fileWatcher->removePaths(m_fileWatcher->files());
    }
    
    m_isInitialized = false;
    
    qCDebug(configManager) << "配置管理器已关闭";
}

bool ConfigurationManager::loadConfig()
{
    // 注意：不在这里加锁，因为调用者已经持有锁
    qCDebug(configManager) << "加载配置文件:" << m_configPath;
    
    if (!QFile::exists(m_configPath)) {
        qCDebug(configManager) << "配置文件不存在";
        return false;
    }
    
    bool success = false;
    
    switch (m_configFormat) {
    case ConfigFormat::JSON:
        success = loadFromJson(m_configPath);
        break;
    case ConfigFormat::INI:
        success = loadFromIni(m_configPath);
        break;
    case ConfigFormat::XML:
        success = loadFromXml(m_configPath);
        break;
    }
    
    if (success) {
        markAsClean();
        qCDebug(configManager) << "配置加载完成";
    } else {
        qCWarning(configManager) << "配置加载失败";
    }
    
    emit configLoaded(success);
    return success;
}

bool ConfigurationManager::saveConfig()
{
    QMutexLocker locker(&m_mutex);
    
    qCDebug(configManager) << "保存配置文件:" << m_configPath;
    
    bool success = false;
    
    switch (m_configFormat) {
    case ConfigFormat::JSON:
        success = saveToJson(m_configPath);
        break;
    case ConfigFormat::INI:
        success = saveToIni(m_configPath);
        break;
    case ConfigFormat::XML:
        success = saveToXml(m_configPath);
        break;
    }
    
    if (success) {
        markAsClean();
        qCDebug(configManager) << "配置保存完成";
        
        // 发布配置保存事件
        if (m_eventBus) {
            auto event = std::make_shared<ConfigSavedEvent>(true);
            m_eventBus->publish(event);
        }
        
        // 更新状态存储
        updateStateStore();
    } else {
        qCWarning(configManager) << "配置保存失败";
        
        // 发布配置保存失败事件
        if (m_eventBus) {
            auto event = std::make_shared<ConfigSavedEvent>(false);
            m_eventBus->publish(event);
        }
    }
    
    emit configSaved(success);
    return success;
}

bool ConfigurationManager::reloadConfig()
{
    qCDebug(configManager) << "重新加载配置";
    bool success = loadConfig();
    
    // 发布配置重载事件
    if (m_eventBus) {
        auto event = std::make_shared<ConfigReloadedEvent>(success);
        m_eventBus->publish(event);
    }
    
    // 更新状态存储
    if (success) {
        updateStateStore();
    }
    
    return success;
}

void ConfigurationManager::resetToDefaults()
{
    QMutexLocker locker(&m_mutex);
    
    qCDebug(configManager) << "重置为默认配置";
    
    if (m_appConfig) {
        m_appConfig->loadDefaults();
    }
    
    markAsModified();
    
    if (m_isInitialized) {
        // 释放锁后再保存，避免saveConfig中的潜在锁定问题
        locker.unlock();
        saveConfig();
    }
}

bool ConfigurationManager::exportConfig(const QString& filePath, ConfigFormat format)
{
    qCDebug(configManager) << "导出配置到:" << filePath;
    
    QString targetPath = filePath.isEmpty() ? (m_configPath + ".export") : filePath;
    
    bool success = false;
    
    switch (format) {
    case ConfigFormat::JSON:
        success = saveToJson(targetPath);
        break;
    case ConfigFormat::INI:
        success = saveToIni(targetPath);
        break;
    case ConfigFormat::XML:
        success = saveToXml(targetPath);
        break;
    }
    
    qCDebug(configManager) << "配置导出" << (success ? "成功" : "失败");
    return success;
}

bool ConfigurationManager::importConfig(const QString& filePath, ConfigFormat format, bool merge)
{
    qCDebug(configManager) << "从文件导入配置:" << filePath << "合并:" << merge;
    
    if (!QFile::exists(filePath)) {
        qCWarning(configManager) << "导入文件不存在:" << filePath;
        return false;
    }
    
    // 如果不合并，先重置为默认配置
    if (!merge) {
        resetToDefaults();
    }
    
    bool success = false;
    
    switch (format) {
    case ConfigFormat::JSON:
        success = loadFromJson(filePath);
        break;
    case ConfigFormat::INI:
        success = loadFromIni(filePath);
        break;
    case ConfigFormat::XML:
        success = loadFromXml(filePath);
        break;
    }
    
    if (success) {
        markAsModified();
        if (m_isInitialized) {
            saveConfig();
        }
    }
    
    qCDebug(configManager) << "配置导入" << (success ? "成功" : "失败");
    return success;
}

void ConfigurationManager::setFileWatchingEnabled(bool enabled)
{
    if (m_fileWatchingEnabled != enabled) {
        m_fileWatchingEnabled = enabled;
        
        if (enabled && m_isInitialized && QFile::exists(m_configPath)) {
            m_fileWatcher->addPath(m_configPath);
        } else if (!enabled && !m_fileWatcher->files().isEmpty()) {
            m_fileWatcher->removePaths(m_fileWatcher->files());
        }
        
        qCDebug(configManager) << "文件监控" << (enabled ? "启用" : "禁用");
    }
}

void ConfigurationManager::setAutoSaveInterval(int intervalMs)
{
    if (m_autoSaveInterval != intervalMs) {
        m_autoSaveInterval = intervalMs;
        
        if (intervalMs > 0) {
            m_autoSaveTimer->setInterval(intervalMs);
            if (m_isInitialized) {
                m_autoSaveTimer->start();
            }
        } else {
            m_autoSaveTimer->stop();
        }
        
        qCDebug(configManager) << "自动保存间隔设置为:" << intervalMs << "ms";
    }
}

bool ConfigurationManager::validateConfigFile(const QString& filePath, QString& errorMessage)
{
    if (!QFile::exists(filePath)) {
        errorMessage = "配置文件不存在: " + filePath;
        return false;
    }
    
    QFileInfo fileInfo(filePath);
    if (!fileInfo.isReadable()) {
        errorMessage = "配置文件不可读: " + filePath;
        return false;
    }
    
    // 根据格式验证文件内容
    ConfigFormat format = stringToFormat(fileInfo.suffix());
    
    switch (format) {
    case ConfigFormat::JSON: {
        QFile file(filePath);
        if (!file.open(QIODevice::ReadOnly)) {
            errorMessage = "无法打开文件: " + file.errorString();
            return false;
        }
        
        QJsonParseError parseError;
        QJsonDocument::fromJson(file.readAll(), &parseError);
        
        if (parseError.error != QJsonParseError::NoError) {
            errorMessage = "JSON解析错误: " + parseError.errorString();
            return false;
        }
        break;
    }
    case ConfigFormat::INI: {
        QSettings settings(filePath, QSettings::IniFormat);
        if (settings.status() != QSettings::NoError) {
            errorMessage = "INI文件格式错误";
            return false;
        }
        break;
    }
    case ConfigFormat::XML: {
        QFile file(filePath);
        if (!file.open(QIODevice::ReadOnly)) {
            errorMessage = "无法打开文件: " + file.errorString();
            return false;
        }
        
        QXmlStreamReader reader(&file);
        while (!reader.atEnd()) {
            reader.readNext();
            if (reader.hasError()) {
                errorMessage = "XML解析错误: " + reader.errorString();
                return false;
            }
        }
        break;
    }
    }
    
    return true;
}

bool ConfigurationManager::createBackup(const QString& backupPath)
{
    QString targetPath = backupPath.isEmpty() ? getBackupPath() : backupPath;
    
    qCDebug(configManager) << "创建配置备份:" << targetPath;
    
    if (!QFile::exists(m_configPath)) {
        qCWarning(configManager) << "源配置文件不存在，无法创建备份";
        return false;
    }
    
    // 删除已存在的备份文件
    if (QFile::exists(targetPath)) {
        QFile::remove(targetPath);
    }
    
    bool success = QFile::copy(m_configPath, targetPath);
    
    qCDebug(configManager) << "配置备份" << (success ? "成功" : "失败");
    return success;
}

bool ConfigurationManager::restoreFromBackup(const QString& backupPath)
{
    QString sourcePath = backupPath.isEmpty() ? getBackupPath() : backupPath;
    
    qCDebug(configManager) << "从备份恢复配置:" << sourcePath;
    
    if (!QFile::exists(sourcePath)) {
        qCWarning(configManager) << "备份文件不存在:" << sourcePath;
        return false;
    }
    
    // 验证备份文件
    QString errorMessage;
    if (!validateConfigFile(sourcePath, errorMessage)) {
        qCWarning(configManager) << "备份文件验证失败:" << errorMessage;
        return false;
    }
    
    // 删除当前配置文件
    if (QFile::exists(m_configPath)) {
        QFile::remove(m_configPath);
    }
    
    // 复制备份文件
    bool success = QFile::copy(sourcePath, m_configPath);
    
    if (success) {
        // 重新加载配置
        loadConfig();
    }
    
    qCDebug(configManager) << "配置恢复" << (success ? "成功" : "失败");
    return success;
}

void ConfigurationManager::onConfigFileChanged(const QString& path)
{
    Q_UNUSED(path)
    
    qCDebug(configManager) << "检测到配置文件变化";
    
    // 延迟重新加载，避免文件正在写入时读取
    QTimer::singleShot(100, this, [this]() {
        if (QFile::exists(m_configPath)) {
            loadConfig();
            emit configFileChanged();
        }
    });
}

void ConfigurationManager::onAutoSaveTimer()
{
    if (m_isModified) {
        qCDebug(configManager) << "自动保存配置";
        saveConfig();
    }
}

void ConfigurationManager::onApplicationConfigChanged()
{
    markAsModified();
    emit configModified();
}

bool ConfigurationManager::loadFromJson(const QString& filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        qCWarning(configManager) << "无法打开JSON文件:" << file.errorString();
        return false;
    }
    
    QByteArray data = file.readAll();
    file.close();
    
    QJsonParseError parseError;
    QJsonDocument doc = QJsonDocument::fromJson(data, &parseError);
    
    if (parseError.error != QJsonParseError::NoError) {
        qCWarning(configManager) << "JSON解析错误:" << parseError.errorString();
        return false;
    }
    
    if (!doc.isObject()) {
        qCWarning(configManager) << "JSON根节点不是对象";
        return false;
    }
    
    QJsonObject rootObj = doc.object();
    
    // 加载应用配置
    if (rootObj.contains("application") && rootObj["application"].isObject()) {
        QVariantMap appConfigMap = rootObj["application"].toObject().toVariantMap();
        m_appConfig->fromVariantMap(appConfigMap);
    }
    
    return true;
}

bool ConfigurationManager::saveToJson(const QString& filePath)
{
    QJsonObject rootObj;
    
    // 添加版本信息
    rootObj["version"] = CONFIG_VERSION;
    rootObj["timestamp"] = QDateTime::currentDateTime().toString(Qt::ISODate);
    
    // 保存应用配置
    QVariantMap appConfigMap = m_appConfig->toVariantMap();
    rootObj["application"] = QJsonObject::fromVariantMap(appConfigMap);
    
    QJsonDocument doc(rootObj);
    
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly)) {
        qCWarning(configManager) << "无法打开JSON文件进行写入:" << file.errorString();
        return false;
    }
    
    qint64 bytesWritten = file.write(doc.toJson());
    file.close();
    
    return bytesWritten != -1;
}

bool ConfigurationManager::loadFromIni(const QString& filePath)
{
    QSettings settings(filePath, QSettings::IniFormat);
    
    if (settings.status() != QSettings::NoError) {
        qCWarning(configManager) << "INI文件读取错误";
        return false;
    }
    
    // 加载应用配置
    settings.beginGroup("Application");
    
    // 这里需要根据ApplicationConfig的具体字段来实现
    // 暂时使用简化实现
    m_appConfig->loadDefaults();
    
    settings.endGroup();
    
    return true;
}

bool ConfigurationManager::saveToIni(const QString& filePath)
{
    QSettings settings(filePath, QSettings::IniFormat);
    
    // 保存应用配置
    settings.beginGroup("Application");
    
    // 这里需要根据ApplicationConfig的具体字段来实现
    // 暂时使用简化实现
    settings.setValue("version", CONFIG_VERSION);
    settings.setValue("timestamp", QDateTime::currentDateTime().toString(Qt::ISODate));
    
    settings.endGroup();
    
    return settings.status() == QSettings::NoError;
}

bool ConfigurationManager::loadFromXml(const QString& filePath)
{
    // XML格式加载的简化实现
    // 实际项目中需要根据具体的XML结构来实现
    Q_UNUSED(filePath)
    
    qCWarning(configManager) << "XML格式加载暂未实现";
    return false;
}

bool ConfigurationManager::saveToXml(const QString& filePath)
{
    // XML格式保存的简化实现
    // 实际项目中需要根据具体的XML结构来实现
    Q_UNUSED(filePath)
    
    qCWarning(configManager) << "XML格式保存暂未实现";
    return false;
}

QString ConfigurationManager::getBackupPath() const
{
    return m_configPath + BACKUP_SUFFIX;
}

QString ConfigurationManager::formatToString(ConfigFormat format) const
{
    switch (format) {
    case ConfigFormat::JSON:
        return "json";
    case ConfigFormat::INI:
        return "ini";
    case ConfigFormat::XML:
        return "xml";
    }
    return "json";
}

ConfigFormat ConfigurationManager::stringToFormat(const QString& formatStr) const
{
    QString lower = formatStr.toLower();
    if (lower == "ini") {
        return ConfigFormat::INI;
    } else if (lower == "xml") {
        return ConfigFormat::XML;
    }
    return ConfigFormat::JSON;
}

bool ConfigurationManager::ensureConfigDirectory()
{
    QFileInfo fileInfo(m_configPath);
    QDir configDir = fileInfo.dir();
    
    if (!configDir.exists()) {
        if (!configDir.mkpath(".")) {
            qCCritical(configManager) << "无法创建配置目录:" << configDir.absolutePath();
            return false;
        }
        qCDebug(configManager) << "配置目录已创建:" << configDir.absolutePath();
    }
    
    return true;
}

void ConfigurationManager::markAsModified()
{
    if (!m_isModified) {
        m_isModified = true;
        qCDebug(configManager) << "配置已标记为修改";
    }
}

void ConfigurationManager::markAsClean()
{
    if (m_isModified) {
        m_isModified = false;
        qCDebug(configManager) << "配置已标记为干净";
    }
}

QString ConfigurationManager::getDefaultConfigPath() const
{
    QString appDataPath = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return QDir(appDataPath).filePath(DEFAULT_CONFIG_FILENAME);
}

void ConfigurationManager::setEventBus(IEventBus* eventBus)
{
    m_eventBus = eventBus;
    qCDebug(configManager) << "事件总线已注入";
}

void ConfigurationManager::setStateStore(IStateStore* stateStore)
{
    m_stateStore = stateStore;
    qCDebug(configManager) << "状态存储已注入";
    
    // 初始化时同步状态
    updateStateStore();
}

void ConfigurationManager::publishConfigChangedEvent(const QString& key, const QVariant& oldValue, const QVariant& newValue)
{
    if (!m_eventBus) {
        return;
    }
    
    auto event = std::make_shared<ConfigChangedEvent>(key, oldValue, newValue);
    m_eventBus->publish(event);
    
    qCDebug(configManager) << "发布配置变更事件:" << key << oldValue << "->" << newValue;
}

void ConfigurationManager::updateStateStore()
{
    if (!m_stateStore || !m_appConfig) {
        return;
    }
    
    // 1) 同步应用配置（保留：后续可扩展到更细粒度）
    // 当前无专用内置动作，先跳过具体字段写入，仅输出日志
    
    // 2) 同步设备配置快照到 StateStore（config.devices.*）
    QVariantMap payload;
    const bool ready = !m_cachedDeviceConfig.isEmpty();
    payload["ready"] = ready;
    payload["path"] = m_lastDeviceConfigPath;
    payload["data"] = m_cachedDeviceConfig.toVariantMap();
    payload["lastUpdated"] = QDateTime::currentDateTime();
    payload["error"] = QVariant();

    auto action = std::make_shared<Action>("UPDATE_CONFIG_DEVICES", payload);
    m_stateStore->dispatch(action);
    
    qCDebug(configManager) << "配置状态已同步到 StateStore（devices.ready=" << ready << ")";
}

QJsonObject ConfigurationManager::loadDeviceConfig(const QString& deviceConfigPath)
{
    qCDebug(configManager) << "加载设备配置:" << deviceConfigPath;

    // 构建候选路径（统一路径回退策略）
    QString appDir = QCoreApplication::applicationDirPath();
    QString primary = deviceConfigPath;
    QStringList candidates;
    candidates << primary;
    if (QFileInfo(primary).isRelative()) {
        // 常见构建输出：.../build/{debug,release}/bin → 回退到项目根需要 ../../../
        candidates << QDir(appDir).absoluteFilePath("../../../" + primary);
        candidates << QDir(appDir).absoluteFilePath("../../" + primary);
        candidates << QDir(appDir).absoluteFilePath("../" + primary);
        candidates << QDir(appDir).absoluteFilePath(primary);
        // 常见直接指向项目根的 device_config.json
        if (primary == "config/device_config.json") {
            candidates << QDir(appDir).absoluteFilePath("../../../config/device_config.json");
            candidates << QDir(appDir).absoluteFilePath("../../config/device_config.json");
            candidates << QDir(appDir).absoluteFilePath("../config/device_config.json");
            candidates << QDir(appDir).absoluteFilePath("config/device_config.json");
        }
    }

    QString usedPath;
    QByteArray data;
    for (const QString& cand : candidates) {
        QFile file(cand);
        if (!file.exists()) {
            continue;
        }
        if (!file.open(QIODevice::ReadOnly)) {
            qCWarning(configManager) << "无法打开设备配置文件:" << cand << file.errorString();
            continue;
        }
        data = file.readAll();
        file.close();
        usedPath = cand;
        break;
    }

    if (usedPath.isEmpty()) {
        // 简明提示 + Debug可选详细候选列表
        qCWarning(configManager) << "设备配置文件不存在（未找到可用路径）";
#ifdef QT_DEBUG
        bool verboseCandidates = false; // 需要时手动启用，排查环境问题
        if (verboseCandidates) {
            qCDebug(configManager) << "候选路径（Debug）:" << candidates;
        }
#endif
        return QJsonObject();
    }

    QJsonParseError parseError;
    QJsonDocument doc = QJsonDocument::fromJson(data, &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        qCCritical(configManager) << "解析设备配置JSON失败:" << parseError.errorString() << " 路径:" << usedPath;
        return QJsonObject();
    }
    if (!doc.isObject()) {
        qCCritical(configManager) << "设备配置JSON格式错误（非对象） 路径:" << usedPath;
        return QJsonObject();
    }

    qCInfo(configManager) << "设备配置加载成功 路径:" << usedPath;
    m_cachedDeviceConfig = doc.object();
    m_lastDeviceConfigPath = usedPath;
    // 先同步到 StateStore，再广播事件，确保服务能在收到事件后读取到状态
    updateStateStore();
    if (m_eventBus) {
        auto event = std::make_shared<ConfigReloadedEvent>(true);
        m_eventBus->publish(event);
    }
    return m_cachedDeviceConfig;
}

QJsonObject ConfigurationManager::getDeviceConfig(const QString& preferredPath)
{
    if (!m_cachedDeviceConfig.isEmpty()) {
        return m_cachedDeviceConfig;
    }
    // 首次按统一回退策略加载
    QJsonObject obj = loadDeviceConfig(preferredPath);
    if (!obj.isEmpty()) {
        // 先同步到 StateStore，再广播一次配置重载事件（非保存）以通知服务主动重载
        updateStateStore();
        if (m_eventBus) {
            auto event = std::make_shared<ConfigReloadedEvent>(true);
            m_eventBus->publish(event);
        }
    }
    return obj;
}

bool ConfigurationManager::saveDeviceConfig(const QJsonObject& deviceConfig, const QString& deviceConfigPath)
{
    qCDebug(configManager) << "保存设备配置:" << deviceConfigPath;
    
    // 确保目录存在
    QFileInfo fileInfo(deviceConfigPath);
    QDir dir = fileInfo.dir();
    if (!dir.exists() && !dir.mkpath(".")) {
        qCCritical(configManager) << "无法创建配置目录:" << dir.path();
        return false;
    }
    
    // 先备份现有文件
    if (QFile::exists(deviceConfigPath)) {
        QString backupPath = deviceConfigPath + ".bak";
        QFile::remove(backupPath);  // 删除旧备份
        if (!QFile::copy(deviceConfigPath, backupPath)) {
            qCWarning(configManager) << "无法创建备份文件";
        }
    }
    
    // 写入新配置
    QFile file(deviceConfigPath);
    if (!file.open(QIODevice::WriteOnly)) {
        qCCritical(configManager) << "无法打开设备配置文件进行写入:" << file.errorString();
        return false;
    }
    
    QJsonDocument doc(deviceConfig);
    qint64 bytesWritten = file.write(doc.toJson(QJsonDocument::Indented));
    file.close();
    
    if (bytesWritten == -1) {
        qCCritical(configManager) << "写入设备配置文件失败";
        return false;
    }
    
    qCInfo(configManager) << "设备配置保存成功:" << bytesWritten << "字节";
    return true;
}

} // namespace RCS