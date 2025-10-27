#ifndef RCS_JOYSTICK_CONFIG_REPOSITORY_H
#define RCS_JOYSTICK_CONFIG_REPOSITORY_H

#include <QObject>
#include <QString>
#include <QJsonObject>
#include <QJsonArray>
#include <QLoggingCategory>
#include "../../services/input/JoystickService.h"

Q_DECLARE_LOGGING_CATEGORY(joystickConfigRepo)

namespace RCS {

/**
 * @brief 手柄配置仓库
 * 
 * 负责加载和保存手柄映射配置
 */
class JoystickConfigRepository : public QObject {
    Q_OBJECT
    
public:
    explicit JoystickConfigRepository(QObject* parent = nullptr);
    ~JoystickConfigRepository();
    
    // ========== 配置加载 ==========
    bool loadConfig(const QString& filePath);
    bool saveConfig(const QString& filePath);
    
    // ========== 映射获取 ==========
    QMap<QString, DeviceMapping> getButtonMappings(int joystickId) const;
    QMap<QString, DeviceMapping> getAxisMappings(int joystickId) const;
    DeviceMapping getButtonMapping(int joystickId, int button) const;
    DeviceMapping getAxisMapping(int joystickId, int axis) const;
    
    // ========== 映射设置 ==========
    void setButtonMapping(int joystickId, int button, const DeviceMapping& mapping);
    void setAxisMapping(int joystickId, int axis, const DeviceMapping& mapping);
    void clearMappings();
    
    // ========== 配置信息 ==========
    QString getConfigVersion() const;
    QString getConfigDescription() const;
    
signals:
    void configLoaded();
    void configSaved();
    void configError(const QString& error);
    
private:
    // ========== 解析JSON ==========
    bool parseJsonConfig(const QJsonObject& root);
    DeviceMapping parseMapping(const QJsonObject& obj) const;
    
    // ========== 生成JSON ==========
    QJsonObject generateJsonConfig() const;
    QJsonObject mappingToJson(const DeviceMapping& mapping) const;
    
    // ========== 数据存储 ==========
    QString m_version;
    QString m_description;
    
    // key格式: "js{id}_btn{button}" 或 "js{id}_axis{axis}"
    QMap<QString, DeviceMapping> m_buttonMappings;
    QMap<QString, DeviceMapping> m_axisMappings;
};

} // namespace RCS

#endif // RCS_JOYSTICK_CONFIG_REPOSITORY_H

