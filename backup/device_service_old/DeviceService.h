#pragma once

#include <QObject>
#include <QTimer>
#include <QMutex>
#include <QHash>
#include <QLoggingCategory>
#include <memory>
#include "../../common/interfaces/IDeviceService.h"
#include "DeviceInstance.h"
#include "DeviceCommandExecutor.h"

Q_DECLARE_LOGGING_CATEGORY(deviceService)

namespace RCS {

// 前向声明
class CameraDeviceInstance;
class MotorDeviceInstance;

/**
 * @brief 设备服务实现类
 * 
 * 实现设备管理的核心功能，包括设备发现、连接管理、状态监控等
 */
class DeviceService : public IDeviceService
{
    Q_OBJECT

public:
    explicit DeviceService(QObject* parent = nullptr);
    ~DeviceService() override;

    // IService接口实现
    bool initialize() override;
    bool start() override { return initialize(); }
    void stop() override { shutdown(); }
    bool isRunning() const override { return m_isRunning; }
    QVariantMap getStatus() const override;
    
    // 自定义方法
    QString getName() const { return "DeviceService"; }
    QString getVersion() const { return "1.0.0"; }
    bool isInitialized() const { return m_isRunning; }
    void shutdown();

    // IDeviceService接口实现
    DeviceOperationResult registerDevice(const DeviceInfo& deviceInfo) override;
    DeviceOperationResult unregisterDevice(const QString& deviceId) override;
    DeviceOperationResult connectDevice(const QString& deviceId) override;
    DeviceOperationResult disconnectDevice(const QString& deviceId) override;
    DeviceOperationResult sendCommand(const DeviceCommand& command) override;
    QList<DeviceOperationResult> sendBatchCommands(const QList<DeviceCommand>& commands) override;
    DeviceOperationResult updateDeviceConfig(const QString& deviceId, const QVariantMap& config) override;
    
    DeviceInfo getDeviceInfo(const QString& deviceId) const override;
    QList<DeviceInfo> getAllDevices() const override;
    QList<DeviceInfo> getDevicesByType(DeviceType type) const override;
    QList<DeviceInfo> getDevicesByStatus(DeviceStatus status) const;
    DeviceStatus getDeviceStatus(const QString& deviceId) const override;
    QVariantMap getDeviceConfig(const QString& deviceId) const override;
    
    DeviceOperationResult startMonitoring(const QString& deviceId, int interval) override;
    DeviceOperationResult stopMonitoring(const QString& deviceId) override;
    DeviceMonitorData getMonitorData(const QString& deviceId) const override;
    
    DeviceOperationResult performSelfTest(const QString& deviceId) override;
    DeviceOperationResult resetDevice(const QString& deviceId) override;
    
    QList<DeviceInfo> discoverDevices() const;

private slots:
    void onHealthCheckTimer();
    void onDeviceStatusChanged(DeviceStatus newStatus);
    void onDeviceEvent(const DeviceEvent& event);
    void onDeviceMonitorData(const DeviceMonitorData& data);
    void onDeviceCommandCompleted(const QString& commandId, const DeviceOperationResult& result);

private:
    // 设备管理
    QHash<QString, std::shared_ptr<DeviceInstance>> m_devices;
    mutable QMutex m_devicesMutex;
    
    // 命令执行
    DeviceCommandExecutor* m_commandExecutor = nullptr;
    QThread* m_commandThread = nullptr;
    
    // 健康检查
    QTimer* m_healthCheckTimer = nullptr;
    int m_healthCheckInterval = 60000; // 1分钟
    
    bool m_isRunning = false;
    
    // 统计信息
    int m_commandCounter = 0;
    QDateTime m_lastDiscoveryTime;
    
    // 辅助方法
    std::shared_ptr<DeviceInstance> createDeviceInstance(const DeviceInfo& deviceInfo);
    void setupDeviceSignals(std::shared_ptr<DeviceInstance> device);
    QString generateDeviceId(DeviceType type) const;
    void performHealthCheck();
    bool validateDeviceInfo(const DeviceInfo& deviceInfo) const;
};

} // namespace RCS