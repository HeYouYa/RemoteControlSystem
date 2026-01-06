#include "JoystickService.h"
#include "../../application/config/ConfigurationManager.h"
#include "../../common/interfaces/IEvent.h"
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
    subscribeToConfigEvents();
    
    // ★ 先加载配置（设置USB端口参数到硬件层）
    loadMappingConfig();
    
    // ★ 配置加载完成后，再扫描设备（此时USB端口配置已生效）
    m_hardware->scanJoysticks();
    
    // 启动热插拔扫描
    m_hardware->startHotplugScanning();
    
    logInfo(QString("手柄服务初始化完成，检测到%1个手柄").arg(m_hardware->getConnectedCount()));
    return true;
}

bool JoystickService::doStart()
{
    logInfo("启动手柄服务");
    
    // 设备扫描和热插拔已在 doInitialize() 中启动
    // 这里不需要重复扫描
    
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
    
    // 返回所有已连接的手柄信息
    for (int i = 0; i < count; ++i) {
        JoystickInfo info;
        info.id = i;
        info.name = QString("手柄%1 (%2)").arg(i).arg(i == 0 ? "左" : "右");
        info.serial = m_hardware->getJoystickSerial(i);
        info.connected = true;  // 如果在列表中，说明已连接
        info.buttonCount = 7;   // 实际手柄按钮数量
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
    // 使用 "left"/"right" 作为键来存储按钮映射，而不是 id
    // 这样当 USB 端口互换时，按钮映射会跟随互换
    for (const QString& key : joysticks.keys()) {
        QJsonObject jsConfig = joysticks[key].toObject();
        int jsId = jsConfig["id"].toInt();
        
        // 读取USB端口配置，支持字符串或数组
        QStringList usbPorts;
        QJsonValue usbPortVal = jsConfig["usb_port"];
        if (usbPortVal.isString()) {
            usbPorts << usbPortVal.toString();
        } else if (usbPortVal.isArray()) {
            QJsonArray arr = usbPortVal.toArray();
            for (const QJsonValue& v : arr) {
                usbPorts << v.toString();
            }
        }
        
        // 读取手柄参数 - 使用 "left"/"right" 作为键
        JoystickParams params;
        params.deadzone = jsConfig["deadzone"].toDouble(0.1);
        params.longPressTime = jsConfig["long_press_time"].toInt(500);
        params.requireLongPress = jsConfig["require_long_press"].toBool(false);
        m_joystickParams[jsId] = params;
        
        // 同步硬件参数到硬件层
        if (m_hardware) {
            JoystickHardwareParams hwParams;
            hwParams.longPressTime = params.longPressTime;
            hwParams.requireLongPress = params.requireLongPress;
            hwParams.deadzone = params.deadzone;
            hwParams.usbPort = usbPorts;

            m_hardware->setHardwareParamsBySide(key, hwParams);
            m_hardware->setHardwareParams(jsId, hwParams);
        }
        logDebug(QString("  手柄 %1 (id=%2) 参数: 死区=%3, 长按时间=%4ms, 需要长按=%5, USB端口=%6")
            .arg(key).arg(jsId).arg(params.deadzone).arg(params.longPressTime).arg(params.requireLongPress).arg(usbPorts.join(",")));
        
        // 按钮映射 - 使用 "left"/"right" 作为键，而不是 jsId
        // 这样按钮映射与配置文件中的 left/right 节点绑定，而不是与 id 绑定
        QJsonObject btnMappings = jsConfig["button_mappings"].toObject();
        for (const QString& btnStr : btnMappings.keys()) {
            int button = btnStr.toInt();
            QJsonObject mapping = btnMappings[btnStr].toObject();
            
            DeviceMapping devMap;
            
            // 解析 control_axis（-1=无，0=X轴，1=Y轴）
            devMap.controlAxis = mapping["control_axis"].toInt(-1);
            
            // 解析 target
            QString target = mapping["target"].toString();
            if (!target.isEmpty()) {
                if (target == "all") {
                    devMap.targetType = DeviceMapping::All;
                    devMap.targetId = 0;
                } else if (target.startsWith("motor_")) {
                    devMap.targetType = DeviceMapping::Motor;
                    devMap.targetId = target.mid(6).toInt();
                } else if (target.startsWith("cylinder_")) {
                    devMap.targetType = DeviceMapping::Cylinder;
                    devMap.targetId = target.mid(9).toInt();
                }
            }
            
            // 解析 action（forward/reverse/extend/retract/stop）
            QString actionStr = mapping["action"].toString();
            if (actionStr == "forward") {
                devMap.action = DeviceMapping::Forward;
            } else if (actionStr == "reverse") {
                devMap.action = DeviceMapping::Reverse;
            } else if (actionStr == "extend") {
                devMap.action = DeviceMapping::Extend;
            } else if (actionStr == "retract") {
                devMap.action = DeviceMapping::Retract;
            } else if (actionStr == "stop") {
                devMap.action = DeviceMapping::Stop;
            }
            
            // 解析 use_fixed
            devMap.useFixed = mapping["use_fixed"].toBool(true);
            
            // 验证必要字段
            if (target.isEmpty()) {
                logWarning(QString("按钮映射缺少 target 字段，跳过按钮%1").arg(button));
                continue;
            }
            
            // 使用 "left"/"right" 作为键，而不是 jsId
            // 这样当 USB 端口互换时，物理设备的 joystickId 会互换，
            // 但按钮映射仍然按 left/right 来查找，从而实现正确的映射
            QString mapKey = QString("%1_btn%2").arg(key).arg(button);
            m_buttonMappings[mapKey] = devMap;
            
            if (devMap.targetType == DeviceMapping::Motor) {
                logDebug(QString("  %1 按钮%2 → 电机%3, useFixed=%4")
                    .arg(key).arg(button).arg(devMap.targetId).arg(devMap.useFixed));
            } else if (devMap.targetType == DeviceMapping::Cylinder) {
                logDebug(QString("  %1 按钮%2 → 油缸%3 %4")
                    .arg(key).arg(button).arg(devMap.targetId)
                    .arg(devMap.action == DeviceMapping::Extend ? "伸出" : "缩回"));
            } else {
                logDebug(QString("  %1 按钮%2 → 全部设备 停止")
                    .arg(key).arg(button));
            }
        }
        
    }
    
    logInfo(QString("加载映射配置: 按钮%1个").arg(m_buttonMappings.size()));
    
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

void JoystickService::subscribeToConfigEvents()
{
    if (!eventBus()) {
        logWarning("EventBus 未注入，无法订阅配置事件");
        return;
    }
    
    // 订阅手柄配置重载事件（类型化事件）
    eventBus()->subscribe("config.reloaded.joystick", [this](std::shared_ptr<IEvent> event) {
        logDebug("收到 config.reloaded.joystick 事件，重新加载手柄配置");
        reloadMappingConfig();
    });
    
    // 同时订阅通用配置重载事件（向后兼容）
    eventBus()->subscribe("CONFIG_RELOADED", [this](std::shared_ptr<IEvent> event) {
        logDebug("收到 CONFIG_RELOADED 事件，重新加载手柄配置");
        reloadMappingConfig();
    });
    
    logDebug("已订阅配置重载事件: config.reloaded.joystick, CONFIG_RELOADED");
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
    // 将 joystickId 转换为 "left"/"right"
    QString side = (joystickId == 0) ? "left" : "right";
    QString key = QString("%1_btn%2").arg(side).arg(button);
    m_buttonMappings[key] = mapping;
    
    logDebug(QString("设置按钮映射: %1 btn%2 → %3 %4")
            .arg(side).arg(button)
            .arg(mapping.targetType == DeviceMapping::Motor ? "电机" : "油缸")
            .arg(mapping.targetId));
    
    return true;
}

DeviceMapping JoystickService::getButtonMapping(int joystickId, int button) const
{
    // 将 joystickId 转换为 "left"/"right"
    // joystickId=0 对应左手柄，joystickId=1 对应右手柄
    QString side = (joystickId == 0) ? "left" : "right";
    QString key = QString("%1_btn%2").arg(side).arg(button);
    return m_buttonMappings.value(key, DeviceMapping());
}

double JoystickService::getAxisValue(int joystickId, int axis) const
{
    QString key = QString("js%1_axis%2").arg(joystickId).arg(axis);
    return m_axisValues.value(key, 0.0);
}

JoystickParams JoystickService::getJoystickParams(int joystickId) const
{
    return m_joystickParams.value(joystickId, JoystickParams());
}

void JoystickService::setJoystickParams(int joystickId, const JoystickParams& params)
{
    m_joystickParams[joystickId] = params;
    logDebug(QString("设置手柄%1参数: 死区=%2, 长按时间=%3ms, 需要长按=%4")
            .arg(joystickId).arg(params.deadzone).arg(params.longPressTime).arg(params.requireLongPress));
}

void JoystickService::clearMappings()
{
    m_buttonMappings.clear();
    logDebug("已清除所有映射配置");
}

// ========== 信号回调 ==========

void JoystickService::onJoystickConnected(int joystickId)
{
    logDebug(QString("手柄连接: %1").arg(joystickId));
    
    // 发送信号（ViewModel 通过信号槽连接）
    emit joystickConnected(joystickId);
    
    logInfo(QString("手柄%1已连接").arg(joystickId));
}

void JoystickService::onJoystickDisconnected(int joystickId)
{
    logDebug(QString("手柄断开: %1").arg(joystickId));
    
    // 发送信号（ViewModel 通过信号槽连接）
    emit joystickDisconnected(joystickId);
    
    logWarning(QString("手柄%1已断开").arg(joystickId));
}

void JoystickService::onButtonChanged(int joystickId, int button, int state)
{
    // 发送信号（ViewModel 通过信号槽连接）
    if (state == 1) {
        emit buttonPressed(joystickId, button);
    } else if (state == 0) {
        emit buttonReleased(joystickId, button);
    } else if (state == 2) {
        emit buttonLongPressed(joystickId, button);
    }
}

void JoystickService::onAxisChanged(int joystickId, int axis, double value)
{
    // 缓存轴值
    QString axisKey = QString("js%1_axis%2").arg(joystickId).arg(axis);
    m_axisValues[axisKey] = value;
    
    if (axis != 2) {
        // 发送信号
        emit axisChanged(joystickId, axis, value);
    }
}

} // namespace RCS
