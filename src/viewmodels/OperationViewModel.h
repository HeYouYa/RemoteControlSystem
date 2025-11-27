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
class ManualModeViewModel;
class AutoModeViewModel;
/**
 * @brief OperationView 对应的门面 ViewModel
 *
 * 职责：
 * - 聚合多个功能 ViewModel（手动模式、自动模式、相机、3D等）
 * - 管理操作界面的资源初始化和清理
 * - 提供模式切换功能（手动/自动）
 * - 暴露统一的 UI 状态
 * 
 * 设计原则：
 * - 门面模式：不包含具体业务逻辑，只负责协调
 * - 依赖注入：通过 setter 注入所需的 ViewModel
 * - 职责分离：业务逻辑在各个专用 ViewModel 中
 */
class OperationViewModel : public QObject {
    Q_OBJECT

    Q_PROPERTY(QString controlMode READ controlMode NOTIFY controlModeChanged)
    Q_PROPERTY(int leftJoystickId READ leftJoystickId NOTIFY joystickAssignmentsChanged)
    Q_PROPERTY(int rightJoystickId READ rightJoystickId NOTIFY joystickAssignmentsChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusMessageChanged)

public:
    explicit OperationViewModel(QObject* parent = nullptr);

    // ==================== 依赖注入 ====================
    void setPrimaryCameraViewModel(CameraTestViewModel* vm);
    void setSecondaryCameraViewModel(CameraTestViewModel* vm);
    void setMotorViewModel(MotorTestViewModel* vm);
    void setCylinderViewModel(CylinderTestViewModel* vm);
    void setJoystickViewModel(JoystickViewModel* vm);
    void setThreeDViewModel(ThreeDViewModel* vm);
    void setManualModeViewModel(ManualModeViewModel* vm);
    void setAutoModeViewModel(AutoModeViewModel* vm);
    // ==================== QML 调用方法 ====================
    /**
     * @brief 设置相机ID
     */
    Q_INVOKABLE void setCameraIds(int cam1Id, int cam2Id);
    
    /**
     * @brief 初始化操作界面
     * 
     * 执行流程：
     * 1. 初始化相机视图
     * 2. 刷新手柄分配
     * 3. 启用手动模式（默认）
     */
    Q_INVOKABLE void initialize();
    
    /**
     * @brief 清理操作界面
     * 
     * 执行流程：
     * 1. 停止相机流
     * 2. 禁用手动模式
     * 3. 停止自动模式
     * 4. 重置为手动模式
     */
    Q_INVOKABLE void cleanup();
    
    /**
     * @brief 设置控制模式
     * @param enabled true=自动模式，false=手动模式
     * 
     * 执行流程：
     * 1. 如果切换到自动模式：禁用手动模式，启用自动模式
     * 2. 如果切换到手动模式：停止自动模式，启用手动模式
     */
    Q_INVOKABLE void setControlModeAuto(bool enabled);
    
    /**
     * @brief 刷新手柄分配
     */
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

    // ==================== 依赖对象 ====================
    CameraTestViewModel* m_primaryCameraViewModel;
    CameraTestViewModel* m_secondaryCameraViewModel;
    MotorTestViewModel* m_motorViewModel;
    CylinderTestViewModel* m_cylinderViewModel;
    JoystickViewModel* m_joystickViewModel;
    ThreeDViewModel* m_threeDViewModel;
    ManualModeViewModel* m_manualModeViewModel;      // ✅ 新增
    AutoModeViewModel* m_autoModeViewModel;          // ✅ 新增
    
    // ==================== 状态 ====================
    QString m_controlMode;
    int m_cam1Id;
    int m_cam2Id;
    int m_leftJoystickId;
    int m_rightJoystickId;
    QString m_statusMessage;
};

} // namespace RCS

#endif // RCS_OPERATION_VIEWMODEL_H


