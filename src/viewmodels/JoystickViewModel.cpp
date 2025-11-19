#include "JoystickViewModel.h"
#include "../services/input/JoystickService.h"

Q_LOGGING_CATEGORY(joystickViewModel, "RCS.JoystickViewModel")

namespace RCS {

JoystickViewModel::JoystickViewModel(QObject* parent)
    : QObject(parent)
    , m_joystickService(nullptr)
    , m_eventBus(nullptr)
    , m_stateStore(nullptr)
    , m_connectedCount(0)
{
    qCDebug(joystickViewModel) << "创建JoystickViewModel";
}

JoystickViewModel::~JoystickViewModel()
{
    qCDebug(joystickViewModel) << "销毁JoystickViewModel";
}

// ========== 依赖注入 ==========

void JoystickViewModel::setJoystickService(JoystickService* service)
{
    m_joystickService = service;
    qCDebug(joystickViewModel) << "JoystickService已注入";
    
    if (m_joystickService) {
        // 连接信号
        connect(m_joystickService, &JoystickService::joystickConnected,
                this, &JoystickViewModel::onJoystickConnected);
        connect(m_joystickService, &JoystickService::joystickDisconnected,
                this, &JoystickViewModel::onJoystickDisconnected);
        connect(m_joystickService, &JoystickService::buttonPressed,
                this, &JoystickViewModel::onButtonPressed);
        connect(m_joystickService, &JoystickService::buttonReleased,
                this, &JoystickViewModel::onButtonReleased);
        connect(m_joystickService, &JoystickService::buttonLongPressed,
                this, &JoystickViewModel::onButtonLongPressed);
        connect(m_joystickService, &JoystickService::axisChanged,
                this, &JoystickViewModel::onAxisChanged);
        
        // 初始化列表
        updateJoystickList();
    }
}

void JoystickViewModel::setEventBus(IEventBus* eventBus)
{
    m_eventBus = eventBus;
    qCDebug(joystickViewModel) << "EventBus已注入";
}

void JoystickViewModel::setStateStore(IStateStore* stateStore)
{
    m_stateStore = stateStore;
    qCDebug(joystickViewModel) << "StateStore已注入";
}

// ========== QML方法 ==========

void JoystickViewModel::refreshJoysticks()
{
    updateJoystickList();
    setStatusMessage("手柄列表已刷新");
}

void JoystickViewModel::setButtonMapping(int joystickId, int button, const QString& target, int targetId)
{
    if (!m_joystickService) {
        setStatusMessage("手柄服务未就绪");
        return;
    }
    
    DeviceMapping mapping;
    mapping.targetType = (target == "motor") ? DeviceMapping::Motor : DeviceMapping::Cylinder;
    mapping.targetId = targetId;
    // 使用默认映射参数（DeviceMapping不包含scale/invert）
    
    if (m_joystickService->setButtonMapping(joystickId, button, mapping)) {
        setStatusMessage(QString("按钮%1映射到%2 %3").arg(button).arg(target).arg(targetId));
    } else {
        setStatusMessage("设置按钮映射失败");
    }
}

void JoystickViewModel::setAxisMapping(int joystickId, int axis, const QString& target, int targetId)
{
    if (!m_joystickService) {
        setStatusMessage("手柄服务未就绪");
        return;
    }
    
    DeviceMapping mapping;
    mapping.targetType = (target == "motor") ? DeviceMapping::Motor : DeviceMapping::Cylinder;
    mapping.targetId = targetId;
    // 使用默认映射参数（DeviceMapping不包含scale/invert）
    
    if (m_joystickService->setAxisMapping(joystickId, axis, mapping)) {
        setStatusMessage(QString("轴%1映射到%2 %3").arg(axis).arg(target).arg(targetId));
    } else {
        setStatusMessage("设置轴映射失败");
    }
}

void JoystickViewModel::clearMappings()
{
    if (m_joystickService) {
        m_joystickService->clearMappings();
        setStatusMessage("已清除所有映射");
    }
}

void JoystickViewModel::saveMappings()
{
    if (m_joystickService) {
        m_joystickService->saveMappingConfig("config/device_config.json");
        setStatusMessage("映射配置已保存");
    }
}

// ========== 信号回调 ==========

void JoystickViewModel::onJoystickConnected(int joystickId)
{
    qCDebug(joystickViewModel) << "手柄连接:" << joystickId;
    updateJoystickList();
    setStatusMessage(QString("手柄%1已连接").arg(joystickId));
}

void JoystickViewModel::onJoystickDisconnected(int joystickId)
{
    qCDebug(joystickViewModel) << "手柄断开:" << joystickId;
    updateJoystickList();
    setStatusMessage(QString("手柄%1已断开").arg(joystickId));
}

void JoystickViewModel::onButtonPressed(int joystickId, int button)
{
    qCDebug(joystickViewModel) << "按钮按下: js" << joystickId << "btn" << button;
    emit buttonPressed(joystickId, button);
    setStatusMessage(QString("手柄%1 按钮%2按下").arg(joystickId).arg(button));
}

void JoystickViewModel::onButtonReleased(int joystickId, int button)
{
    qCDebug(joystickViewModel) << "按钮释放: js" << joystickId << "btn" << button;
    emit buttonReleased(joystickId, button);
}

void JoystickViewModel::onButtonLongPressed(int joystickId, int button)
{
    qCDebug(joystickViewModel) << "按钮长按: js" << joystickId << "btn" << button;
    setStatusMessage(QString("手柄%1 按钮%2长按").arg(joystickId).arg(button));
}

void JoystickViewModel::onAxisChanged(int joystickId, int axis, double value)
{
    if (qAbs(value) > 0.1) {
        emit axisChanged(joystickId, axis, value);
    }
}

// ========== 私有方法 ==========

void JoystickViewModel::updateJoystickList()
{
    if (!m_joystickService) {
        return;
    }
    
    m_joysticks.clear();
    
    QList<JoystickInfo> jsList = m_joystickService->getAvailableJoysticks();
    for (const JoystickInfo& info : jsList) {
        QVariantMap item;
        item["id"] = info.id;
        item["name"] = info.name;
        item["serial"] = info.serial;
        item["connected"] = info.connected;
        item["buttonCount"] = info.buttonCount;
        item["axisCount"] = info.axisCount;
        m_joysticks.append(item);
    }
    
    m_connectedCount = m_joystickService->getConnectedCount();
    
    emit joysticksChanged();
    emit connectedCountChanged();
}

void JoystickViewModel::setStatusMessage(const QString& message)
{
    if (m_statusMessage != message) {
        m_statusMessage = message;
        emit statusMessageChanged();
    }
}

QVariantList JoystickViewModel::getButtonMappingSnapshot(int joystickId) const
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

    // 仅返回前7个按钮以匹配当前UI布局（7个按钮）
    int maxButtons = (buttonCount < 7) ? buttonCount : 7;
    for (int b = 0; b < maxButtons; ++b) {
        DeviceMapping map = m_joystickService->getButtonMapping(joystickId, b);

        QVariantMap item;
        const bool isMotor = (map.targetType == DeviceMapping::Motor);
        item[QStringLiteral("type")] = isMotor ? QStringLiteral("motor") : QStringLiteral("cylinder");
        item[QStringLiteral("id")] = QString::number(map.targetId);
        if (isMotor) {
            item[QStringLiteral("name")] = QStringLiteral("电机") + QString::number(map.targetId);
        } else {
            const QString action = (map.action == DeviceMapping::Extend) ? QStringLiteral("伸出") : QStringLiteral("缩回");
            item[QStringLiteral("name")] = QStringLiteral("油缸") + QString::number(map.targetId) + QStringLiteral(" ") + action;
        }

        result.append(item);
    }

    return result;
}

} // namespace RCS



