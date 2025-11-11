#include "ThreeDViewModel.h"
#include "../core/state/StateStore.h"
#include "../core/event/EventBus.h"
#include "../events/DeviceEvents.h"
#include <QDebug>

namespace RCS {

ThreeDViewModel::ThreeDViewModel(QObject *parent)
    : QObject(parent)
    , m_sceneAdapter(new ThreeDSceneAdapter(this))
    , m_stateStore(nullptr)
    , m_eventBus(nullptr)
    , m_autoUpdate(true)
{
    setStatus("未初始化");
    
    // 连接适配器信号
    connect(m_sceneAdapter, &ThreeDSceneAdapter::statusChanged,
            this, [this]() {
        setStatus(m_sceneAdapter->status());
    });

    // 刷新定时器（3D侧节流/合并）：默认约60FPS（16ms）
    m_flushTimer.setInterval(16);
    m_flushTimer.setTimerType(Qt::PreciseTimer);
    connect(&m_flushTimer, &QTimer::timeout, this, &ThreeDViewModel::onFlushTimer);
}

ThreeDViewModel::~ThreeDViewModel()
{
    stopMonitoring();
}

void ThreeDViewModel::setStatus(const QString &status)
{
    if (m_status != status) {
        m_status = status;
        emit statusChanged();
    }
}

void ThreeDViewModel::setAutoUpdate(bool enabled)
{
    if (m_autoUpdate != enabled) {
        m_autoUpdate = enabled;
        emit autoUpdateChanged();
        
        if (enabled) {
            startMonitoring();
            startFlushTimer();
        } else {
            stopMonitoring();
            stopFlushTimer();
        }
    }
}

void ThreeDViewModel::setStateStore(IStateStore *stateStore)
{
    m_stateStore = stateStore;
    qDebug() << "[ThreeDViewModel] StateStore已注入";
}

void ThreeDViewModel::setEventBus(IEventBus *eventBus)
{
    m_eventBus = eventBus;
    qDebug() << "[ThreeDViewModel] EventBus已注入";
}

void ThreeDViewModel::initialize()
{
    setStatus("正在初始化3D视图...");
    
    // 加载映射配置
    if (!m_sceneAdapter->loadMappingConfig("config/3d_mapping.json")) {
        setStatus("初始化失败：无法加载映射配置");
        return;
    }
    
    // 如果启用自动更新，开始监听
    if (m_autoUpdate) {
        startMonitoring();
        startFlushTimer();
    }
    
    setStatus("初始化完成");
    emit initialized();
}

void ThreeDViewModel::startMonitoring()
{
    if (!m_eventBus) {
        qWarning() << "[ThreeDViewModel] EventBus未注入，无法开始监听";
        return;
    }
    
    subscribeToEvents();
    setStatus("正在监听设备状态...");
    qDebug() << "[ThreeDViewModel] 开始监听设备状态";
}

void ThreeDViewModel::stopMonitoring()
{
    unsubscribeFromEvents();
    qDebug() << "[ThreeDViewModel] 停止监听设备状态";
}

void ThreeDViewModel::subscribeToEvents()
{
    if (!m_eventBus) return;
    
    // 订阅电机状态变化事件
    QString motorSubId = m_eventBus->subscribe("MOTOR_STATE_CHANGED", 
        [this](std::shared_ptr<IEvent> event) {
            auto motorEvent = std::dynamic_pointer_cast<MotorStateChangedEvent>(event);
            if (motorEvent && m_autoUpdate && m_stateStore) {
                int motorId = motorEvent->motorId();
                // 从StateStore获取电机位置
                QVariantMap allState = m_stateStore->getState();
                QString key = QString("devices.motors.%1").arg(motorId);
                if (allState.contains(key)) {
                    QVariantMap motorState = allState[key].toMap();
                    if (motorState.contains("position")) {
                        double position = motorState["position"].toDouble();
                        // 合并到最新快照（切到VM线程）
                        QMetaObject::invokeMethod(
                            this,
                            [this, motorId, position]() {
                                m_pendingMotorPositions[motorId] = position;
                            },
                            Qt::QueuedConnection
                        );
                    }
                }
            }
        });
    m_subscriptionIds.append(motorSubId);
    
    // 订阅油缸状态变化事件
    QString cylinderSubId = m_eventBus->subscribe("CYLINDER_STATE_CHANGED",
        [this](std::shared_ptr<IEvent> event) {
            auto cylinderEvent = std::dynamic_pointer_cast<CylinderStateChangedEvent>(event);
            if (cylinderEvent && m_autoUpdate && m_stateStore) {
                int cylinderId = cylinderEvent->cylinderId();
                // 从StateStore获取油缸位置
                QVariantMap allState = m_stateStore->getState();
                QString key = QString("devices.cylinders.%1").arg(cylinderId);
                if (allState.contains(key)) {
                    QVariantMap cylinderState = allState[key].toMap();
                    if (cylinderState.contains("position")) {
                        double position = cylinderState["position"].toDouble();
                        // 合并到最新快照（切到VM线程）
                        QMetaObject::invokeMethod(
                            this,
                            [this, cylinderId, position]() {
                                m_pendingCylinderPositions[cylinderId] = position;
                            },
                            Qt::QueuedConnection
                        );
                    }
                }
            }
        });
    m_subscriptionIds.append(cylinderSubId);
    
    qDebug() << "[ThreeDViewModel] 已订阅" << m_subscriptionIds.size() << "个事件";
}

void ThreeDViewModel::unsubscribeFromEvents()
{
    if (!m_eventBus) return;
    
    for (const QString &subId : m_subscriptionIds) {
        m_eventBus->unsubscribe(subId);
    }
    m_subscriptionIds.clear();
}

void ThreeDViewModel::onStateChanged(const QString &key, const QVariant &value)
{
    if (!m_autoUpdate) return;
    
    // 解析StateStore的key，例如 "devices.motors.1.position"
    QStringList parts = key.split('.');
    if (parts.size() < 3) return;
    
    if (parts[1] == "motors") {
        int motorId = parts[2].toInt();
        QVariantMap motorState = value.toMap();
        if (motorState.contains("position")) {
            m_sceneAdapter->updateMotorPosition(motorId, motorState["position"].toDouble());
        }
    } else if (parts[1] == "cylinders") {
        int cylinderId = parts[2].toInt();
        QVariantMap cylinderState = value.toMap();
        if (cylinderState.contains("position")) {
            m_sceneAdapter->updateCylinderPosition(cylinderId, cylinderState["position"].toDouble());
        }
    }
}

void ThreeDViewModel::manualUpdateMotor(int motorId, double position)
{
    m_sceneAdapter->updateMotorPosition(motorId, position);
}

void ThreeDViewModel::manualUpdateCylinder(int cylinderId, double position)
{
    m_sceneAdapter->updateCylinderPosition(cylinderId, position);
}

bool ThreeDViewModel::loadMapping(const QString &path)
{
    if (!m_sceneAdapter) return false;
    bool ok = m_sceneAdapter->loadMappingConfig(path);
    if (ok) {
        setStatus(QString("映射加载成功: %1").arg(path));
        if (m_autoUpdate) {
            syncAllFromState();
        }
    } else {
        setStatus(QString("映射加载失败: %1").arg(path));
    }
    return ok;
}

void ThreeDViewModel::syncAllFromState()
{
    if (!m_stateStore || !m_sceneAdapter) return;
    QVariantMap all = m_stateStore->getState();
    // 同步电机
    if (all.contains("devices.motors")) {
        QVariantMap motors = all["devices.motors"].toMap();
        for (auto it = motors.begin(); it != motors.end(); ++it) {
            int motorId = it.key().toInt();
            QVariantMap m = it.value().toMap();
            if (m.contains("position")) {
                m_pendingMotorPositions[motorId] = m["position"].toDouble();
            }
        }
    }
    // 同步油缸
    if (all.contains("devices.cylinders")) {
        QVariantMap cylinders = all["devices.cylinders"].toMap();
        for (auto it = cylinders.begin(); it != cylinders.end(); ++it) {
            int cylinderId = it.key().toInt();
            QVariantMap c = it.value().toMap();
            if (c.contains("position")) {
                m_pendingCylinderPositions[cylinderId] = c["position"].toDouble();
            }
        }
    }
    // 立即刷新一次，随后交给定时器节流
    flushPending();
    qDebug() << "[ThreeDViewModel] 已完成一次全量状态同步到3D场景（批量刷新）";
}

void ThreeDViewModel::onFlushTimer()
{
    flushPending();
}

void ThreeDViewModel::startFlushTimer()
{
    if (!m_flushTimer.isActive()) {
        m_flushTimer.start();
    }
}

void ThreeDViewModel::stopFlushTimer()
{
    if (m_flushTimer.isActive()) {
        m_flushTimer.stop();
    }
}

void ThreeDViewModel::flushPending()
{
    if (!m_sceneAdapter) return;
    // 在VM/GUI线程执行，直接调用SceneAdapter（GUI线程）以减少额外queued开销
    if (!m_pendingMotorPositions.isEmpty()) {
        for (auto it = m_pendingMotorPositions.begin(); it != m_pendingMotorPositions.end(); ++it) {
            m_sceneAdapter->updateMotorPosition(it.key(), it.value());
        }
        m_pendingMotorPositions.clear();
    }
    if (!m_pendingCylinderPositions.isEmpty()) {
        for (auto it = m_pendingCylinderPositions.begin(); it != m_pendingCylinderPositions.end(); ++it) {
            m_sceneAdapter->updateCylinderPosition(it.key(), it.value());
        }
        m_pendingCylinderPositions.clear();
    }
}

} // namespace RCS
