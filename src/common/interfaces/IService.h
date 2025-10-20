#pragma once

#include <QObject>
#include <QString>
#include <QVariantMap>
#include "../types/CoreTypes.h"

namespace RCS {

/**
 * @brief 服务基础接口
 * 
 * 定义了所有服务的基础接口，包括生命周期管理和基本操作
 */
class IService : public QObject {
    Q_OBJECT
    
public:
    virtual ~IService() = default;
    
    /**
     * @brief 初始化服务
     * @return 初始化是否成功
     */
    virtual bool initialize() = 0;
    
    /**
     * @brief 启动服务
     * @return 启动是否成功
     */
    virtual bool start() = 0;
    
    /**
     * @brief 停止服务
     */
    virtual void stop() = 0;
    
    /**
     * @brief 检查服务是否正在运行
     * @return 如果服务正在运行返回true，否则返回false
     */
    virtual bool isRunning() const = 0;
    
    /**
     * @brief 获取服务名称
     * @return 服务名称
     */
    virtual QString getName() const = 0;
    
    /**
     * @brief 获取服务版本
     * @return 服务版本
     */
    virtual QString getVersion() const = 0;
    
    /**
     * @brief 获取服务状态信息
     * @return 服务状态信息映射
     */
    virtual QVariantMap getStatus() const = 0;

signals:
    /**
     * @brief 服务状态变化信号
     * @param serviceName 服务名称
     * @param status 新的状态信息
     */
    void statusChanged(const QString& serviceName, const QVariantMap& status);
    
    /**
     * @brief 服务错误信号
     * @param serviceName 服务名称
     * @param error 错误信息
     */
    void errorOccurred(const QString& serviceName, const QString& error);
};

/**
 * @brief 设备服务接口
 */
class IDeviceService : public IService {
    Q_OBJECT
    
public:
    virtual ~IDeviceService() = default;
    
    /**
     * @brief 连接设备
     * @param deviceId 设备ID
     * @param config 连接配置
     * @return 连接是否成功
     */
    virtual bool connectDevice(const QString& deviceId, const QVariantMap& config) = 0;
    
    /**
     * @brief 断开设备连接
     * @param deviceId 设备ID
     * @return 断开是否成功
     */
    virtual bool disconnectDevice(const QString& deviceId) = 0;
    
    /**
     * @brief 发送命令到设备
     * @param deviceId 设备ID
     * @param command 命令名称
     * @param parameters 命令参数
     * @return 命令发送是否成功
     */
    virtual bool sendCommand(const QString& deviceId, const QString& command, const QVariantMap& parameters) = 0;
    
    /**
     * @brief 获取设备状态
     * @param deviceId 设备ID
     * @return 设备状态信息
     */
    virtual DeviceInfo getDeviceState(const QString& deviceId) const = 0;
    
    /**
     * @brief 获取所有设备ID列表
     * @return 设备ID列表
     */
    virtual QStringList getDeviceIds() const = 0;
    
    /**
     * @brief 检查设备是否已连接
     * @param deviceId 设备ID
     * @return 如果设备已连接返回true，否则返回false
     */
    virtual bool isDeviceConnected(const QString& deviceId) const = 0;

signals:
    /**
     * @brief 设备状态变化信号
     * @param deviceId 设备ID
     * @param deviceInfo 设备信息
     */
    void deviceStateChanged(const QString& deviceId, const DeviceInfo& deviceInfo);
    
    /**
     * @brief 设备数据接收信号
     * @param deviceId 设备ID
     * @param data 接收到的数据
     */
    void deviceDataReceived(const QString& deviceId, const QVariantMap& data);
    
    /**
     * @brief 设备错误信号
     * @param deviceId 设备ID
     * @param error 错误信息
     */
    void deviceErrorOccurred(const QString& deviceId, const QString& error);
};

/**
 * @brief 通信服务接口
 */
class ICommunicationService : public IService {
    Q_OBJECT
    
public:
    virtual ~ICommunicationService() = default;
    
    /**
     * @brief 建立连接
     * @param connectionId 连接ID
     * @param config 连接配置
     * @return 连接是否成功
     */
    virtual bool connect(const QString& connectionId, const QVariantMap& config) = 0;
    
    /**
     * @brief 断开连接
     * @param connectionId 连接ID
     * @return 断开是否成功
     */
    virtual bool disconnect(const QString& connectionId) = 0;
    
    /**
     * @brief 发送数据
     * @param connectionId 连接ID
     * @param data 要发送的数据
     * @return 发送是否成功
     */
    virtual bool sendData(const QString& connectionId, const QByteArray& data) = 0;
    
    /**
     * @brief 获取连接状态
     * @param connectionId 连接ID
     * @return 连接状态信息
     */
    virtual ConnectionInfo getConnectionState(const QString& connectionId) const = 0;
    
    /**
     * @brief 获取所有连接ID列表
     * @return 连接ID列表
     */
    virtual QStringList getConnectionIds() const = 0;

signals:
    /**
     * @brief 连接状态变化信号
     * @param connectionId 连接ID
     * @param connectionInfo 连接信息
     */
    void connectionStateChanged(const QString& connectionId, const ConnectionInfo& connectionInfo);
    
    /**
     * @brief 数据接收信号
     * @param connectionId 连接ID
     * @param data 接收到的数据
     */
    void dataReceived(const QString& connectionId, const QByteArray& data);
    
    /**
     * @brief 连接错误信号
     * @param connectionId 连接ID
     * @param error 错误信息
     */
    void connectionErrorOccurred(const QString& connectionId, const QString& error);
};

} // namespace RCS
