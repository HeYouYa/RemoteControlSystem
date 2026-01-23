#ifndef RCS_OPERATION_VIEWMODEL_H
#define RCS_OPERATION_VIEWMODEL_H

#include <QObject>
#include <QString>
#include <QLoggingCategory>

Q_DECLARE_LOGGING_CATEGORY(operationViewModel)

namespace RCS {

/**
 * @brief 操作界面 ViewModel
 *
 * 职责：
 * - 控制模式管理（手动/自动切换）
 * - 界面生命周期管理（初始化/清理）
 * - 状态消息
 * 
 * 注意：
 * - 手柄分配由 JoysticksViewModel 管理
 * - 设备状态由各自的 ViewModel 管理
 */
class OperationViewModel : public QObject {
    Q_OBJECT

    // 控制模式: "Manual" 或 "Auto"
    Q_PROPERTY(QString controlMode READ controlMode NOTIFY controlModeChanged)
    
    // 状态消息
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusMessageChanged)

public:
    explicit OperationViewModel(QObject* parent = nullptr);
    ~OperationViewModel() = default;

    // ==================== QML 调用方法 ====================
    
    /**
     * @brief 初始化操作界面
     */
    Q_INVOKABLE void initialize();
    
    /**
     * @brief 清理操作界面
     */
    Q_INVOKABLE void cleanup();
    
    /**
     * @brief 设置控制模式
     * @param enabled true=自动模式，false=手动模式
     */
    Q_INVOKABLE void setControlModeAuto(bool enabled);

    // ==================== 属性访问器 ====================
    QString controlMode() const { return m_controlMode; }
    QString statusMessage() const { return m_statusMessage; }

signals:
    void controlModeChanged();
    void statusMessageChanged();

private:
    void setControlModeInternal(const QString& mode);
    void setStatusMessage(const QString& message);

    // ==================== 状态 ====================
    QString m_controlMode;
    QString m_statusMessage;
};

} // namespace RCS

#endif // RCS_OPERATION_VIEWMODEL_H
