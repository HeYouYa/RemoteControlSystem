#pragma once

#include <QObject>
#include <QVariant>
#include <QVariantMap>

namespace RCS {

class IStateStore;
class ICommunicationService;
class LogService;
class UserService;

class SystemStateViewModel : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantMap serialState READ serialState NOTIFY stateChanged)
    Q_PROPERTY(QVariantMap logState READ logState NOTIFY stateChanged)
    Q_PROPERTY(QVariantMap userPolicyState READ userPolicyState NOTIFY stateChanged)
    Q_PROPERTY(QVariantMap cameras READ cameras NOTIFY stateChanged)
    Q_PROPERTY(QVariantMap motors READ motors NOTIFY stateChanged)
    Q_PROPERTY(QVariantMap cylinders READ cylinders NOTIFY stateChanged)
    // 便于QML展示的JSON字符串
    Q_PROPERTY(QString serialJson READ serialJson NOTIFY stateChanged)
    Q_PROPERTY(QString logJson READ logJson NOTIFY stateChanged)
    Q_PROPERTY(QString userPolicyJson READ userPolicyJson NOTIFY stateChanged)
    Q_PROPERTY(QString camerasJson READ camerasJson NOTIFY stateChanged)
    Q_PROPERTY(QString motorsJson READ motorsJson NOTIFY stateChanged)
    Q_PROPERTY(QString cylindersJson READ cylindersJson NOTIFY stateChanged)
    Q_PROPERTY(int camerasCount READ camerasCount NOTIFY stateChanged)
    Q_PROPERTY(int motorsCount READ motorsCount NOTIFY stateChanged)
    Q_PROPERTY(int cylindersCount READ cylindersCount NOTIFY stateChanged)
    Q_PROPERTY(int activeConnections READ activeConnections NOTIFY stateChanged)
    Q_PROPERTY(int totalErrors READ totalErrors NOTIFY stateChanged)

public:
    explicit SystemStateViewModel(QObject* parent = nullptr);
    ~SystemStateViewModel() override;

    void setStateStore(IStateStore* store);
    void setCommunicationService(ICommunicationService* svc) { m_comm = svc; }
    void setLogService(LogService* svc) { m_logSvc = svc; }
    void setUserService(UserService* svc) { m_userSvc = svc; }

    Q_INVOKABLE QVariantMap fullState() const { return m_fullState; }
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void refreshAll(); // 触发各服务 publishState 后再刷新
    // 设备摘要（用于表格化展示）：每项包含 id/state/lastUpdate/connected/err
    Q_INVOKABLE QVariantList deviceSummary() const;

    QVariantMap serialState() const { return m_serial; }
    QVariantMap logState() const { return m_log; }
    QVariantMap userPolicyState() const { return m_userPolicy; }
    QVariantMap cameras() const { return m_cameras; }
    QVariantMap motors() const { return m_motors; }
    QVariantMap cylinders() const { return m_cylinders; }

    QString serialJson() const;
    QString logJson() const;
    QString userPolicyJson() const;
    QString camerasJson() const;
    QString motorsJson() const;
    QString cylindersJson() const;
    int camerasCount() const { return m_cameras.size(); }
    int motorsCount() const { return m_motors.size(); }
    int cylindersCount() const { return m_cylinders.size(); }
    int activeConnections() const { return m_serial.value("activeConnections").toInt(); }
    int totalErrors() const { return m_serial.value("totalErrors").toInt(); }

signals:
    void stateChanged();

private:
    void refreshFromStore();
    void onStoreChanged(const QVariantMap& newState);

private:
    IStateStore* m_stateStore = nullptr;
    ICommunicationService* m_comm = nullptr;
    LogService* m_logSvc = nullptr;
    UserService* m_userSvc = nullptr;
    QString m_subscriptionId;
    QVariantMap m_fullState;
    QVariantMap m_serial;
    QVariantMap m_log;
    QVariantMap m_userPolicy;
    QVariantMap m_cameras;
    QVariantMap m_motors;
    QVariantMap m_cylinders;
};

} // namespace RCS


