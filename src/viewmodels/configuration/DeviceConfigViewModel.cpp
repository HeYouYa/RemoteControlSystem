#include "DeviceConfigViewModel.h"
#include "../../application/config/ConfigurationManager.h"
#include "../../common/interfaces/IEvent.h"
#include "../../events/ConfigEvents.h"
#include <QDebug>
#include <QLoggingCategory>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonValue>
#include <QRegularExpression>
#include <QSet>

Q_LOGGING_CATEGORY(deviceConfigViewModel, "RCS.DeviceConfigViewModel")

namespace RCS {

DeviceConfigViewModel::DeviceConfigViewModel(QObject* parent)
    : BaseViewModel(parent)
{
    qCDebug(deviceConfigViewModel) << "DeviceConfigViewModel 创建";
}

DeviceConfigViewModel::~DeviceConfigViewModel()
{
    qCDebug(deviceConfigViewModel) << "DeviceConfigViewModel 销毁";
}

// ========== 依赖注入 ==========

void DeviceConfigViewModel::setConfigurationManager(ConfigurationManager* manager)
{
    m_configManager = manager;
    qCDebug(deviceConfigViewModel) << "ConfigurationManager 已注入";
}

void DeviceConfigViewModel::setEventBus(IEventBus* bus)
{
    m_eventBus = bus;
    qCDebug(deviceConfigViewModel) << "EventBus 已注入";
}

// ========== 重写基类方法 ==========

void DeviceConfigViewModel::initialize()
{
    if (isInitialized()) {
        return;
    }
    
    qCDebug(deviceConfigViewModel) << "初始化 DeviceConfigViewModel";
    
    if (!m_configManager) {
        setErrorMessage("ConfigurationManager 未注入");
        qCWarning(deviceConfigViewModel) << "初始化失败: ConfigurationManager 未注入";
        return;
    }
    
    // 从 ConfigurationManager 加载配置
    loadConfigFromManager();
    
    BaseViewModel::initialize();
    qCInfo(deviceConfigViewModel) << "DeviceConfigViewModel 初始化完成";
}

void DeviceConfigViewModel::cleanup()
{
    qCDebug(deviceConfigViewModel) << "清理 DeviceConfigViewModel";
    
    m_motorConfigs.clear();
    m_cylinderConfigs.clear();
    m_joystickConfigs.clear();
    m_cameraConfigs.clear();
    m_hasUnsavedChanges = false;
    
    BaseViewModel::cleanup();
}

// ========== 配置加载 ==========

void DeviceConfigViewModel::loadConfigFromManager()
{
    if (!m_configManager) {
        qCWarning(deviceConfigViewModel) << "无法加载配置: ConfigurationManager 未注入";
        return;
    }
    
    setLoadingState(true);
    
    QJsonObject config = m_configManager->getDeviceConfig();
    
    if (config.isEmpty()) {
        qCWarning(deviceConfigViewModel) << "设备配置为空";
        setLoadingState(false);
        return;
    }
    
    // 清空现有数据
    m_motorConfigs.clear();
    m_cylinderConfigs.clear();
    m_joystickConfigs.clear();
    m_cameraConfigs.clear();
    m_pathConfig.clear();
    
    // 解析电机配置 (motors 是一个对象，键为 motor_1, motor_2, ...)
    QJsonObject motors = config["motors"].toObject();
    for (int i = 1; i <= 6; ++i) {
        QString key = QString("motor_%1").arg(i);
        QJsonObject motorObj = motors[key].toObject();
        
        if (!motorObj.isEmpty()) {
            QVariantMap motorMap = motorObj.toVariantMap();
            // 确保 device_id 存在
            if (!motorMap.contains("device_id")) {
                motorMap["device_id"] = i;
            }
            m_motorConfigs.append(motorMap);
        }
    }
    
    // 解析油缸配置 (cylinders 是一个对象，键为 cylinder_1, cylinder_2, ...)
    QJsonObject cylinders = config["cylinders"].toObject();
    for (int i = 1; i <= 6; ++i) {
        QString key = QString("cylinder_%1").arg(i);
        QJsonObject cylinderObj = cylinders[key].toObject();
        
        if (!cylinderObj.isEmpty()) {
            QVariantMap cylinderMap = cylinderObj.toVariantMap();
            // 确保 device_id 存在
            if (!cylinderMap.contains("device_id")) {
                cylinderMap["device_id"] = i;
            }
            m_cylinderConfigs.append(cylinderMap);
        }
    }
    
    // 解析手柄配置 (joysticks 是一个对象，键为 left, right)
    QJsonObject joysticks = config["joysticks"].toObject();
    QJsonObject leftJoy = joysticks["left"].toObject();
    QJsonObject rightJoy = joysticks["right"].toObject();
    
    if (!leftJoy.isEmpty()) {
        QVariantMap leftMap = leftJoy.toVariantMap();
        // 确保 id 存在
        if (!leftMap.contains("id")) {
            leftMap["id"] = 0;
        }
        m_joystickConfigs.append(leftMap);
    }
    if (!rightJoy.isEmpty()) {
        QVariantMap rightMap = rightJoy.toVariantMap();
        // 确保 id 存在
        if (!rightMap.contains("id")) {
            rightMap["id"] = 1;
        }
        m_joystickConfigs.append(rightMap);
    }
    
    // 解析相机配置 (cameras 可能是数组或对象)
    QJsonValue camerasValue = config["cameras"];
    if (camerasValue.isArray()) {
        // 相机配置是数组格式
        QJsonArray camerasArray = camerasValue.toArray();
        for (int i = 0; i < camerasArray.size(); ++i) {
            QJsonObject cameraObj = camerasArray[i].toObject();
            if (!cameraObj.isEmpty()) {
                QVariantMap cameraMap = cameraObj.toVariantMap();
                // 确保 camera_id 存在
                if (!cameraMap.contains("camera_id")) {
                    cameraMap["camera_id"] = i + 1;
                }
                m_cameraConfigs.append(cameraMap);
            }
        }
    } else if (camerasValue.isObject()) {
        // 相机配置是对象格式 (兼容旧格式)
        QJsonObject cameras = camerasValue.toObject();
        QStringList cameraIds = {"cam01", "cam02"};
        int cameraIndex = 1;
        for (const QString& camId : cameraIds) {
            QJsonObject cameraObj = cameras[camId].toObject();
            
            if (!cameraObj.isEmpty()) {
                QVariantMap cameraMap = cameraObj.toVariantMap();
                if (!cameraMap.contains("camera_id")) {
                    cameraMap["camera_id"] = cameraIndex;
                }
                if (!cameraMap.contains("id")) {
                    cameraMap["id"] = camId;
                }
                m_cameraConfigs.append(cameraMap);
            }
            cameraIndex++;
        }
    }
    
    // 解析路径配置（只读取 model、logs、database）
    QJsonObject paths = config["paths"].toObject();
    m_pathConfig.clear();
    if (!paths.isEmpty()) {
        // 只读取需要的字段
        if (paths.contains("model")) {
            m_pathConfig["model"] = paths["model"].toString();
        }
        if (paths.contains("logs")) {
            m_pathConfig["logs"] = paths["logs"].toString();
        }
        if (paths.contains("database")) {
            m_pathConfig["database"] = paths["database"].toString();
        }
    }
    
    // 设置默认值（如果不存在）
    if (!m_pathConfig.contains("model")) {
        m_pathConfig["model"] = "";
    }
    if (!m_pathConfig.contains("logs")) {
        m_pathConfig["logs"] = "";
    }
    if (!m_pathConfig.contains("database")) {
        m_pathConfig["database"] = "";
    }
    
    setLoadingState(false);
    
    // 发射信号
    emit motorConfigsChanged();
    emit cylinderConfigsChanged();
    emit joystickConfigsChanged();
    emit cameraConfigsChanged();
    emit pathConfigChanged();
    emit motorCountChanged();
    emit cylinderCountChanged();
    
    qCInfo(deviceConfigViewModel) << "配置加载完成:"
        << m_motorConfigs.size() << "个电机,"
        << m_cylinderConfigs.size() << "个油缸,"
        << m_joystickConfigs.size() << "个手柄,"
        << m_cameraConfigs.size() << "个相机";
}

// ========== 配置列表访问器 ==========

QVariantList DeviceConfigViewModel::motorConfigs() const
{
    return m_motorConfigs;
}

QVariantList DeviceConfigViewModel::cylinderConfigs() const
{
    return m_cylinderConfigs;
}

QVariantList DeviceConfigViewModel::joystickConfigs() const
{
    return m_joystickConfigs;
}

QVariantList DeviceConfigViewModel::cameraConfigs() const
{
    return m_cameraConfigs;
}

QVariantMap DeviceConfigViewModel::pathConfig() const
{
    return m_pathConfig;
}

int DeviceConfigViewModel::motorCount() const
{
    return m_motorConfigs.size();
}

int DeviceConfigViewModel::cylinderCount() const
{
    return m_cylinderConfigs.size();
}

// ========== 配置读取 ==========

QVariantMap DeviceConfigViewModel::getMotorConfig(int motorId) const
{
    if (motorId < 1 || motorId > 6) {
        qCWarning(deviceConfigViewModel) << "无效的电机ID:" << motorId;
        return QVariantMap();
    }
    
    int index = motorId - 1;
    if (index < m_motorConfigs.size()) {
        return m_motorConfigs[index].toMap();
    }
    
    return QVariantMap();
}

QVariantMap DeviceConfigViewModel::getCylinderConfig(int cylinderId) const
{
    if (cylinderId < 1 || cylinderId > 6) {
        qCWarning(deviceConfigViewModel) << "无效的油缸ID:" << cylinderId;
        return QVariantMap();
    }
    
    int index = cylinderId - 1;
    if (index < m_cylinderConfigs.size()) {
        return m_cylinderConfigs[index].toMap();
    }
    
    return QVariantMap();
}

QVariantMap DeviceConfigViewModel::getJoystickConfig(int joystickId) const
{
    if (joystickId < 0 || joystickId > 1) {
        qCWarning(deviceConfigViewModel) << "无效的手柄ID:" << joystickId;
        return QVariantMap();
    }
    
    if (joystickId < m_joystickConfigs.size()) {
        return m_joystickConfigs[joystickId].toMap();
    }
    
    return QVariantMap();
}

QVariantMap DeviceConfigViewModel::getCameraConfig(int cameraId) const
{
    if (cameraId < 1 || cameraId > 2) {
        qCWarning(deviceConfigViewModel) << "无效的相机ID:" << cameraId;
        return QVariantMap();
    }
    
    int index = cameraId - 1;
    if (index < m_cameraConfigs.size()) {
        return m_cameraConfigs[index].toMap();
    }
    
    return QVariantMap();
}

QVariantMap DeviceConfigViewModel::getPathConfig() const
{
    return m_pathConfig;
}

// ========== 配置修改 ==========

bool DeviceConfigViewModel::setMotorConfig(int motorId, const QVariantMap& config)
{
    if (motorId < 1 || motorId > 6) {
        setErrorMessage(QString("无效的电机ID: %1").arg(motorId));
        return false;
    }
    
    QString errorMsg;
    if (!validateMotorConfig(config, errorMsg)) {
        setErrorMessage(errorMsg);
        return false;
    }
    
    int index = motorId - 1;
    if (index < m_motorConfigs.size()) {
        m_motorConfigs[index] = config;
    } else {
        // 扩展列表
        while (m_motorConfigs.size() <= index) {
            m_motorConfigs.append(QVariantMap());
        }
        m_motorConfigs[index] = config;
    }
    
    setHasUnsavedChanges(true);
    emit motorConfigChanged(motorId);
    emit motorConfigsChanged();
    
    qCDebug(deviceConfigViewModel) << "电机" << motorId << "配置已更新";
    return true;
}

bool DeviceConfigViewModel::setCylinderConfig(int cylinderId, const QVariantMap& config)
{
    if (cylinderId < 1 || cylinderId > 6) {
        setErrorMessage(QString("无效的油缸ID: %1").arg(cylinderId));
        return false;
    }
    
    QString errorMsg;
    if (!validateCylinderConfig(config, errorMsg)) {
        setErrorMessage(errorMsg);
        return false;
    }
    
    int index = cylinderId - 1;
    if (index < m_cylinderConfigs.size()) {
        m_cylinderConfigs[index] = config;
    } else {
        while (m_cylinderConfigs.size() <= index) {
            m_cylinderConfigs.append(QVariantMap());
        }
        m_cylinderConfigs[index] = config;
    }
    
    setHasUnsavedChanges(true);
    emit cylinderConfigChanged(cylinderId);
    emit cylinderConfigsChanged();
    
    qCDebug(deviceConfigViewModel) << "油缸" << cylinderId << "配置已更新";
    return true;
}

bool DeviceConfigViewModel::setJoystickConfig(int joystickId, const QVariantMap& config)
{
    if (joystickId < 0 || joystickId > 1) {
        setErrorMessage(QString("无效的手柄ID: %1").arg(joystickId));
        return false;
    }
    
    QString errorMsg;
    if (!validateJoystickConfig(config, errorMsg)) {
        setErrorMessage(errorMsg);
        return false;
    }
    
    if (joystickId < m_joystickConfigs.size()) {
        m_joystickConfigs[joystickId] = config;
    } else {
        while (m_joystickConfigs.size() <= joystickId) {
            m_joystickConfigs.append(QVariantMap());
        }
        m_joystickConfigs[joystickId] = config;
    }
    
    setHasUnsavedChanges(true);
    emit joystickConfigChanged(joystickId);
    emit joystickConfigsChanged();
    
    qCDebug(deviceConfigViewModel) << "手柄" << joystickId << "配置已更新";
    return true;
}

bool DeviceConfigViewModel::setCameraConfig(int cameraId, const QVariantMap& config)
{
    if (cameraId < 1 || cameraId > 2) {
        setErrorMessage(QString("无效的相机ID: %1").arg(cameraId));
        return false;
    }
    
    QString errorMsg;
    if (!validateCameraConfig(config, errorMsg)) {
        setErrorMessage(errorMsg);
        return false;
    }
    
    int index = cameraId - 1;
    if (index < m_cameraConfigs.size()) {
        m_cameraConfigs[index] = config;
    } else {
        while (m_cameraConfigs.size() <= index) {
            m_cameraConfigs.append(QVariantMap());
        }
        m_cameraConfigs[index] = config;
    }
    
    setHasUnsavedChanges(true);
    emit cameraConfigChanged(cameraId);
    emit cameraConfigsChanged();
    
    qCDebug(deviceConfigViewModel) << "相机" << cameraId << "配置已更新";
    return true;
}

bool DeviceConfigViewModel::setPathConfig(const QVariantMap& config)
{
    qCDebug(deviceConfigViewModel) << "设置路径配置";
    
    // 只处理 model、logs、database 字段
    if (config.contains("model")) {
        m_pathConfig["model"] = config["model"].toString();
    }
    if (config.contains("logs")) {
        m_pathConfig["logs"] = config["logs"].toString();
    }
    if (config.contains("database")) {
        m_pathConfig["database"] = config["database"].toString();
    }
    
    setHasUnsavedChanges(true);
    emit pathConfigChanged();
    
    qCDebug(deviceConfigViewModel) << "路径配置已更新";
    return true;
}

// ========== 电机增删操作 ==========

QString DeviceConfigViewModel::addMotor(const QString& name)
{
    if (m_motorConfigs.size() >= MAX_MOTORS) {
        setErrorMessage(QString("电机数量已达上限(%1)").arg(MAX_MOTORS));
        qCWarning(deviceConfigViewModel) << "无法添加电机: 数量已达上限" << MAX_MOTORS;
        return QString();
    }
    
    // 查找下一个可用的device_id
    int nextDeviceId = findNextAvailableMotorDeviceId();
    if (nextDeviceId < 0) {
        setErrorMessage("无法分配设备ID");
        qCWarning(deviceConfigViewModel) << "无法添加电机: 无可用的device_id";
        return QString();
    }
    
    // 生成电机ID
    int motorIndex = m_motorConfigs.size() + 1;
    QString motorId = QString("motor_%1").arg(motorIndex);
    
    // 生成电机名称
    QString motorName = name.isEmpty() ? QString("电机%1").arg(motorIndex) : name;
    
    // 创建默认电机配置
    QVariantMap motorConfig;
    motorConfig["id"] = motorId;
    motorConfig["name"] = motorName;
    motorConfig["device_id"] = nextDeviceId;
    motorConfig["control_mode"] = 0;
    motorConfig["speed_value"] = 0;
    motorConfig["position_value"] = 0;
    motorConfig["torque_value"] = 0;
    motorConfig["max_speed"] = 20;
    motorConfig["min_speed"] = -20;
    motorConfig["max_position"] = 1000;
    motorConfig["min_position"] = -1000;
    motorConfig["max_torque"] = 100;
    motorConfig["max_temperature"] = 60;
    
    m_motorConfigs.append(motorConfig);
    
    setHasUnsavedChanges(true);
    emit motorAdded(motorId);
    emit motorConfigsChanged();
    emit motorCountChanged();
    
    qCInfo(deviceConfigViewModel) << "添加电机:" << motorId << "device_id:" << nextDeviceId;
    return motorId;
}

bool DeviceConfigViewModel::removeMotor(const QString& motorId)
{
    // 查找电机索引
    int indexToRemove = -1;
    for (int i = 0; i < m_motorConfigs.size(); ++i) {
        QVariantMap config = m_motorConfigs[i].toMap();
        if (config["id"].toString() == motorId) {
            indexToRemove = i;
            break;
        }
    }
    
    if (indexToRemove < 0) {
        setErrorMessage(QString("未找到电机: %1").arg(motorId));
        qCWarning(deviceConfigViewModel) << "无法删除电机: 未找到" << motorId;
        return false;
    }
    
    m_motorConfigs.removeAt(indexToRemove);
    
    setHasUnsavedChanges(true);
    emit motorRemoved(motorId);
    emit motorConfigsChanged();
    emit motorCountChanged();
    
    qCInfo(deviceConfigViewModel) << "删除电机:" << motorId;
    return true;
}

QStringList DeviceConfigViewModel::getMotorIds() const
{
    QStringList ids;
    for (const QVariant& config : m_motorConfigs) {
        QVariantMap configMap = config.toMap();
        QString id = configMap["id"].toString();
        if (!id.isEmpty()) {
            ids.append(id);
        }
    }
    return ids;
}

// ========== 油缸增删操作 ==========

QString DeviceConfigViewModel::addCylinder(const QString& name)
{
    if (m_cylinderConfigs.size() >= MAX_CYLINDERS) {
        setErrorMessage(QString("油缸数量已达上限(%1)").arg(MAX_CYLINDERS));
        qCWarning(deviceConfigViewModel) << "无法添加油缸: 数量已达上限" << MAX_CYLINDERS;
        return QString();
    }
    
    // 查找下一个可用的device_id
    int nextDeviceId = findNextAvailableCylinderDeviceId();
    if (nextDeviceId < 0) {
        setErrorMessage("无法分配设备ID");
        qCWarning(deviceConfigViewModel) << "无法添加油缸: 无可用的device_id";
        return QString();
    }
    
    // 生成油缸ID
    int cylinderIndex = m_cylinderConfigs.size() + 1;
    QString cylinderId = QString("cylinder_%1").arg(cylinderIndex);
    
    // 生成油缸名称
    QString cylinderName = name.isEmpty() ? QString("油缸%1").arg(cylinderIndex) : name;
    
    // 创建默认油缸配置
    QVariantMap cylinderConfig;
    cylinderConfig["id"] = QString("Cylinder_%1").arg(cylinderIndex);
    cylinderConfig["name"] = cylinderName;
    cylinderConfig["device_id"] = nextDeviceId;
    cylinderConfig["has_position_sensor"] = false;
    cylinderConfig["max_position"] = 150.0;
    cylinderConfig["min_position"] = 0.0;
    cylinderConfig["safety_margin"] = 5.0;
    
    m_cylinderConfigs.append(cylinderConfig);
    
    setHasUnsavedChanges(true);
    emit cylinderAdded(cylinderId);
    emit cylinderConfigsChanged();
    emit cylinderCountChanged();
    
    qCInfo(deviceConfigViewModel) << "添加油缸:" << cylinderId << "device_id:" << nextDeviceId;
    return cylinderId;
}

bool DeviceConfigViewModel::removeCylinder(const QString& cylinderId)
{
    // 查找油缸索引
    int indexToRemove = -1;
    for (int i = 0; i < m_cylinderConfigs.size(); ++i) {
        QVariantMap config = m_cylinderConfigs[i].toMap();
        // 通过索引匹配（如"cylinder_1"）
        QString keyId = QString("cylinder_%1").arg(i + 1);
        if (keyId == cylinderId) {
            indexToRemove = i;
            break;
        }
    }
    
    if (indexToRemove < 0) {
        setErrorMessage(QString("未找到油缸: %1").arg(cylinderId));
        qCWarning(deviceConfigViewModel) << "无法删除油缸: 未找到" << cylinderId;
        return false;
    }
    
    m_cylinderConfigs.removeAt(indexToRemove);
    
    setHasUnsavedChanges(true);
    emit cylinderRemoved(cylinderId);
    emit cylinderConfigsChanged();
    emit cylinderCountChanged();
    
    qCInfo(deviceConfigViewModel) << "删除油缸:" << cylinderId;
    return true;
}

QStringList DeviceConfigViewModel::getCylinderIds() const
{
    QStringList ids;
    for (int i = 0; i < m_cylinderConfigs.size(); ++i) {
        // 返回键格式的ID（如"cylinder_1"）
        ids.append(QString("cylinder_%1").arg(i + 1));
    }
    return ids;
}

// ========== 配置保存 ==========

bool DeviceConfigViewModel::saveConfig()
{
    if (!m_configManager) {
        setErrorMessage("ConfigurationManager 未注入");
        emitFailure("保存配置失败: ConfigurationManager 未注入");
        return false;
    }
    
    qCDebug(deviceConfigViewModel) << "保存配置到文件";
    
    // 构建配置 JSON（不写入 version 字段）
    QJsonObject config;
    
    // 构建电机配置
    QJsonObject motors;
    for (int i = 0; i < m_motorConfigs.size(); ++i) {
        QString key = QString("motor_%1").arg(i + 1);
        QVariantMap motorMap = m_motorConfigs[i].toMap();
        motors[key] = QJsonObject::fromVariantMap(motorMap);
    }
    config["motors"] = motors;
    
    // 构建油缸配置
    QJsonObject cylinders;
    for (int i = 0; i < m_cylinderConfigs.size(); ++i) {
        QString key = QString("cylinder_%1").arg(i + 1);
        QVariantMap cylinderMap = m_cylinderConfigs[i].toMap();
        cylinders[key] = QJsonObject::fromVariantMap(cylinderMap);
    }
    config["cylinders"] = cylinders;
    
    // 构建手柄配置
    QJsonObject joysticks;
    if (m_joystickConfigs.size() > 0) {
        joysticks["left"] = QJsonObject::fromVariantMap(m_joystickConfigs[0].toMap());
    }
    if (m_joystickConfigs.size() > 1) {
        joysticks["right"] = QJsonObject::fromVariantMap(m_joystickConfigs[1].toMap());
    }
    config["joysticks"] = joysticks;
    
    // 构建相机配置 (使用数组格式)
    QJsonArray camerasArray;
    for (int i = 0; i < m_cameraConfigs.size(); ++i) {
        QVariantMap cameraMap = m_cameraConfigs[i].toMap();
        camerasArray.append(QJsonObject::fromVariantMap(cameraMap));
    }
    config["cameras"] = camerasArray;
    
    // 构建路径配置（只写入 model、logs、database）
    if (!m_pathConfig.isEmpty()) {
        QJsonObject paths;
        if (m_pathConfig.contains("model")) {
            paths["model"] = m_pathConfig["model"].toString();
        }
        if (m_pathConfig.contains("logs")) {
            paths["logs"] = m_pathConfig["logs"].toString();
        }
        if (m_pathConfig.contains("database")) {
            paths["database"] = m_pathConfig["database"].toString();
        }
        config["paths"] = paths;
    }
    
    // 构建串口配置（从当前配置中获取）
    QJsonObject currentConfig = m_configManager->getDeviceConfig();
    if (currentConfig.contains("serialport")) {
        config["serialport"] = currentConfig["serialport"].toObject();
    }
    
    // 更新配置并保存
    m_configManager->updateDeviceConfig(config, false);
    
    if (!m_configManager->saveDeviceConfig()) {
        setErrorMessage("保存配置文件失败");
        emitFailure("保存配置失败");
        return false;
    }
    
    // 发布配置重载事件
    publishConfigReloadedEvent();
    
    setHasUnsavedChanges(false);
    emit configSaved();
    emitSuccess("配置已保存");
    
    qCInfo(deviceConfigViewModel) << "配置保存成功";
    return true;
}

void DeviceConfigViewModel::reloadConfig()
{
    qCDebug(deviceConfigViewModel) << "重新加载配置";
    
    if (m_configManager) {
        m_configManager->reloadDeviceConfig();
    }
    
    loadConfigFromManager();
    setHasUnsavedChanges(false);
    emit configReloaded();
    
    qCInfo(deviceConfigViewModel) << "配置已重新加载";
}

void DeviceConfigViewModel::discardChanges()
{
    qCDebug(deviceConfigViewModel) << "放弃未保存的修改";
    
    loadConfigFromManager();
    setHasUnsavedChanges(false);
    
    qCInfo(deviceConfigViewModel) << "已恢复到上次保存的配置";
}

// ========== 状态查询 ==========

bool DeviceConfigViewModel::hasUnsavedChanges() const
{
    return m_hasUnsavedChanges;
}

void DeviceConfigViewModel::setHasUnsavedChanges(bool hasChanges)
{
    if (m_hasUnsavedChanges != hasChanges) {
        m_hasUnsavedChanges = hasChanges;
        emit hasUnsavedChangesChanged();
    }
}

void DeviceConfigViewModel::publishConfigReloadedEvent()
{
    if (!m_eventBus) {
        qCWarning(deviceConfigViewModel) << "无法发布事件: EventBus 未注入";
        return;
    }
    
    // 发布电机配置事件
    if (!m_motorConfigs.isEmpty()) {
        QVariantMap motorData;
        for (int i = 0; i < m_motorConfigs.size(); ++i) {
            QString key = QString("motor_%1").arg(i + 1);
            motorData[key] = m_motorConfigs[i];
        }
        auto motorEvent = std::make_shared<TypedConfigReloadedEvent>(ConfigType::Motor, motorData);
        m_eventBus->publish(motorEvent);
        qCDebug(deviceConfigViewModel) << "已发布 config.reloaded.motor 事件";
    }
    
    // 发布油缸配置事件
    if (!m_cylinderConfigs.isEmpty()) {
        QVariantMap cylinderData;
        for (int i = 0; i < m_cylinderConfigs.size(); ++i) {
            QString key = QString("cylinder_%1").arg(i + 1);
            cylinderData[key] = m_cylinderConfigs[i];
        }
        auto cylinderEvent = std::make_shared<TypedConfigReloadedEvent>(ConfigType::Cylinder, cylinderData);
        m_eventBus->publish(cylinderEvent);
        qCDebug(deviceConfigViewModel) << "已发布 config.reloaded.cylinder 事件";
    }
    
    // 发布手柄配置事件
    if (!m_joystickConfigs.isEmpty()) {
        QVariantMap joystickData;
        if (m_joystickConfigs.size() > 0) {
            joystickData["left"] = m_joystickConfigs[0];
        }
        if (m_joystickConfigs.size() > 1) {
            joystickData["right"] = m_joystickConfigs[1];
        }
        auto joystickEvent = std::make_shared<TypedConfigReloadedEvent>(ConfigType::Joystick, joystickData);
        m_eventBus->publish(joystickEvent);
        qCDebug(deviceConfigViewModel) << "已发布 config.reloaded.joystick 事件";
    }
    
    // 发布串口配置事件
    if (m_configManager) {
        QJsonObject currentConfig = m_configManager->getDeviceConfig();
        if (currentConfig.contains("serialport")) {
            QVariantMap serialportData = currentConfig["serialport"].toObject().toVariantMap();
            auto serialportEvent = std::make_shared<TypedConfigReloadedEvent>(ConfigType::SerialPort, serialportData);
            m_eventBus->publish(serialportEvent);
            qCDebug(deviceConfigViewModel) << "已发布 config.reloaded.serialport 事件";
        }
    }
    
    // 发布路径配置事件
    if (!m_pathConfig.isEmpty()) {
        auto pathEvent = std::make_shared<TypedConfigReloadedEvent>(ConfigType::Path, m_pathConfig);
        m_eventBus->publish(pathEvent);
        qCDebug(deviceConfigViewModel) << "已发布 config.reloaded.path 事件";
    }
    
    // 发布相机配置事件
    if (!m_cameraConfigs.isEmpty()) {
        QVariantMap cameraData;
        for (int i = 0; i < m_cameraConfigs.size(); ++i) {
            QString key = QString("camera%1").arg(i + 1);
            cameraData[key] = m_cameraConfigs[i];
        }
        auto cameraEvent = std::make_shared<TypedConfigReloadedEvent>(ConfigType::Camera, cameraData);
        m_eventBus->publish(cameraEvent);
        qCDebug(deviceConfigViewModel) << "已发布 config.reloaded.camera 事件";
    }
    
    // 发布通用配置重载事件（用于向后兼容）
    auto event = std::make_shared<ConfigReloadedEvent>(true);
    m_eventBus->publish(event);
    qCDebug(deviceConfigViewModel) << "已发布 CONFIG_RELOADED 事件";
}

// ========== 配置验证 ==========

bool DeviceConfigViewModel::validateMotorConfig(const QVariantMap& config, QString& errorMsg) const
{
    // 验证 control_mode 在 0-2 范围内
    if (config.contains("control_mode")) {
        int controlMode = config["control_mode"].toInt();
        if (controlMode < 0 || controlMode > 2) {
            errorMsg = QString("控制模式必须在 0-2 范围内，当前值: %1").arg(controlMode);
            return false;
        }
    }
    
    // 获取速度范围
    int minSpeed = config.value("min_speed", -3000).toInt();
    int maxSpeed = config.value("max_speed", 3000).toInt();
    
    // 验证 speed_value 在 min_speed 到 max_speed 范围内
    if (config.contains("speed_value")) {
        int speedValue = config["speed_value"].toInt();
        if (speedValue < minSpeed || speedValue > maxSpeed) {
            errorMsg = QString("速度值必须在 %1 到 %2 范围内，当前值: %3")
                .arg(minSpeed).arg(maxSpeed).arg(speedValue);
            return false;
        }
    }
    
    // 获取位置范围
    int minPosition = config.value("min_position", -1000).toInt();
    int maxPosition = config.value("max_position", 1000).toInt();
    
    // 验证 position_value 在 min_position 到 max_position 范围内
    if (config.contains("position_value")) {
        int positionValue = config["position_value"].toInt();
        if (positionValue < minPosition || positionValue > maxPosition) {
            errorMsg = QString("位置值必须在 %1 到 %2 范围内，当前值: %3")
                .arg(minPosition).arg(maxPosition).arg(positionValue);
            return false;
        }
    }
    
    // 获取力矩范围
    int maxTorque = config.value("max_torque", 100).toInt();
    
    // 验证 torque_value 在 0 到 max_torque 范围内
    if (config.contains("torque_value")) {
        int torqueValue = config["torque_value"].toInt();
        if (torqueValue < 0 || torqueValue > maxTorque) {
            errorMsg = QString("力矩值必须在 0 到 %1 范围内，当前值: %2")
                .arg(maxTorque).arg(torqueValue);
            return false;
        }
    }
    
    return true;
}

bool DeviceConfigViewModel::validateCylinderConfig(const QVariantMap& config, QString& errorMsg) const
{
    // 验证 min_position 小于等于 max_position
    double minPosition = config.value("min_position", 0.0).toDouble();
    double maxPosition = config.value("max_position", 100.0).toDouble();
    
    if (minPosition > maxPosition) {
        errorMsg = QString("最小位置(%1)不能大于最大位置(%2)")
            .arg(minPosition).arg(maxPosition);
        return false;
    }
    
    // 验证 safety_margin 为非负数
    if (config.contains("safety_margin")) {
        double safetyMargin = config["safety_margin"].toDouble();
        if (safetyMargin < 0) {
            errorMsg = QString("安全边距不能为负数，当前值: %1").arg(safetyMargin);
            return false;
        }
    }
    
    return true;
}

bool DeviceConfigViewModel::validateJoystickConfig(const QVariantMap& config, QString& errorMsg) const
{
    // 验证 control_type 为 "motor" 或 "cylinder"
    if (config.contains("control_type")) {
        QString controlType = config["control_type"].toString();
        if (controlType != "motor" && controlType != "cylinder") {
            errorMsg = QString("控制类型必须是 'motor' 或 'cylinder'，当前值: %1").arg(controlType);
            return false;
        }
    }
    
    // 验证 button_mappings 中的设备ID有效
    if (config.contains("button_mappings")) {
        QVariantMap buttonMappings = config["button_mappings"].toMap();
        for (auto it = buttonMappings.begin(); it != buttonMappings.end(); ++it) {
            QVariantMap mapping = it.value().toMap();
            
            // 检查 motor_id 或 device_id
            int deviceId = mapping.value("motor_id", mapping.value("device_id", 0)).toInt();
            if (deviceId < 1 || deviceId > 6) {
                errorMsg = QString("按钮 %1 的设备ID无效: %2").arg(it.key()).arg(deviceId);
                return false;
            }
        }
    }
    
    return true;
}

bool DeviceConfigViewModel::validateCameraConfig(const QVariantMap& config, QString& errorMsg) const
{
    // 验证 ip 格式有效
    if (config.contains("ip")) {
        QString ip = config["ip"].toString();
        // 简单的 IP 格式验证
        QRegularExpression ipRegex("^\\d{1,3}\\.\\d{1,3}\\.\\d{1,3}\\.\\d{1,3}$");
        if (!ipRegex.match(ip).hasMatch()) {
            errorMsg = QString("IP 地址格式无效: %1").arg(ip);
            return false;
        }
    }
    
    // 验证 port 在有效范围内
    if (config.contains("port")) {
        int port = config["port"].toInt();
        if (port < 1 || port > 65535) {
            errorMsg = QString("端口号必须在 1-65535 范围内，当前值: %1").arg(port);
            return false;
        }
    }
    
    return true;
}

// ========== 辅助方法 ==========

int DeviceConfigViewModel::findNextAvailableMotorDeviceId() const
{
    // 收集已使用的device_id
    QSet<int> usedIds;
    for (const QVariant& config : m_motorConfigs) {
        QVariantMap configMap = config.toMap();
        int deviceId = configMap["device_id"].toInt();
        if (deviceId > 0) {
            usedIds.insert(deviceId);
        }
    }
    
    // 查找下一个可用的ID (1-255)
    for (int id = 1; id <= 255; ++id) {
        if (!usedIds.contains(id)) {
            return id;
        }
    }
    
    return -1; // 没有可用的ID
}

int DeviceConfigViewModel::findNextAvailableCylinderDeviceId() const
{
    // 收集已使用的device_id
    QSet<int> usedIds;
    for (const QVariant& config : m_cylinderConfigs) {
        QVariantMap configMap = config.toMap();
        int deviceId = configMap["device_id"].toInt();
        if (deviceId > 0) {
            usedIds.insert(deviceId);
        }
    }
    
    // 查找下一个可用的ID (1-255)
    for (int id = 1; id <= 255; ++id) {
        if (!usedIds.contains(id)) {
            return id;
        }
    }
    
    return -1; // 没有可用的ID
}

// ========== 串口配置 ==========

QVariantMap DeviceConfigViewModel::getSerialPortConfig() const
{
    if (!m_configManager) {
        qCWarning(deviceConfigViewModel) << "无法获取串口配置: ConfigurationManager 未注入";
        return QVariantMap();
    }
    
    QJsonObject config = m_configManager->getDeviceConfig();
    QJsonObject serialport = config["serialport"].toObject();
    
    QVariantMap result;
    result["portName"] = serialport["portname"].toString("/dev/ttyUSB0");
    result["baudRate"] = serialport["baudrate"].toInt(115200);
    result["dataBits"] = serialport["databit"].toInt(8);
    result["stopBits"] = serialport["stopbit"].toDouble(1.0);
    
    // 转换校验位格式
    QString checkbit = serialport["checkbit"].toString("无");
    if (checkbit == "无" || checkbit == "none" || checkbit.isEmpty()) {
        result["parity"] = "None";
    } else if (checkbit == "偶校验" || checkbit == "even") {
        result["parity"] = "Even";
    } else if (checkbit == "奇校验" || checkbit == "odd") {
        result["parity"] = "Odd";
    } else {
        result["parity"] = checkbit;
    }
    
    return result;
}

bool DeviceConfigViewModel::setSerialPortConfig(const QVariantMap& config)
{
    if (!m_configManager) {
        setErrorMessage("ConfigurationManager 未注入");
        return false;
    }
    
    QJsonObject deviceConfig = m_configManager->getDeviceConfig();
    QJsonObject serialport;
    
    serialport["portname"] = config.value("portName", "/dev/ttyUSB0").toString();
    serialport["baudrate"] = config.value("baudRate", 115200).toInt();
    serialport["databit"] = config.value("dataBits", 8).toInt();
    serialport["stopbit"] = config.value("stopBits", 1.0).toDouble();
    
    // 转换校验位格式
    QString parity = config.value("parity", "None").toString();
    if (parity == "None" || parity.isEmpty()) {
        serialport["checkbit"] = "无";
    } else if (parity == "Even") {
        serialport["checkbit"] = "偶校验";
    } else if (parity == "Odd") {
        serialport["checkbit"] = "奇校验";
    } else {
        serialport["checkbit"] = parity;
    }
    
    deviceConfig["serialport"] = serialport;
    m_configManager->updateDeviceConfig(deviceConfig, false);
    
    setHasUnsavedChanges(true);
    qCDebug(deviceConfigViewModel) << "串口配置已更新";
    
    return true;
}

} // namespace RCS
