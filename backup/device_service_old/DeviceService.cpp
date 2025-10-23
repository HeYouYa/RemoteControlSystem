#include "DeviceService.h"
#include "CameraDeviceInstance.h"
#include "MotorDeviceInstance.h"
#include <QDebug>
#include <QUuid>
#include <QtConcurrent>

Q_LOGGING_CATEGORY(deviceService, "RCS.DeviceService")

namespace RCS {

DeviceService::DeviceService(QObject* parent)
    : IDeviceService(parent)
    , m_isRunning(false)
{
    qCDebug(deviceService) << "创建设备服务";
}

DeviceService::~DeviceService()
{
    shutdown();
    qCDebug(deviceService) << "销毁设备服务";
}

bool DeviceService::initialize()
{
    if (m_isRunning) {
        qCWarning(deviceService) << "设备服务已经在运行";
        return true;
    }
    
    qCDebug(deviceService) << "初始化设备服务";
    
    // 创建命令执行器
    m_commandExecutor = new DeviceCommandExecutor(this);
    QObject::connect(m_commandExecutor, &DeviceCommandExecutor::commandCompleted,
            this, &DeviceService::onDeviceCommandCompleted);
    
    // 创建健康检查定时器
    m_healthCheckTimer = new QTimer(this);
    QObject::connect(m_healthCheckTimer, &QTimer::timeout, this, &DeviceService::onHealthCheckTimer);
    m_healthCheckTimer->start(m_healthCheckInterval);
    
    m_isRunning = true;
    
    qCDebug(deviceService) << "设备服务初始化完成";
    return true;
}

void DeviceService::shutdown()
{
    if (!m_isRunning) {
        return;
    }
    
    qCDebug(deviceService) << "关闭设备服务";
    
    // 停止健康检查
    if (m_healthCheckTimer) {
        m_healthCheckTimer->stop();
    }
    
    // 停止命令执行器
    if (m_commandExecutor) {
        m_commandExecutor->stop();
    }
    
    // 断开所有设备
    QMutexLocker locker(&m_devicesMutex);
    for (auto& device : m_devices) {
        device->disconnect();
    }
    m_devices.clear();
    
    m_isRunning = false;
    
    qCDebug(deviceService) << "设备服务已关闭";
}

QVariantMap DeviceService::getStatus() const
{
    QMutexLocker locker(&m_devicesMutex);
    
    QVariantMap status;
    status["serviceName"] = getName();
    status["version"] = getVersion();
    status["isRunning"] = m_isRunning;
    status["deviceCount"] = m_devices.size();
    status["commandCounter"] = m_commandCounter;
    
    QVariantList deviceList;
    for (const auto& device : m_devices) {
        QVariantMap deviceStatus;
        deviceStatus["id"] = device->getDeviceId();
        deviceStatus["type"] = static_cast<int>(device->getDeviceType());
        deviceStatus["status"] = static_cast<int>(device->getStatus());
        deviceList.append(deviceStatus);
    }
    status["devices"] = deviceList;
    
    return status;
}

DeviceOperationResult DeviceService::registerDevice(const DeviceInfo& deviceInfo)
{
    qCDebug(deviceService) << "注册设备:" << deviceInfo.id;
    
    if (!validateDeviceInfo(deviceInfo)) {
        return DeviceOperationResult(false, "设备信息无效");
    }
    
    QMutexLocker locker(&m_devicesMutex);
    
    if (m_devices.contains(deviceInfo.id)) {
        return DeviceOperationResult(false, "设备ID已存在: " + deviceInfo.id);
    }
    
    // 创建设备实例
    auto device = createDeviceInstance(deviceInfo);
    if (!device) {
        return DeviceOperationResult(false, "不支持的设备类型");
    }
    
    // 设置信号连接
    setupDeviceSignals(device);
    
    // 添加到设备列表
    m_devices[deviceInfo.id] = device;
    
    qCDebug(deviceService) << "设备注册成功:" << deviceInfo.id;
    return DeviceOperationResult(true, "设备注册成功");
}

DeviceOperationResult DeviceService::unregisterDevice(const QString& deviceId)
{
    qCDebug(deviceService) << "注销设备:" << deviceId;
    
    QMutexLocker locker(&m_devicesMutex);
    
    if (!m_devices.contains(deviceId)) {
        return DeviceOperationResult(false, "设备不存在: " + deviceId);
    }
    
    // 断开设备连接
    auto device = m_devices[deviceId];
    device->disconnect();
    
    // 从列表中移除
    m_devices.remove(deviceId);
    
    qCDebug(deviceService) << "设备注销成功:" << deviceId;
    return DeviceOperationResult(true, "设备注销成功");
}

DeviceOperationResult DeviceService::connectDevice(const QString& deviceId)
{
    qCDebug(deviceService) << "连接设备:" << deviceId;
    
    QMutexLocker locker(&m_devicesMutex);
    
    if (!m_devices.contains(deviceId)) {
        return DeviceOperationResult(false, "设备不存在: " + deviceId);
    }
    
    auto device = m_devices[deviceId];
    locker.unlock();
    
    return device->connect();
}

DeviceOperationResult DeviceService::disconnectDevice(const QString& deviceId)
{
    qCDebug(deviceService) << "断开设备:" << deviceId;
    
    QMutexLocker locker(&m_devicesMutex);
    
    if (!m_devices.contains(deviceId)) {
        return DeviceOperationResult(false, "设备不存在: " + deviceId);
    }
    
    auto device = m_devices[deviceId];
    locker.unlock();
    
    return device->disconnect();
}

DeviceOperationResult DeviceService::sendCommand(const DeviceCommand& command)
{
    qCDebug(deviceService) << "发送设备命令:" << command.deviceId << command.commandType;
    
    QMutexLocker locker(&m_devicesMutex);
    
    if (!m_devices.contains(command.deviceId)) {
        return DeviceOperationResult(false, "设备不存在: " + command.deviceId);
    }
    
    auto device = m_devices[command.deviceId];
    locker.unlock();
    
    m_commandCounter++;
    return device->sendCommand(command);
}

QList<DeviceOperationResult> DeviceService::sendBatchCommands(const QList<DeviceCommand>& commands)
{
    qCDebug(deviceService) << "发送批量命令，数量:" << commands.size();
    
    QList<DeviceOperationResult> results;
    bool allSuccess = true;
    
    for (const auto& command : commands) {
        auto result = sendCommand(command);
        results.append(result);
        if (!result.success) {
            allSuccess = false;
        }
    }
    
    return results;
}

DeviceOperationResult DeviceService::updateDeviceConfig(const QString& deviceId, const QVariantMap& config)
{
    qCDebug(deviceService) << "更新设备配置:" << deviceId;
    
    QMutexLocker locker(&m_devicesMutex);
    
    if (!m_devices.contains(deviceId)) {
        return DeviceOperationResult(false, "设备不存在: " + deviceId);
    }
    
    auto device = m_devices[deviceId];
    locker.unlock();
    
    return device->updateConfig(config);
}

DeviceInfo DeviceService::getDeviceInfo(const QString& deviceId) const
{
    QMutexLocker locker(&m_devicesMutex);
    
    if (m_devices.contains(deviceId)) {
        return m_devices[deviceId]->getDeviceInfo();
    }
    
    return DeviceInfo(); // 返回空的设备信息
}

QList<DeviceInfo> DeviceService::getAllDevices() const
{
    QMutexLocker locker(&m_devicesMutex);
    
    QList<DeviceInfo> devices;
    for (const auto& device : m_devices) {
        devices.append(device->getDeviceInfo());
    }
    
    return devices;
}

QList<DeviceInfo> DeviceService::getDevicesByType(DeviceType type) const
{
    QMutexLocker locker(&m_devicesMutex);
    
    QList<DeviceInfo> devices;
    for (const auto& device : m_devices) {
        if (device->getDeviceType() == type) {
            devices.append(device->getDeviceInfo());
        }
    }
    
    return devices;
}

QList<DeviceInfo> DeviceService::getDevicesByStatus(DeviceStatus status) const
{
    QMutexLocker locker(&m_devicesMutex);
    
    QList<DeviceInfo> devices;
    for (const auto& device : m_devices) {
        if (device->getStatus() == status) {
            devices.append(device->getDeviceInfo());
        }
    }
    
    return devices;
}

DeviceStatus DeviceService::getDeviceStatus(const QString& deviceId) const
{
    QMutexLocker locker(&m_devicesMutex);
    
    if (!m_devices.contains(deviceId)) {
        return DeviceStatus::Disconnected;
    }
    
    return m_devices[deviceId]->getStatus();
}

QVariantMap DeviceService::getDeviceConfig(const QString& deviceId) const
{
    QMutexLocker locker(&m_devicesMutex);
    
    if (!m_devices.contains(deviceId)) {
        return QVariantMap();
    }
    
    return m_devices[deviceId]->getConfig();
}

DeviceOperationResult DeviceService::startMonitoring(const QString& deviceId, int interval)
{
    qCDebug(deviceService) << "启动设备监控:" << deviceId << "间隔:" << interval;
    
    QMutexLocker locker(&m_devicesMutex);
    
    if (!m_devices.contains(deviceId)) {
        return DeviceOperationResult(false, "设备不存在: " + deviceId);
    }
    
    auto device = m_devices[deviceId];
    locker.unlock();
    
    return device->startMonitoring(interval);
}

DeviceOperationResult DeviceService::stopMonitoring(const QString& deviceId)
{
    qCDebug(deviceService) << "停止设备监控:" << deviceId;
    
    QMutexLocker locker(&m_devicesMutex);
    
    if (!m_devices.contains(deviceId)) {
        return DeviceOperationResult(false, "设备不存在: " + deviceId);
    }
    
    auto device = m_devices[deviceId];
    locker.unlock();
    
    return device->stopMonitoring();
}

DeviceMonitorData DeviceService::getMonitorData(const QString& deviceId) const
{
    QMutexLocker locker(&m_devicesMutex);
    
    if (!m_devices.contains(deviceId)) {
        return DeviceMonitorData();
    }
    
    return m_devices[deviceId]->getMonitorData();
}

DeviceOperationResult DeviceService::performSelfTest(const QString& deviceId)
{
    qCDebug(deviceService) << "执行设备自检:" << deviceId;
    
    QMutexLocker locker(&m_devicesMutex);
    
    if (!m_devices.contains(deviceId)) {
        return DeviceOperationResult(false, "设备不存在: " + deviceId);
    }
    
    auto device = m_devices[deviceId];
    locker.unlock();
    
    return device->performSelfTest();
}

DeviceOperationResult DeviceService::resetDevice(const QString& deviceId)
{
    qCDebug(deviceService) << "重置设备:" << deviceId;
    
    QMutexLocker locker(&m_devicesMutex);
    
    if (!m_devices.contains(deviceId)) {
        return DeviceOperationResult(false, "设备不存在: " + deviceId);
    }
    
    auto device = m_devices[deviceId];
    locker.unlock();
    
    return device->resetDevice();
}

QList<DeviceInfo> DeviceService::discoverDevices() const
{
    qCDebug(deviceService) << "发现设备";
    
    // 模拟设备发现过程
    QList<DeviceInfo> discoveredDevices;
    
    // 模拟发现一些设备
    DeviceInfo camera;
    camera.id = generateDeviceId(DeviceType::Camera);
    camera.name = "发现的相机设备";
    camera.type = DeviceType::Camera;
    camera.status = DeviceStatus::Disconnected;
    camera.manufacturer = "CameraCorp";
    camera.model = "CAM-2000";
    discoveredDevices.append(camera);
    
    DeviceInfo motor;
    motor.id = generateDeviceId(DeviceType::Motor);
    motor.name = "发现的电机设备";
    motor.type = DeviceType::Motor;
    motor.status = DeviceStatus::Disconnected;
    motor.manufacturer = "MotorCorp";
    motor.model = "MOT-1000";
    discoveredDevices.append(motor);
    
    return discoveredDevices;
}

// 私有槽函数实现
void DeviceService::onHealthCheckTimer()
{
    performHealthCheck();
}

void DeviceService::onDeviceStatusChanged(DeviceStatus newStatus)
{
    DeviceInstance* device = qobject_cast<DeviceInstance*>(sender());
    if (device) {
        emit deviceStatusChanged(device->getDeviceId(), newStatus);
    }
}

void DeviceService::onDeviceEvent(const DeviceEvent& event)
{
    emit deviceEvent(event);
}

void DeviceService::onDeviceMonitorData(const DeviceMonitorData& data)
{
    emit monitorDataUpdated(data);
}

void DeviceService::onDeviceCommandCompleted(const QString& commandId, const DeviceOperationResult& result)
{
    emit commandCompleted(commandId, result);
}

// 私有辅助方法实现
std::shared_ptr<DeviceInstance> DeviceService::createDeviceInstance(const DeviceInfo& deviceInfo)
{
    std::shared_ptr<DeviceInstance> device;
    
    switch (deviceInfo.type) {
    case DeviceType::Camera:
        device = std::make_shared<CameraDeviceInstance>(deviceInfo, this);
        break;
    case DeviceType::Motor:
        device = std::make_shared<MotorDeviceInstance>(deviceInfo, this);
        break;
    default:
        qCWarning(deviceService) << "不支持的设备类型:" << static_cast<int>(deviceInfo.type);
        return nullptr;
    }
    
    return device;
}

void DeviceService::setupDeviceSignals(std::shared_ptr<DeviceInstance> device)
{
    QObject::connect(device.get(), &DeviceInstance::statusChanged,
            this, &DeviceService::onDeviceStatusChanged);
    QObject::connect(device.get(), &DeviceInstance::eventOccurred,
            this, &DeviceService::onDeviceEvent);
    QObject::connect(device.get(), &DeviceInstance::monitorDataReady,
            this, &DeviceService::onDeviceMonitorData);
    QObject::connect(device.get(), &DeviceInstance::commandCompleted,
            this, &DeviceService::onDeviceCommandCompleted);
}

QString DeviceService::generateDeviceId(DeviceType type) const
{
    QString prefix;
    switch (type) {
    case DeviceType::Camera:    prefix = "CAM"; break;
    case DeviceType::Motor:     prefix = "MOT"; break;
    case DeviceType::Cylinder:  prefix = "CYL"; break;
    case DeviceType::Sensor:    prefix = "SEN"; break;
    case DeviceType::Controller:prefix = "CTL"; break;
    case DeviceType::Display:   prefix = "DSP"; break;
    case DeviceType::Network:   prefix = "NET"; break;
    default:                    prefix = "DEV"; break;
    }
    
    return QString("%1_%2").arg(prefix).arg(QUuid::createUuid().toString().mid(1, 8).toUpper());
}

void DeviceService::performHealthCheck()
{
    QMutexLocker locker(&m_devicesMutex);
    
    for (auto& device : m_devices) {
        Q_UNUSED(device)
        // 检查设备状态，如果长时间无响应则标记为离线
        // 这里可以添加更复杂的健康检查逻辑
    }
}

bool DeviceService::validateDeviceInfo(const DeviceInfo& deviceInfo) const
{
    if (deviceInfo.id.isEmpty()) {
        qCWarning(deviceService) << "设备ID不能为空";
        return false;
    }
    
    if (deviceInfo.name.isEmpty()) {
        qCWarning(deviceService) << "设备名称不能为空";
        return false;
    }
    
    if (deviceInfo.type == DeviceType::Unknown) {
        qCWarning(deviceService) << "设备类型不能为未知";
        return false;
    }
    
    return true;
}

} // namespace RCS

