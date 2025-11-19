#include "JoystickService.h"
#include "../../commands/DeviceCommands.h"
#include "../../events/JoystickEvents.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QCoreApplication>
#include <QDir>
#include <QDateTime>

Q_LOGGING_CATEGORY(joystickService, "RCS.JoystickService")

namespace RCS {

JoystickService::JoystickService(QObject* parent)
    : QObject(parent)
    , m_eventBus(nullptr)
    , m_stateStore(nullptr)
    , m_configManager(nullptr)
    , m_logService(nullptr)
    , m_motorService(nullptr)
    , m_cylinderService(nullptr)
    , m_commandBus(nullptr)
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
    loadMappingConfig();
    
    // 启动设备扫描
    m_hardware->scanJoysticks();
    
    m_initialized = true;

    // 订阅配置重载事件（加载成功时也触发），主动重载手柄映射
    if (m_eventBus) {
        m_eventBus->subscribe("CONFIG_RELOADED", [this](std::shared_ptr<IEvent> event) {
            Q_UNUSED(event);
            reloadMappingConfig();
        });
        
        // 订阅操作模式变化事件
        m_eventBus->subscribe("OPERATION_MODE_CHANGED", [this](std::shared_ptr<IEvent> event) {
            if (!event) return;
            
            QVariantMap data = event->getData();
            bool isManual = data.value("isManual", true).toBool();
            setManualControlEnabled(isManual);
            
            qCDebug(joystickService) << "收到操作模式变化事件: mode=" << data.value("mode").toString()
                                     << "isManual=" << isManual;
        });
    }
    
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

void JoystickService::setCylinderService(CylinderService* cylinderService)
{
    m_cylinderService = cylinderService;
    qCDebug(joystickService) << "CylinderService已注入";
}

void JoystickService::setCommandBus(ICommandBus* commandBus)
{
    m_commandBus = commandBus;
    qCDebug(joystickService) << "CommandBus已注入";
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
    if (!m_configManager) {
        qCWarning(joystickService) << "ConfigurationManager未注入";
        return false;
    }
    
    qCDebug(joystickService) << "从StateStore加载手柄配置（规范化快照）";

    if (!m_stateStore) {
        qCWarning(joystickService) << "StateStore未注入";
        return false;
    }

    QVariant devicesSection = m_stateStore->getState([](const QVariantMap& s){
        return s.value("config").toMap().value("devices").toMap().value("data");
    });
    QJsonObject config = QJsonObject::fromVariantMap(devicesSection.toMap());
    if (config.isEmpty()) {
        qCWarning(joystickService) << "StateStore中没有设备配置";
        return false;
    }
    QJsonObject joysticks = config["joysticks"].toObject();
    
    if (joysticks.isEmpty()) {
        qCWarning(joystickService) << "配置文件中没有joysticks节点";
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
                    qCWarning(joystickService) << "电机按钮映射缺少 motor_id 或 device_id，跳过按钮" << button;
                    continue;
                }
                devMap.useFixed = mapping["use_fixed"].toBool(true);
            } else {
                // 油缸模式
                if (!mapping.contains("cylinder_id")) {
                    qCWarning(joystickService) << "油缸按钮映射缺少 cylinder_id，跳过按钮" << button;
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
                qCDebug(joystickService) << QString("  手柄%1 按钮%2 → 电机%3, useFixed=%4")
                    .arg(jsId).arg(button).arg(devMap.targetId).arg(devMap.useFixed);
            } else {
                qCDebug(joystickService) << QString("  手柄%1 按钮%2 → 油缸%3 %4")
                    .arg(jsId).arg(button).arg(devMap.targetId)
                    .arg(devMap.action == DeviceMapping::Extend ? "伸出" : "缩回");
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
                    qCWarning(joystickService) << "轴映射缺少 motor_id 或 device_id，跳过轴" << axis;
                    continue;
                }
                
                devMap.useFixed = mapping["use_fixed"].toBool(false);  // 轴默认比例模式
                
                QString mapKey = QString("js%1_axis%2").arg(jsId).arg(axis);
                m_axisMappings[mapKey] = devMap;
                
                qCDebug(joystickService) << QString("  手柄%1 轴%2 → %3%4, useFixed=%5")
                    .arg(jsId)
                    .arg(axis)
                    .arg(devMap.targetType == DeviceMapping::Motor ? "电机" : "油缸")
                    .arg(devMap.targetId)
                    .arg(devMap.useFixed);
            }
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

bool JoystickService::reloadMappingConfig()
{
    qCDebug(joystickService) << "重新加载手柄映射配置（集中式配置管理）";
    
    // 清除当前映射
    clearMappings();
    
    // 重新加载
    return loadMappingConfig();
}

bool JoystickService::saveMappingConfig(const QString& filePath)
{
    // 注意：此函数不推荐直接调用！
    // 应该通过 DeviceConfigTestViewModel::saveConfig() 统一保存所有设备配置。
    // 
    // 原因：
    // 1. 避免与 UI 层数据不一致
    // 2. 避免重复的序列化逻辑
    // 3. 遵循 MVVM 架构，ViewModel 负责配置持久化
    //
    // 如果未来确实需要此功能（如独立工具、测试脚本），
    // 可以参考 loadMappingConfig() 的逆向逻辑实现。
    
    Q_UNUSED(filePath);
    
    qCWarning(joystickService) << "saveMappingConfig() 未实现。"
                              << "请使用 DeviceConfigTestViewModel::saveConfig() 统一保存配置。";
    
    return false;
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

// ========== 模式控制 ==========

void JoystickService::setManualControlEnabled(bool enabled)
{
    if (m_manualControlEnabled == enabled) {
        return;
    }
    
    m_manualControlEnabled = enabled;
    
    qCDebug(joystickService) << "手动控制" << (enabled ? "已启用" : "已禁用");
    
    // 如果禁用手动控制，停止所有活动的电机
    if (!enabled && !m_activeButtons.isEmpty()) {
        qCDebug(joystickService) << "禁用手动控制，停止所有活动电机";
        
        for (auto it = m_activeButtons.begin(); it != m_activeButtons.end(); ++it) {
            DeviceMapping mapping = it.value();
            if (mapping.targetType == DeviceMapping::Motor && m_commandBus) {
                auto cmd = std::make_shared<MotorStopCommand>(mapping.targetId);
                m_commandBus->execute(cmd);
                qCDebug(joystickService) << "停止电机" << mapping.targetId;
            }
        }
        
        m_activeButtons.clear();
    }
    
    // 记录日志
    if (m_logService) {
        m_logService->logSystem(LogLevel::Info, LogCategory::System,
                               QString("手柄手动控制%1").arg(enabled ? "已启用" : "已禁用"));
    }
}

// ========== 信号回调 ==========

void JoystickService::onJoystickConnected(int joystickId)
{
    qCDebug(joystickService) << "手柄连接:" << joystickId;
    
    // 发送信号
    emit joystickConnected(joystickId);
    
    // 发布事件
    if (m_eventBus) {
        QString jsName = joystickId == 0 ? "左手柄" : "右手柄";
        auto event = std::make_shared<JoystickConnectedEvent>(joystickId, jsName);
        m_eventBus->publish(event);
        qCDebug(joystickService) << "发布事件: JOYSTICK_CONNECTED, ID=" << joystickId;
    }
    
    // 更新状态
    if (m_stateStore) {
        QVariantMap state;
        state["joystickId"] = joystickId;
        state["connected"] = true;
        state["name"] = (joystickId == 0 ? "左手柄" : "右手柄");
        state["connectedCount"] = getConnectedCount();
        state["lastEventTime"] = QDateTime::currentDateTime();
        m_stateStore->updateDeviceState(QString("joystick_%1").arg(joystickId), state);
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
    
    // 清除按钮状态（防止手柄断开时电机失控）
    if (m_activeButtons.contains(joystickId)) {
        DeviceMapping mapping = m_activeButtons[joystickId];
        
        // 通过 CommandBus 发送 Stop 命令
        if (m_commandBus) {
            auto cmd = std::make_shared<MotorStopCommand>(mapping.targetId);
            m_commandBus->execute(cmd);
            qCDebug(joystickService) << "手柄断开，自动停止电机" << mapping.targetId;
        } else {
            qCWarning(joystickService) << "CommandBus未注入，无法停止电机" << mapping.targetId;
        }
        
        m_activeButtons.remove(joystickId);
    }
    
    // 发送信号
    emit joystickDisconnected(joystickId);
    
    // 发布事件
    if (m_eventBus) {
        QString jsName = joystickId == 0 ? "左手柄" : "右手柄";
        auto event = std::make_shared<JoystickDisconnectedEvent>(joystickId, jsName);
        m_eventBus->publish(event);
        qCDebug(joystickService) << "发布事件: JOYSTICK_DISCONNECTED, ID=" << joystickId;
    }
    
    // 更新状态
    if (m_stateStore) {
        QVariantMap state;
        state["joystickId"] = joystickId;
        state["connected"] = false;
        state["name"] = (joystickId == 0 ? "左手柄" : "右手柄");
        state["connectedCount"] = getConnectedCount();
        state["lastEventTime"] = QDateTime::currentDateTime();
        m_stateStore->updateDeviceState(QString("joystick_%1").arg(joystickId), state);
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
    // 按钮日志节流
    if (m_verboseLogsEnabled) {
        const qint64 delta = m_lastButtonLogAt.isValid() ? m_lastButtonLogAt.msecsTo(QDateTime::currentDateTime()) : m_buttonLogMinIntervalMs+1;
        if (delta >= m_buttonLogMinIntervalMs) {
            m_lastButtonLogAt = QDateTime::currentDateTime();
            qCDebug(joystickService) << "按钮事件: js" << joystickId << "btn" << button << "state" << state;
        }
    }
    
    // 懒加载映射：若初始化早于配置加载，首次交互时尝试从缓存加载
    if (!m_triedLazyLoad && m_buttonMappings.isEmpty() && m_axisMappings.isEmpty() && m_configManager) {
        m_triedLazyLoad = true;
        loadMappingConfig();
    }
    
    // 发送信号
    if (state == 1) {
        emit buttonPressed(joystickId, button);
        
        // 发布按钮按下事件
        if (m_eventBus) {
            auto event = std::make_shared<JoystickButtonPressedEvent>(joystickId, button);
            m_eventBus->publish(event);
        }
    } else if (state == 0) {
        emit buttonReleased(joystickId, button);
        
        // 发布按钮释放事件
        if (m_eventBus) {
            auto event = std::make_shared<JoystickButtonReleasedEvent>(joystickId, button);
            m_eventBus->publish(event);
        }
    } else if (state == 2) {
        emit buttonLongPressed(joystickId, button);
    }
    
    // 路由到设备
    routeButtonEvent(joystickId, button, state);
}

void JoystickService::onAxisChanged(int joystickId, int axis, double value)
{
    // 只处理控制轴（Y轴，前后推），忽略其他轴（X轴、左右推等）
    if (axis != CONTROL_AXIS) {
        return;  // 非控制轴，直接忽略
    }
    
    // 缓存轴值（用于按钮按下时主动查询）
    QString axisKey = QString("js%1_axis%2").arg(joystickId).arg(axis);
    m_axisValues[axisKey] = value;
    
    // 轴事件日志节流（在超过死区时，且到达最小间隔才打印）
    if (m_verboseLogsEnabled && qAbs(value) > AXIS_DEADZONE) {
        const qint64 delta = m_lastAxisLogAt.isValid() ? m_lastAxisLogAt.msecsTo(QDateTime::currentDateTime()) : m_axisLogMinIntervalMs+1;
        if (delta >= m_axisLogMinIntervalMs) {
            m_lastAxisLogAt = QDateTime::currentDateTime();
            qCDebug(joystickService) << "轴事件: js" << joystickId << "axis" << axis << "value" << value;
        }
    }
    
    // 发送信号（Qt信号，低开销）
    emit axisChanged(joystickId, axis, value);
    
    // 可选：发布轴变化事件（默认关闭，避免频繁事件影响性能）
    if (PUBLISH_AXIS_EVENTS && qAbs(value) > AXIS_DEADZONE && m_eventBus) {
        auto event = std::make_shared<JoystickAxisChangedEvent>(joystickId, axis, value);
        m_eventBus->publish(event);
    }
    
    // 路由到设备
    routeAxisEvent(joystickId, axis, value);
}

// ========== 路由处理 ==========

void JoystickService::routeButtonEvent(int joystickId, int button, int state)
{
    // 检查手动控制是否启用
    if (!m_manualControlEnabled) {
        qCDebug(joystickService) << "手动控制已禁用，忽略按钮事件: js" << joystickId << "btn" << button;
        return;
    }
    
    QString key = QString("js%1_btn%2").arg(joystickId).arg(button);
    if (!m_buttonMappings.contains(key)) {
        return;  // 无映射，忽略
    }
    
    DeviceMapping mapping = m_buttonMappings[key];
    
    if (mapping.targetType == DeviceMapping::Cylinder) {
        // 油缸模式：按下执行动作，释放停止
        routeToCylinder(mapping, state);
    } else if (mapping.targetType == DeviceMapping::Motor) {
        if (state == 1) {  // 按下 → 记录按钮映射
            m_activeButtons[joystickId] = mapping;
            
            qCDebug(joystickService) << QString("手柄%1 按钮%2按下 → 选择电机%3")
                .arg(joystickId).arg(button).arg(mapping.targetId);
            
            // 发布控制激活事件
            if (m_eventBus) {
                QString targetType = (mapping.targetType == DeviceMapping::Motor) ? "Motor" : "Cylinder";
                auto event = std::make_shared<JoystickControlActivatedEvent>(
                    joystickId, mapping.targetId, targetType
                );
                m_eventBus->publish(event);
            }
            
            // 立即检查控制轴的当前值并发送控制命令（支持"先推轴后按钮"）
            QString controlAxisKey = QString("js%1_axis%2").arg(joystickId).arg(CONTROL_AXIS);
            if (m_axisValues.contains(controlAxisKey)) {
                double axisValue = m_axisValues[controlAxisKey];
                // 应用死区：只有超出死区才发送命令
                if (qAbs(axisValue) > AXIS_DEADZONE) {
                    qCDebug(joystickService) << QString("检测到控制轴(axis%1)已偏离死区: %2，立即发送控制命令")
                        .arg(CONTROL_AXIS).arg(axisValue);
                    routeToMotor(mapping, axisValue);
                }
            }
        } 
        else if (state == 0) {  // 释放 → 停止电机并清除按钮状态
            if (m_activeButtons.contains(joystickId)) {
                qCDebug(joystickService) << QString("手柄%1 按钮%2释放 → 停止电机%3")
                    .arg(joystickId).arg(button).arg(mapping.targetId);
                
                // 通过 CommandBus 发送 Stop 命令
                if (m_commandBus) {
                    auto cmd = std::make_shared<MotorStopCommand>(mapping.targetId);
                    m_commandBus->execute(cmd);
                } else {
                    qCWarning(joystickService) << "CommandBus未注入，无法停止电机";
                }
                
                // 清除按钮状态
                m_activeButtons.remove(joystickId);
                
                if (m_logService) {
                    m_logService->logOperation("joystick", "stop_motor",
                                              QString("js%1_btn%2").arg(joystickId).arg(button),
                                              "success",
                                              QString("停止电机%1").arg(mapping.targetId));
                }
            }
        }
    }
}

void JoystickService::routeAxisEvent(int joystickId, int axis, double value)
{
    // 检查手动控制是否启用
    if (!m_manualControlEnabled) {
        return;
    }
    
    // 检查是否有按钮按下
    if (!m_activeButtons.contains(joystickId)) {
        return;  // 没有按钮按下，忽略轴输入
    }
    
    // 应用死区：在死区内视为0，不发送命令
    if (qAbs(value) <= AXIS_DEADZONE) {
        // 如果轴值进入死区，发送停止命令（防止漂移）
        DeviceMapping mapping = m_activeButtons[joystickId];
        if (mapping.targetType == DeviceMapping::Motor && m_commandBus) {
            auto cmd = std::make_shared<MotorStopCommand>(mapping.targetId);
            m_commandBus->execute(cmd);
        }
        return;
    }
    
    DeviceMapping mapping = m_activeButtons[joystickId];
    
    if (mapping.targetType == DeviceMapping::Motor) {
        routeToMotor(mapping, value);
    }
}

void JoystickService::routeToMotor(const DeviceMapping& mapping, double value)
{
    if (!m_commandBus) {
        qCWarning(joystickService) << "CommandBus 未注入，无法控制电机";
        return;
    }
    
    if (!m_motorService) {
        qCWarning(joystickService) << "MotorService 未注入，无法获取电机参数";
        return;
    }
    
    // 获取电机参数
    MotorParams params = m_motorService->getMotorParams(mapping.targetId);
    if (params.device_id == 0) {
        qCWarning(joystickService) << "电机" << mapping.targetId << "未注册";
        return;
    }
    
    // 计算控制值
    qint16 controlValue = calculateControlValue(mapping, value, params);
    
    // 获取控制模式（从配置的 control_mode，默认速度控制）
    MotorControlType controlType = static_cast<MotorControlType>(params.control_mode);
    
    // 通过 CommandBus 发送控制命令
    auto cmd = std::make_shared<ControlMotorCommand>(
        mapping.targetId, 
        controlType, 
        controlValue
    );
    m_commandBus->execute(cmd);
    
    qCDebug(joystickService) << QString("电机%1: 轴值=%2 → 控制值=%3, 模式=%4 (通过CommandBus)")
        .arg(mapping.targetId)
        .arg(value, 0, 'f', 2)
        .arg(controlValue)
        .arg(params.control_mode);
}

void JoystickService::routeToCylinder(const DeviceMapping& mapping, int buttonState)
{
    if (!m_commandBus) {
        qCWarning(joystickService) << "CommandBus 未注入，无法控制油缸";
        return;
    }
    
    if (!m_cylinderService) {
        qCWarning(joystickService) << "CylinderService 未注入，无法控制油缸";
        return;
    }
    
    quint8 cylinderId = static_cast<quint8>(mapping.targetId);
    
    if (buttonState == 1) {  // 按下 → 执行伸出或缩回
        if (mapping.action == DeviceMapping::Extend) {
            // 伸出
            qCDebug(joystickService) << QString("油缸%1: 伸出 (通过CommandBus)").arg(cylinderId);
            auto cmd = std::make_shared<ExtendCylinderCommand>(cylinderId);
            m_commandBus->execute(cmd);
            
            if (m_logService) {
                m_logService->logOperation("joystick", "extend_cylinder",
                                          QString("cylinder%1").arg(cylinderId),
                                          "success",
                                          QString("油缸%1伸出").arg(cylinderId));
            }
        } else {
            // 缩回
            qCDebug(joystickService) << QString("油缸%1: 缩回 (通过CommandBus)").arg(cylinderId);
            auto cmd = std::make_shared<RetractCylinderCommand>(cylinderId);
            m_commandBus->execute(cmd);
            
            if (m_logService) {
                m_logService->logOperation("joystick", "retract_cylinder",
                                          QString("cylinder%1").arg(cylinderId),
                                          "success",
                                          QString("油缸%1缩回").arg(cylinderId));
            }
        }
        
        // 发布控制激活事件
        if (m_eventBus) {
            auto event = std::make_shared<JoystickControlActivatedEvent>(
                0,  // joystickId（此处简化，实际可传入）
                cylinderId,
                "Cylinder"
            );
            m_eventBus->publish(event);
        }
    } else if (buttonState == 0) {  // 释放 → 停止
        qCDebug(joystickService) << QString("油缸%1: 停止 (通过CommandBus)").arg(cylinderId);
        auto cmd = std::make_shared<CylinderStopCommand>(cylinderId);
        m_commandBus->execute(cmd);
        
        if (m_logService) {
            m_logService->logOperation("joystick", "stop_cylinder",
                                      QString("cylinder%1").arg(cylinderId),
                                      "success",
                                      QString("停止油缸%1").arg(cylinderId));
        }
    }
}

qint16 JoystickService::calculateControlValue(const DeviceMapping& mapping, double inputValue, const MotorParams& params)
{
    qint16 controlValue = 0;
    
    // 应用死区（双重保障，防止微小抖动）
    if (qAbs(inputValue) <= AXIS_DEADZONE) {
        return 0;  // 在死区内，返回0
    }
    
    if (mapping.useFixed) {
        // ========== 固定值模式 ==========
        // 轴超出死区 → 根据方向发送固定值
        // 使用 params.control_value（已在初始化时根据 control_mode 设置）
        
        qint16 fixedValue = params.control_value;
        
        // 根据轴方向决定正负
        controlValue = (inputValue > 0) ? fixedValue : -fixedValue;
    } 
    else {
        // ========== 比例模式 ==========
        // 控制值 = 轴值 × 最大值
        
        qint16 maxValue = 0;
        switch (params.control_mode) {
            case 0:  // 速度控制
                maxValue = params.max_speed;
                break;
            case 1:  // 位置控制
                maxValue = params.max_position;
                break;
            case 2:  // 力矩控制
                maxValue = params.max_torque;
                break;
            default:
                qCWarning(joystickService) << "未知的控制模式:" << params.control_mode;
                maxValue = params.max_speed;
                break;
        }
        
        // 计算控制值（轴值 × 最大值）
        controlValue = static_cast<qint16>(inputValue * maxValue);
    }
    
    return controlValue;
}

} // namespace RCS

