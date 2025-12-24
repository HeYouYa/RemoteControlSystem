#ifndef THREEDVIEWMODEL_H
#define THREEDVIEWMODEL_H

#include <QObject>
#include <QVariantMap>
#include "ThreeDSceneAdapter.h"
#include <QTimer>
#include <QMap>
#include "../common/types/CoreTypes.h"

// Forward declarations
namespace RCS {
class MotorService;
class CylinderService;
}

namespace RCS {

/**
 * @brief 3D视图ViewModel
 * 
 * 职责：
 * 1. 管理ThreeDSceneAdapter
 * 2. 监听StateStore中的设备状态变化
 * 3. 自动更新3D场景
 */
class ThreeDViewModel : public QObject
{
    Q_OBJECT
    Q_PROPERTY(ThreeDSceneAdapter* sceneAdapter READ sceneAdapter CONSTANT)
    Q_PROPERTY(bool autoUpdate READ autoUpdate WRITE setAutoUpdate NOTIFY autoUpdateChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)

public:
    explicit ThreeDViewModel(QObject *parent = nullptr);
    ~ThreeDViewModel() override;

    ThreeDSceneAdapter* sceneAdapter() const { return m_sceneAdapter; }
    bool autoUpdate() const { return m_autoUpdate; }
    void setAutoUpdate(bool enabled);
    QString status() const { return m_status; }

    // 依赖注入接口
    void setMotorService(MotorService* motorService);
    void setCylinderService(CylinderService* cylinderService);

    // QML调用接口
    Q_INVOKABLE void initialize();
    Q_INVOKABLE void startMonitoring();
    Q_INVOKABLE void stopMonitoring();
    Q_INVOKABLE void manualUpdateMotor(int motorId, double position);
    Q_INVOKABLE void manualUpdateCylinder(int cylinderId, double position);
    Q_INVOKABLE bool loadMapping(const QString &path);
    Q_INVOKABLE void syncAllFromState();

signals:
    void autoUpdateChanged();
    void statusChanged();
    void initialized();

private slots:
    void onStateChanged(const QString &key, const QVariant &value);
    void onFlushTimer();
    
    // 设备状态变化槽函数
    void onMotorStateChanged(quint8 motorId, const MotorInfo& info);
    void onCylinderPositionChanged(quint8 cylinderId, float position);

private:
    void setStatus(const QString &status);
    void subscribeToEvents();
    void unsubscribeFromEvents();
    void startFlushTimer();
    void stopFlushTimer();
    void flushPending();

    ThreeDSceneAdapter *m_sceneAdapter;
    bool m_autoUpdate;
    QString m_status;
    QStringList m_subscriptionIds;

    // Service 依赖
    MotorService* m_motorService = nullptr;
    CylinderService* m_cylinderService = nullptr;

    // 双层节流/合并（3D侧）：事件合并成最新快照，按帧率批量刷新
    QTimer m_flushTimer;
    QMap<int, double> m_pendingMotorPositions;     // motorId -> latest position
    QMap<int, double> m_pendingCylinderPositions;  // cylinderId -> latest position
};

} // namespace RCS

#endif // THREEDVIEWMODEL_H
