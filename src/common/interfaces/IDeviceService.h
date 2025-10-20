#pragma once

#include <QObject>
#include <QString>
#include <QVariantMap>
#include <QTimer>
#include <memory>
#include "IService.h"
#include "../types/CoreTypes.h"

namespace RCS {

/**
 * @brief 设备操作结果
 */
struct DeviceOperationResult {
    bool success = false;           // 操作是否成功
    QString errorMessage;           // 错误信息
    QVariantMap data;              // 返回数据
    int errorCode = 0;             // 错误代码
    QDateTime timestamp;           // 操作时间戳
    
    DeviceOperationResult() : timestamp(QDateTime::currentDateTime()) {}
    DeviceOperationResult(bool success, const QString& error = QString()) 
        : success(success), errorMessage(error), timestamp(QDateTime::currentDateTime()) {}
};

/**
 * @brief 设备命令
 */
struct DeviceCommand {
    QString commandId;             // 命令ID
    QString deviceId;              // 目标设备ID
    QString commandType;           // 命令类型
    QVariantMap parameters;        // 命令参数
    int priority = 0;              // 优先级
    int timeout = 5000;            // 超时时间(ms)
    QDateTime timestamp;           // 创建时间戳
    
    DeviceCommand() : timestamp(QDateTime::currentDateTime()) {}
};

/**
 * @brief 设备事件
 */
struct DeviceEvent {
    QString eventId;               // 事件ID
    QString deviceId;              // 设备ID
    QString eventType;             // 事件类型
    QVariantMap data;              // 事件数据
    ErrorLevel level = ErrorLevel::Info;  // 事件级别
    QDateTime timestamp;           // 事件时间戳
    
    DeviceEvent() : timestamp(QDateTime::currentDateTime()) {}
};

/**
 * @brief 设备监控数据
 */
struct DeviceMonitorData {
    QString deviceId;              // 设备ID
    QVariantMap metrics;           // 监控指标
    QVariantMap status;            // 状态信息
    QDateTime timestamp;           // 数据时间戳
    
    DeviceMonitorData() : timestamp(QDateTime::currentDateTime()) {}
};

/**
 * @brief 设备服务接口
 */
class IDeviceService : public IService {
    Q_OBJECT
    
public:
    explicit IDeviceService(QObject* parent = nullptr) : IService(parent) {}
    virtual ~IDeviceService() = default;
    
    /**
     * @brief 注册设备
     * @param deviceInfo 设备信息
     * @return 操作结果
     */
    virtual DeviceOperationResult registerDevice(const DeviceInfo& deviceInfo) = 0;
    
    /**
     * @brief 注销设备
     * @param deviceId 设备ID
     * @return 操作结果
     */
    virtual DeviceOperationResult unregisterDevice(const QString& deviceId) = 0;
    
    /**
     * @brief 连接设备
     * @param deviceId 设备ID
     * @return 操作结果
     */
    virtual DeviceOperationResult connectDevice(const QString& deviceId) = 0;
    
    /**
     * @brief 断开设备连接
     * @param deviceId 设备ID
     * @return 操作结果
     */
    virtual DeviceOperationResult disconnectDevice(const QString& deviceId) = 0;
    
    /**
     * @brief 发送设备命令
     * @param command 设备命令
     * @return 操作结果
     */
    virtual DeviceOperationResult sendCommand(const DeviceCommand& command) = 0;
    
    /**
     * @brief 批量发送命令
     * @param commands 命令列表
     * @return 操作结果列表
     */
    virtual QList<DeviceOperationResult> sendBatchCommands(const QList<DeviceCommand>& commands) = 0;
    
    /**
     * @brief 获取设备状态
     * @param deviceId 设备ID
     * @return 设备状态
     */
    virtual DeviceStatus getDeviceStatus(const QString& deviceId) const = 0;
    
    /**
     * @brief 获取设备信息
     * @param deviceId 设备ID
     * @return 设备信息
     */
    virtual DeviceInfo getDeviceInfo(const QString& deviceId) const = 0;
    
    /**
     * @brief 获取所有设备列表
     * @return 设备信息列表
     */
    virtual QList<DeviceInfo> getAllDevices() const = 0;
    
    /**
     * @brief 按类型获取设备列表
     * @param deviceType 设备类型
     * @return 设备信息列表
     */
    virtual QList<DeviceInfo> getDevicesByType(DeviceType deviceType) const = 0;
    
    /**
     * @brief 更新设备配置
     * @param deviceId 设备ID
     * @param config 新配置
     * @return 操作结果
     */
    virtual DeviceOperationResult updateDeviceConfig(const QString& deviceId, const QVariantMap& config) = 0;
    
    /**
     * @brief 获取设备配置
     * @param deviceId 设备ID
     * @return 设备配置
     */
    virtual QVariantMap getDeviceConfig(const QString& deviceId) const = 0;
    
    /**
     * @brief 启动设备监控
     * @param deviceId 设备ID
     * @param interval 监控间隔(ms)
     * @return 操作结果
     */
    virtual DeviceOperationResult startMonitoring(const QString& deviceId, int interval = 1000) = 0;
    
    /**
     * @brief 停止设备监控
     * @param deviceId 设备ID
     * @return 操作结果
     */
    virtual DeviceOperationResult stopMonitoring(const QString& deviceId) = 0;
    
    /**
     * @brief 获取监控数据
     * @param deviceId 设备ID
     * @return 监控数据
     */
    virtual DeviceMonitorData getMonitorData(const QString& deviceId) const = 0;
    
    /**
     * @brief 设备自检
     * @param deviceId 设备ID
     * @return 操作结果
     */
    virtual DeviceOperationResult performSelfTest(const QString& deviceId) = 0;
    
    /**
     * @brief 重置设备
     * @param deviceId 设备ID
     * @return 操作结果
     */
    virtual DeviceOperationResult resetDevice(const QString& deviceId) = 0;

signals:
    /**
     * @brief 设备状态变化信号
     * @param deviceId 设备ID
     * @param status 新状态
     */
    void deviceStatusChanged(const QString& deviceId, DeviceStatus status);
    
    /**
     * @brief 设备事件信号
     * @param event 设备事件
     */
    void deviceEvent(const DeviceEvent& event);
    
    /**
     * @brief 设备监控数据信号
     * @param data 监控数据
     */
    void monitorDataUpdated(const DeviceMonitorData& data);
    
    /**
     * @brief 设备命令完成信号
     * @param commandId 命令ID
     * @param result 执行结果
     */
    void commandCompleted(const QString& commandId, const DeviceOperationResult& result);
    
    /**
     * @brief 设备连接状态变化信号
     * @param deviceId 设备ID
     * @param connected 是否连接
     */
    void deviceConnectionChanged(const QString& deviceId, bool connected);
};

} // namespace RCS

Q_DECLARE_METATYPE(RCS::DeviceOperationResult)
Q_DECLARE_METATYPE(RCS::DeviceCommand)
Q_DECLARE_METATYPE(RCS::DeviceEvent)
Q_DECLARE_METATYPE(RCS::DeviceMonitorData)

