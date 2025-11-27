#include "ConfigurationManager.h"
#include "../../events/ConfigEvents.h"
#include <QFile>
#include <QDir>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QMutexLocker>
#include <QCoreApplication>
#include <QFileInfo>

Q_LOGGING_CATEGORY(configManager, "RCS.Config.Manager")

namespace RCS {

ConfigurationManager::ConfigurationManager(QObject* parent)
    : QObject(parent)
{
    qCDebug(configManager) << "创建配置管理器";
}

ConfigurationManager::~ConfigurationManager()
{
    qCDebug(configManager) << "销毁配置管理器";
    if (m_isInitialized && m_isModified) {
        saveDeviceConfig();
    }
}

bool ConfigurationManager::initialize(const QString& deviceConfigPath)
{
    QMutexLocker locker(&m_mutex);
    
    if (m_isInitialized) {
        qCWarning(configManager) << "配置管理器已经初始化";
        return true;
    }
    
    qCDebug(configManager) << "初始化配置管理器，路径:" << deviceConfigPath;
    
    m_deviceConfigPath = deviceConfigPath;
    
    // 查找配置文件
    m_resolvedConfigPath = findConfigFile(deviceConfigPath);
    
    if (m_resolvedConfigPath.isEmpty()) {
        qCWarning(configManager) << "配置文件不存在:" << deviceConfigPath;
        m_isInitialized = true;
        return true;  // 允许不存在配置文件的情况
    }
    
    // 加载配置
    if (!loadDeviceConfig()) {
        qCWarning(configManager) << "加载配置失败";
    }
    
    m_isInitialized = true;
    qCDebug(configManager) << "配置管理器初始化完成";
    return true;
}

void ConfigurationManager::setEventBus(IEventBus* eventBus)
{
    m_eventBus = eventBus;
    qCDebug(configManager) << "事件总线已注入";
}

void ConfigurationManager::shutdown()
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_isInitialized) {
        return;
    }
    
    qCDebug(configManager) << "关闭配置管理器";
    
    if (m_isModified) {
        saveDeviceConfig();
    }
    
    m_isInitialized = false;
    qCDebug(configManager) << "配置管理器已关闭";
}

bool ConfigurationManager::loadDeviceConfig()
{
    qCDebug(configManager) << "加载设备配置:" << m_resolvedConfigPath;
    
    if (m_resolvedConfigPath.isEmpty()) {
        qCWarning(configManager) << "配置文件路径为空";
        return false;
    }
    
    QFile file(m_resolvedConfigPath);
    if (!file.open(QIODevice::ReadOnly)) {
        qCWarning(configManager) << "无法打开配置文件:" << file.errorString();
        return false;
    }
    
    QByteArray data = file.readAll();
    file.close();
    
    QJsonParseError parseError;
    QJsonDocument doc = QJsonDocument::fromJson(data, &parseError);
    
    if (parseError.error != QJsonParseError::NoError) {
        qCCritical(configManager) << "JSON解析错误:" << parseError.errorString();
        return false;
    }
    
    if (!doc.isObject()) {
        qCCritical(configManager) << "配置文件格式错误（非对象）";
        return false;
    }
    
    m_deviceConfig = doc.object();
    m_isConfigLoaded = true;
    markAsClean();
    
    qCInfo(configManager) << "设备配置加载成功";
    
    // 发布配置加载事件
    if (m_eventBus) {
        auto event = std::make_shared<ConfigReloadedEvent>(true);
        m_eventBus->publish(event);
    }
    
    return true;
}

