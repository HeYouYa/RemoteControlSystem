#include "ThreeDViewModel.h"
#include "../services/device/MotorService.h"
#include "../services/device/CylinderService.h"
#include <QDebug>

namespace RCS {

ThreeDViewModel::ThreeDViewModel(QObject *parent)
    : QObject(parent)
    , m_sceneAdapter(new ThreeDSceneAdapter(this))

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

void ThreeDViewModel::setMotorService(MotorService* motorService)
{
    if (!motorService) {
        qWarning() << "[ThreeDViewModel] setMotorService: motorService is null, operating in manual-only mode";
    }
    m_motorService = motorService;
}

void ThreeDViewModel::setCylinderService(CylinderService* cylinderService)
{
    if (!cylinderService) {
        qWarning() << "[ThreeDViewModel] setCylinderService: cylinderService is null, operating in manual-only mode";
    }
    m_cylinderService = cylinderService;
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
    // 连接 MotorService::motorStateChanged 信号
    if (m_motorService) {
        connect(m_motorService, &MotorService::motorStateChanged,
                this, &ThreeDViewModel::onMotorStateChanged);
        qDebug() << "[ThreeDViewModel] 已连接 MotorService::motorStateChanged 信号";
    } else {
        qWarning() << "[ThreeDViewModel] subscribeToEvents: MotorService is null, motor updates disabled";
    }
    
    // 连接 CylinderService::cylinderPositionChanged 信号
    if (m_cylinderService) {
        connect(m_cylinderService, &CylinderService::cylinderPositionChanged,
                this, &ThreeDViewModel::onCylinderPositionChanged);
        qDebug() << "[ThreeDViewModel] 已连接 CylinderService::cylinderPositionChanged 信号";
    } else {
        qWarning() << "[ThreeDViewModel] subscribeToEvents: CylinderService is null, cylinder updates disabled";
    }
}

void ThreeDViewModel::unsubscribeFromEvents()
{
    // 断开 MotorService::motorStateChanged 信号
    if (m_motorService) {
        disconnect(m_motorService, &MotorService::motorStateChanged,
                   this, &ThreeDViewModel::onMotorStateChanged);
        qDebug() << "[ThreeDViewModel] 已断开 MotorService::motorStateChanged 信号";
    }
    
    // 断开 CylinderService::cylinderPositionChanged 信号
    if (m_cylinderService) {
        disconnect(m_cylinderService, &CylinderService::cylinderPositionChanged,
                   this, &ThreeDViewModel::onCylinderPositionChanged);
        qDebug() << "[ThreeDViewModel] 已断开 CylinderService::cylinderPositionChanged 信号";
    }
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
    if (!m_sceneAdapter) return;
    
    // 从 MotorService 获取所有电机状态
    if (m_motorService) {
        QList<quint8> motorIds = m_motorService->getAllMotorIds();
        for (quint8 motorId : motorIds) {
            MotorInfo info = m_motorService->getMotorState(motorId);
            m_pendingMotorPositions[motorId] = info.position;
        }
        qDebug() << "[ThreeDViewModel] syncAllFromState: 同步了" << motorIds.size() << "个电机状态";
    } else {
        qWarning() << "[ThreeDViewModel] syncAllFromState: MotorService is null, skipping motor sync";
    }
    
    // 从 CylinderService 获取所有油缸状态
    if (m_cylinderService) {
        QList<quint8> cylinderIds = m_cylinderService->getAllCylinderIds();
        for (quint8 cylinderId : cylinderIds) {
            float position = m_cylinderService->getCylinderPosition(cylinderId);
            m_pendingCylinderPositions[cylinderId] = position;
        }
        qDebug() << "[ThreeDViewModel] syncAllFromState: 同步了" << cylinderIds.size() << "个油缸状态";
    } else {
        qWarning() << "[ThreeDViewModel] syncAllFromState: CylinderService is null, skipping cylinder sync";
    }
    
    // 立即刷新一次，随后交给定时器节流
    flushPending();
    qDebug() << "[ThreeDViewModel] 已完成一次全量状态同步到3D场景（批量刷新）";
}

void ThreeDViewModel::onFlushTimer()
{
    flushPending();
}

void ThreeDViewModel::onMotorStateChanged(quint8 motorId, const MotorInfo& info)
{
    if (!m_autoUpdate) return;
    
    // 从 MotorInfo 提取 position（单位：度）存入 pending queue
    m_pendingMotorPositions[motorId] = info.position;
}

void ThreeDViewModel::onCylinderPositionChanged(quint8 cylinderId, float position)
{
    if (!m_autoUpdate) return;
    
    // 直接将 position（单位：mm）存入 pending queue
    m_pendingCylinderPositions[cylinderId] = position;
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
