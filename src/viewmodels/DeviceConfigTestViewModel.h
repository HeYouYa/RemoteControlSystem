#ifndef DEVICECONFIGTESTVIEWMODEL_H
#define DEVICECONFIGTESTVIEWMODEL_H

#include <QObject>
#include <QString>
#include <QJsonObject>
#include <QJsonArray>
#include <QVariantMap>
#include <QVariantList>

namespace RCS {

class ConfigurationManager;

/**
 * @brief 设备配置测试ViewModel
 * 
 * 用于测试设备配置的加载、编辑、保存、验证功能
 * 支持电机、油缸、相机的配置管理
 */
class DeviceConfigTestViewModel : public QObject
{
    Q_OBJECT
    
    // 配置文件路径
    Q_PROPERTY(QString configPath READ configPath WRITE setConfigPath NOTIFY configPathChanged)
    
    // 当前配置JSON（只读显示）
    Q_PROPERTY(QString currentConfigJson READ currentConfigJson NOTIFY currentConfigJsonChanged)
    
    // 电机配置列表（用于UI显示）
    Q_PROPERTY(QVariantList motorConfigs READ motorConfigs NOTIFY motorConfigsChanged)
    
    // 油缸配置列表
    Q_PROPERTY(QVariantList cylinderConfigs READ cylinderConfigs NOTIFY cylinderConfigsChanged)
    
    // 相机配置列表
    Q_PROPERTY(QVariantList cameraConfigs READ cameraConfigs NOTIFY cameraConfigsChanged)
    
    // 串口配置
    Q_PROPERTY(QVariantMap serialPortConfig READ serialPortConfig NOTIFY serialPortConfigChanged)
    
    // 手柄配置
    Q_PROPERTY(QVariantMap leftJoystickConfig READ leftJoystickConfig NOTIFY leftJoystickConfigChanged)
    Q_PROPERTY(QVariantMap rightJoystickConfig READ rightJoystickConfig NOTIFY rightJoystickConfigChanged)
    
    // 状态信息
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusMessageChanged)
    Q_PROPERTY(bool isModified READ isModified NOTIFY isModifiedChanged)
    
public:
    explicit DeviceConfigTestViewModel(QObject* parent = nullptr);
    ~DeviceConfigTestViewModel() override;
    
    // 属性访问器
    QString configPath() const { return m_configPath; }
    void setConfigPath(const QString& path);
    
    QString currentConfigJson() const { return m_currentConfigJson; }
    
    QVariantList motorConfigs() const { return m_motorConfigs; }
    QVariantList cylinderConfigs() const { return m_cylinderConfigs; }
    QVariantList cameraConfigs() const { return m_cameraConfigs; }
    QVariantMap serialPortConfig() const { return m_serialPortConfig; }
    QVariantMap leftJoystickConfig() const { return m_leftJoystickConfig; }
    QVariantMap rightJoystickConfig() const { return m_rightJoystickConfig; }
    
    QString statusMessage() const { return m_statusMessage; }
    bool isModified() const { return m_isModified; }
    
    // 依赖注入
    void setConfigurationManager(ConfigurationManager* configManager);
    
public slots:
    // ============ 配置加载 ============
    /**
     * @brief 加载配置文件
     */
    void loadConfig();
    
    /**
     * @brief 从文件导入配置
     * @param filePath 配置文件路径
     */
    void importConfig(const QString& filePath);
    
    /**
     * @brief 重新加载配置（放弃修改）
     */
    void reloadConfig();
    
    // ============ 配置保存 ============
    /**
     * @brief 保存配置到当前文件
     */
    void saveConfig();
    
    /**
     * @brief 导出配置到指定文件
     * @param filePath 目标文件路径
     */
    void exportConfig(const QString& filePath);
    
    // ============ 电机配置编辑 ============
    /**
     * @brief 更新电机配置
     * @param motorId 电机ID (1-6)
     * @param config 电机配置（QVariantMap）
     */
    void updateMotorConfig(int motorId, const QVariantMap& config);
    
    /**
     * @brief 重置电机配置为默认值
     * @param motorId 电机ID (1-6)
     */
    void resetMotorConfig(int motorId);
    
