#include "JoystickConfigRepository.h"
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QDebug>

Q_LOGGING_CATEGORY(joystickConfigRepo, "RCS.JoystickConfigRepo")

namespace RCS {

JoystickConfigRepository::JoystickConfigRepository(QObject* parent)
    : QObject(parent)
    , m_version("1.0")
{
    qCDebug(joystickConfigRepo) << "创建JoystickConfigRepository";
}

JoystickConfigRepository::~JoystickConfigRepository()
{
    qCDebug(joystickConfigRepo) << "销毁JoystickConfigRepository";
}

// ========== 配置加载 ==========

bool JoystickConfigRepository::loadConfig(const QString& filePath)
{
    qCDebug(joystickConfigRepo) << "加载配置文件:" << filePath;
    
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        QString error = QString("无法打开配置文件: %1").arg(file.errorString());
        qCWarning(joystickConfigRepo) << error;
        emit configError(error);
        return false;
    }
    
    QByteArray data = file.readAll();
    file.close();
    
    QJsonParseError parseError;
    QJsonDocument doc = QJsonDocument::fromJson(data, &parseError);
    
    if (parseError.error != QJsonParseError::NoError) {
        QString error = QString("JSON解析错误: %1").arg(parseError.errorString());
        qCWarning(joystickConfigRepo) << error;
        emit configError(error);
        return false;
    }
    
    if (!parseJsonConfig(doc.object())) {
        emit configError("配置格式错误");
        return false;
    }
    
    qCDebug(joystickConfigRepo) << "配置加载成功";
    emit configLoaded();
    return true;
}

bool JoystickConfigRepository::saveConfig(const QString& filePath)
{
    qCDebug(joystickConfigRepo) << "保存配置文件:" << filePath;
    
    QJsonObject root = generateJsonConfig();
    QJsonDocument doc(root);
    
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly)) {
        QString error = QString("无法保存配置文件: %1").arg(file.errorString());
        qCWarning(joystickConfigRepo) << error;
        emit configError(error);
        return false;
    }
    
    file.write(doc.toJson(QJsonDocument::Indented));
    file.close();
    
    qCDebug(joystickConfigRepo) << "配置保存成功";
    emit configSaved();
    return true;
}

// ========== 映射获取 ==========

QMap<QString, DeviceMapping> JoystickConfigRepository::getButtonMappings(int joystickId) const
{
    QMap<QString, DeviceMapping> result;
    QString prefix = QString("js%1_btn").arg(joystickId);
    
    for (auto it = m_buttonMappings.begin(); it != m_buttonMappings.end(); ++it) {
        if (it.key().startsWith(prefix)) {
            result.insert(it.key(), it.value());
        }
    }
    
    return result;
}

QMap<QString, DeviceMapping> JoystickConfigRepository::getAxisMappings(int joystickId) const
{
    QMap<QString, DeviceMapping> result;
    QString prefix = QString("js%1_axis").arg(joystickId);
    
    for (auto it = m_axisMappings.begin(); it != m_axisMappings.end(); ++it) {
        if (it.key().startsWith(prefix)) {
            result.insert(it.key(), it.value());
        }
    }
    
    return result;
}

DeviceMapping JoystickConfigRepository::getButtonMapping(int joystickId, int button) const
{
    QString key = QString("js%1_btn%2").arg(joystickId).arg(button);
    return m_buttonMappings.value(key, DeviceMapping());
}

DeviceMapping JoystickConfigRepository::getAxisMapping(int joystickId, int axis) const
{
    QString key = QString("js%1_axis%2").arg(joystickId).arg(axis);
    return m_axisMappings.value(key, DeviceMapping());
}

// ========== 映射设置 ==========

void JoystickConfigRepository::setButtonMapping(int joystickId, int button, const DeviceMapping& mapping)
{
    QString key = QString("js%1_btn%2").arg(joystickId).arg(button);
    m_buttonMappings[key] = mapping;
    qCDebug(joystickConfigRepo) << "设置按钮映射:" << key;
}

void JoystickConfigRepository::setAxisMapping(int joystickId, int axis, const DeviceMapping& mapping)
{
    QString key = QString("js%1_axis%2").arg(joystickId).arg(axis);
    m_axisMappings[key] = mapping;
    qCDebug(joystickConfigRepo) << "设置轴映射:" << key;
}

void JoystickConfigRepository::clearMappings()
{
    m_buttonMappings.clear();
    m_axisMappings.clear();
    qCDebug(joystickConfigRepo) << "清空所有映射";
}

// ========== 配置信息 ==========

QString JoystickConfigRepository::getConfigVersion() const
{
    return m_version;
}

QString JoystickConfigRepository::getConfigDescription() const
{
    return m_description;
}

// ========== 解析JSON ==========

bool JoystickConfigRepository::parseJsonConfig(const QJsonObject& root)
{
    m_version = root["version"].toString("1.0");
    m_description = root["description"].toString();
    
    QJsonArray joysticks = root["joysticks"].toArray();
    
    for (const QJsonValue& value : joysticks) {
        QJsonObject jsObj = value.toObject();
        int jsId = jsObj["id"].toInt();
        
        // 解析按钮映射
        QJsonArray buttonMappings = jsObj["button_mappings"].toArray();
        for (const QJsonValue& btnValue : buttonMappings) {
            QJsonObject btnObj = btnValue.toObject();
            int button = btnObj["button"].toInt();
            DeviceMapping mapping = parseMapping(btnObj);
            setButtonMapping(jsId, button, mapping);
        }
        
        // 解析轴映射
        QJsonArray axisMappings = jsObj["axis_mappings"].toArray();
        for (const QJsonValue& axisValue : axisMappings) {
            QJsonObject axisObj = axisValue.toObject();
            int axis = axisObj["axis"].toInt();
            DeviceMapping mapping = parseMapping(axisObj);
            setAxisMapping(jsId, axis, mapping);
        }
    }
    
    qCDebug(joystickConfigRepo) << "解析配置: 按钮映射" << m_buttonMappings.size()
                                << "轴映射" << m_axisMappings.size();
    return true;
}

DeviceMapping JoystickConfigRepository::parseMapping(const QJsonObject& obj) const
{
    DeviceMapping mapping;
    
    QString targetType = obj["target_type"].toString();
    if (targetType == "motor") {
        mapping.targetType = DeviceMapping::Motor;
    } else if (targetType == "cylinder") {
        mapping.targetType = DeviceMapping::Cylinder;
    }
    
    mapping.targetId = obj["target_id"].toInt();
    mapping.scale = obj["scale"].toDouble(1.0);
    mapping.invert = obj["invert"].toBool(false);
    
    return mapping;
}

// ========== 生成JSON ==========

QJsonObject JoystickConfigRepository::generateJsonConfig() const
{
    QJsonObject root;
    root["version"] = m_version;
    root["description"] = m_description;
    
    // TODO: 生成joysticks数组
    // 暂时简化实现
    
    return root;
}

QJsonObject JoystickConfigRepository::mappingToJson(const DeviceMapping& mapping) const
{
    QJsonObject obj;
    
    obj["target_type"] = (mapping.targetType == DeviceMapping::Motor) ? "motor" : "cylinder";
    obj["target_id"] = mapping.targetId;
    obj["scale"] = mapping.scale;
    obj["invert"] = mapping.invert;
    
    return obj;
}

} // namespace RCS

