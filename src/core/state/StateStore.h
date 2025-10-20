#pragma once

#include <QObject>
#include <QVariantMap>
#include <QMutex>
#include <QTimer>
#include <QUuid>
#include <QDebug>
#include <memory>
#include <functional>
#include "../../common/interfaces/IStateStore.h"
#include "../../common/types/CoreTypes.h"

namespace RCS {

/**
 * @brief 基础动作实现
 */
class Action : public IAction {
public:
    Action(const QString& type, const QVariantMap& payload = QVariantMap())
        : m_type(type), m_payload(payload), m_timestamp(QDateTime::currentDateTime()) {}
    
    QString getType() const override { return m_type; }
    QVariantMap getPayload() const override { return m_payload; }
    QDateTime getTimestamp() const override { return m_timestamp; }

private:
    QString m_type;
    QVariantMap m_payload;
    QDateTime m_timestamp;
};

/**
 * @brief 状态存储实现
 * 
 * 基于Redux模式的状态管理系统，提供集中式状态管理
 */
class StateStore : public IStateStore {
    Q_OBJECT
    
public:
    explicit StateStore(QObject* parent = nullptr);
    virtual ~StateStore();
    
    // IStateStore接口实现
    QVariantMap getState() const override;
    QVariant getState(StateSelector selector) const override;
    void dispatch(std::shared_ptr<IAction> action) override;
    QString subscribe(StateSubscriber subscriber) override;
    QString subscribe(const QString& path, StateSubscriber subscriber) override;
    void unsubscribe(const QString& subscriptionId) override;
    void registerReducer(std::shared_ptr<IReducer> reducer) override;
    
    // 便利方法
    DeviceInfo getDeviceState(const QString& deviceId) const override;
    ConnectionInfo getConnectionState(const QString& connectionId) const override;
    UserSession getUserSession() const override;
    SystemConfig getSystemConfig() const override;
    
    /**
     * @brief 批量分发动作
     * @param actions 动作列表
     */
    void batchDispatch(const QList<std::shared_ptr<IAction>>& actions);
    
    /**
     * @brief 获取状态历史记录数量
     * @return 历史记录数量
     */
    int getHistorySize() const;
    
    /**
     * @brief 清除状态历史
     */
    void clearHistory();
    
    /**
     * @brief 重置状态到初始状态
     */
    void reset();

public slots:
    /**
     * @brief 更新设备状态
     * @param deviceId 设备ID
     * @param deviceInfo 设备信息
     */
    void updateDeviceState(const QString& deviceId, const DeviceInfo& deviceInfo);
    void updateDeviceState(const QString& deviceId, const QVariantMap& deviceInfo) override;
    
    /**
     * @brief 更新连接状态
     * @param connectionId 连接ID
     * @param connectionInfo 连接信息
     */
    void updateConnectionState(const QString& connectionId, const ConnectionInfo& connectionInfo);
    
    /**
     * @brief 更新用户会话
     * @param userSession 用户会话信息
     */
    void updateUserSession(const UserSession& userSession);

private slots:
    void onNotificationTimer();

private:
    // 状态数据
    mutable QMutex m_stateMutex;
    QVariantMap m_currentState;
    QList<QVariantMap> m_stateHistory;
    static const int MAX_HISTORY_SIZE = 100;
    
    // 订阅管理
    struct Subscription {
        QString id;
        QString path;  // 空表示订阅全部状态
        StateSubscriber callback;
        bool isActive = true;
    };
    
    mutable QMutex m_subscriptionMutex;
    QMap<QString, Subscription> m_subscriptions;
    
    // 缩减器管理
    mutable QMutex m_reducerMutex;
    QList<std::shared_ptr<IReducer>> m_reducers;
    
    // 通知系统
    QTimer* m_notificationTimer;
    QVariantMap m_lastNotifiedState;
    bool m_hasStateChanged = false;
    
    /**
     * @brief 初始化默认状态
     */
    void initializeDefaultState();
    
    /**
     * @brief 应用动作到状态
     * @param action 要应用的动作
     */
    void applyAction(std::shared_ptr<IAction> action);
    
    /**
     * @brief 通知订阅者状态变化
     * @param oldState 旧状态
     * @param newState 新状态
     */
    void notifySubscribers(const QVariantMap& oldState, const QVariantMap& newState);
    
    /**
     * @brief 检查路径是否匹配
     * @param path 订阅路径
     * @param statePath 状态路径
     * @return 是否匹配
     */
    bool isPathMatched(const QString& path, const QString& statePath) const;
    
    /**
     * @brief 从状态中提取路径值
     * @param state 状态映射
     * @param path 路径字符串
     * @return 路径对应的值
     */
    QVariant getValueByPath(const QVariantMap& state, const QString& path) const;
    
    /**
     * @brief 设置路径值到状态
     * @param state 状态映射
     * @param path 路径字符串
     * @param value 要设置的值
     */
    void setValueByPath(QVariantMap& state, const QString& path, const QVariant& value);
    
    /**
     * @brief 处理内置动作
     * @param currentState 当前状态
     * @param action 要处理的动作
     * @return 新状态
     */
    QVariantMap handleBuiltinAction(const QVariantMap& currentState, std::shared_ptr<IAction> action);
    
    /**
     * @brief 生成唯一ID
     * @return 唯一标识符
     */
    QString generateUniqueId() const;
};

} // namespace RCS