    /**
     * @brief 获取指定电机的配置
     * @param motorId 电机ID (1-6)
     * @return 电机配置
     */
    QVariantMap getMotorConfig(int motorId) const;
    
    // ============ 油缸配置编辑 ============
    /**
     * @brief 更新油缸配置
     * @param cylinderId 油缸ID (1-6)
     * @param config 油缸配置
     */
    void updateCylinderConfig(int cylinderId, const QVariantMap& config);
    
    /**
     * @brief 重置油缸配置为默认值
     * @param cylinderId 油缸ID (1-6)
     */
    void resetCylinderConfig(int cylinderId);
    
    // ============ 相机配置编辑 ============
    /**
     * @brief 更新相机配置
     * @param cameraId 相机ID ("cam01", "cam02")
     * @param config 相机配置
     */
    void updateCameraConfig(const QString& cameraId, const QVariantMap& config);
    
    // ============ 串口配置编辑 ============
    /**
     * @brief 更新串口配置
     * @param config 串口配置
     */
    void updateSerialPortConfig(const QVariantMap& config);
    
    // ============ 手柄配置编辑 ============
    /**
     * @brief 更新左手柄配置
     * @param config 手柄配置
     */
    void updateLeftJoystickConfig(const QVariantMap& config);
    
    /**
     * @brief 更新右手柄配置
     * @param config 手柄配置
     */
    void updateRightJoystickConfig(const QVariantMap& config);
    
    /**
     * @brief 更新手柄按钮映射
     * @param isLeft true=左手柄, false=右手柄
     * @param buttonId 按钮ID (0-5)
     * @param motorId 电机ID (1-6)
     * @param useFixed 是否使用固定值模式
     */
    Q_INVOKABLE void updateJoystickButtonMapping(bool isLeft, int buttonId, int motorId, bool useFixed);
    
    // ============ 配置验证 ============
    /**
     * @brief 验证配置的合法性
     * @return 验证结果消息
     */
    QString validateConfig();
    
    /**
     * @brief 重置所有配置为默认值
     */
    void resetAllToDefaults();
    
signals:
    void configPathChanged();
    void currentConfigJsonChanged();
    void motorConfigsChanged();
    void cylinderConfigsChanged();
    void cameraConfigsChanged();
    void serialPortConfigChanged();
    void leftJoystickConfigChanged();
    void rightJoystickConfigChanged();
    void statusMessageChanged();
    void isModifiedChanged();
    
    // 操作结果信号
    void configLoaded(bool success, const QString& message);
    void configSaved(bool success, const QString& message);
    void configValidated(bool valid, const QString& message);
    
    // 导航信号
    void backRequested();
    
private:
    // 辅助方法
    void parseDeviceConfig(const QJsonObject& config);
    void buildDeviceConfig();
    QString formatJsonForDisplay(const QJsonObject& json) const;
    void setStatusMessage(const QString& message);
    void markAsModified();
    void markAsClean();
    
    QVariantMap jsonObjectToVariantMap(const QJsonObject& obj) const;
    QJsonObject variantMapToJsonObject(const QVariantMap& map) const;
    
    // 默认配置生成
    QJsonObject getDefaultMotorConfig(int motorId) const;
    QJsonObject getDefaultCylinderConfig(int cylinderId) const;
    QJsonObject getDefaultCameraConfig(const QString& cameraId) const;
    QJsonObject getDefaultSerialPortConfig() const;
    
    // 依赖
    ConfigurationManager* m_configManager = nullptr;
    
    // 数据
    QString m_configPath = "config/device_config.json";
    QJsonObject m_deviceConfig;
    QString m_currentConfigJson;
    
    QVariantList m_motorConfigs;
    QVariantList m_cylinderConfigs;
    QVariantList m_cameraConfigs;
    QVariantMap m_serialPortConfig;
    QVariantMap m_leftJoystickConfig;
    QVariantMap m_rightJoystickConfig;
    
    // 原始配置（用于检测变化）
    QVariantMap m_originalSerialPortConfig;
    
    // 状态
    QString m_statusMessage;
    bool m_isModified = false;
};

} // namespace RCS

#endif // DEVICECONFIGTESTVIEWMODEL_H



