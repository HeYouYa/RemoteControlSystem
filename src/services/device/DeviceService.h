#pragma once

#include <QObject>
#include <QTimer>
#include <QMutex>
#include <QThread>
#include <QQueue>
#include <QLoggingCategory>
#include <QThreadPool>
#include "../../common/interfaces/IDeviceService.h"

Q_DECLARE_LOGGING_CATEGORY(deviceService)

namespace RCS {

/**
 * @brief 设备实例基类
 */
class DeviceInstance : public QObject {
    Q_OBJECT
    
public:
    explicit DeviceInstance(const DeviceInfo& info, QObject* parent = nullptr);
    virtual ~DeviceInstance();
    
    // 基本操作
    virtual DeviceOperationResult connect() = 0;
    virtual DeviceOperationResult disconnect() = 0;
    virtual DeviceOperationResult sendCommand(const DeviceCommand& command) = 0;
    virtual DeviceOperationResult performSelfTest() = 0;
    virtual DeviceOperationResult reset() = 0;
    
    // 配置管理
    virtual DeviceOperationResult updateConfig(const QVariantMap& config) = 0;
    virtual QVariantMap getConfig() const = 0;
    
    // 监控相关
    virtual DeviceOperationResult startMonitoring(int interval) = 0;
    virtual DeviceOperationResult stopMonitoring() = 0;
    virtual DeviceMonitorData getMonitorData() const = 0;
    
    // 状态查询
    DeviceStatus getStatus() const { return m_info.status; }
    const DeviceInfo& getInfo() const { return m_info; }
    QString getDeviceId() const { return m_info.id; }
    DeviceType getDeviceType() const { return m_info.type; }
    
    // 统计信息
    QVariantMap getStatistics() const;
    void resetStatistics();

signals:
    void statusChanged(DeviceStatus newStatus);
    void eventOccurred(const DeviceEvent& event);
    void monitorDataReady(const DeviceMonitorData& data);
    void commandCompleted(const QString& commandId, const DeviceOperationResult& result);

protected:
    void setStatus(DeviceStatus newStatus);
    void emitEvent(const QString& eventType, const QVariantMap& data, ErrorLevel level = ErrorLevel::Info);
    void updateStatistics(const QString& operation, bool success);
    
    DeviceInfo m_info;
    QVariantMap m_config;
    
    // 监控相关
    QTimer* m_monitorTimer = nullptr;
    int m_monitorInterval = 1000;
    bool m_isMonitoring = false;
    
    // 统计信息
    mutable QMutex m_statsMutex;
    struct Statistics {
        int commandsExecuted = 0;
        int commandsSucceeded = 0;
        int commandsFailed = 0;
        int eventsGenerated = 0;
        QDateTime lastActivity;
        QDateTime connectedTime;
        QMap<QString, int> operationCounts;
    } m_stats;

protected slots:
    virtual void onMonitorTimer() = 0;
};

/**
 * @brief 相机设备实例
 */
class CameraDeviceInstance : public DeviceInstance {
    Q_OBJECT
    
public:
    explicit CameraDeviceInstance(const DeviceInfo& info, QObject* parent = nullptr);
    ~CameraDeviceInstance() override;
    
    DeviceOperationResult connect() override;
    DeviceOperationResult disconnect() override;
    DeviceOperationResult sendCommand(const DeviceCommand& command) override;
    DeviceOperationResult performSelfTest() override;
    DeviceOperationResult reset() override;
    
    DeviceOperationResult updateConfig(const QVariantMap& config) override;
    QVariantMap getConfig() const override;
    
    DeviceOperationResult startMonitoring(int interval) override;
    DeviceOperationResult stopMonitoring() override;
    DeviceMonitorData getMonitorData() const override;

protected slots:
    void onMonitorTimer() override;

private:
    // 相机特有的方法
    DeviceOperationResult startCapture();
    DeviceOperationResult stopCapture();
    DeviceOperationResult setResolution(int width, int height);
    DeviceOperationResult setFrameRate(int fps);
    
    bool m_isCapturing = false;
    int m_currentWidth = 1920;
    int m_currentHeight = 1080;
    int m_currentFps = 30;
};

/**
 * @brief 电机设备实例
 */
class MotorDeviceInstance : public DeviceInstance {
    Q_OBJECT
    
public:
    explicit MotorDeviceInstance(const DeviceInfo& info, QObject* parent = nullptr);
    ~MotorDeviceInstance() override;
    
    DeviceOperationResult connect() override;
    DeviceOperationResult disconnect() override;
    DeviceOperationResult sendCommand(const DeviceCommand& command) override;
    DeviceOperationResult performSelfTest() override;
    DeviceOperationResult reset() override;
    
