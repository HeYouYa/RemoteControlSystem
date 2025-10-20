#pragma once

#include <QObject>
#include <QVariantMap>
#include <functional>
#include <memory>
#include "../types/CoreTypes.h"

namespace RCS {

// 前向声明
class IAction;
class IReducer;

/**
 * @brief 动作接口
 */
class IAction {
public:
    virtual ~IAction() = default;
    virtual QString getType() const = 0;
    virtual QVariantMap getPayload() const = 0;
    virtual QDateTime getTimestamp() const = 0;
};

/**
 * @brief 状态缩减器接口
 */
class IReducer {
public:
    virtual ~IReducer() = default;
    virtual bool canHandle(const QString& actionType) const = 0;
    virtual QVariantMap reduce(const QVariantMap& currentState, std::shared_ptr<IAction> action) = 0;
    virtual QString getName() const = 0;
};

/**
 * @brief 状态选择器类型
 */
using StateSelector = std::function<QVariant(const QVariantMap&)>;

/**
 * @brief 状态订阅者类型
 */
using StateSubscriber = std::function<void(const QVariantMap&)>;

/**
 * @brief 状态存储接口
 */
class IStateStore : public QObject {
    Q_OBJECT
    
public:
    explicit IStateStore(QObject* parent = nullptr) : QObject(parent) {}
    virtual ~IStateStore() = default;
    
    /**
     * @brief 获取完整状态
     * @return 当前应用状态
     */
    virtual QVariantMap getState() const = 0;
    
    /**
     * @brief 使用选择器获取状态
     * @param selector 状态选择器
     * @return 选择的状态值
     */
    virtual QVariant getState(StateSelector selector) const = 0;
    
    /**
     * @brief 分发动作
     * @param action 要分发的动作
     */
    virtual void dispatch(std::shared_ptr<IAction> action) = 0;
    
    /**
     * @brief 订阅状态变化
     * @param subscriber 订阅回调
     * @return 订阅ID
     */
    virtual QString subscribe(StateSubscriber subscriber) = 0;
    
    /**
     * @brief 订阅特定路径的状态变化
     * @param path 状态路径
     * @param subscriber 订阅回调
     * @return 订阅ID
     */
    virtual QString subscribe(const QString& path, StateSubscriber subscriber) = 0;
    
    /**
     * @brief 取消订阅
     * @param subscriptionId 订阅ID
     */
    virtual void unsubscribe(const QString& subscriptionId) = 0;
    
    /**
     * @brief 注册状态缩减器
     * @param reducer 缩减器实例
     */
    virtual void registerReducer(std::shared_ptr<IReducer> reducer) = 0;
    
    // 便利方法
    virtual DeviceInfo getDeviceState(const QString& deviceId) const = 0;
    virtual ConnectionInfo getConnectionState(const QString& connectionId) const = 0;
    virtual UserSession getUserSession() const = 0;
    virtual SystemConfig getSystemConfig() const = 0;
    
    /**
     * @brief 清空状态历史
     */
    virtual void clearHistory() = 0;
    
    /**
     * @brief 更新设备状态
     * @param deviceId 设备ID
     * @param deviceInfo 设备信息
     */
    virtual void updateDeviceState(const QString& deviceId, const QVariantMap& deviceInfo) = 0;

signals:
    /**
     * @brief 状态变化信号
     * @param newState 新状态
     */
    void stateChanged(const QVariantMap& newState);
};

} // namespace RCS