#include "BaseMultiDeviceViewModel.h"

namespace RCS {

BaseMultiDeviceViewModel::BaseMultiDeviceViewModel(int maxDeviceCount, QObject* parent)
    : BaseViewModel(parent)
    , m_maxDeviceCount(maxDeviceCount)
    , m_connectedCount(0)
{
    // 初始化设备状态列表
    initializeDeviceStates();
}

BaseMultiDeviceViewModel::~BaseMultiDeviceViewModel()
{
}

// ========== QML 调用方法 ==========

QVariantMap BaseMultiDeviceViewModel::getDeviceState(int deviceId) const
{
    if (!isValidDeviceId(deviceId)) {
        return QVariantMap();
    }
    return m_deviceStates.at(deviceId).toMap();
}

bool BaseMultiDeviceViewModel::isValidDeviceId(int deviceId) const
{
    return deviceId >= 0 && deviceId < m_maxDeviceCount;
}

bool BaseMultiDeviceViewModel::isDeviceConnected(int deviceId) const
{
    if (!isValidDeviceId(deviceId)) {
        return false;
    }
    QVariantMap state = m_deviceStates.at(deviceId).toMap();
    return state.value(QStringLiteral("isConnected"), false).toBool();
}

void BaseMultiDeviceViewModel::refreshDevices()
{
    // 子类应该重写此方法实现具体的刷新逻辑
    setStatusMessage(QStringLiteral("设备列表已刷新"));
}

// ========== Protected Methods ==========

QVariantMap BaseMultiDeviceViewModel::createDefaultDeviceState(int deviceId) const
{
    // 基类提供通用的默认状态，子类可以重写
    QVariantMap state;
    state[QStringLiteral("deviceId")] = deviceId;
    state[QStringLiteral("isConnected")] = false;
    state[QStringLiteral("name")] = QString("设备%1").arg(deviceId);
    return state;
}

void BaseMultiDeviceViewModel::updateDeviceState(int deviceId, const QVariantMap& state)
{
    if (!isValidDeviceId(deviceId)) {
        return;
    }
    
    m_deviceStates[deviceId] = state;
    emit deviceStateChanged(deviceId);
    emit deviceStatesChanged();
}

void BaseMultiDeviceViewModel::setConnectedCount(int count)
{
    if (m_connectedCount == count) {
        return;
    }
    m_connectedCount = count;
    emit connectedCountChanged();
}

void BaseMultiDeviceViewModel::setStatusMessage(const QString& message)
{
    if (m_statusMessage == message) {
        return;
    }
    m_statusMessage = message;
    emit statusMessageChanged();
}

void BaseMultiDeviceViewModel::initializeDeviceStates()
{
    m_deviceStates.clear();
    for (int i = 0; i < m_maxDeviceCount; ++i) {
        m_deviceStates.append(createDefaultDeviceState(i));
    }
}

} // namespace RCS
