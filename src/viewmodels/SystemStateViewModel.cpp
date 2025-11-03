#include "SystemStateViewModel.h"
#include "../core/state/StateStore.h"
#include "../common/interfaces/ICommunicationService.h"
#include <QJsonDocument>
#include <QJsonObject>
#include "../services/log/LogService.h"
#include "../services/user/UserService.h"

namespace RCS {

SystemStateViewModel::SystemStateViewModel(QObject* parent)
    : QObject(parent)
{
}

SystemStateViewModel::~SystemStateViewModel()
{
    if (m_stateStore && !m_subscriptionId.isEmpty()) {
        m_stateStore->unsubscribe(m_subscriptionId);
    }
}

void SystemStateViewModel::setStateStore(IStateStore* store)
{
    if (m_stateStore == store) return;
    if (m_stateStore && !m_subscriptionId.isEmpty()) {
        m_stateStore->unsubscribe(m_subscriptionId);
        m_subscriptionId.clear();
    }
    m_stateStore = store;
    if (m_stateStore) {
        refreshFromStore();
        // 订阅全局状态变化
        m_subscriptionId = m_stateStore->subscribe([this](const QVariantMap& newState){
            onStoreChanged(newState);
        });
    }
}

void SystemStateViewModel::refreshFromStore()
{
    if (!m_stateStore) return;
    m_fullState = m_stateStore->getState();

    // 设备状态通常存放在 state["devices"][key]
    const QVariantMap devices = m_fullState.value("devices").toMap();
    auto getDeviceMap = [&](const QString& key) -> QVariantMap {
        QVariantMap v = m_fullState.value(key).toMap();
        if (!v.isEmpty()) return v;
        return devices.value(key).toMap();
    };

    // 提取常用分组（兼容顶层直挂与 devices 下挂）
    m_serial = getDeviceMap("serial");
    m_log = getDeviceMap("log");
    m_userPolicy = getDeviceMap("user_policy");

    // 聚合设备分组（优先遍历 devices）
    m_cameras.clear();
    m_motors.clear();
    m_cylinders.clear();
    auto collect = [&](const QVariantMap& src){
        for (auto it = src.constBegin(); it != src.constEnd(); ++it) {
            const QString& key = it.key();
            if (key.startsWith("camera_")) {
                m_cameras.insert(key, it.value().toMap());
            } else if (key.startsWith("motor_")) {
                m_motors.insert(key, it.value().toMap());
            } else if (key.startsWith("cylinder_")) {
                m_cylinders.insert(key, it.value().toMap());
            }
        }
    };
    collect(devices);
    collect(m_fullState); // 兼容少量顶层直挂键

    emit stateChanged();
}

void SystemStateViewModel::onStoreChanged(const QVariantMap& newState)
{
    Q_UNUSED(newState);
    refreshFromStore();
    // 订阅回调叠加一次通信实时状态，避免短暂回落为旧值
    if (m_comm) {
        const QVariantMap live = m_comm->getStatus();
        if (!live.isEmpty()) {
            m_serial = live;
            emit stateChanged();
        }
    }
}

void SystemStateViewModel::refresh()
{
    // 为保证一致快照：先让服务发布到StateStore，再拉取Store，然后用通信实时快照覆盖Serial
    if (m_logSvc) { m_logSvc->requestStatePublish(); }
    if (m_userSvc) { m_userSvc->requestStatePublish(); }
    refreshFromStore();
    if (m_comm) {
        const QVariantMap live = m_comm->getStatus();
        if (!live.isEmpty()) { m_serial = live; emit stateChanged(); }
    }
}

void SystemStateViewModel::refreshAll()
{
    // 先刷新StateStore快照
    refreshFromStore();

    // 再从服务拉取最新通信层快照，并覆盖Serial区（避免被上一步覆盖）
    if (m_comm) {
        const QVariantMap live = m_comm->getStatus();
        if (!live.isEmpty()) {
            m_serial = live;
            emit stateChanged();
        }
    }
}

// ==================== JSON Helpers ====================
static QString toPrettyJson(const QVariantMap& map)
{
    QJsonObject obj = QJsonObject::fromVariantMap(map);
    return QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Indented));
}

QString SystemStateViewModel::serialJson() const { return toPrettyJson(m_serial); }
QString SystemStateViewModel::logJson() const { return toPrettyJson(m_log); }
QString SystemStateViewModel::userPolicyJson() const { return toPrettyJson(m_userPolicy); }
QString SystemStateViewModel::camerasJson() const { return toPrettyJson(m_cameras); }
QString SystemStateViewModel::motorsJson() const { return toPrettyJson(m_motors); }
QString SystemStateViewModel::cylindersJson() const { return toPrettyJson(m_cylinders); }

QVariantList SystemStateViewModel::deviceSummary() const
{
    QVariantList rows;
    auto appendGroup = [&rows](const QString& prefix, const QVariantMap& group){
        for (auto it = group.constBegin(); it != group.constEnd(); ++it) {
            const QString id = it.key();
            if (!id.startsWith(prefix)) continue;
            const QVariantMap s = it.value().toMap();
            QVariantMap row;
            row["id"] = id;
            row["state"] = s.value("streamState").isValid() ? s.value("streamState") : s.value("state");
            row["lastUpdate"] = s.value("lastUpdate");
            row["connected"] = s.value("video_connected", s.value("control_connected", s.value("isRunning")));
            row["err"] = s.value("errorMessage", s.value("lastError"));
            rows.append(row);
        }
    };
    appendGroup("camera_", m_cameras);
    appendGroup("motor_", m_motors);
    appendGroup("cylinder_", m_cylinders);
    return rows;
}

} // namespace RCS


