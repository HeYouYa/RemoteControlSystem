#include "CylindersViewModel.h"
#include "../../services/device/CylinderService.h"
#include <QDebug>

namespace RCS {

CylindersViewModel::CylindersViewModel(QObject* parent)
    : BaseMultiDeviceViewModel(CYLINDER_COUNT, parent)
    , m_cylinderService(nullptr)
{
    // 基类构造函数已调用 initializeDeviceStates()
    // 使用 createDefaultDeviceState() 初始化 6 个油缸状态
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

    // 从服务获取当前所有油缸状态
    QList<quint8> cylinderIds = m_cylinderService->getAllCylinderIds();
    for (quint8 cylinderId : cylinderIds) {
        if (isValidCylinderId(cylinderId)) {
            CylinderStateEnum state = m_cylinderService->getCylinderState(cylinderId);
            onCylinderStateChanged(cylinderId, static_cast<quint8>(state));
        }
    }
    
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
    return state;
}

// ========== 状态更新处理 ==========

void CylindersViewModel::onCylinderStateChanged(quint8 cylinderId, quint8 state)
{
    if (!isValidCylinderId(cylinderId)) {
        return;
    }
    
    int deviceIndex = cylinderIdToDeviceIndex(cylinderId);
    
    // 获取油缸参数以检查是否有传感器
    bool hasSensor = false;
    float position = 0.0f;
    bool isConnected = false;
    
    if (m_cylinderService) {
        hasSensor = m_cylinderService->hasSensor(static_cast<quint8>(cylinderId));
        if (hasSensor) {
            position = m_cylinderService->getCylinderPosition(static_cast<quint8>(cylinderId));
        }
        // 判断连接状态：使用 CylinderService 的连接检测（基于数据接收超时）
        isConnected = m_cylinderService->isCylinderConnected(static_cast<quint8>(cylinderId));
        
        qDebug() << "CylindersViewModel::onCylinderStateChanged - cylinderId:" << cylinderId 
                 << "state:" << state << "isConnected:" << isConnected << "hasSensor:" << hasSensor;
    }
    
    QVariantMap stateMap;
    stateMap[QStringLiteral("deviceId")] = deviceIndex;
    stateMap[QStringLiteral("cylinderId")] = static_cast<int>(cylinderId);
    stateMap[QStringLiteral("isConnected")] = isConnected;
    stateMap[QStringLiteral("name")] = QString("油缸%1").arg(cylinderId);
    stateMap[QStringLiteral("state")] = stateToString(state);
    stateMap[QStringLiteral("stateText")] = stateToText(state);
    stateMap[QStringLiteral("position")] = static_cast<double>(position);
    stateMap[QStringLiteral("hasSensor")] = hasSensor;
    stateMap[QStringLiteral("errorCode")] = (state == static_cast<quint8>(CylinderStateEnum::ERROR)) ? 1 : 0;
    stateMap[QStringLiteral("errorMessage")] = (state == static_cast<quint8>(CylinderStateEnum::ERROR)) 
                                                ? QStringLiteral("油缸错误") : QString();
    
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

} // namespace RCS
