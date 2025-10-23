#pragma once

#include <QObject>
#include <QTimer>
#include <QMutex>
#include <QDateTime>
#include <QVariantMap>
#include <QLoggingCategory>
#include "common/types/CoreTypes.h"

Q_DECLARE_LOGGING_CATEGORY(deviceInstance)

namespace RCS {

/**
 * @brief 设备实例基类
 * 
 * 提供设备的基础功能实现，包括连接管理、命令执行、监控等
 */
class DeviceInstance : public QObject
{
    Q_OBJECT

public:
    explicit DeviceInstance(const DeviceInfo& info, QObject* parent = nullptr);
    virtual ~DeviceInstance();

    // 基础信息
    QString getDeviceId() const { return m_info.id; }
    QString getDeviceName() const { return m_info.name; }
    DeviceType getDeviceType() const { return m_info.type; }
    DeviceStatus getStatus() const { return m_info.status; }
    DeviceInfo getDeviceInfo() const { return m_info; }

    // 设备操作接口（纯虚函数，由子类实现）
    virtual DeviceOperationResult connect() = 0;
    virtual DeviceOperationResult disconnect() = 0;
    virtual DeviceOperationResult sendCommand(const DeviceCommand& command) = 0;
    virtual DeviceOperationResult performSelfTest() = 0;
    virtual DeviceOperationResult resetDevice() = 0;

    // 配置管理
    virtual DeviceOperationResult updateConfig(const QVariantMap& config);
    virtual QVariantMap getConfig() const;

    // 监控功能
    virtual DeviceOperationResult startMonitoring(int interval = 1000);
    virtual DeviceOperationResult stopMonitoring();
    virtual DeviceMonitorData getMonitorData() const;

    // 统计信息
    DeviceStatistics getStatistics() const { return m_stats; }
    void resetStatistics();

protected:
    // 状态管理
    void setStatus(DeviceStatus newStatus);
    void updateLastActivity();

    // 事件发送
    void emitEvent(const QString& eventType, const QVariantMap& data, ErrorLevel level = ErrorLevel::Info);

    // 统计更新
    void updateStatistics(const QString& operation, bool success);

    // 监控数据更新（由子类调用）
    void updateMonitorData(const QVariantMap& metrics, const QVariantMap& status);

protected slots:
    virtual void onMonitorTimer();

signals:
    void statusChanged(DeviceStatus newStatus);
    void eventOccurred(const DeviceEvent& event);
    void monitorDataReady(const DeviceMonitorData& data);
    void commandCompleted(const QString& commandId, const DeviceOperationResult& result);

protected:
    DeviceInfo m_info;
    QVariantMap m_config;
    DeviceStatistics m_stats;
    DeviceMonitorData m_monitorData;
    
    // 监控定时器
    QTimer* m_monitorTimer = nullptr;
    int m_monitorInterval = 1000;
    bool m_isMonitoring = false;
    
    // 线程安全
    mutable QMutex m_mutex;
    
    // 事件计数器
    int m_eventCounter = 0;
};

} // namespace RCS
