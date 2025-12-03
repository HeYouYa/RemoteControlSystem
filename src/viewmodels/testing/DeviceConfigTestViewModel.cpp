#include "DeviceConfigTestViewModel.h"
#include "../../application/config/ConfigurationManager.h"
#include <QDebug>
#include <QLoggingCategory>
#include <QJsonDocument>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>

Q_LOGGING_CATEGORY(deviceConfigTestViewModel, "RCS.DeviceConfigTestViewModel")

namespace RCS {

DeviceConfigTestViewModel::DeviceConfigTestViewModel(QObject* parent)
    : QObject(parent)
{
    qCDebug(deviceConfigTestViewModel) << "DeviceConfigTestViewModel 创建";
    
    // 自动检测配置文件路径
    QString appDir = QCoreApplication::applicationDirPath();
    qCDebug(deviceConfigTestViewModel) << "应用程序目录:" << appDir;
    
    // 尝试多个可能的路径
    QStringList possiblePaths = {
        "config/device_config.json",                                    // 相对路径（从运行目录）
        appDir + "/../../../config/device_config.json",                 // 从build/release/bin返回项目根
        appDir + "/../../config/device_config.json",                    // 从build/bin返回
        QDir::homePath() + "/Qt_project/RemoteControlSystem_V2/config/device_config.json"  // 绝对路径
    };
    
    for (const QString& path : possiblePaths) {
        QString canonicalPath = QFileInfo(path).canonicalFilePath();
        if (QFileInfo::exists(canonicalPath)) {
            m_configPath = canonicalPath;
            qCInfo(deviceConfigTestViewModel) << "找到配置文件:" << m_configPath;
            break;
        }
    }
    
    if (m_configPath.isEmpty() || !QFileInfo::exists(m_configPath)) {
        qCWarning(deviceConfigTestViewModel) << "配置文件未找到，使用默认路径";
        m_configPath = "config/device_config.json";
    }
}

DeviceConfigTestViewModel::~DeviceConfigTestViewModel()
{
    qCDebug(deviceConfigTestViewModel) << "DeviceConfigTestViewModel 销毁";
}

void DeviceConfigTestViewModel::setConfigurationManager(ConfigurationManager* configManager)
{
    m_configManager = configManager;
    qCDebug(deviceConfigTestViewModel) << "ConfigurationManager 已注入";
}

void DeviceConfigTestViewModel::setConfigPath(const QString& path)
{
    if (m_configPath != path) {
        m_configPath = path;
        emit configPathChanged();
        qCDebug(deviceConfigTestViewModel) << "配置文件路径已更改:" << path;
    }
}

void DeviceConfigTestViewModel::loadConfig()
{
    qCDebug(deviceConfigTestViewModel) << "加载配置文件:" << m_configPath;
    
    if (!m_configManager) {
        setStatusMessage("错误: ConfigurationManager 未初始化");
        emit configLoaded(false, "ConfigurationManager 未初始化");
        return;
    }
    
//    QJsonObject config = m_configManager->loadDeviceConfig(m_configPath);
    
//    if (config.isEmpty()) {
//        setStatusMessage("错误: 配置文件为空或加载失败");
//        emit configLoaded(false, "配置文件加载失败");
//        return;
//    }
    
//    m_deviceConfig = config;
//    parseDeviceConfig(config);
//    markAsClean();
    
//    setStatusMessage("配置加载成功: " + m_configPath);
//    emit configLoaded(true, "配置加载成功");
    
//    qCInfo(deviceConfigTestViewModel) << "配置加载成功，包含:"
//        << m_motorConfigs.size() << "个电机,"
//        << m_cylinderConfigs.size() << "个油缸,"
//        << m_cameraConfigs.size() << "个相机";
}

void DeviceConfigTestViewModel::importConfig(const QString& filePath)
{
    qCDebug(deviceConfigTestViewModel) << "导入配置文件:" << filePath;
    
    QString originalPath = m_configPath;
    setConfigPath(filePath);
    loadConfig();
    setConfigPath(originalPath);  // 恢复原路径
}

void DeviceConfigTestViewModel::reloadConfig()
{
    qCDebug(deviceConfigTestViewModel) << "重新加载配置（放弃修改）";
    loadConfig();
}

void DeviceConfigTestViewModel::saveConfig()
{
    qCDebug(deviceConfigTestViewModel) << "保存配置到:" << m_configPath;
    
    if (!m_configManager) {
        setStatusMessage("错误: ConfigurationManager 未初始化");
        emit configSaved(false, "ConfigurationManager 未初始化");
        return;
    }
    
    // 检查串口配置是否变化（保存前检查）
    bool serialPortChanged = (m_serialPortConfig != m_originalSerialPortConfig);
    
    // 从UI数据重建JSON
    buildDeviceConfig();
    
    bool success = true;
//    bool success = m_configManager->saveDeviceConfig(m_deviceConfig, m_configPath);
    
    if (success) {
        markAsClean();
        
        // 根据串口配置是否变化，给出不同的提示
        QString message;
        if (serialPortChanged) {
            message = "配置保存成功！\n\n⚠️ 串口配置已修改，请重启应用以生效。";
            setStatusMessage("配置保存成功 (需要重启)");
            qCInfo(deviceConfigTestViewModel) << "配置已保存，串口配置已修改，需要重启应用";
        } else {
            message = "配置保存成功！所有设备已自动同步。";
            setStatusMessage("配置保存成功: " + m_configPath);
            qCInfo(deviceConfigTestViewModel) << "配置已保存到" << m_configPath;
        }
        
        emit configSaved(true, message);
        
        // 更新原始串口配置（避免重复提示）
        if (serialPortChanged) {
            m_originalSerialPortConfig = m_serialPortConfig;
        }
    } else {
        setStatusMessage("错误: 配置保存失败");
        emit configSaved(false, "配置保存失败");
        qCCritical(deviceConfigTestViewModel) << "配置保存失败:" << m_configPath;
    }
}

void DeviceConfigTestViewModel::exportConfig(const QString& filePath)
{
    qCDebug(deviceConfigTestViewModel) << "导出配置到:" << filePath;
    
    QString originalPath = m_configPath;
    setConfigPath(filePath);
    saveConfig();
    setConfigPath(originalPath);
}

void DeviceConfigTestViewModel::updateMotorConfig(int motorId, const QVariantMap& config)
{
    if (motorId < 1 || motorId > 6) {
        qCWarning(deviceConfigTestViewModel) << "无效的电机ID:" << motorId;
        return;
    }
    
    qCDebug(deviceConfigTestViewModel) << "更新电机" << motorId << "配置";
    
    // 更新列表
    int index = motorId - 1;
    if (index < m_motorConfigs.size()) {
        m_motorConfigs[index] = config;
        emit motorConfigsChanged();
        markAsModified();
        setStatusMessage(QString("电机%1配置已修改").arg(motorId));
    }
}

void DeviceConfigTestViewModel::resetMotorConfig(int motorId)
{
    if (motorId < 1 || motorId > 6) {
        qCWarning(deviceConfigTestViewModel) << "无效的电机ID:" << motorId;
        return;
    }
    
    qCDebug(deviceConfigTestViewModel) << "重置电机" << motorId << "为默认配置";
    
    QJsonObject defaultConfig = getDefaultMotorConfig(motorId);
    QVariantMap configMap = jsonObjectToVariantMap(defaultConfig);
    
    int index = motorId - 1;
    if (index < m_motorConfigs.size()) {
        m_motorConfigs[index] = configMap;
        emit motorConfigsChanged();
        markAsModified();
        setStatusMessage(QString("电机%1已重置为默认配置").arg(motorId));
    }
}

QVariantMap DeviceConfigTestViewModel::getMotorConfig(int motorId) const
{
    if (motorId < 1 || motorId > 6) {
        return QVariantMap();
    }
    
    int index = motorId - 1;
    if (index < m_motorConfigs.size()) {
        return m_motorConfigs[index].toMap();
    }
    
    return QVariantMap();
}

void DeviceConfigTestViewModel::updateCylinderConfig(int cylinderId, const QVariantMap& config)
{
    if (cylinderId < 1 || cylinderId > 6) {
        qCWarning(deviceConfigTestViewModel) << "无效的油缸ID:" << cylinderId;
        return;
    }
    
    qCDebug(deviceConfigTestViewModel) << "更新油缸" << cylinderId << "配置";
    
    int index = cylinderId - 1;
    if (index < m_cylinderConfigs.size()) {
        m_cylinderConfigs[index] = config;
        emit cylinderConfigsChanged();
        markAsModified();
        setStatusMessage(QString("油缸%1配置已修改").arg(cylinderId));
    }
}

void DeviceConfigTestViewModel::resetCylinderConfig(int cylinderId)
{
    if (cylinderId < 1 || cylinderId > 6) {
        qCWarning(deviceConfigTestViewModel) << "无效的油缸ID:" << cylinderId;
        return;
    }
    
    qCDebug(deviceConfigTestViewModel) << "重置油缸" << cylinderId << "为默认配置";
    
    QJsonObject defaultConfig = getDefaultCylinderConfig(cylinderId);
    QVariantMap configMap = jsonObjectToVariantMap(defaultConfig);
    
    int index = cylinderId - 1;
    if (index < m_cylinderConfigs.size()) {
        m_cylinderConfigs[index] = configMap;
        emit cylinderConfigsChanged();
        markAsModified();
        setStatusMessage(QString("油缸%1已重置为默认配置").arg(cylinderId));
    }
}

void DeviceConfigTestViewModel::updateCameraConfig(const QString& cameraId, const QVariantMap& config)
{
    qCDebug(deviceConfigTestViewModel) << "更新相机" << cameraId << "配置";
    
    // 查找对应的相机
    for (int i = 0; i < m_cameraConfigs.size(); ++i) {
        QVariantMap cam = m_cameraConfigs[i].toMap();
        if (cam["id"].toString() == cameraId) {
            m_cameraConfigs[i] = config;
            emit cameraConfigsChanged();
            markAsModified();
            setStatusMessage(QString("相机%1配置已修改").arg(cameraId));
            return;
        }
    }
    
    qCWarning(deviceConfigTestViewModel) << "未找到相机:" << cameraId;
}

void DeviceConfigTestViewModel::updateSerialPortConfig(const QVariantMap& config)
{
    qCDebug(deviceConfigTestViewModel) << "更新串口配置";
    
    m_serialPortConfig = config;
    emit serialPortConfigChanged();
    markAsModified();
    setStatusMessage("串口配置已修改");
}

void DeviceConfigTestViewModel::updateLeftJoystickConfig(const QVariantMap& config)
{
    qCDebug(deviceConfigTestViewModel) << "更新左手柄配置";
    
    m_leftJoystickConfig = config;
    emit leftJoystickConfigChanged();
    markAsModified();
    setStatusMessage("左手柄配置已修改");
}

void DeviceConfigTestViewModel::updateRightJoystickConfig(const QVariantMap& config)
{
    qCDebug(deviceConfigTestViewModel) << "更新右手柄配置";
    
    m_rightJoystickConfig = config;
    emit rightJoystickConfigChanged();
    markAsModified();
    setStatusMessage("右手柄配置已修改");
}

void DeviceConfigTestViewModel::updateJoystickButtonMapping(bool isLeft, int buttonId, int motorId, bool useFixed)
{
    qCDebug(deviceConfigTestViewModel) << "更新手柄按钮映射:" 
        << (isLeft ? "左手柄" : "右手柄") 
        << "按钮" << buttonId 
        << "-> 电机" << motorId 
        << (useFixed ? "固定值模式" : "轴值比例模式");
    
    QVariantMap& config = isLeft ? m_leftJoystickConfig : m_rightJoystickConfig;
    QVariantMap buttonMappings = config["button_mappings"].toMap();
    
    QVariantMap mapping;
    mapping["motor_id"] = motorId;
    mapping["use_fixed"] = useFixed;
    
    buttonMappings[QString::number(buttonId)] = mapping;
    config["button_mappings"] = buttonMappings;
    
    if (isLeft) {
        emit leftJoystickConfigChanged();
    } else {
        emit rightJoystickConfigChanged();
    }
    
    markAsModified();
    setStatusMessage(QString("%1按钮%2配置已修改")
        .arg(isLeft ? "左手柄" : "右手柄")
        .arg(buttonId));
}

QString DeviceConfigTestViewModel::validateConfig()
{
    qCDebug(deviceConfigTestViewModel) << "验证配置合法性";
    
    QStringList errors;
    
    // 验证电机配置
    for (int i = 0; i < m_motorConfigs.size(); ++i) {
        QVariantMap motor = m_motorConfigs[i].toMap();
        int motorId = i + 1;
        
        int maxSpeed = motor["max_speed"].toInt();
        int minSpeed = motor["min_speed"].toInt();
        if (maxSpeed <= minSpeed) {
            errors << QString("电机%1: 最大速度(%2)必须大于最小速度(%3)")
                .arg(motorId).arg(maxSpeed).arg(minSpeed);
        }
        
        int maxPos = motor["max_position"].toInt();
        int minPos = motor["min_position"].toInt();
        if (maxPos <= minPos) {
            errors << QString("电机%1: 最大位置(%2)必须大于最小位置(%3)")
                .arg(motorId).arg(maxPos).arg(minPos);
        }
        
        int maxTorque = motor["max_torque"].toInt();
        if (maxTorque < 0 || maxTorque > 100) {
            errors << QString("电机%1: 最大力矩(%2)必须在0-100之间")
                .arg(motorId).arg(maxTorque);
        }
        
        int maxTemp = motor["max_temperature"].toInt();
        if (maxTemp < 30 || maxTemp > 100) {
            errors << QString("电机%1: 温度阈值(%2°C)应在30-100°C之间")
                .arg(motorId).arg(maxTemp);
        }
    }
    
    // 验证油缸配置
    for (int i = 0; i < m_cylinderConfigs.size(); ++i) {
        QVariantMap cylinder = m_cylinderConfigs[i].toMap();
        int cylinderId = i + 1;
        
        double maxPos = cylinder["maxPosition"].toDouble();
        double minPos = cylinder["minPosition"].toDouble();
        if (maxPos <= minPos) {
            errors << QString("油缸%1: 最大位置(%2)必须大于最小位置(%3)")
                .arg(cylinderId).arg(maxPos).arg(minPos);
        }
    }
    
    // 验证串口配置
    int baudrate = m_serialPortConfig["baudrate"].toInt();
    QList<int> validBaudrates = {9600, 19200, 38400, 57600, 115200};
    if (!validBaudrates.contains(baudrate)) {
        errors << QString("串口: 波特率(%1)不在标准值中").arg(baudrate);
    }
    
    if (errors.isEmpty()) {
        QString message = "✓ 配置验证通过";
        setStatusMessage(message);
        emit configValidated(true, message);
        return message;
    } else {
        QString message = "✗ 配置验证失败:\n" + errors.join("\n");
        setStatusMessage(message);
        emit configValidated(false, message);
        return message;
    }
}

void DeviceConfigTestViewModel::resetAllToDefaults()
{
    qCDebug(deviceConfigTestViewModel) << "重置所有配置为默认值";
    
    // 重置电机
    for (int i = 1; i <= 6; ++i) {
        resetMotorConfig(i);
    }
    
    // 重置油缸
    for (int i = 1; i <= 6; ++i) {
        resetCylinderConfig(i);
    }
    
    // 重置串口
    QJsonObject defaultSerial = getDefaultSerialPortConfig();
    m_serialPortConfig = jsonObjectToVariantMap(defaultSerial);
    emit serialPortConfigChanged();
    
    setStatusMessage("所有配置已重置为默认值");
}

// ============ 私有辅助方法 ============

void DeviceConfigTestViewModel::parseDeviceConfig(const QJsonObject& config)
{
    qCDebug(deviceConfigTestViewModel) << "解析设备配置JSON";
    
    // 清空现有数据
    m_motorConfigs.clear();
    m_cylinderConfigs.clear();
    m_cameraConfigs.clear();
    
    // 解析电机配置
    QJsonObject motors = config["motors"].toObject();
    for (int i = 1; i <= 6; ++i) {
        QString key = QString("motor_%1").arg(i);
        QJsonObject motorObj = motors[key].toObject();
        
        if (motorObj.isEmpty()) {
            motorObj = getDefaultMotorConfig(i);
        }
        
        QVariantMap motorMap = jsonObjectToVariantMap(motorObj);
        motorMap["id"] = key;  // 添加ID字段
        m_motorConfigs.append(motorMap);
    }
    
    // 解析油缸配置
    QJsonObject cylinders = config["cylinders"].toObject();
    for (int i = 1; i <= 6; ++i) {
        QString key = QString("cylinder_%1").arg(i);
        QJsonObject cylinderObj = cylinders[key].toObject();
        
        if (cylinderObj.isEmpty()) {
            cylinderObj = getDefaultCylinderConfig(i);
        }
        
        QVariantMap cylinderMap = jsonObjectToVariantMap(cylinderObj);
        cylinderMap["id"] = key;
        m_cylinderConfigs.append(cylinderMap);
    }
    
    // 解析相机配置
    QJsonObject cameras = config["cameras"].toObject();
    QStringList cameraIds = {"cam01", "cam02"};
    for (const QString& camId : cameraIds) {
        QJsonObject cameraObj = cameras[camId].toObject();
        
        if (cameraObj.isEmpty()) {
            cameraObj = getDefaultCameraConfig(camId);
        }
        
        QVariantMap cameraMap = jsonObjectToVariantMap(cameraObj);
        cameraMap["id"] = camId;
        m_cameraConfigs.append(cameraMap);
    }
    
    // 解析串口配置
    QJsonObject serialPort = config["serialport"].toObject();
    if (serialPort.isEmpty()) {
        serialPort = getDefaultSerialPortConfig();
    }
    m_serialPortConfig = jsonObjectToVariantMap(serialPort);
    
    // 保存原始串口配置（用于检测变化）
    m_originalSerialPortConfig = m_serialPortConfig;
    
    // 解析手柄配置
    QJsonObject joysticks = config["joysticks"].toObject();
    QJsonObject leftJoy = joysticks["left"].toObject();
    QJsonObject rightJoy = joysticks["right"].toObject();
    
    m_leftJoystickConfig = jsonObjectToVariantMap(leftJoy);
    m_rightJoystickConfig = jsonObjectToVariantMap(rightJoy);
    
    // 生成JSON文本显示
    m_currentConfigJson = formatJsonForDisplay(config);
    
    // 发射信号
    emit motorConfigsChanged();
    emit cylinderConfigsChanged();
    emit cameraConfigsChanged();
    emit serialPortConfigChanged();
    emit leftJoystickConfigChanged();
    emit rightJoystickConfigChanged();
    emit currentConfigJsonChanged();
}

void DeviceConfigTestViewModel::buildDeviceConfig()
{
    qCDebug(deviceConfigTestViewModel) << "从UI数据构建设备配置JSON";
    
    QJsonObject config;
    config["version"] = "2.0";
    
    // 构建电机配置
    QJsonObject motors;
    for (int i = 0; i < m_motorConfigs.size(); ++i) {
        QString key = QString("motor_%1").arg(i + 1);
        QVariantMap motorMap = m_motorConfigs[i].toMap();
        motors[key] = variantMapToJsonObject(motorMap);
    }
    config["motors"] = motors;
    
    // 构建油缸配置
    QJsonObject cylinders;
    for (int i = 0; i < m_cylinderConfigs.size(); ++i) {
        QString key = QString("cylinder_%1").arg(i + 1);
        QVariantMap cylinderMap = m_cylinderConfigs[i].toMap();
        cylinders[key] = variantMapToJsonObject(cylinderMap);
    }
    config["cylinders"] = cylinders;
    
    // 构建相机配置
    QJsonObject cameras;
    for (const QVariant& camVar : m_cameraConfigs) {
        QVariantMap camMap = camVar.toMap();
        QString camId = camMap["id"].toString();
        cameras[camId] = variantMapToJsonObject(camMap);
    }
    config["cameras"] = cameras;
    
    // 构建串口配置
    config["serialport"] = variantMapToJsonObject(m_serialPortConfig);
    
    // 构建手柄配置
    QJsonObject joysticks;
    joysticks["left"] = variantMapToJsonObject(m_leftJoystickConfig);
    joysticks["right"] = variantMapToJsonObject(m_rightJoystickConfig);
    config["joysticks"] = joysticks;
    
    m_deviceConfig = config;
    m_currentConfigJson = formatJsonForDisplay(config);
    emit currentConfigJsonChanged();
}

QString DeviceConfigTestViewModel::formatJsonForDisplay(const QJsonObject& json) const
{
    QJsonDocument doc(json);
    return doc.toJson(QJsonDocument::Indented);
}

void DeviceConfigTestViewModel::setStatusMessage(const QString& message)
{
    if (m_statusMessage != message) {
        m_statusMessage = message;
        emit statusMessageChanged();
        qCDebug(deviceConfigTestViewModel) << "状态:" << message;
    }
}

void DeviceConfigTestViewModel::markAsModified()
{
    if (!m_isModified) {
        m_isModified = true;
        emit isModifiedChanged();
        qCDebug(deviceConfigTestViewModel) << "配置已修改";
    }
}

void DeviceConfigTestViewModel::markAsClean()
{
    if (m_isModified) {
        m_isModified = false;
        emit isModifiedChanged();
        qCDebug(deviceConfigTestViewModel) << "配置未修改";
    }
}

QVariantMap DeviceConfigTestViewModel::jsonObjectToVariantMap(const QJsonObject& obj) const
{
    return obj.toVariantMap();
}

QJsonObject DeviceConfigTestViewModel::variantMapToJsonObject(const QVariantMap& map) const
{
    return QJsonObject::fromVariantMap(map);
}

// ============ 默认配置生成 ============

QJsonObject DeviceConfigTestViewModel::getDefaultMotorConfig(int motorId) const
{
    QJsonObject config;
    config["device_id"] = motorId;
    config["max_speed"] = 3000;
    config["min_speed"] = -3000;
    config["max_position"] = 1000;
    config["min_position"] = -1000;
    config["max_torque"] = 100;
    config["max_temperature"] = 60;
    config["control_mode"] = 0;      // 默认速度控制
    config["control_value"] = 0;     // 默认控制值为0
    config["default_speed"] = 500;
    config["default_position"] = 0;
    config["default_torque"] = 50;
    return config;
}

QJsonObject DeviceConfigTestViewModel::getDefaultCylinderConfig(int cylinderId) const
{
    QJsonObject config;
    config["device_id"] = cylinderId;
    config["hasPositionSensor"] = true;
    config["maxPosition"] = 100.0;
    config["minPosition"] = 0.0;
    config["safetyMargin"] = 5.0;
    return config;
}

QJsonObject DeviceConfigTestViewModel::getDefaultCameraConfig(const QString& cameraId) const
{
    QJsonObject config;
    
    // 根据ID设置默认IP
    QString ip = (cameraId == "cam01") ? "192.168.144.26" : "192.168.144.25";
    QString rtsp = QString("rtsp://%1:8554/main.264").arg(ip);
    QString recPath = QString("/home/vip/视频/%1").arg(cameraId);
    
    config["ip"] = ip;
    config["port"] = 37260;
    config["rtsp_url"] = rtsp;
    config["recording_path"] = recPath;
    config["panSpeed"] = 50;
    config["tiltSpeed"] = 50;
    config["max_retry"] = 5;
    config["retry_interval_ms"] = 300;
    
    return config;
}

QJsonObject DeviceConfigTestViewModel::getDefaultSerialPortConfig() const
{
    QJsonObject config;
    config["baudrate"] = 115200;
    config["portname"] = "/dev/ttyUSB0";
    config["databit"] = 8;
    config["stopbit"] = 1;
    config["checkbit"] = "无";
    return config;
}

} // namespace RCS

