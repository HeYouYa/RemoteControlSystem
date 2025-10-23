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
    explicit IService(QObject* parent = nullptr) : QObject(parent) {}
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



} // namespace RCS
