#include "JoystickService.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>

Q_LOGGING_CATEGORY(joystickService, "RCS.JoystickService")

namespace RCS {

JoystickService::JoystickService(QObject* parent)
    : QObject(parent)
    , m_eventBus(nullptr)
    , m_stateStore(nullptr)
    , m_configManager(nullptr)
    , m_logService(nullptr)
    , m_motorService(nullptr)
    , m_hardware(nullptr)
    , m_initialized(false)
{
    qCDebug(joystickService) << "创建JoystickService";
}

JoystickService::~JoystickService()
{
    qCDebug(joystickService) << "销毁JoystickService";
    shutdown();
}

bool JoystickService::initialize()
{
    if (m_initialized) {
        qCWarning(joystickService) << "JoystickService already initialized";
        return true;
    }
    
    qCDebug(joystickService) << "初始化JoystickService";
    
    // 创建硬件层
    m_hardware = new JoystickHardware(this);
    
    // 连接信号
    connect(m_hardware, &JoystickHardware::joystickConnected,
            this, &JoystickService::onJoystickConnected);
    connect(m_hardware, &JoystickHardware::joystickDisconnected,
            this, &JoystickService::onJoystickDisconnected);
    connect(m_hardware, &JoystickHardware::joystickButtonChanged,
            this, &JoystickService::onButtonChanged);
    connect(m_hardware, &JoystickHardware::joystickAxisChanged,
            this, &JoystickService::onAxisChanged);
    
    // 从ConfigurationManager加载映射配置
    loadMappingConfig("config/device_config.json");
    
    // 启动设备扫描
    m_hardware->scanJoysticks();
    
    m_initialized = true;
    
    // 记录日志
    if (m_logService) {
        m_logService->logSystem(LogLevel::Info, LogCategory::System,
                               QString("手柄服务已初始化，检测到%1个手柄")
                               .arg(m_hardware->getConnectedCount()));
    }
    
    qCDebug(joystickService) << "JoystickService初始化完成";
    return true;
}

void JoystickService::shutdown()
{
    if (!m_initialized) {
        return;
    }
    
    qCDebug(joystickService) << "关闭JoystickService";
    
    if (m_hardware) {
        delete m_hardware;
        m_hardware = nullptr;
    }
    
    m_initialized = false;
    
    // 记录日志
    if (m_logService) {
        m_logService->logSystem(LogLevel::Info, LogCategory::System,
                               "手柄服务已关闭");
    }
}

// ========== 依赖注入 ==========

void JoystickService::setEventBus(IEventBus* eventBus)
{
    m_eventBus = eventBus;
    qCDebug(joystickService) << "EventBus已注入";
}

void JoystickService::setStateStore(IStateStore* stateStore)
{
    m_stateStore = stateStore;
    qCDebug(joystickService) << "StateStore已注入";
}

void JoystickService::setConfigurationManager(ConfigurationManager* configManager)
{
    m_configManager = configManager;
    qCDebug(joystickService) << "ConfigurationManager已注入";
}

void JoystickService::setLogService(LogService* logService)
{
    m_logService = logService;
    qCDebug(joystickService) << "LogService已注入";
}

void JoystickService::setMotorService(MotorService* motorService)
{
    m_motorService = motorService;
    qCDebug(joystickService) << "MotorService已注入";
}

// ========== 手柄管理 ==========

QList<JoystickInfo> JoystickService::getAvailableJoysticks() const
{
    QList<JoystickInfo> result;
    
    if (!m_hardware) {
        return result;
    }
    
    int count = m_hardware->getConnectedCount();
    for (int i = 0; i < count; ++i) {
        JoystickInfo info;
        info.id = i;
        info.name = QString("Hand %1").arg(i == 0 ? "Left" : "Right");
        info.serial = m_hardware->getJoystickSerial(i);
        info.connected = m_hardware->isConnected();
        info.buttonCount = 24;  // CGDK手柄
        info.axisCount = 3;
        result.append(info);
    }
    
    return result;
}

bool JoystickService::isJoystickConnected(int joystickId) const
{
    Q_UNUSED(joystickId);
    return m_hardware && m_hardware->isConnected();
}

int JoystickService::getConnectedCount() const
{
    return m_hardware ? m_hardware->getConnectedCount() : 0;
}

// ========== 映射配置 ==========

bool JoystickService::loadMappingConfig(const QString& filePath)
{
    Q_UNUSED(filePath);
    
    if (!m_configManager) {
        qCWarning(joystickService) << "ConfigurationManager未注入";
        return false;
    }
    
    qCDebug(joystickService) << "从ConfigurationManager加载手柄配置";
    
    // 加载设备配置
    QJsonObject config = m_configManager->loadDeviceConfig("config/device_config.json");
    QJsonObject joysticks = config["joysticks"].toObject();
    
    if (joysticks.isEmpty()) {
        qCWarning(joystickService) << "配置文件中没有joysticks节点";
        return false;
    }
    
    // 解析左右手柄配置
    for (const QString& key : joysticks.keys()) {
        QJsonObject jsConfig = joysticks[key].toObject();
        int jsId = jsConfig["id"].toInt();
        
        // 按钮映射
        QJsonObject btnMappings = jsConfig["button_mappings"].toObject();
        for (const QString& btnStr : btnMappings.keys()) {
            int button = btnStr.toInt();
            QJsonObject mapping = btnMappings[btnStr].toObject();
            
            DeviceMapping devMap;
            devMap.targetType = (mapping["target"].toString() == "motor") 
                               ? DeviceMapping::Motor : DeviceMapping::Cylinder;
            devMap.targetId = mapping["id"].toInt();
            devMap.scale = mapping["scale"].toDouble(1.0);
            devMap.invert = mapping["invert"].toBool(false);
            
            QString mapKey = QString("js%1_btn%2").arg(jsId).arg(button);
            m_buttonMappings[mapKey] = devMap;
        }
        
        // 轴映射
        QJsonObject axisMappings = jsConfig["axis_mappings"].toObject();
        for (const QString& axisStr : axisMappings.keys()) {
            int axis = axisStr.toInt();
            QJsonObject mapping = axisMappings[axisStr].toObject();
            
            DeviceMapping devMap;
            devMap.targetType = (mapping["target"].toString() == "motor") 
                               ? DeviceMapping::Motor : DeviceMapping::Cylinder;
            devMap.targetId = mapping["id"].toInt();
            devMap.scale = mapping["scale"].toDouble(1.0);
            devMap.invert = mapping["invert"].toBool(false);
            
            QString mapKey = QString("js%1_axis%2").arg(jsId).arg(axis);
            m_axisMappings[mapKey] = devMap;
        }
    }
    
    qCDebug(joystickService) << "加载映射配置: 按钮" << m_buttonMappings.size()
                            << "轴" << m_axisMappings.size();
    
    if (m_logService) {
        m_logService->logSystem(LogLevel::Info, LogCategory::System,
                               QString("加载手柄映射配置，按钮映射%1个，轴映射%2个")
                               .arg(m_buttonMappings.size())
                               .arg(m_axisMappings.size()));
    }
    
    return true;
}

bool JoystickService::saveMappingConfig(const QString& filePath)
{
    // TODO: 保存到ConfigurationManager
    Q_UNUSED(filePath);
    qCDebug(joystickService) << "保存映射配置（暂未实现）";
    return true;
}

bool JoystickService::setButtonMapping(int joystickId, int button, const DeviceMapping& mapping)
{
    QString key = QString("js%1_btn%2").arg(joystickId).arg(button);
    m_buttonMappings[key] = mapping;
    
    qCDebug(joystickService) << "设置按钮映射: js" << joystickId << "btn" << button
                            << "→" << (mapping.targetType == DeviceMapping::Motor ? "电机" : "油缸")
                            << mapping.targetId;
    
    // 记录日志
    if (m_logService) {
        m_logService->logOperation("system", "joystick_button_mapping", 
                                  QString("js%1_btn%2").arg(joystickId).arg(button),
                                  "success", QString("按钮%1映射到%2 %3")
                                  .arg(button)
                                  .arg(mapping.targetType == DeviceMapping::Motor ? "电机" : "油缸")
                                  .arg(mapping.targetId));
    }
    
    return true;
}

bool JoystickService::setAxisMapping(int joystickId, int axis, const DeviceMapping& mapping)
{
    QString key = QString("js%1_axis%2").arg(joystickId).arg(axis);
    m_axisMappings[key] = mapping;
    
    qCDebug(joystickService) << "设置轴映射: js" << joystickId << "axis" << axis
                            << "→" << (mapping.targetType == DeviceMapping::Motor ? "电机" : "油缸")
                            << mapping.targetId;
    
    // 记录日志
    if (m_logService) {
        m_logService->logOperation("system", "joystick_axis_mapping",
                                  QString("js%1_axis%2").arg(joystickId).arg(axis),
                                  "success", QString("轴%1映射到%2 %3")
                                  .arg(axis)
                                  .arg(mapping.targetType == DeviceMapping::Motor ? "电机" : "油缸")
                                  .arg(mapping.targetId));
    }
    
    return true;
}

DeviceMapping JoystickService::getButtonMapping(int joystickId, int button) const
{
    QString key = QString("js%1_btn%2").arg(joystickId).arg(button);
    return m_buttonMappings.value(key, DeviceMapping());
}

DeviceMapping JoystickService::getAxisMapping(int joystickId, int axis) const
{
    QString key = QString("js%1_axis%2").arg(joystickId).arg(axis);
    return m_axisMappings.value(key, DeviceMapping());
}

void JoystickService::clearMappings()
{
    m_buttonMappings.clear();
    m_axisMappings.clear();
    qCDebug(joystickService) << "已清除所有映射配置";
}

// ========== 信号回调 ==========

void JoystickService::onJoystickConnected(int joystickId)
{
    qCDebug(joystickService) << "手柄连接:" << joystickId;
    
    // 发送信号
    emit joystickConnected(joystickId);
    
    // 发布事件
    if (m_eventBus) {
        // TODO: 发布JOYSTICK_CONNECTED事件
    }
    
    // 记录日志
    if (m_logService) {
        m_logService->logDevice(QString::number(joystickId), "joystick", "connected",
                               LogLevel::Info, 
                               QString("手柄%1已连接").arg(joystickId));
    }
}

void JoystickService::onJoystickDisconnected(int joystickId)
{
    qCDebug(joystickService) << "手柄断开:" << joystickId;
    
    // 发送信号
    emit joystickDisconnected(joystickId);
    
    // 发布事件
    if (m_eventBus) {
        // TODO: 发布JOYSTICK_DISCONNECTED事件
    }
    
    // 记录日志
    if (m_logService) {
        m_logService->logDevice(QString::number(joystickId), "joystick", "disconnected",
                               LogLevel::Warning, 
                               QString("手柄%1已断开").arg(joystickId));
    }
}

void JoystickService::onButtonChanged(int joystickId, int button, int state)
{
    qCDebug(joystickService) << "按钮事件: js" << joystickId 
                            << "btn" << button << "state" << state;
    
    // 发送信号
    if (state == 1) {
        emit buttonPressed(joystickId, button);
    } else if (state == 0) {
        emit buttonReleased(joystickId, button);
    } else if (state == 2) {
        emit buttonLongPressed(joystickId, button);
    }
    
    // 路由到设备
    routeButtonEvent(joystickId, button, state);
}

void JoystickService::onAxisChanged(int joystickId, int axis, double value)
{
    // 只在值变化较大时记录
    if (qAbs(value) > 0.1) {
        qCDebug(joystickService) << "轴事件: js" << joystickId 
                                << "axis" << axis << "value" << value;
    }
    
    // 发送信号
    emit axisChanged(joystickId, axis, value);
    
    // 路由到设备
    routeAxisEvent(joystickId, axis, value);
}

// ========== 路由处理 ==========

void JoystickService::routeButtonEvent(int joystickId, int button, int state)
{
    DeviceMapping mapping = getButtonMapping(joystickId, button);
    
    if (mapping.targetType == DeviceMapping::Motor && m_motorService) {
        if (state == 1) {  // 按下
            // 根据映射控制电机
            double value = 1.0 * mapping.scale;
            if (mapping.invert) {
                value = -value;
            }
            routeToMotor(mapping, value);
        } else if (state == 0) {  // 释放
            // 停止电机
            routeToMotor(mapping, 0.0);
        }
    }
}

void JoystickService::routeAxisEvent(int joystickId, int axis, double value)
{
    DeviceMapping mapping = getAxisMapping(joystickId, axis);
    
    if (mapping.targetType == DeviceMapping::Motor && m_motorService) {
        routeToMotor(mapping, value);
    }
}

void JoystickService::routeToMotor(const DeviceMapping& mapping, double value)
{
    if (!m_motorService) {
        return;
    }
    
    qint16 controlValue = calculateControlValue(mapping, value);
    
    // 调用MotorService (需要通过CommandBus，暂时注释)
    // TODO: 通过CommandBus发送MotorControlCommand
    // m_motorService->controlMotor(mapping.targetId, controlValue);
    
    qCDebug(joystickService) << "路由到电机" << mapping.targetId 
                            << "value" << value << "→" << controlValue;
}

qint16 JoystickService::calculateControlValue(const DeviceMapping& mapping, double inputValue)
{
    // 应用缩放和反转
    double scaled = inputValue * mapping.scale;
    if (mapping.invert) {
        scaled = -scaled;
    }
    
    // 限制范围并转换为qint16
    scaled = qBound(-1.0, scaled, 1.0);
    return static_cast<qint16>(scaled * 32767);
}

} // namespace RCS

