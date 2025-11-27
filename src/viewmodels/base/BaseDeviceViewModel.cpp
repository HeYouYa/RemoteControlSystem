#include "BaseDeviceViewModel.h"

namespace RCS {

BaseDeviceViewModel::BaseDeviceViewModel(QObject* parent)
    : BaseViewModel(parent)
    , m_isConnected(false)
    , m_isEnabled(false)
    , m_deviceName()
    , m_deviceId()
    , m_connectionStatus(QStringLiteral("未连接"))
    , m_lastUpdateTime()
{
}

BaseDeviceViewModel::~BaseDeviceViewModel()
{
}

// ========== Public Slots ==========

void BaseDeviceViewModel::connectDevice()
{
    if (m_isConnected) {
        return;
    }
    
    setConnectionStatus(QStringLiteral("连接中..."));
    // 子类应该重写此方法实现具体的连接逻辑
}

void BaseDeviceViewModel::disconnectDevice()
{
    if (!m_isConnected) {
        return;
    }
    
    setConnectionStatus(QStringLiteral("断开中..."));
    setEnabled(false);
    // 子类应该重写此方法实现具体的断开逻辑
}

void BaseDeviceViewModel::enableDevice()
{
    if (m_isEnabled) {
        return;
    }
    
    if (!m_isConnected) {
        emitFailure(QStringLiteral("设备未连接，无法启用"));
        return;
    }
    
    setEnabled(true);
    emitSuccess(QStringLiteral("设备已启用"));
}

void BaseDeviceViewModel::disableDevice()
{
    if (!m_isEnabled) {
        return;
    }
    
    setEnabled(false);
    emitSuccess(QStringLiteral("设备已禁用"));
}

void BaseDeviceViewModel::resetDevice()
{
    // 子类应该重写此方法实现具体的重置逻辑
    clearError();
    setLoadingState(false);
}

void BaseDeviceViewModel::updateStatus()
{
    // 子类应该重写此方法实现具体的状态读取逻辑
    updateLastUpdateTime();
    emit deviceStatusUpdated();
}

// ========== Protected Methods ==========

void BaseDeviceViewModel::setConnected(bool connected)
{
    if (m_isConnected == connected) {
        return;
    }
    
    m_isConnected = connected;
    emit connectedChanged();
    
    // 更新连接状态描述
    if (connected) {
        setConnectionStatus(QStringLiteral("已连接"));
    } else {
        setConnectionStatus(QStringLiteral("已断开"));
        setEnabled(false);  // 断开连接时自动禁用设备
    }
}

void BaseDeviceViewModel::setEnabled(bool enabled)
{
    if (m_isEnabled == enabled) {
        return;
    }
    
    m_isEnabled = enabled;
    emit enabledChanged();
}

void BaseDeviceViewModel::setDeviceName(const QString& name)
{
    if (m_deviceName == name) {
        return;
    }
    
    m_deviceName = name;
    emit deviceNameChanged();
}

void BaseDeviceViewModel::setDeviceId(const QString& id)
{
    if (m_deviceId == id) {
        return;
    }
    
    m_deviceId = id;
    emit deviceIdChanged();
}

void BaseDeviceViewModel::setConnectionStatus(const QString& status)
{
    if (m_connectionStatus == status) {
        return;
    }
    
    m_connectionStatus = status;
    emit connectionStatusChanged();
}

void BaseDeviceViewModel::updateLastUpdateTime()
{
    m_lastUpdateTime = QDateTime::currentDateTime();
    emit lastUpdateTimeChanged();
}

} // namespace RCS

