#include "CylindersViewModel.h"
#include "../../services/device/CylinderService.h"
#include <QDebug>
#include <QTimer>

namespace RCS {

CylindersViewModel::CylindersViewModel(QObject* parent)
    : BaseMultiDeviceViewModel(CYLINDER_COUNT, parent)
    , m_cylinderService(nullptr)
{
    // 基类构造函数已调用 initializeDeviceStates()
    // 使用 createDefaultDeviceState() 初始化 6 个油缸状态
    
    // ⭐ 连接基类信号到兼容信号（与 JoysticksViewModel 保持一致）
    // 这样当 updateDeviceState() 被调用时，cylinderStatesChanged 也会被触发
    connect(this, &BaseMultiDeviceViewModel::deviceStatesChanged,
            this, &CylindersViewModel::cylinderStatesChanged);
    connect(this, &BaseMultiDeviceViewModel::deviceStateChanged,
            this, [this](int deviceId) {
                emit cylinderStateChanged(deviceIndexToCylinderId(deviceId));
            });
}

CylindersViewModel::~CylindersViewModel()
{
    cleanup();
}

// ========== 依赖注入 ==========

void CylindersViewModel::setCylinderService(CylinderService* service)
{
    if (m_cylinderService == service) {
        return;
    }
    
    // 断开旧服务的信号
    if (m_cylinderService) {
        disconnect(m_cylinderService, nullptr, this, nullptr);
    }
    
    m_cylinderService = service;
}

// ========== 重写基类方法 ==========

void CylindersViewModel::initialize()
{
    // 调用基类初始化
    BaseMultiDeviceViewModel::initialize();
    
    if (!m_cylinderService) {
        qWarning() << "CylindersViewModel::initialize - CylinderService not set";
        return;
    }

    // 连接 CylinderService 信号
    connect(m_cylinderService, &CylinderService::cylinderStateChanged,
            this, &CylindersViewModel::onCylinderStateChanged);

    // ⭐ 连接传感器数据变化信号
    connect(m_cylinderService, &CylinderService::sensorDataChanged,
            this, &CylindersViewModel::onSensorDataChanged);

    // ⭐ 连接油缸连接超时信号
    connect(m_cylinderService, &CylinderService::cylinderTimeout,
            this, &CylindersViewModel::onCylinderTimeout);

    // ⭐ 初始化所有油缸的传感器配置（从配置文件读取）
    // 使用延迟调用确保 CylinderService 的配置已加载完成
    QTimer::singleShot(100, this, [this]() {
        refreshSensorConfigs();
    });

    // 从服务获取当前所有油缸状态
    QList<quint8> cylinderIds = m_cylinderService->getAllCylinderIds();
    for (quint8 cylinderId : cylinderIds) {
        if (isValidCylinderId(cylinderId)) {
            CylinderStateEnum state = m_cylinderService->getCylinderState(cylinderId);
            onCylinderStateChanged(cylinderId, static_cast<quint8>(state));
        }
    }
    
    // 获取初始传感器数据
    m_sensorData = m_cylinderService->getSensorData();
    
    qDebug() << "CylindersViewModel initialized with" << CYLINDER_COUNT << "cylinders";
}

void CylindersViewModel::cleanup()
{
    // 断开服务信号
    if (m_cylinderService) {
        disconnect(m_cylinderService, nullptr, this, nullptr);
    }
    
    // 调用基类清理
    BaseMultiDeviceViewModel::cleanup();
}

void CylindersViewModel::refreshDevices()
{
    if (!m_cylinderService) {
        setStatusMessage(QStringLiteral("油缸服务未设置"));
        return;
    }
    
    // 从服务获取当前所有油缸状态
    QList<quint8> cylinderIds = m_cylinderService->getAllCylinderIds();
    for (quint8 cylinderId : cylinderIds) {
        if (isValidCylinderId(cylinderId)) {
            CylinderStateEnum state = m_cylinderService->getCylinderState(cylinderId);
            onCylinderStateChanged(cylinderId, static_cast<quint8>(state));
        }
    }
    
    setStatusMessage(QStringLiteral("油缸状态已刷新"));
}

// ========== 兼容旧 API ==========

QVariantMap CylindersViewModel::getCylinderState(int cylinderId) const
{
    if (!isValidCylinderId(cylinderId)) {
        qWarning() << "CylindersViewModel::getCylinderState - Invalid cylinderId:" << cylinderId;
        return QVariantMap();
    }
    
    // cylinderId 1-6 对应 deviceId 0-5
    int deviceIndex = cylinderIdToDeviceIndex(cylinderId);
    return getDeviceState(deviceIndex);
}

// ========== 控制方法 ==========

void CylindersViewModel::extendCylinder(int cylinderId)
{
    if (!isValidCylinderId(cylinderId)) {
        qWarning() << "CylindersViewModel::extendCylinder - Invalid cylinderId:" << cylinderId;
        return;
    }
    
    if (!m_cylinderService) {
        qWarning() << "CylindersViewModel::extendCylinder - CylinderService not set";
        return;
    }
    
    m_cylinderService->extendCylinder(static_cast<quint8>(cylinderId));
}

void CylindersViewModel::retractCylinder(int cylinderId)
{
    if (!isValidCylinderId(cylinderId)) {
        qWarning() << "CylindersViewModel::retractCylinder - Invalid cylinderId:" << cylinderId;
        return;
    }
    
    if (!m_cylinderService) {
        qWarning() << "CylindersViewModel::retractCylinder - CylinderService not set";
        return;
    }
    
    m_cylinderService->retractCylinder(static_cast<quint8>(cylinderId));
}

bool CylindersViewModel::stopCylinder(int cylinderId)
{
    if (!isValidCylinderId(cylinderId)) {
        qWarning() << "CylindersViewModel::stopCylinder - Invalid cylinderId:" << cylinderId;
        return false;
    }
    
    if (!m_cylinderService) {
        qWarning() << "CylindersViewModel::stopCylinder - CylinderService not set";
        return false;
    }
    
    return m_cylinderService->stopCylinder(static_cast<quint8>(cylinderId));
}

int CylindersViewModel::stopAllCylinders()
{
    if (!m_cylinderService) {
        qWarning() << "CylindersViewModel::stopAllCylinders - CylinderService not set";
        return 0;
    }
    
    int successCount = 0;
    for (int cylinderId = 1; cylinderId <= CYLINDER_COUNT; ++cylinderId) {
        if (m_cylinderService->stopCylinder(static_cast<quint8>(cylinderId))) {
            successCount++;
        }
    }
    return successCount;
}

// ========== Protected 方法 ==========

QVariantMap CylindersViewModel::createDefaultDeviceState(int deviceId) const
{
    // deviceId 0-5 对应 cylinderId 1-6
    int cylinderId = deviceIndexToCylinderId(deviceId);
    
    QVariantMap state;
    state[QStringLiteral("deviceId")] = deviceId;
    state[QStringLiteral("cylinderId")] = cylinderId;
    state[QStringLiteral("isConnected")] = false;
    state[QStringLiteral("name")] = QString("油缸%1").arg(cylinderId);
    state[QStringLiteral("state")] = QStringLiteral("stopped");
    state[QStringLiteral("stateText")] = QStringLiteral("停止");
    state[QStringLiteral("position")] = 0.0;
    state[QStringLiteral("hasSensor")] = false;
    state[QStringLiteral("errorCode")] = 0;
    state[QStringLiteral("errorMessage")] = QString();
    
    // ⭐ 传感器相关属性（从配置获取，如果 CylinderService 已设置）
    if (m_cylinderService) {
        state[QStringLiteral("hasPositionSensor")] = m_cylinderService->hasSensor(static_cast<quint8>(cylinderId));
        state[QStringLiteral("hasProximitySensor")] = m_cylinderService->hasProximitySensor(static_cast<quint8>(cylinderId));
        state[QStringLiteral("hasDistanceSensor")] = m_cylinderService->hasDistanceSensor(static_cast<quint8>(cylinderId));
    } else {
        // 默认值（等待 initialize() 后从配置更新）
        state[QStringLiteral("hasPositionSensor")] = false;
        state[QStringLiteral("hasProximitySensor")] = false;
        state[QStringLiteral("hasDistanceSensor")] = false;
    }
    state[QStringLiteral("proximityTriggered")] = false;
    state[QStringLiteral("distanceValue")] = 0;
    state[QStringLiteral("positionAdc")] = 0;
    
    return state;
}

// ========== 状态更新处理 ==========

void CylindersViewModel::onCylinderStateChanged(quint8 cylinderId, quint8 state)
{
    if (!isValidCylinderId(cylinderId)) {
        return;
    }
    
    int deviceIndex = cylinderIdToDeviceIndex(cylinderId);
    
    // ⭐ 获取当前状态，保留连接状态和传感器数据（连接状态由传感器数据反馈决定）
    QVariantMap currentState = m_deviceStates.at(deviceIndex).toMap();
    bool isConnected = currentState.value(QStringLiteral("isConnected"), false).toBool();
    
    // 获取油缸参数以检查是否有传感器（基于配置）
    bool hasPositionSensor = false;
    bool hasProximitySensor = false;
    bool hasDistanceSensor = false;
    float position = 0.0f;
    
    // 保留当前传感器数据
    bool proximityTriggered = currentState.value(QStringLiteral("proximityTriggered"), false).toBool();
    int distanceValue = currentState.value(QStringLiteral("distanceValue"), 0).toInt();
    int positionAdc = currentState.value(QStringLiteral("positionAdc"), 0).toInt();
    
    if (m_cylinderService) {
        // 从配置获取传感器类型
        hasPositionSensor = m_cylinderService->hasSensor(static_cast<quint8>(cylinderId));
        hasProximitySensor = m_cylinderService->hasProximitySensor(static_cast<quint8>(cylinderId));
        hasDistanceSensor = m_cylinderService->hasDistanceSensor(static_cast<quint8>(cylinderId));
        
        if (hasPositionSensor) {
            position = m_cylinderService->getCylinderPosition(static_cast<quint8>(cylinderId));
        }
        
        // ⭐ 注意：不在这里更新 isConnected，连接状态由 onSensorDataChanged 决定
        // isConnected 已从 currentState 获取，保持不变
    }
    
    QVariantMap stateMap;
    stateMap[QStringLiteral("deviceId")] = deviceIndex;
    stateMap[QStringLiteral("cylinderId")] = static_cast<int>(cylinderId);
    stateMap[QStringLiteral("isConnected")] = isConnected;  // 保留原连接状态
    stateMap[QStringLiteral("name")] = QString("油缸%1").arg(cylinderId);
    stateMap[QStringLiteral("state")] = stateToString(state);  // ⭐ 只更新运动状态
    stateMap[QStringLiteral("stateText")] = stateToText(state);
    stateMap[QStringLiteral("position")] = static_cast<double>(position);
    stateMap[QStringLiteral("hasSensor")] = hasPositionSensor;  // 兼容旧属性
    stateMap[QStringLiteral("errorCode")] = (state == static_cast<quint8>(CylinderStateEnum::ERROR)) ? 1 : 0;
    stateMap[QStringLiteral("errorMessage")] = (state == static_cast<quint8>(CylinderStateEnum::ERROR)) 
                                                ? QStringLiteral("油缸错误") : QString();
    
    // ⭐ 传感器相关属性（基于配置）
    stateMap[QStringLiteral("hasProximitySensor")] = hasProximitySensor;
    stateMap[QStringLiteral("hasDistanceSensor")] = hasDistanceSensor;
    stateMap[QStringLiteral("hasPositionSensor")] = hasPositionSensor;
    stateMap[QStringLiteral("proximityTriggered")] = proximityTriggered;  // 保留原值
    stateMap[QStringLiteral("distanceValue")] = distanceValue;  // 保留原值
    stateMap[QStringLiteral("positionAdc")] = positionAdc;  // 保留原值
    
    // 使用基类方法更新状态
    updateDeviceState(deviceIndex, stateMap);
    
    // 发出兼容信号
    emit cylinderStateChanged(cylinderId);
    emit cylinderStatesChanged();
    
    // 更新连接计数
    int connected = 0;
    for (int i = 0; i < CYLINDER_COUNT; ++i) {
        QVariantMap s = m_deviceStates.at(i).toMap();
        if (s.value(QStringLiteral("isConnected"), false).toBool()) {
            ++connected;
        }
    }
    setConnectedCount(connected);
}

// ========== Private 方法 ==========

bool CylindersViewModel::isValidCylinderId(int cylinderId) const
{
    return cylinderId >= 1 && cylinderId <= CYLINDER_COUNT;
}

int CylindersViewModel::cylinderIdToDeviceIndex(int cylinderId) const
{
    // cylinderId 1-6 对应 deviceIndex 0-5
    return cylinderId - 1;
}

int CylindersViewModel::deviceIndexToCylinderId(int deviceIndex) const
{
    // deviceIndex 0-5 对应 cylinderId 1-6
    return deviceIndex + 1;
}

QString CylindersViewModel::stateToString(quint8 state) const
{
    switch (static_cast<CylinderStateEnum>(state)) {
        case CylinderStateEnum::IDLE:
            return QStringLiteral("stopped");
        case CylinderStateEnum::EXTENDING:
            return QStringLiteral("extending");
        case CylinderStateEnum::RETRACTING:
            return QStringLiteral("retracting");
        case CylinderStateEnum::EXTENDED:
            return QStringLiteral("extended");
        case CylinderStateEnum::RETRACTED:
            return QStringLiteral("retracted");
        case CylinderStateEnum::ERROR:
            return QStringLiteral("error");
        default:
            return QStringLiteral("unknown");
    }
}

QString CylindersViewModel::stateToText(quint8 state) const
{
    switch (static_cast<CylinderStateEnum>(state)) {
        case CylinderStateEnum::IDLE:
            return QStringLiteral("停止");
        case CylinderStateEnum::EXTENDING:
            return QStringLiteral("伸出中");
        case CylinderStateEnum::RETRACTING:
            return QStringLiteral("缩回中");
        case CylinderStateEnum::EXTENDED:
            return QStringLiteral("已伸出");
        case CylinderStateEnum::RETRACTED:
            return QStringLiteral("已缩回");
        case CylinderStateEnum::ERROR:
            return QStringLiteral("错误");
        default:
            return QStringLiteral("未知");
    }
}

// ========== 传感器数据查询 ==========

QVariantMap CylindersViewModel::sensorData() const
{
    QVariantMap data;
    
    // 接近开关状态（油缸2、3）
    data[QStringLiteral("cylinder2ProximityTriggered")] = m_sensorData.cylinder2ProximityTriggered;
    data[QStringLiteral("cylinder3ProximityTriggered")] = m_sensorData.cylinder3ProximityTriggered;
    
    // 距离传感器值（油缸5、6）
    data[QStringLiteral("cylinder5Distance")] = static_cast<int>(m_sensorData.cylinder5Distance);
    data[QStringLiteral("cylinder6Distance")] = static_cast<int>(m_sensorData.cylinder6Distance);
    
    // 位移传感器ADC值（油缸4、5、6）
    data[QStringLiteral("cylinder4Position")] = static_cast<int>(m_sensorData.cylinder4Position);
    data[QStringLiteral("cylinder5Position")] = static_cast<int>(m_sensorData.cylinder5Position);
    data[QStringLiteral("cylinder6Position")] = static_cast<int>(m_sensorData.cylinder6Position);
    
    return data;
}

bool CylindersViewModel::getProximitySensorState(int cylinderId) const
{
    if (cylinderId == 2) {
        return m_sensorData.cylinder2ProximityTriggered;
    } else if (cylinderId == 3) {
        return m_sensorData.cylinder3ProximityTriggered;
    }
    return false;
}

int CylindersViewModel::getDistanceSensorValue(int cylinderId) const
{
    if (cylinderId == 5) {
        return static_cast<int>(m_sensorData.cylinder5Distance);
    } else if (cylinderId == 6) {
        return static_cast<int>(m_sensorData.cylinder6Distance);
    }
    return 0;
}

int CylindersViewModel::getPositionSensorAdc(int cylinderId) const
{
    if (cylinderId == 4) {
        return static_cast<int>(m_sensorData.cylinder4Position);
    } else if (cylinderId == 5) {
        return static_cast<int>(m_sensorData.cylinder5Position);
    } else if (cylinderId == 6) {
        return static_cast<int>(m_sensorData.cylinder6Position);
    }
    return 0;
}

void CylindersViewModel::onSensorDataChanged(const CylinderSensorData& sensorData)
{
    m_sensorData = sensorData;
    
    // qDebug() << "CylindersViewModel::onSensorDataChanged - 传感器数据更新:"
    //          << "接近[2]=" << sensorData.cylinder2ProximityTriggered
    //          << "接近[3]=" << sensorData.cylinder3ProximityTriggered
    //          << "距离[5]=" << sensorData.cylinder5Distance
    //          << "距离[6]=" << sensorData.cylinder6Distance
    //          << "位移[4]=" << sensorData.cylinder4Position
    //          << "位移[5]=" << sensorData.cylinder5Position
    //          << "位移[6]=" << sensorData.cylinder6Position;
    
    // 收到传感器数据说明油缸板已连接，更新所有油缸状态
    // 同时从配置文件获取传感器配置
    for (int cylinderId = 1; cylinderId <= CYLINDER_COUNT; ++cylinderId) {
        int deviceIndex = cylinderIdToDeviceIndex(cylinderId);
        QVariantMap state = m_deviceStates.at(deviceIndex).toMap();
        
        // ⭐ 收到传感器数据说明已连接
        state[QStringLiteral("isConnected")] = true;
        
        // ⭐ 从配置获取传感器类型
        if (m_cylinderService) {
            state[QStringLiteral("hasPositionSensor")] = m_cylinderService->hasSensor(static_cast<quint8>(cylinderId));
            state[QStringLiteral("hasProximitySensor")] = m_cylinderService->hasProximitySensor(static_cast<quint8>(cylinderId));
            state[QStringLiteral("hasDistanceSensor")] = m_cylinderService->hasDistanceSensor(static_cast<quint8>(cylinderId));
        }
        
        // 更新传感器数据
        switch (cylinderId) {
            case 2:
                state[QStringLiteral("proximityTriggered")] = sensorData.cylinder2ProximityTriggered;
                break;
            case 3:
                state[QStringLiteral("proximityTriggered")] = sensorData.cylinder3ProximityTriggered;
                break;
            case 4:
                state[QStringLiteral("positionAdc")] = static_cast<int>(sensorData.cylinder4Position);
                break;
            case 5:
                state[QStringLiteral("distanceValue")] = static_cast<int>(sensorData.cylinder5Distance);
                state[QStringLiteral("positionAdc")] = static_cast<int>(sensorData.cylinder5Position);
                break;
            case 6:
                state[QStringLiteral("distanceValue")] = static_cast<int>(sensorData.cylinder6Distance);
                state[QStringLiteral("positionAdc")] = static_cast<int>(sensorData.cylinder6Position);
                break;
        }
        
        updateDeviceState(deviceIndex, state);
    }
    
    // 更新连接计数
    setConnectedCount(CYLINDER_COUNT);  // 收到传感器数据说明所有油缸都连接
    
    // 发出信号通知QML
    emit sensorDataChanged();
    emit cylinderStatesChanged();
}

// ========== 传感器配置刷新 ==========

void CylindersViewModel::refreshSensorConfigs()
{
    if (!m_cylinderService) {
        return;
    }
    
    // 刷新所有油缸的传感器配置（从配置文件读取）
    for (int cylinderId = 1; cylinderId <= CYLINDER_COUNT; ++cylinderId) {
        int deviceIndex = cylinderIdToDeviceIndex(cylinderId);
        QVariantMap state = m_deviceStates.at(deviceIndex).toMap();
        
        // 从配置获取传感器类型
        state[QStringLiteral("hasPositionSensor")] = m_cylinderService->hasSensor(static_cast<quint8>(cylinderId));
        state[QStringLiteral("hasProximitySensor")] = m_cylinderService->hasProximitySensor(static_cast<quint8>(cylinderId));
        state[QStringLiteral("hasDistanceSensor")] = m_cylinderService->hasDistanceSensor(static_cast<quint8>(cylinderId));
        
        qDebug() << "CylindersViewModel::refreshSensorConfigs - cylinderId:" << cylinderId 
                 << "hasPositionSensor:" << state[QStringLiteral("hasPositionSensor")].toBool()
                 << "hasProximitySensor:" << state[QStringLiteral("hasProximitySensor")].toBool()
                 << "hasDistanceSensor:" << state[QStringLiteral("hasDistanceSensor")].toBool();
        
        updateDeviceState(deviceIndex, state);
    }
    
    // 发出信号通知QML更新
    emit cylinderStatesChanged();
}

void CylindersViewModel::onCylinderTimeout(quint8 cylinderId)
{
    if (!isValidCylinderId(cylinderId)) {
        return;
    }

    int deviceIndex = cylinderIdToDeviceIndex(cylinderId);
    QVariantMap state = m_deviceStates.at(deviceIndex).toMap();

    // 检查是否已经处于断开状态，避免重复更新
    if (!state.value(QStringLiteral("isConnected"), false).toBool()) {
        return;
    }

    // 设置为断开状态
    state[QStringLiteral("isConnected")] = false;
    state[QStringLiteral("state")] = QStringLiteral("stopped");
    state[QStringLiteral("stateText")] = QStringLiteral("断开");
    state[QStringLiteral("errorCode")] = 0;
    state[QStringLiteral("errorMessage")] = QString();

    updateDeviceState(deviceIndex, state);

    qWarning() << QString("油缸%1 连接超时，已标记为断开").arg(cylinderId);

    // 更新连接计数
    int connected = 0;
    for (int i = 0; i < CYLINDER_COUNT; ++i) {
        QVariantMap s = m_deviceStates.at(i).toMap();
        if (s.value(QStringLiteral("isConnected"), false).toBool()) {
            ++connected;
        }
    }
    setConnectedCount(connected);

    emit cylinderStateChanged(cylinderId);
    emit cylinderStatesChanged();
}

} // namespace RCS
