#include "JoystickService.h"
#include "../../events/JoystickEvents.h"
#include "../../application/config/ConfigurationManager.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QCoreApplication>
#include <QDir>
#include <QDateTime>

Q_LOGGING_CATEGORY(joystickService, "RCS.JoystickService")

namespace RCS {

JoystickService::JoystickService(QObject* parent)
    : BaseService("JoystickService", parent)
    , m_hardware(nullptr)
{
    qCDebug(joystickService) << "创建JoystickService";
}

JoystickService::~JoystickService()
{
    qCDebug(joystickService) << "销毁JoystickService";
}

// ========== BaseService 生命周期 ==========

bool JoystickService::doInitialize()
{
    logInfo("初始化手柄服务");
    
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
    
    // 订阅配置重载事件
    if (eventBus()) {
        eventBus()->subscribe("CONFIG_RELOADED", [this](std::shared_ptr<IEvent> event) {
            Q_UNUSED(event);
            reloadMappingConfig();
        });
    }
    
    // 初始化时加载配置
    loadMappingConfig();
    
    logInfo(QString("手柄服务初始化完成，检测到%1个手柄").arg(m_hardware->getConnectedCount()));
    return true;
}

bool JoystickService::doStart()
{
    logInfo("启动手柄服务");
    
    // 启动设备扫描
    m_hardware->scanJoysticks();
    
    logInfo("手柄服务已启动");
    return true;
}

void JoystickService::doStop()
{
    logInfo("停止手柄服务");
    logInfo("手柄服务已停止");
}

void JoystickService::doShutdown()
{
    logInfo("关闭手柄服务");
    
    if (m_hardware) {
        delete m_hardware;
        m_hardware = nullptr;
    }
    
    clearMappings();
    
    logInfo("手柄服务已关闭");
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

bool JoystickService::loadMappingConfig()
{
    if (!configManager()) {
        logWarning("ConfigurationManager未注入");
        return false;
    }
    
    logDebug("从ConfigurationManager加载手柄配置");

    QJsonObject config = configManager()->getDeviceConfig();
    if (config.isEmpty()) {
        logWarning("ConfigurationManager中没有设备配置");
        return false;
    }
    QJsonObject joysticks = config["joysticks"].toObject();
    
    if (joysticks.isEmpty()) {
        logWarning("配置文件中没有joysticks节点");
        return false;
    }
    
    // 解析左右手柄配置
    for (const QString& key : joysticks.keys()) {
        QJsonObject jsConfig = joysticks[key].toObject();
        int jsId = jsConfig["id"].toInt();
        
        // 读取手柄层级的 control_type
        QString controlType = jsConfig["control_type"].toString("motor");
        
        // 按钮映射
        QJsonObject btnMappings = jsConfig["button_mappings"].toObject();
        for (const QString& btnStr : btnMappings.keys()) {
            int button = btnStr.toInt();
            QJsonObject mapping = btnMappings[btnStr].toObject();
            
            DeviceMapping devMap;
            
            // 使用手柄层级的 control_type 确定目标类型
            devMap.targetType = (controlType == "motor") 
                               ? DeviceMapping::Motor : DeviceMapping::Cylinder;
            
            // 根据目标类型解析 ID
            if (devMap.targetType == DeviceMapping::Motor) {
                // 兼容 motor_id 或 device_id
                if (mapping.contains("motor_id")) {
                    devMap.targetId = mapping["motor_id"].toInt();
                } else if (mapping.contains("device_id")) {
                    devMap.targetId = mapping["device_id"].toInt();
                } else {
                    logWarning(QString("电机按钮映射缺少 motor_id 或 device_id，跳过按钮%1").arg(button));
                    continue;
                }
                devMap.useFixed = mapping["use_fixed"].toBool(true);
            } else {
                // 油缸模式
                if (!mapping.contains("cylinder_id")) {
                    logWarning(QString("油缸按钮映射缺少 cylinder_id，跳过按钮%1").arg(button));
                    continue;
                }
                devMap.targetId = mapping["cylinder_id"].toInt();
                
                // 解析 action (extend/retract)
                QString action = mapping["action"].toString("extend");
                devMap.action = (action == "retract") 
                               ? DeviceMapping::Retract : DeviceMapping::Extend;
                
                devMap.useFixed = true;  // 油缸始终使用固定值模式
            }
            
            QString mapKey = QString("js%1_btn%2").arg(jsId).arg(button);
            m_buttonMappings[mapKey] = devMap;
            
            if (devMap.targetType == DeviceMapping::Motor) {
                logDebug(QString("  手柄%1 按钮%2 → 电机%3, useFixed=%4")
                    .arg(jsId).arg(button).arg(devMap.targetId).arg(devMap.useFixed));
            } else {
                logDebug(QString("  手柄%1 按钮%2 → 油缸%3 %4")
                    .arg(jsId).arg(button).arg(devMap.targetId)
                    .arg(devMap.action == DeviceMapping::Extend ? "伸出" : "缩回"));
            }
        }
        
        // 轴映射（可选，如果配置文件中没有则跳过）
        QJsonObject axisMappings = jsConfig["axis_mappings"].toObject();
        if (!axisMappings.isEmpty()) {
            for (const QString& axisStr : axisMappings.keys()) {
                int axis = axisStr.toInt();
                QJsonObject mapping = axisMappings[axisStr].toObject();
                
                DeviceMapping devMap;
                devMap.targetType = (controlType == "motor") 
                                   ? DeviceMapping::Motor : DeviceMapping::Cylinder;
                
                // 兼容 motor_id 或 device_id
                if (mapping.contains("motor_id")) {
                    devMap.targetId = mapping["motor_id"].toInt();
                } else if (mapping.contains("device_id")) {
                    devMap.targetId = mapping["device_id"].toInt();
                } else {
                    logWarning(QString("轴映射缺少 motor_id 或 device_id，跳过轴%1").arg(axis));
                    continue;
                }
                
                devMap.useFixed = mapping["use_fixed"].toBool(false);  // 轴默认比例模式
                
                QString mapKey = QString("js%1_axis%2").arg(jsId).arg(axis);
                m_axisMappings[mapKey] = devMap;
                
                logDebug(QString("  手柄%1 轴%2 → %3%4, useFixed=%5")
                    .arg(jsId)
                    .arg(axis)
                    .arg(devMap.targetType == DeviceMapping::Motor ? "电机" : "油缸")
                    .arg(devMap.targetId)
                    .arg(devMap.useFixed));
            }
        }
    }
    
    logInfo(QString("加载映射配置: 按钮%1个，轴%2个")
            .arg(m_buttonMappings.size())
            .arg(m_axisMappings.size()));
    
    return true;
}

bool JoystickService::reloadMappingConfig()
{
    logDebug("重新加载手柄映射配置（集中式配置管理）");
    
    // 清除当前映射
    clearMappings();
    
    // 重新加载
    return loadMappingConfig();
}

bool JoystickService::saveMappingConfig(const QString& filePath)
{
    // 注意：此函数不推荐直接调用！
    // 应该通过 DeviceConfigTestViewModel::saveConfig() 统一保存所有设备配置。
    
    Q_UNUSED(filePath);
    
    logWarning("saveMappingConfig() 未实现。请使用 DeviceConfigTestViewModel::saveConfig() 统一保存配置。");
    
    return false;
}

bool JoystickService::setButtonMapping(int joystickId, int button, const DeviceMapping& mapping)
{
    QString key = QString("js%1_btn%2").arg(joystickId).arg(button);
    m_buttonMappings[key] = mapping;
    
    logDebug(QString("设置按钮映射: js%1 btn%2 → %3 %4")
            .arg(joystickId).arg(button)
            .arg(mapping.targetType == DeviceMapping::Motor ? "电机" : "油缸")
            .arg(mapping.targetId));
    
    return true;
}

bool JoystickService::setAxisMapping(int joystickId, int axis, const DeviceMapping& mapping)
{
    QString key = QString("js%1_axis%2").arg(joystickId).arg(axis);
    m_axisMappings[key] = mapping;
    
    logDebug(QString("设置轴映射: js%1 axis%2 → %3 %4")
            .arg(joystickId).arg(axis)
            .arg(mapping.targetType == DeviceMapping::Motor ? "电机" : "油缸")
            .arg(mapping.targetId));
    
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

double JoystickService::getAxisValue(int joystickId, int axis) const
{
    QString key = QString("js%1_axis%2").arg(joystickId).arg(axis);
    return m_axisValues.value(key, 0.0);
}

void JoystickService::clearMappings()
{
    m_buttonMappings.clear();
    m_axisMappings.clear();
    logDebug("已清除所有映射配置");
}

// ========== 信号回调 ==========

void JoystickService::onJoystickConnected(int joystickId)
{
    logDebug(QString("手柄连接: %1").arg(joystickId));
    
    // 发送信号
    emit joystickConnected(joystickId);
    
    // 发布事件
    if (eventBus()) {
        QString jsName = joystickId == 0 ? "左手柄" : "右手柄";
        auto event = std::make_shared<JoystickConnectedEvent>(joystickId, jsName);
        eventBus()->publish(event);
        logDebug(QString("发布事件: JOYSTICK_CONNECTED, ID=%1").arg(joystickId));
    }
    
    logInfo(QString("手柄%1已连接").arg(joystickId));
}

void JoystickService::onJoystickDisconnected(int joystickId)
{
    logDebug(QString("手柄断开: %1").arg(joystickId));
    
    // 发送信号
    emit joystickDisconnected(joystickId);
    
    // 发布事件
    if (eventBus()) {
        QString jsName = joystickId == 0 ? "左手柄" : "右手柄";
        auto event = std::make_shared<JoystickDisconnectedEvent>(joystickId, jsName);
        eventBus()->publish(event);
        logDebug(QString("发布事件: JOYSTICK_DISCONNECTED, ID=%1").arg(joystickId));
    }
    
    logWarning(QString("手柄%1已断开").arg(joystickId));
}

void JoystickService::onButtonChanged(int joystickId, int button, int state)
{
    // 发送信号
    if (state == 1) {
        emit buttonPressed(joystickId, button);
        
        // 发布按钮按下事件
        if (eventBus()) {
            auto event = std::make_shared<JoystickButtonPressedEvent>(joystickId, button);
            eventBus()->publish(event);
        }
    } else if (state == 0) {
        emit buttonReleased(joystickId, button);
        
        // 发布按钮释放事件
        if (eventBus()) {
            auto event = std::make_shared<JoystickButtonReleasedEvent>(joystickId, button);
            eventBus()->publish(event);
        }
    } else if (state == 2) {
        emit buttonLongPressed(joystickId, button);
    }
}

void JoystickService::onAxisChanged(int joystickId, int axis, double value)
{
    // 缓存轴值
    QString axisKey = QString("js%1_axis%2").arg(joystickId).arg(axis);
    m_axisValues[axisKey] = value;
    
    // 发送信号（Qt信号，低开销）
    emit axisChanged(joystickId, axis, value);
    
    // 可选：发布轴变化事件（默认关闭，避免频繁事件影响性能）
    // 如果需要启用，可以在这里发布事件
}

} // namespace RCS