    DeviceOperationResult updateConfig(const QVariantMap& config) override;
    QVariantMap getConfig() const override;
    
    DeviceOperationResult startMonitoring(int interval) override;
    DeviceOperationResult stopMonitoring() override;
    DeviceMonitorData getMonitorData() const override;

protected slots:
    void onMonitorTimer() override;

private:
    // 电机特有的方法
    DeviceOperationResult moveToPosition(double position);
    DeviceOperationResult setSpeed(double speed);
    DeviceOperationResult stop();
    DeviceOperationResult home();
    
    double m_currentPosition = 0.0;
    double m_targetPosition = 0.0;
    double m_currentSpeed = 0.0;
    bool m_isMoving = false;
    bool m_isHomed = false;
};

/**
 * @brief 设备命令执行器
 */
class DeviceCommandExecutor : public QObject {
    Q_OBJECT
    
public:
    explicit DeviceCommandExecutor(QObject* parent = nullptr);
    ~DeviceCommandExecutor();
    
    void executeCommand(std::shared_ptr<DeviceInstance> device, const DeviceCommand& command);

signals:
    void commandCompleted(const QString& commandId, const DeviceOperationResult& result);

private slots:
    void processCommandQueue();

private:
    struct CommandTask {
        std::shared_ptr<DeviceInstance> device;
        DeviceCommand command;
    };
    
    QQueue<CommandTask> m_commandQueue;
    QMutex m_queueMutex;
    QTimer* m_processTimer = nullptr;
    bool m_isProcessing = false;
};

/**
 * @brief 设备服务实现
 */
class DeviceService : public IDeviceService {
    Q_OBJECT
    
public:
    explicit DeviceService(QObject* parent = nullptr);
    ~DeviceService() override;
    
    // IService接口实现
    bool initialize() override;
    void shutdown() override;
    bool isRunning() const override;
    QString getServiceName() const override { return "DeviceService"; }
    
    // IDeviceService接口实现
    DeviceOperationResult registerDevice(const DeviceInfo& deviceInfo) override;
    DeviceOperationResult unregisterDevice(const QString& deviceId) override;
    DeviceOperationResult connectDevice(const QString& deviceId) override;
    DeviceOperationResult disconnectDevice(const QString& deviceId) override;
    DeviceOperationResult sendCommand(const DeviceCommand& command) override;
    QList<DeviceOperationResult> sendBatchCommands(const QList<DeviceCommand>& commands) override;
    DeviceStatus getDeviceStatus(const QString& deviceId) const override;
    DeviceInfo getDeviceInfo(const QString& deviceId) const override;
    QList<DeviceInfo> getAllDevices() const override;
    QList<DeviceInfo> getDevicesByType(DeviceType deviceType) const override;
    DeviceOperationResult updateDeviceConfig(const QString& deviceId, const QVariantMap& config) override;
    QVariantMap getDeviceConfig(const QString& deviceId) const override;
    DeviceOperationResult startMonitoring(const QString& deviceId, int interval = 1000) override;
    DeviceOperationResult stopMonitoring(const QString& deviceId) override;
    DeviceMonitorData getMonitorData(const QString& deviceId) const override;
    DeviceOperationResult performSelfTest(const QString& deviceId) override;
    DeviceOperationResult resetDevice(const QString& deviceId) override;

private slots:
    void onDeviceStatusChanged(DeviceStatus newStatus);
    void onDeviceEvent(const DeviceEvent& event);
    void onDeviceMonitorData(const DeviceMonitorData& data);
    void onDeviceCommandCompleted(const QString& commandId, const DeviceOperationResult& result);
    void onHealthCheckTimer();

private:
    // 设备管理
    mutable QMutex m_devicesMutex;
    QMap<QString, std::shared_ptr<DeviceInstance>> m_devices;
    
    // 命令执行
    DeviceCommandExecutor* m_commandExecutor = nullptr;
    QThread* m_commandThread = nullptr;
    
    // 健康检查
    QTimer* m_healthCheckTimer = nullptr;
    int m_healthCheckInterval = 60000; // 1分钟
    
    bool m_isRunning = false;
    
    // 辅助方法
    std::shared_ptr<DeviceInstance> createDeviceInstance(const DeviceInfo& deviceInfo);
    void setupDeviceSignals(std::shared_ptr<DeviceInstance> device);
    QString generateDeviceId(DeviceType type) const;
    void performHealthCheck();
    bool validateDeviceInfo(const DeviceInfo& deviceInfo) const;
};

} // namespace RCS

