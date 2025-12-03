#include "JoysticksViewModel.h"
#include "../../services/input/JoystickService.h"

Q_LOGGING_CATEGORY(joysticksViewModel, "RCS.JoysticksViewModel")

namespace RCS {

JoysticksViewModel::JoysticksViewModel(QObject* parent)
    : BaseMultiDeviceViewModel(JOYSTICK_COUNT, parent)
    , m_joystickService(nullptr)
    , m_leftJoystickId(-1)
    , m_rightJoystickId(-1)
{
    qCDebug(joysticksViewModel) << "创建 JoysticksViewModel";
    
    // 连接基类信号到兼容信号
    connect(this, &BaseMultiDeviceViewModel::deviceStatesChanged,
            this, &JoysticksViewModel::joystickStatesChanged);
    connect(this, &BaseMultiDeviceViewModel::deviceStateChanged,
            this, &JoysticksViewModel::joystickStateChanged);
}

JoysticksViewModel::~JoysticksViewModel()
{
    qCDebug(joysticksViewModel) << "销毁 JoysticksViewModel";
}

// ========== 依赖注入 ==========

void JoysticksViewModel::setJoystickService(JoystickService* service)
{
    m_joystickService = service;
    qCDebug(joysticksViewModel) << "JoystickService 已注入";
}

// ========== 重写基类方法 ==========

void JoysticksViewModel::initialize()
{
    if (!m_joystickService) {
        qCWarning(joysticksViewModel) << "JoystickService 未注入，无法初始化";
        emitFailure("JoystickService 未注入");
        return;
    }
    
    // 连接服务信号
    connect(m_joystickService, &JoystickService::joystickConnected,
            this, &JoysticksViewModel::onJoystickConnected);
    connect(m_joystickService, &JoystickService::joystickDisconnected,
            this, &JoysticksViewModel::onJoystickDisconnected);
    connect(m_joystickService, &JoystickService::buttonPressed,
            this, &JoysticksViewModel::onButtonPressed);
    connect(m_joystickService, &JoystickService::buttonReleased,
            this, &JoysticksViewModel::onButtonReleased);
    connect(m_joystickService, &JoystickService::buttonLongPressed,
            this, &JoysticksViewModel::onButtonLongPressed);
    connect(m_joystickService, &JoystickService::axisChanged,
            this, &JoysticksViewModel::onAxisChanged);
    
    // 从 Service 加载手柄参数
    loadJoystickParamsFromService();
    
    // 初始化手柄列表
    updateJoystickList();
    
    // 调用基类初始化
    BaseMultiDeviceViewModel::initialize();
    
    qCDebug(joysticksViewModel) << "JoysticksViewModel 初始化完成";
}

void JoysticksViewModel::cleanup()
{
    if (m_joystickService) {
        disconnect(m_joystickService, nullptr, this, nullptr);
    }
    
    m_leftJoystickId = -1;
    m_rightJoystickId = -1;
    
    BaseMultiDeviceViewModel::cleanup();
    qCDebug(joysticksViewModel) << "JoysticksViewModel 已清理";
}

void JoysticksViewModel::refreshDevices()
{
    updateJoystickList();
    setStatusMessage("手柄列表已刷新");
}

// ========== 状态查询 ==========

QVariantMap JoysticksViewModel::getJoystickState(int joystickId) const
{
    return getDeviceState(joystickId);
}

DeviceMapping JoysticksViewModel::getButtonMapping(int joystickId, int button) const
{
    if (!m_joystickService) {
        qCWarning(joysticksViewModel) << "JoystickService 未注入，无法获取按钮映射";
        return DeviceMapping();  // 返回默认值，targetId = 0
    }
    
    return m_joystickService->getButtonMapping(joystickId, button);
}

// ========== 映射配置方法 ==========

void JoysticksViewModel::setButtonMapping(int joystickId, int button, const QString& target, int targetId)
{
    if (!m_joystickService) {
        setStatusMessage("手柄服务未就绪");
        return;
    }
    
    DeviceMapping mapping;
    mapping.targetType = (target == "motor") ? DeviceMapping::Motor : DeviceMapping::Cylinder;
    mapping.targetId = targetId;
    
    if (m_joystickService->setButtonMapping(joystickId, button, mapping)) {
        setStatusMessage(QString("按钮%1映射到%2 %3").arg(button).arg(target).arg(targetId));
    } else {
        setStatusMessage("设置按钮映射失败");
    }
}

void JoysticksViewModel::setAxisMapping(int joystickId, int axis, const QString& target, int targetId)
{
    if (!m_joystickService) {
        setStatusMessage("手柄服务未就绪");
        return;
    }
    
    DeviceMapping mapping;
    mapping.targetType = (target == "motor") ? DeviceMapping::Motor : DeviceMapping::Cylinder;
    mapping.targetId = targetId;
    
    if (m_joystickService->setAxisMapping(joystickId, axis, mapping)) {
        setStatusMessage(QString("轴%1映射到%2 %3").arg(axis).arg(target).arg(targetId));
    } else {
        setStatusMessage("设置轴映射失败");
    }
}

QVariantList JoysticksViewModel::getButtonMappings(int joystickId) const
{
    QVariantList result;
    if (!m_joystickService || joystickId < 0) {
        return result;
    }

    int buttonCount = 7;
    QList<JoystickInfo> jsList = m_joystickService->getAvailableJoysticks();
    for (const JoystickInfo& info : jsList) {
        if (info.id == joystickId) {
            buttonCount = info.buttonCount > 0 ? info.buttonCount : 7;
            break;
        }
    }

    int maxButtons = qMin(buttonCount, 7);
    for (int b = 0; b < maxButtons; ++b) {
        DeviceMapping map = m_joystickService->getButtonMapping(joystickId, b);

        QVariantMap item;
        item[QStringLiteral("buttonId")] = b;
        
        // 设备类型
        QString typeStr;
        QString targetStr;
        QString nameStr;
        
        switch (map.targetType) {
            case DeviceMapping::Motor:
                typeStr = QStringLiteral("motor");
                targetStr = QString("motor_%1").arg(map.targetId);
                nameStr = QStringLiteral("电机") + QString::number(map.targetId);
                break;
            case DeviceMapping::Cylinder:
                typeStr = QStringLiteral("cylinder");
                targetStr = QString("cylinder_%1").arg(map.targetId);
                nameStr = QStringLiteral("油缸") + QString::number(map.targetId);
                break;
            case DeviceMapping::All:
                typeStr = QStringLiteral("all");
                targetStr = QStringLiteral("all");
                nameStr = QStringLiteral("全部");
                break;
        }
        
        item[QStringLiteral("type")] = typeStr;
        item[QStringLiteral("id")] = QString::number(map.targetId);
        item[QStringLiteral("name")] = nameStr;
        item[QStringLiteral("target")] = targetStr;
        item[QStringLiteral("controlAxis")] = map.controlAxis;
        
        // 动作
        QString actionStr;
        switch (map.action) {
            case DeviceMapping::Forward:
                actionStr = QStringLiteral("forward");
                break;
            case DeviceMapping::Reverse:
                actionStr = QStringLiteral("reverse");
                break;
            case DeviceMapping::Extend:
                actionStr = QStringLiteral("extend");
                break;
            case DeviceMapping::Retract:
                actionStr = QStringLiteral("retract");
                break;
            case DeviceMapping::Stop:
                actionStr = QStringLiteral("stop");
                break;
        }
        item[QStringLiteral("action")] = actionStr;
        item[QStringLiteral("useFixed")] = map.useFixed;
        
        result.append(item);
    }

    return result;
}

void JoysticksViewModel::clearMappings()
{
    if (m_joystickService) {
        m_joystickService->clearMappings();
        setStatusMessage("已清除所有映射");
    }
}

void JoysticksViewModel::saveMappings()
{
    if (m_joystickService) {
        m_joystickService->saveMappingConfig("config/device_config.json");
        setStatusMessage("映射配置已保存");
    }
}

QVariantList JoysticksViewModel::getButtonMappingsForJoystick(int joystickIndex) const
{
    // 获取指定手柄的ID
    // 即使手柄未物理连接，也使用配置中的默认ID (0=左, 1=右)
    int joystickId = (joystickIndex == 0) ? 
                     (m_leftJoystickId >= 0 ? m_leftJoystickId : 0) : 
                     (m_rightJoystickId >= 0 ? m_rightJoystickId : 1);
    
    QVariantList result;
    int buttonCount = 7; // 默认7个按钮（与实际手柄匹配）
    
    if (m_joystickService) {
        // 获取手柄按钮数量
        QList<JoystickInfo> jsList = m_joystickService->getAvailableJoysticks();
        for (const JoystickInfo& info : jsList) {
            if (info.id == joystickId) {
                buttonCount = info.buttonCount > 0 ? info.buttonCount : 7;
                break;
            }
        }
        
        for (int b = 0; b < buttonCount; ++b) {
            DeviceMapping map = m_joystickService->getButtonMapping(joystickId, b);
            
            QVariantMap item;
            item["buttonId"] = b;
            item["buttonName"] = QString("B%1").arg(b);
            
            // 设备类型和ID
            QString targetId;
            switch (map.targetType) {
                case DeviceMapping::Motor:
                    targetId = QString("motor_%1").arg(map.targetId);
                    break;
                case DeviceMapping::Cylinder:
                    targetId = QString("cylinder_%1").arg(map.targetId);
                    break;
                case DeviceMapping::All:
                    targetId = "all";
                    break;
            }
            item["targetId"] = targetId;
            item["controlAxis"] = map.controlAxis;
            
            // 动作
            QString actionStr;
            switch (map.action) {
                case DeviceMapping::Forward: actionStr = "forward"; break;
                case DeviceMapping::Reverse: actionStr = "reverse"; break;
                case DeviceMapping::Extend: actionStr = "extend"; break;
                case DeviceMapping::Retract: actionStr = "retract"; break;
                case DeviceMapping::Stop: actionStr = "stop"; break;
            }
            item["action"] = actionStr;
            item["useFixed"] = map.useFixed;
            
            result.append(item);
        }
    } else {
        // 返回默认空映射列表
        for (int i = 0; i < buttonCount; ++i) {
            QVariantMap item;
            item["buttonId"] = i;
            item["buttonName"] = QString("B%1").arg(i);
            item["targetId"] = "";
            item["controlAxis"] = -1;
            item["action"] = "forward";
            item["useFixed"] = true;
            result.append(item);
        }
    }
    
    return result;
}

bool JoysticksViewModel::updateButtonMappingForJoystick(int joystickIndex, int buttonIndex, const QString& field, const QVariant& value)
{
    // 获取指定手柄的ID
    // 即使手柄未物理连接，也使用配置中的默认ID (0=左, 1=右)
    int joystickId = (joystickIndex == 0) ? 
                     (m_leftJoystickId >= 0 ? m_leftJoystickId : 0) : 
                     (m_rightJoystickId >= 0 ? m_rightJoystickId : 1);
    
    if (!m_joystickService) {
        qCWarning(joysticksViewModel) << "JoystickService 未注入，无法更新映射";
        return false;
    }
    
    // 获取当前映射
    DeviceMapping mapping = m_joystickService->getButtonMapping(joystickId, buttonIndex);
    
    // 根据字段更新
    if (field == "targetId") {
        QString targetStr = value.toString();
        if (targetStr.isEmpty() || targetStr == "none") {
            mapping.targetType = DeviceMapping::All;
            mapping.targetId = 0;
        } else if (targetStr.startsWith("motor")) {
            mapping.targetType = DeviceMapping::Motor;
            mapping.targetId = targetStr.mid(5).toInt();
        } else if (targetStr.startsWith("cylinder")) {
            mapping.targetType = DeviceMapping::Cylinder;
            mapping.targetId = targetStr.mid(8).toInt();
        } else if (targetStr == "all") {
            mapping.targetType = DeviceMapping::All;
            mapping.targetId = 0;
        }
    } else if (field == "controlAxis") {
        mapping.controlAxis = value.toInt();
    } else if (field == "action") {
        QString actionStr = value.toString().toLower();
        if (actionStr == "forward") mapping.action = DeviceMapping::Forward;
        else if (actionStr == "reverse") mapping.action = DeviceMapping::Reverse;
        else if (actionStr == "extend") mapping.action = DeviceMapping::Extend;
        else if (actionStr == "retract") mapping.action = DeviceMapping::Retract;
        else if (actionStr == "stop") mapping.action = DeviceMapping::Stop;
    } else if (field == "useFixed") {
        mapping.useFixed = value.toBool();
    } else {
        qCWarning(joysticksViewModel) << "未知的映射字段:" << field;
        return false;
    }
    
    // 应用更新
    if (m_joystickService->setButtonMapping(joystickId, buttonIndex, mapping)) {
        qCDebug(joysticksViewModel) << "更新手柄" << joystickIndex << "按钮" << buttonIndex 
                                    << "字段" << field << "=" << value;
        return true;
    }
    
    return false;
}

// ========== 手柄映射设置方法 ==========

void JoysticksViewModel::setJoystickEnabled(bool enabled)
{
    if (m_joystickEnabled != enabled) {
        m_joystickEnabled = enabled;
        
        // 通过 start()/stop() 启用/禁用手柄服务
        if (m_joystickService) {
            if (enabled) {
                m_joystickService->start();
            } else {
                m_joystickService->stop();
            }
        }
        
        emit joystickEnabledChanged();
        qCDebug(joysticksViewModel) << "手柄控制" << (enabled ? "启用" : "禁用");
    }
}

void JoysticksViewModel::setSelectedJoystick(int index)
{
    if (index >= 0 && index < JOYSTICK_COUNT && m_selectedJoystick != index) {
        m_selectedJoystick = index;
        emit selectedJoystickChanged();
        emit currentButtonMappingsChanged();
        // 切换手柄时也需要更新参数显示
        emit currentDeadzoneChanged();
        emit currentLongPressTimeChanged();
        emit currentRequireLongPressChanged();
        qCDebug(joysticksViewModel) << "选中手柄:" << index << (index == 0 ? "(左)" : "(右)");
    }
}

QStringList JoysticksViewModel::controlDevices() const
{
    QStringList devices;
    // 电机 1-6
    for (int i = 1; i <= 6; ++i) {
        devices << QString("电机%1").arg(i);
    }
    // 油缸 1-6
    for (int i = 1; i <= 6; ++i) {
        devices << QString("油缸%1").arg(i);
    }
    return devices;
}

QVariantList JoysticksViewModel::currentButtonMappings() const
{
    // 获取当前选中手柄的ID
    int joystickId = (m_selectedJoystick == 0) ? m_leftJoystickId : m_rightJoystickId;
    
    if (joystickId < 0 || !m_joystickService) {
        // 返回默认空映射列表
        QVariantList result;
        for (int i = 0; i < 7; ++i) {
            QVariantMap item;
            item["buttonId"] = i;
            item["deviceType"] = "motor";
            item["deviceId"] = 1;
            item["deviceName"] = "电机1";
            item["target"] = "motor_1";
            item["controlAxis"] = -1;
            item["action"] = "forward";
            item["useFixed"] = true;
            result.append(item);
        }
        return result;
    }
    
    // 获取实际映射
    QVariantList result;
    int buttonCount = 7;
    
    // 获取手柄按钮数量
    QList<JoystickInfo> jsList = m_joystickService->getAvailableJoysticks();
    for (const JoystickInfo& info : jsList) {
        if (info.id == joystickId) {
            buttonCount = qMin(info.buttonCount > 0 ? info.buttonCount : 7, 7);
            break;
        }
    }
    
    for (int b = 0; b < buttonCount; ++b) {
        DeviceMapping map = m_joystickService->getButtonMapping(joystickId, b);
        
        QVariantMap item;
        item["buttonId"] = b;
        
        // 设备类型和ID
        QString deviceType;
        QString target;
        QString deviceName;
        
        switch (map.targetType) {
            case DeviceMapping::Motor:
                deviceType = "motor";
                target = QString("motor_%1").arg(map.targetId);
                deviceName = QString("电机%1").arg(map.targetId);
                break;
            case DeviceMapping::Cylinder:
                deviceType = "cylinder";
                target = QString("cylinder_%1").arg(map.targetId);
                deviceName = QString("油缸%1").arg(map.targetId);
                break;
            case DeviceMapping::All:
                deviceType = "all";
                target = "all";
                deviceName = "全部";
                break;
        }
        
        item["deviceType"] = deviceType;
        item["deviceId"] = map.targetId;
        item["deviceName"] = deviceName;
        item["target"] = target;
        
        // 控制轴
        item["controlAxis"] = map.controlAxis;
        
        // 动作
        QString actionStr;
        switch (map.action) {
            case DeviceMapping::Forward:
                actionStr = "forward";
                break;
            case DeviceMapping::Reverse:
                actionStr = "reverse";
                break;
            case DeviceMapping::Extend:
                actionStr = "extend";
                break;
            case DeviceMapping::Retract:
                actionStr = "retract";
                break;
            case DeviceMapping::Stop:
                actionStr = "stop";
                break;
        }
        item["action"] = actionStr;
        
        item["useFixed"] = map.useFixed;
        
        result.append(item);
    }
    
    return result;
}

// ========== 手柄参数访问器实现 ==========

double JoysticksViewModel::currentDeadzone() const
{
    return (m_selectedJoystick == 0) ? m_leftDeadzone : m_rightDeadzone;
}

void JoysticksViewModel::setCurrentDeadzone(double value)
{
    // 参数验证: 0.0-0.5
    if (value < 0.0) value = 0.0;
    if (value > 0.5) value = 0.5;
    
    double& targetDeadzone = (m_selectedJoystick == 0) ? m_leftDeadzone : m_rightDeadzone;
    
    if (!qFuzzyCompare(targetDeadzone, value)) {
        targetDeadzone = value;
        emit currentDeadzoneChanged();
        qCDebug(joysticksViewModel) << "设置" << (m_selectedJoystick == 0 ? "左" : "右") 
                                    << "手柄死区:" << value;
    }
}

int JoysticksViewModel::currentLongPressTime() const
{
    return (m_selectedJoystick == 0) ? m_leftLongPressTime : m_rightLongPressTime;
}

void JoysticksViewModel::setCurrentLongPressTime(int value)
{
    // 参数验证: 100-2000ms
    if (value < 100) value = 100;
    if (value > 2000) value = 2000;
    
    int& targetTime = (m_selectedJoystick == 0) ? m_leftLongPressTime : m_rightLongPressTime;
    
    if (targetTime != value) {
        targetTime = value;
        emit currentLongPressTimeChanged();
        qCDebug(joysticksViewModel) << "设置" << (m_selectedJoystick == 0 ? "左" : "右") 
                                    << "手柄长按时间:" << value << "ms";
    }
}

bool JoysticksViewModel::currentRequireLongPress() const
{
    return (m_selectedJoystick == 0) ? m_leftRequireLongPress : m_rightRequireLongPress;
}

void JoysticksViewModel::setCurrentRequireLongPress(bool value)
{
    bool& targetRequire = (m_selectedJoystick == 0) ? m_leftRequireLongPress : m_rightRequireLongPress;
    
    if (targetRequire != value) {
        targetRequire = value;
        emit currentRequireLongPressChanged();
        qCDebug(joysticksViewModel) << "设置" << (m_selectedJoystick == 0 ? "左" : "右") 
                                    << "手柄需要长按:" << value;
    }
}

// ========== 手柄参数获取/设置方法实现 ==========

double JoysticksViewModel::getDeadzone(const QString& joystickId) const
{
    if (joystickId == "left" || joystickId == "0") {
        return m_leftDeadzone;
    } else if (joystickId == "right" || joystickId == "1") {
        return m_rightDeadzone;
    }
    qCWarning(joysticksViewModel) << "无效的手柄ID:" << joystickId;
    return 0.1; // 默认值
}

int JoysticksViewModel::getLongPressTime(const QString& joystickId) const
{
    if (joystickId == "left" || joystickId == "0") {
        return m_leftLongPressTime;
    } else if (joystickId == "right" || joystickId == "1") {
        return m_rightLongPressTime;
    }
    qCWarning(joysticksViewModel) << "无效的手柄ID:" << joystickId;
    return 500; // 默认值
}

bool JoysticksViewModel::getRequireLongPress(const QString& joystickId) const
{
    if (joystickId == "left" || joystickId == "0") {
        return m_leftRequireLongPress;
    } else if (joystickId == "right" || joystickId == "1") {
        return m_rightRequireLongPress;
    }
    qCWarning(joysticksViewModel) << "无效的手柄ID:" << joystickId;
    return false; // 默认值
}

bool JoysticksViewModel::setDeadzone(const QString& joystickId, double value)
{
    // 参数验证: 0.0-0.5
    if (value < 0.0 || value > 0.5) {
        qCWarning(joysticksViewModel) << "死区值超出范围 (0.0-0.5):" << value;
        return false;
    }
    
    if (joystickId == "left" || joystickId == "0") {
        if (!qFuzzyCompare(m_leftDeadzone, value)) {
            m_leftDeadzone = value;
            if (m_selectedJoystick == 0) {
                emit currentDeadzoneChanged();
            }
            qCDebug(joysticksViewModel) << "设置左手柄死区:" << value;
        }
        return true;
    } else if (joystickId == "right" || joystickId == "1") {
        if (!qFuzzyCompare(m_rightDeadzone, value)) {
            m_rightDeadzone = value;
            if (m_selectedJoystick == 1) {
                emit currentDeadzoneChanged();
            }
            qCDebug(joysticksViewModel) << "设置右手柄死区:" << value;
        }
        return true;
    }
    
    qCWarning(joysticksViewModel) << "无效的手柄ID:" << joystickId;
    return false;
}

bool JoysticksViewModel::setLongPressTime(const QString& joystickId, int value)
{
    // 参数验证: 100-2000ms
    if (value < 100 || value > 2000) {
        qCWarning(joysticksViewModel) << "长按时间超出范围 (100-2000ms):" << value;
        return false;
    }
    
    if (joystickId == "left" || joystickId == "0") {
        if (m_leftLongPressTime != value) {
            m_leftLongPressTime = value;
            if (m_selectedJoystick == 0) {
                emit currentLongPressTimeChanged();
            }
            qCDebug(joysticksViewModel) << "设置左手柄长按时间:" << value << "ms";
        }
        return true;
    } else if (joystickId == "right" || joystickId == "1") {
        if (m_rightLongPressTime != value) {
            m_rightLongPressTime = value;
            if (m_selectedJoystick == 1) {
                emit currentLongPressTimeChanged();
            }
            qCDebug(joysticksViewModel) << "设置右手柄长按时间:" << value << "ms";
        }
        return true;
    }
    
    qCWarning(joysticksViewModel) << "无效的手柄ID:" << joystickId;
    return false;
}

bool JoysticksViewModel::setRequireLongPress(const QString& joystickId, bool value)
{
    if (joystickId == "left" || joystickId == "0") {
        if (m_leftRequireLongPress != value) {
            m_leftRequireLongPress = value;
            if (m_selectedJoystick == 0) {
                emit currentRequireLongPressChanged();
            }
            qCDebug(joysticksViewModel) << "设置左手柄需要长按:" << value;
        }
        return true;
    } else if (joystickId == "right" || joystickId == "1") {
        if (m_rightRequireLongPress != value) {
            m_rightRequireLongPress = value;
            if (m_selectedJoystick == 1) {
                emit currentRequireLongPressChanged();
            }
            qCDebug(joysticksViewModel) << "设置右手柄需要长按:" << value;
        }
        return true;
    }
    
    qCWarning(joysticksViewModel) << "无效的手柄ID:" << joystickId;
    return false;
}

void JoysticksViewModel::updateButtonMapping(int buttonId, const QString& deviceType, int deviceId, bool useFixed)
{
    // 获取当前选中手柄的ID
    int joystickId = (m_selectedJoystick == 0) ? m_leftJoystickId : m_rightJoystickId;
    
    if (joystickId < 0 || !m_joystickService) {
        setStatusMessage("手柄未连接");
        return;
    }
    
    DeviceMapping mapping;
    mapping.targetType = (deviceType == "motor") ? DeviceMapping::Motor : DeviceMapping::Cylinder;
    mapping.targetId = deviceId;
    mapping.useFixed = useFixed;
    
    if (m_joystickService->setButtonMapping(joystickId, buttonId, mapping)) {
        emit currentButtonMappingsChanged();
        
        QString deviceName = (deviceType == "motor") 
            ? QString("电机%1").arg(deviceId) 
            : QString("油缸%1").arg(deviceId);
        setStatusMessage(QString("按钮%1映射到%2").arg(buttonId + 1).arg(deviceName));
    } else {
        setStatusMessage("设置按钮映射失败");
    }
}

bool JoysticksViewModel::updateButtonMapping(const QString& joystickId, int buttonId, 
                                              const QString& target, int controlAxis, 
                                              const QString& action, bool useFixed)
{
    // 解析手柄ID
    int jsId = -1;
    if (joystickId == "left" || joystickId == "0") {
        jsId = m_leftJoystickId;
    } else if (joystickId == "right" || joystickId == "1") {
        jsId = m_rightJoystickId;
    }
    
    if (jsId < 0 || !m_joystickService) {
        setStatusMessage("手柄未连接");
        return false;
    }
    
    // 验证 controlAxis 参数
    if (controlAxis < -1 || controlAxis > 1) {
        qCWarning(joysticksViewModel) << "无效的控制轴:" << controlAxis;
        return false;
    }
    
    DeviceMapping mapping;
    mapping.controlAxis = controlAxis;
    mapping.useFixed = useFixed;
    
    // 解析 target
    if (target == "all") {
        mapping.targetType = DeviceMapping::All;
        mapping.targetId = 0;
    } else if (target.startsWith("motor_")) {
        mapping.targetType = DeviceMapping::Motor;
        mapping.targetId = target.mid(6).toInt();
    } else if (target.startsWith("cylinder_")) {
        mapping.targetType = DeviceMapping::Cylinder;
        mapping.targetId = target.mid(9).toInt();
    } else {
        qCWarning(joysticksViewModel) << "无效的控制对象:" << target;
        return false;
    }
    
    // 解析 action
    if (action == "forward") {
        mapping.action = DeviceMapping::Forward;
    } else if (action == "reverse") {
        mapping.action = DeviceMapping::Reverse;
    } else if (action == "extend") {
        mapping.action = DeviceMapping::Extend;
    } else if (action == "retract") {
        mapping.action = DeviceMapping::Retract;
    } else if (action == "stop") {
        mapping.action = DeviceMapping::Stop;
    } else {
        qCWarning(joysticksViewModel) << "无效的动作:" << action;
        return false;
    }
    
    // 验证动作与目标类型的匹配
    if (mapping.targetType == DeviceMapping::Motor) {
        if (mapping.action != DeviceMapping::Forward && 
            mapping.action != DeviceMapping::Reverse && 
            mapping.action != DeviceMapping::Stop) {
            qCWarning(joysticksViewModel) << "电机不支持动作:" << action;
            return false;
        }
    } else if (mapping.targetType == DeviceMapping::Cylinder) {
        if (mapping.action != DeviceMapping::Extend && 
            mapping.action != DeviceMapping::Retract && 
            mapping.action != DeviceMapping::Stop) {
            qCWarning(joysticksViewModel) << "油缸不支持动作:" << action;
            return false;
        }
    } else if (mapping.targetType == DeviceMapping::All) {
        if (mapping.action != DeviceMapping::Stop) {
            qCWarning(joysticksViewModel) << "全部设备仅支持急停动作";
            return false;
        }
    }
    
    if (m_joystickService->setButtonMapping(jsId, buttonId, mapping)) {
        // 如果修改的是当前选中的手柄，更新UI
        bool isCurrentJoystick = (joystickId == "left" && m_selectedJoystick == 0) ||
                                  (joystickId == "right" && m_selectedJoystick == 1) ||
                                  (joystickId == "0" && m_selectedJoystick == 0) ||
                                  (joystickId == "1" && m_selectedJoystick == 1);
        if (isCurrentJoystick) {
            emit currentButtonMappingsChanged();
        }
        
        qCDebug(joysticksViewModel) << "更新按钮映射: 手柄" << joystickId 
                                    << "按钮" << buttonId 
                                    << "→" << target << action;
        return true;
    }
    
    setStatusMessage("设置按钮映射失败");
    return false;
}

// ========== 信号回调 ==========

void JoysticksViewModel::onJoystickConnected(int joystickId)
{
    qCDebug(joysticksViewModel) << "手柄连接:" << joystickId;
    updateJoystickList();
    setStatusMessage(QString("手柄%1已连接").arg(joystickId));
}

void JoysticksViewModel::onJoystickDisconnected(int joystickId)
{
    qCDebug(joysticksViewModel) << "手柄断开:" << joystickId;
    updateJoystickList();
    setStatusMessage(QString("手柄%1已断开").arg(joystickId));
}

void JoysticksViewModel::onButtonPressed(int joystickId, int button)
{
    qCDebug(joysticksViewModel) << "按钮按下: js" << joystickId << "btn" << button;
    emit buttonPressed(joystickId, button);
    setStatusMessage(QString("手柄%1 按钮%2按下").arg(joystickId).arg(button));
}

void JoysticksViewModel::onButtonReleased(int joystickId, int button)
{
    qCDebug(joysticksViewModel) << "按钮释放: js" << joystickId << "btn" << button;
    emit buttonReleased(joystickId, button);
}

void JoysticksViewModel::onButtonLongPressed(int joystickId, int button)
{
    qCDebug(joysticksViewModel) << "按钮长按: js" << joystickId << "btn" << button;
    setStatusMessage(QString("手柄%1 按钮%2长按").arg(joystickId).arg(button));
}

void JoysticksViewModel::onAxisChanged(int joystickId, int axis, double value)
{
    if (qAbs(value) > 0.1) {
        emit axisChanged(joystickId, axis, value);
    }
}

// ========== Protected ==========

QVariantMap JoysticksViewModel::createDefaultDeviceState(int deviceId) const
{
    QVariantMap state;
    state["deviceId"] = deviceId;
    state["joystickId"] = deviceId;
    state["name"] = QString("手柄%1").arg(deviceId);
    state["isConnected"] = false;
    state["buttonCount"] = 0;
    state["axisCount"] = 0;
    state["axes"] = QVariantList();
    state["buttons"] = QVariantList();
    return state;
}

// ========== Private ==========

void JoysticksViewModel::updateJoystickList()
{
    if (!m_joystickService) {
        qCWarning(joysticksViewModel) << "JoystickService 未注入";
        return;
    }
    
    QList<JoystickInfo> jsList = m_joystickService->getAvailableJoysticks();
    qCDebug(joysticksViewModel) << "获取到" << jsList.size() << "个手柄";
    
    // 重置所有手柄状态
    for (int i = 0; i < JOYSTICK_COUNT; ++i) {
        QVariantMap state = m_deviceStates[i].toMap();
        state["isConnected"] = false;
        m_deviceStates[i] = state;
    }
    
    // 更新已连接的手柄
    for (const JoystickInfo& info : jsList) {
        if (isValidDeviceId(info.id)) {
            QVariantMap state;
            state["deviceId"] = info.id;
            state["joystickId"] = info.id;
            state["name"] = info.name;
            state["isConnected"] = info.connected;
            state["buttonCount"] = info.buttonCount;
            state["axisCount"] = info.axisCount;
            state["axes"] = QVariantList();
            state["buttons"] = QVariantList();
            
            updateDeviceState(info.id, state);
            qCDebug(joysticksViewModel) << "更新手柄:" << info.id << "连接:" << info.connected;
        }
    }
    
    // 更新连接计数
    setConnectedCount(m_joystickService->getConnectedCount());
    
    // 更新左右手柄分配
    updateJoystickAssignments();
    
    emit deviceStatesChanged();
}

void JoysticksViewModel::updateJoystickAssignments()
{
    int newLeftId = -1;
    int newRightId = -1;
    
    // ID=0 为左手柄, ID=1 为右手柄
    for (int i = 0; i < JOYSTICK_COUNT; ++i) {
        QVariantMap state = m_deviceStates[i].toMap();
        if (state.value("isConnected").toBool()) {
            int jsId = state.value("joystickId").toInt();
            if (jsId == 0) {
                newLeftId = jsId;
            } else if (jsId == 1) {
                newRightId = jsId;
            }
        }
    }
    
    bool changed = (newLeftId != m_leftJoystickId) || (newRightId != m_rightJoystickId);
    m_leftJoystickId = newLeftId;
    m_rightJoystickId = newRightId;
    
    if (changed) {
        qCDebug(joysticksViewModel) << "手柄分配: 左=" << m_leftJoystickId << "右=" << m_rightJoystickId;
        emit joystickAssignmentsChanged();
    }
}

void JoysticksViewModel::loadJoystickParamsFromService()
{
    if (!m_joystickService) {
        qCWarning(joysticksViewModel) << "JoystickService 未注入，无法加载参数";
        return;
    }
    
    // 加载左手柄参数 (ID=0)
    JoystickParams leftParams = m_joystickService->getJoystickParams(0);
    m_leftDeadzone = leftParams.deadzone;
    m_leftLongPressTime = leftParams.longPressTime;
    m_leftRequireLongPress = leftParams.requireLongPress;
    
    // 加载右手柄参数 (ID=1)
    JoystickParams rightParams = m_joystickService->getJoystickParams(1);
    m_rightDeadzone = rightParams.deadzone;
    m_rightLongPressTime = rightParams.longPressTime;
    m_rightRequireLongPress = rightParams.requireLongPress;
    
    qCDebug(joysticksViewModel) << "从 Service 加载手柄参数:";
    qCDebug(joysticksViewModel) << "  左手柄: 死区=" << m_leftDeadzone 
                                << "长按时间=" << m_leftLongPressTime 
                                << "需要长按=" << m_leftRequireLongPress;
    qCDebug(joysticksViewModel) << "  右手柄: 死区=" << m_rightDeadzone 
                                << "长按时间=" << m_rightLongPressTime 
                                << "需要长按=" << m_rightRequireLongPress;
    
    // 通知 UI 更新
    emit currentDeadzoneChanged();
    emit currentLongPressTimeChanged();
    emit currentRequireLongPressChanged();
}

} // namespace RCS
