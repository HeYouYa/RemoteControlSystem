#include "OperationViewModel.h"

#include "CameraTestViewModel.h"
#include "MotorTestViewModel.h"
#include "CylinderTestViewModel.h"
#include "JoystickViewModel.h"
#include "ThreeDViewModel.h"
#include "../core/state/StateStore.h"
#include "../core/event/EventBus.h"
#include "../common/types/CoreTypes.h"
#include "../events/ConfigEvents.h"

#include <QtGlobal>
#include <QVariantMap>

Q_LOGGING_CATEGORY(operationViewModel, "RCS.OperationViewModel")

namespace RCS {

OperationViewModel::OperationViewModel(QObject* parent)
    : QObject(parent)
    , m_primaryCameraViewModel(nullptr)
    , m_secondaryCameraViewModel(nullptr)
    , m_motorViewModel(nullptr)
    , m_cylinderViewModel(nullptr)
    , m_joystickViewModel(nullptr)
    , m_threeDViewModel(nullptr)
    , m_stateStore(nullptr)
    , m_eventBus(nullptr)
    , m_controlMode(QStringLiteral("Manual"))
    , m_cam1Id(1)
    , m_cam2Id(2)
    , m_leftJoystickId(-1)
    , m_rightJoystickId(-1)
{
    m_statusMessage = tr("操作界面未初始化");
}

void OperationViewModel::setPrimaryCameraViewModel(CameraTestViewModel* vm)
{
    m_primaryCameraViewModel = vm;
}

void OperationViewModel::setSecondaryCameraViewModel(CameraTestViewModel* vm)
{
    m_secondaryCameraViewModel = vm;
}

void OperationViewModel::setMotorViewModel(MotorTestViewModel* vm)
{
    m_motorViewModel = vm;
    Q_UNUSED(m_motorViewModel)
}

void OperationViewModel::setCylinderViewModel(CylinderTestViewModel* vm)
{
    m_cylinderViewModel = vm;
    Q_UNUSED(m_cylinderViewModel)
}

void OperationViewModel::setJoystickViewModel(JoystickViewModel* vm)
{
    if (m_joystickViewModel) {
        disconnect(m_joystickViewModel, nullptr, this, nullptr);
    }

    m_joystickViewModel = vm;

    if (m_joystickViewModel) {
        connect(m_joystickViewModel, &JoystickViewModel::joysticksChanged,
                this, &OperationViewModel::refreshJoystickAssignments);
        connect(m_joystickViewModel, &JoystickViewModel::connectedCountChanged,
                this, &OperationViewModel::refreshJoystickAssignments);
    }
}

void OperationViewModel::setThreeDViewModel(ThreeDViewModel* vm)
{
    m_threeDViewModel = vm;
    Q_UNUSED(m_threeDViewModel)
}

void OperationViewModel::setStateStore(IStateStore* stateStore)
{
    m_stateStore = stateStore;
}

void OperationViewModel::setEventBus(IEventBus* eventBus)
{
    m_eventBus = eventBus;
}

void OperationViewModel::setCameraIds(int cam1Id, int cam2Id)
{
    m_cam1Id = cam1Id;
    m_cam2Id = cam2Id;
}

void OperationViewModel::initialize()
{
    if (m_primaryCameraViewModel) {
        m_primaryCameraViewModel->setSelectedCameraId(m_cam1Id);
    }
    if (m_secondaryCameraViewModel) {
        m_secondaryCameraViewModel->setSelectedCameraId(m_cam2Id);
    }

    refreshJoystickAssignments();
    setStatusMessage(tr("操作界面资源已初始化"));
    qCDebug(operationViewModel) << "[OperationViewModel] 初始化完成";
}

void OperationViewModel::cleanup()
{
    stopCameraStreams(m_primaryCameraViewModel);
    stopCameraStreams(m_secondaryCameraViewModel);
    setControlModeInternal(QStringLiteral("Manual"));
    setStatusMessage(tr("操作界面资源已清理"));
    qCDebug(operationViewModel) << "[OperationViewModel] 已执行清理";
}

void OperationViewModel::setControlModeAuto(bool enabled)
{
    setControlModeInternal(enabled ? QStringLiteral("Auto") : QStringLiteral("Manual"));
}

void OperationViewModel::refreshJoystickAssignments()
{
    if (!m_joystickViewModel) {
        return;
    }

    QVariantList list = m_joystickViewModel->joysticks();
    int leftId = -1;
    int rightId = -1;

    for (const QVariant& itemVar : list) {
        const QVariantMap map = itemVar.toMap();
        if (!map.value(QStringLiteral("connected")).toBool()) {
            continue;
        }

        const int joystickId = map.value(QStringLiteral("id"), -1).toInt();
        if (joystickId < 0) {
            continue;
        }

        if (leftId == -1) {
            leftId = joystickId;
        } else if (rightId == -1 && joystickId != leftId) {
            rightId = joystickId;
            break;
        }
    }

    const bool changed = (leftId != m_leftJoystickId) || (rightId != m_rightJoystickId);
    m_leftJoystickId = leftId;
    m_rightJoystickId = rightId;

    if (changed) {
        emit joystickAssignmentsChanged();
        qCDebug(operationViewModel) << "[OperationViewModel] 分配手柄: 左"
                                    << m_leftJoystickId << "右" << m_rightJoystickId;
    }
}

void OperationViewModel::stopCameraStreams(CameraTestViewModel* vm)
{
    if (!vm) {
        return;
    }

    if (vm->isRecording()) {
        vm->stopRecording();
    }
    if (vm->isStreaming()) {
        vm->stopVideoStream();
    }
}

void OperationViewModel::setControlModeInternal(const QString& mode)
{
    if (m_controlMode == mode) {
        return;
    }
    m_controlMode = mode;
    emit controlModeChanged();
    
    // 通过EventBus发布操作模式变化事件
    if (m_eventBus) {
        bool isManual = (mode == "Manual");
        auto event = std::make_shared<OperationModeChangedEvent>(mode, isManual);
        m_eventBus->publish(event);
        qCDebug(operationViewModel) << "[OperationViewModel] 操作模式已发布到EventBus:" << mode << "isManual:" << isManual;
    }
    
    // 同时更新StateStore（用于UI状态查询）
    if (m_stateStore) {
        QVariantMap modeState;
        modeState["mode"] = mode;
        modeState["isManual"] = (mode == "Manual");
        modeState["isAuto"] = (mode == "Auto");
        
        auto action = std::make_shared<RCS::Action>("UPDATE_OPERATION_MODE", modeState);
        m_stateStore->dispatch(action);
    }
}

void OperationViewModel::setStatusMessage(const QString& message)
{
    if (m_statusMessage == message) {
        return;
    }
    m_statusMessage = message;
    emit statusMessageChanged();
}

} // namespace RCS