bool ConfigurationManager::saveDeviceConfig()
{
    QMutexLocker locker(&m_mutex);
    
    qCDebug(configManager) << "保存设备配置:" << m_resolvedConfigPath;
    
    if (m_resolvedConfigPath.isEmpty()) {
        qCWarning(configManager) << "配置文件路径为空";
        return false;
    }
    
    // 确保目录存在
    if (!ensureConfigDirectory(m_resolvedConfigPath)) {
        qCCritical(configManager) << "无法创建配置目录";
        return false;
    }
    
    // 备份现有文件
    if (QFile::exists(m_resolvedConfigPath)) {
        QString backupPath = m_resolvedConfigPath + ".bak";
        QFile::remove(backupPath);
        QFile::copy(m_resolvedConfigPath, backupPath);
    }
    
    // 写入新配置
    QFile file(m_resolvedConfigPath);
    if (!file.open(QIODevice::WriteOnly)) {
        qCCritical(configManager) << "无法打开配置文件进行写入:" << file.errorString();
        return false;
    }
    
    QJsonDocument doc(m_deviceConfig);
    qint64 bytesWritten = file.write(doc.toJson(QJsonDocument::Indented));
    file.close();
    
    if (bytesWritten == -1) {
        qCCritical(configManager) << "写入配置文件失败";
        return false;
    }
    
    markAsClean();
    qCInfo(configManager) << "设备配置保存成功:" << bytesWritten << "字节";
    
    // 发布配置保存事件
    if (m_eventBus) {
        auto event = std::make_shared<ConfigSavedEvent>(true);
        m_eventBus->publish(event);
    }
    
    return true;
}

bool ConfigurationManager::reloadDeviceConfig()
{
    qCDebug(configManager) << "重新加载设备配置";
    
    bool success = loadDeviceConfig();
    
    if (success) {
        publishConfigUpdateEvents();
    }
    
    return success;
}

QJsonObject ConfigurationManager::getDeviceConfig() const
{
    QMutexLocker locker(&m_mutex);
    return m_deviceConfig;
}

void ConfigurationManager::updateDeviceConfig(const QJsonObject& deviceConfig, bool notifyServices)
{
    QMutexLocker locker(&m_mutex);
    
    m_deviceConfig = deviceConfig;
    markAsModified();
    
    if (notifyServices) {
        locker.unlock();
        publishConfigUpdateEvents();
    }
}

bool ConfigurationManager::saveAndApplyConfig()
{
    bool success = saveDeviceConfig();
    
    if (success) {
        publishConfigUpdateEvents();
    }
    
    return success;
}

QString ConfigurationManager::findConfigFile(const QString& relativePath) const
{
    QString appDir = QCoreApplication::applicationDirPath();
    QStringList candidates;
    
    // 添加候选路径
    candidates << relativePath;
    
    if (QFileInfo(relativePath).isRelative()) {
        candidates << QDir(appDir).absoluteFilePath("../../../" + relativePath);
        candidates << QDir(appDir).absoluteFilePath("../../" + relativePath);
        candidates << QDir(appDir).absoluteFilePath("../" + relativePath);
        candidates << QDir(appDir).absoluteFilePath(relativePath);
    }
    
    // 查找第一个存在的文件
    for (const QString& candidate : candidates) {
        if (QFile::exists(candidate)) {
            qCDebug(configManager) << "找到配置文件:" << candidate;
            return candidate;
        }
    }
    
    qCWarning(configManager) << "未找到配置文件，候选路径:" << candidates;
    return QString();
}

bool ConfigurationManager::ensureConfigDirectory(const QString& filePath) const
{
    QFileInfo fileInfo(filePath);
    QDir dir = fileInfo.dir();
    
    if (!dir.exists()) {
        if (!dir.mkpath(".")) {
            qCCritical(configManager) << "无法创建配置目录:" << dir.absolutePath();
            return false;
        }
        qCDebug(configManager) << "配置目录已创建:" << dir.absolutePath();
    }
    
    return true;
}

void ConfigurationManager::markAsModified()
{
    if (!m_isModified) {
        m_isModified = true;
        qCDebug(configManager) << "配置已标记为修改";
        emit configModified();
    }
}

void ConfigurationManager::markAsClean()
{
    if (m_isModified) {
        m_isModified = false;
        qCDebug(configManager) << "配置已标记为干净";
    }
}

void ConfigurationManager::publishConfigUpdateEvents()
{
    if (!m_eventBus) {
        return;
    }
    
    qCDebug(configManager) << "发布配置更新事件";
    
    auto event = std::make_shared<ConfigReloadedEvent>(true);
    m_eventBus->publish(event);
}

} // namespace RCS