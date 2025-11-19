#ifndef RCS_OPERATION_VIEWMODEL_H
#define RCS_OPERATION_VIEWMODEL_H

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QLoggingCategory>

Q_DECLARE_LOGGING_CATEGORY(operationViewModel)

namespace RCS {

class CameraTestViewModel;
class MotorTestViewModel;
class CylinderTestViewModel;
class JoystickViewModel;
class ThreeDViewModel;
class IStateStore;
class IEventBus;

/**
 * @brief OperationView 对应的门面 ViewModel
 *
 * 负责聚合多种测试 ViewModel 的初始化/清理，并对外暴露统一的 UI 状态。
 */
class OperationViewModel : public QObject {
    Q_OBJECT

    Q_PROPERTY(QString controlMode READ controlMode NOTIFY controlModeChanged)
    Q_PROPERTY(int leftJoystickId READ leftJoystickId NOTIFY joystickAssignmentsChanged)
    Q_PROPERTY(int rightJoystickId READ rightJoystickId NOTIFY joystickAssignmentsChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusMessageChanged)

public:
    explicit OperationViewModel(QObject* parent = nullptr);

    void setPrimaryCameraViewModel(CameraTestViewModel* vm);
    void setSecondaryCameraViewModel(CameraTestViewModel* vm);
    void setMotorViewModel(MotorTestViewModel* vm);
    void setCylinderViewModel(CylinderTestViewModel* vm);
    void setJoystickViewModel(JoystickViewModel* vm);
    void setThreeDViewModel(ThreeDViewModel* vm);
    void setStateStore(IStateStore* stateStore);
    void setEventBus(IEventBus* eventBus);

    Q_INVOKABLE void setCameraIds(int cam1Id, int cam2Id);
    Q_INVOKABLE void initialize();
    Q_INVOKABLE void cleanup();
    Q_INVOKABLE void setControlModeAuto(bool enabled);
    Q_INVOKABLE void refreshJoystickAssignments();

    QString controlMode() const { return m_controlMode; }
    int leftJoystickId() const { return m_leftJoystickId; }
    int rightJoystickId() const { return m_rightJoystickId; }
    QString statusMessage() const { return m_statusMessage; }

signals:
    void controlModeChanged();
    void joystickAssignmentsChanged();
    void statusMessageChanged();

private:
    void stopCameraStreams(CameraTestViewModel* vm);
    void setControlModeInternal(const QString& mode);
    void setStatusMessage(const QString& message);

    CameraTestViewModel* m_primaryCameraViewModel;
    CameraTestViewModel* m_secondaryCameraViewModel;
    MotorTestViewModel* m_motorViewModel;
    CylinderTestViewModel* m_cylinderViewModel;
    JoystickViewModel* m_joystickViewModel;
    ThreeDViewModel* m_threeDViewModel;
    IStateStore* m_stateStore;
    IEventBus* m_eventBus;

    QString m_controlMode;
    int m_cam1Id;
    int m_cam2Id;
    int m_leftJoystickId;
    int m_rightJoystickId;
    QString m_statusMessage;
};

} // namespace RCS

#endif // RCS_OPERATION_VIEWMODEL_H


