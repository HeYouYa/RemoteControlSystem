#include "StateStore.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>

Q_LOGGING_CATEGORY(stateStoreLog, "RCS.StateStore")

namespace RCS {

StateStore::StateStore(QObject* parent)
    : IStateStore(parent)
    , m_notificationTimer(new QTimer(this))
{
    qCDebug(stateStoreLog) << "创建状态存储";
    
    // 初始化默认状态
    initializeDefaultState();
    
    // 设置通知定时器
    m_notificationTimer->setInterval(16); // 约60FPS
    m_notificationTimer->setSingleShot(false);
    connect(m_notificationTimer, &QTimer::timeout, this, &StateStore::onNotificationTimer);
    m_notificationTimer->start();
    
    m_lastNotifiedState = m_currentState;
}

StateStore::~StateStore()
{
    qCDebug(stateStoreLog) << "销毁状态存储";
}

QVariantMap StateStore::getState() const
{
    QMutexLocker locker(&m_stateMutex);
    return m_currentState;
}

QVariant StateStore::getState(StateSelector selector) const
{
    if (!selector) {
        return QVariant();
    }
    
    QMutexLocker locker(&m_stateMutex);
    return selector(m_currentState);
}

void StateStore::dispatch(std::shared_ptr<IAction> action)
{
    if (!action) {
        qWarning() << "尝试分发空动作";
        return;
    }
    
    // ✅ 注释掉日志输出，减少日志噪音
    // qDebug() << "分发动作:" << action->getType();
    
    // 应用动作
    applyAction(action);
    
    // 标记状态已变化
    m_hasStateChanged = true;
}

QString StateStore::subscribe(StateSubscriber subscriber)
{
    if (!subscriber) {
        qWarning() << "尝试订阅空回调函数";
        return QString();
    }
    
    QMutexLocker locker(&m_subscriptionMutex);
    
    QString subscriptionId = generateUniqueId();
    Subscription subscription;
    subscription.id = subscriptionId;
    subscription.callback = subscriber;
    subscription.isActive = true;
    
    m_subscriptions[subscriptionId] = subscription;
    
    qCDebug(stateStoreLog) << "添加全局状态订阅:" << subscriptionId;
    return subscriptionId;
}

QString StateStore::subscribe(const QString& path, StateSubscriber subscriber)
{
    if (!subscriber) {
        qWarning() << "尝试订阅空回调函数";
        return QString();
    }
    
    QMutexLocker locker(&m_subscriptionMutex);
    
    QString subscriptionId = generateUniqueId();
    Subscription subscription;
    subscription.id = subscriptionId;
    subscription.path = path;
    subscription.callback = subscriber;
    subscription.isActive = true;
    
    m_subscriptions[subscriptionId] = subscription;
    
    qCDebug(stateStoreLog) << "添加路径状态订阅:" << subscriptionId << "路径:" << path;
    return subscriptionId;
}

void StateStore::unsubscribe(const QString& subscriptionId)
{
    QMutexLocker locker(&m_subscriptionMutex);
    
    if (m_subscriptions.contains(subscriptionId)) {
        m_subscriptions.remove(subscriptionId);
        qCDebug(stateStoreLog) << "移除状态订阅:" << subscriptionId;
    } else {
        qWarning() << "尝试移除不存在的订阅:" << subscriptionId;
    }
}

void StateStore::registerReducer(std::shared_ptr<IReducer> reducer)
{
    if (!reducer) {
        qWarning() << "尝试注册空缩减器";
        return;
    }
    
    QMutexLocker locker(&m_reducerMutex);
    m_reducers.append(reducer);
    
    qCDebug(stateStoreLog) << "注册状态缩减器，当前缩减器数量:" << m_reducers.size();
}

DeviceInfo StateStore::getDeviceState(const QString& deviceId) const
{
    QMutexLocker locker(&m_stateMutex);
    
    QVariantMap devices = m_currentState.value("devices").toMap();
    QVariantMap deviceData = devices.value(deviceId).toMap();
    
    if (deviceData.isEmpty()) {
        return DeviceInfo();
    }
    
    DeviceInfo info;
    info.id = deviceId;
    info.name = deviceData.value("name").toString();
    info.type = static_cast<DeviceType>(deviceData.value("type").toInt());
    info.status = static_cast<DeviceStatus>(deviceData.value("status").toInt());
    info.properties = deviceData.value("properties").toMap();
    info.lastUpdate = deviceData.value("lastUpdate").toDateTime();
    info.errorMessage = deviceData.value("errorMessage").toString();
    
    return info;
}

ConnectionInfo StateStore::getConnectionState(const QString& connectionId) const
{
    QMutexLocker locker(&m_stateMutex);
    
    QVariantMap connections = m_currentState.value("connections").toMap();
    QVariantMap connectionData = connections.value(connectionId).toMap();
    
    if (connectionData.isEmpty()) {
        return ConnectionInfo();
    }
    
    ConnectionInfo info;
    info.id = connectionId;
    info.state = static_cast<ConnectionState>(connectionData.value("state").toInt());
    info.address = connectionData.value("address").toString();
    info.port = connectionData.value("port").toInt();
    info.connectedTime = connectionData.value("connectedTime").toDateTime();
    info.lastActivity = connectionData.value("lastActivity").toDateTime();
    info.errorMessage = connectionData.value("errorMessage").toString();
    info.parameters = connectionData.value("parameters").toMap();
    
    return info;
}

UserSession StateStore::getUserSession() const
{
    QMutexLocker locker(&m_stateMutex);
    
    QVariantMap sessionData = m_currentState.value("userSession").toMap();
    
    UserSession session;
    session.userId = sessionData.value("userId").toString();
    session.username = sessionData.value("username").toString();
    session.role = static_cast<UserRole>(sessionData.value("role").toInt());
    session.loginTime = sessionData.value("loginTime").toDateTime();
    session.lastActivity = sessionData.value("lastActivity").toDateTime();
    session.permissions = sessionData.value("permissions").toStringList();
    session.preferences = sessionData.value("preferences").toMap();
    session.isActive = sessionData.value("isActive").toBool();
    
    return session;
}

SystemConfig StateStore::getSystemConfig() const
{
    QMutexLocker locker(&m_stateMutex);
    
    QVariantMap configData = m_currentState.value("systemConfig").toMap();
    
    SystemConfig config;
    config.deviceConfigs = configData.value("deviceConfigs").toMap();
    config.networkConfigs = configData.value("networkConfigs").toMap();
    config.uiConfigs = configData.value("uiConfigs").toMap();
    config.securityConfigs = configData.value("securityConfigs").toMap();
    config.configVersion = configData.value("configVersion").toString();
    config.lastModified = configData.value("lastModified").toDateTime();
    
    return config;
}

void StateStore::batchDispatch(const QList<std::shared_ptr<IAction>>& actions)
{
    if (actions.isEmpty()) {
        return;
    }
    
    qDebug() << "批量分发动作，数量:" << actions.size();
    
    QVariantMap oldState;
    {
        QMutexLocker locker(&m_stateMutex);
        oldState = m_currentState;
    }
    
    // 批量应用动作
    for (auto action : actions) {
        if (action) {
            applyAction(action);
        }
    }
    
    // 标记状态已变化
    m_hasStateChanged = true;
}

int StateStore::getHistorySize() const
{
    QMutexLocker locker(&m_stateMutex);
    return m_stateHistory.size();
}

void StateStore::clearHistory()
{
    QMutexLocker locker(&m_stateMutex);
    m_stateHistory.clear();
    qDebug() << "清除状态历史";
}

void StateStore::updateDeviceState(const QString& deviceId, const QVariantMap& deviceInfo)
{
    // 将QVariantMap转换为DeviceInfo结构
    DeviceInfo info;
    info.id = deviceId;
    info.type = static_cast<DeviceType>(deviceInfo.value("deviceType", 0).toInt());
    info.name = deviceInfo.value("deviceName").toString();
    info.status = static_cast<DeviceStatus>(deviceInfo.value("status", 0).toInt());
    info.lastUpdate = deviceInfo.value("lastUpdate").toDateTime();
    info.errorMessage = deviceInfo.value("errorMessage").toString();
    info.properties = deviceInfo.value("properties").toMap();
    
    // 调用原有的方法
    updateDeviceState(deviceId, info);
}

void StateStore::reset()
{
    qDebug() << "重置状态存储";
    
    {
        QMutexLocker locker(&m_stateMutex);
        m_stateHistory.clear();
        initializeDefaultState();
    }
    
    m_hasStateChanged = true;
}

void StateStore::updateDeviceState(const QString& deviceId, const DeviceInfo& deviceInfo)
{
    auto action = std::make_shared<Action>("UPDATE_DEVICE_STATE");
    QVariantMap payload;
    payload["deviceId"] = deviceId;
    payload["name"] = deviceInfo.name;
    payload["type"] = static_cast<int>(deviceInfo.type);
    payload["status"] = static_cast<int>(deviceInfo.status);
    payload["properties"] = deviceInfo.properties;
    payload["lastUpdate"] = deviceInfo.lastUpdate;
    payload["errorMessage"] = deviceInfo.errorMessage;
    
    action = std::make_shared<Action>("UPDATE_DEVICE_STATE", payload);
    dispatch(action);
}

void StateStore::updateConnectionState(const QString& connectionId, const ConnectionInfo& connectionInfo)
{
    QVariantMap payload;
    payload["connectionId"] = connectionId;
    payload["state"] = static_cast<int>(connectionInfo.state);
    payload["address"] = connectionInfo.address;
    payload["port"] = connectionInfo.port;
    payload["connectedTime"] = connectionInfo.connectedTime;
    payload["lastActivity"] = connectionInfo.lastActivity;
    payload["errorMessage"] = connectionInfo.errorMessage;
    payload["parameters"] = connectionInfo.parameters;
    
    auto action = std::make_shared<Action>("UPDATE_CONNECTION_STATE", payload);
    dispatch(action);
}

void StateStore::updateUserSession(const UserSession& userSession)
{
    QVariantMap payload;
    payload["userId"] = userSession.userId;
    payload["username"] = userSession.username;
    payload["role"] = static_cast<int>(userSession.role);
    payload["loginTime"] = userSession.loginTime;
    payload["lastActivity"] = userSession.lastActivity;
    payload["permissions"] = userSession.permissions;
    payload["preferences"] = userSession.preferences;
    payload["isActive"] = userSession.isActive;
    
    auto action = std::make_shared<Action>("UPDATE_USER_SESSION", payload);
    dispatch(action);
}

void StateStore::onNotificationTimer()
{
    if (!m_hasStateChanged) {
        return;
    }
    
    QVariantMap currentState;
    {
        QMutexLocker locker(&m_stateMutex);
        currentState = m_currentState;
    }
    
    // 通知订阅者
    notifySubscribers(m_lastNotifiedState, currentState);
    
    // 发送全局信号
    emit stateChanged(currentState);
    
    m_lastNotifiedState = currentState;
    m_hasStateChanged = false;
}

void StateStore::initializeDefaultState()
{
    m_currentState.clear();
    
    // 初始化设备状态
    m_currentState["devices"] = QVariantMap();
    
    // 初始化连接状态
    m_currentState["connections"] = QVariantMap();
    
    // 初始化用户会话
    QVariantMap userSession;
    userSession["userId"] = "";
    userSession["username"] = "";
    userSession["role"] = static_cast<int>(UserRole::Operator);
    userSession["loginTime"] = QDateTime();
    userSession["lastActivity"] = QDateTime();
    userSession["permissions"] = QStringList();
    userSession["preferences"] = QVariantMap();
    userSession["isActive"] = false;
    m_currentState["userSession"] = userSession;
    
    // 初始化系统配置
    QVariantMap systemConfig;
    systemConfig["deviceConfigs"] = QVariantMap();
    systemConfig["networkConfigs"] = QVariantMap();
    systemConfig["uiConfigs"] = QVariantMap();
    systemConfig["securityConfigs"] = QVariantMap();
    systemConfig["configVersion"] = "1.0";
    systemConfig["lastModified"] = QDateTime::currentDateTime();
    m_currentState["systemConfig"] = systemConfig;
    
    // 初始化应用状态
    QVariantMap appState;
    appState["currentView"] = "login";
    appState["isLoading"] = false;
    appState["errorMessage"] = "";
    m_currentState["app"] = appState;
    
    qDebug() << "初始化默认状态完成";
}

void StateStore::applyAction(std::shared_ptr<IAction> action)
{
    // ✅ 优化：分离锁的作用域，减少锁持有时间
    QVariantMap oldState;
    QVariantMap newState;
    QList<std::shared_ptr<IReducer>> reducersCopy;
    
    // 第一步：快速复制当前状态和reducers（锁内）
    {
        QMutexLocker stateLock(&m_stateMutex);
        oldState = m_currentState;
        newState = oldState;
    }
    
    {
        QMutexLocker reducerLock(&m_reducerMutex);
        reducersCopy = m_reducers;
    }
    
    // 第二步：在锁外执行reduce操作（耗时操作）
    bool hasReducer = false;
    for (auto reducer : reducersCopy) {
        if (reducer && reducer->canHandle(action->getType())) {
            newState = reducer->reduce(newState, action);
            hasReducer = true;
        }
    }
    
    // 如果没有缩减器处理，使用内置处理逻辑（锁外）
    if (!hasReducer) {
        newState = handleBuiltinAction(newState, action);
    }
    
    // 第三步：快速更新状态（锁内）
    {
        QMutexLocker stateLock(&m_stateMutex);
        m_currentState = newState;
        
        // 添加到历史记录
        m_stateHistory.append(oldState);
        if (m_stateHistory.size() > MAX_HISTORY_SIZE) {
            m_stateHistory.removeFirst();
        }
    }
}

QVariantMap StateStore::handleBuiltinAction(const QVariantMap& currentState, std::shared_ptr<IAction> action)
{
    QVariantMap newState = currentState;
    QString actionType = action->getType();
    QVariantMap payload = action->getPayload();
    
    if (actionType == "UPDATE_DEVICE_STATE") {
        QString deviceId = payload.value("deviceId").toString();
        QVariantMap devices = newState.value("devices").toMap();
        
        QVariantMap deviceData;
        deviceData["name"] = payload.value("name");
        deviceData["type"] = payload.value("type");
        deviceData["status"] = payload.value("status");
        deviceData["properties"] = payload.value("properties");
        deviceData["lastUpdate"] = payload.value("lastUpdate");
        deviceData["errorMessage"] = payload.value("errorMessage");
        
        devices[deviceId] = deviceData;
        newState["devices"] = devices;
        
    } else if (actionType == "UPDATE_CONNECTION_STATE") {
        QString connectionId = payload.value("connectionId").toString();
        QVariantMap connections = newState.value("connections").toMap();
        
        QVariantMap connectionData;
        connectionData["state"] = payload.value("state");
        connectionData["address"] = payload.value("address");
        connectionData["port"] = payload.value("port");
        connectionData["connectedTime"] = payload.value("connectedTime");
        connectionData["lastActivity"] = payload.value("lastActivity");
        connectionData["errorMessage"] = payload.value("errorMessage");
        connectionData["parameters"] = payload.value("parameters");
        
        connections[connectionId] = connectionData;
        newState["connections"] = connections;
        
    } else if (actionType == "UPDATE_USER_SESSION") {
        QVariantMap userSession;
        userSession["userId"] = payload.value("userId");
        userSession["username"] = payload.value("username");
        userSession["role"] = payload.value("role");
        userSession["loginTime"] = payload.value("loginTime");
        userSession["lastActivity"] = payload.value("lastActivity");
        userSession["permissions"] = payload.value("permissions");
        userSession["preferences"] = payload.value("preferences");
        userSession["isActive"] = payload.value("isActive");
        
        newState["userSession"] = userSession;
    } else if (actionType == "UPDATE_CONFIG_DEVICES") {
        // 将配置设备快照写入 state.config.devices
        QVariantMap config = newState.value("config").toMap();
        QVariantMap devicesSection = config.value("devices").toMap();

        // 期望的payload字段：ready(bool), path(string), data(map), lastUpdated(QDateTime), error(string)
        devicesSection["ready"] = payload.value("ready");
        devicesSection["path"] = payload.value("path");
        devicesSection["data"] = payload.value("data");
        devicesSection["lastUpdated"] = payload.value("lastUpdated");
        devicesSection["error"] = payload.value("error");

        config["devices"] = devicesSection;
        newState["config"] = config;
    } else if (actionType == "UPDATE_OPERATION_MODE") {
        // 更新操作模式（手动/自动）
        QVariantMap operation = newState.value("operation").toMap();
        operation["controlMode"] = payload.value("controlMode");
        newState["operation"] = operation;
        
        qCDebug(stateStoreLog) << "操作模式已更新到StateStore:" << payload.value("controlMode").toString();
    }
    
    return newState;
}

void StateStore::notifySubscribers(const QVariantMap& oldState, const QVariantMap& newState)
{
    // ✅ 简化：直接在当前线程中同步调用回调，避免QMetaObject::invokeMethod的复杂性
    // 注意：这要求所有订阅回调都是线程安全的
    QList<std::function<void()>> callbacks;
    
    // 第一步：在锁内收集回调（快速）
    {
        QMutexLocker locker(&m_subscriptionMutex);
        
        for (auto it = m_subscriptions.begin(); it != m_subscriptions.end(); ++it) {
            const Subscription& subscription = it.value();
            
            if (!subscription.isActive) {
                continue;
            }
            
            if (subscription.path.isEmpty()) {
                // 全局订阅
                QVariantMap stateCopy = newState;
                callbacks.append([callback = subscription.callback, stateCopy]() {
                    try {
                        callback(stateCopy);
                    } catch (const std::exception& e) {
                        qWarning() << "订阅回调异常:" << e.what();
                    }
                });
            } else {
                // 路径订阅
                QVariant oldValue = getValueByPath(oldState, subscription.path);
                QVariant newValue = getValueByPath(newState, subscription.path);
                
                if (oldValue != newValue) {
                    QVariantMap stateMap;
                    stateMap[subscription.path] = newValue;
                    callbacks.append([callback = subscription.callback, stateMap]() {
                        try {
                            callback(stateMap);
                        } catch (const std::exception& e) {
                            qWarning() << "订阅回调异常:" << e.what();
                        }
                    });
                }
            }
        }
    }  // ✅ 锁在这里释放
    
    // 第二步：在锁外执行所有回调（避免死锁）
    for (const auto& callback : callbacks) {
        callback();
    }
}

QVariant StateStore::getValueByPath(const QVariantMap& state, const QString& path) const
{
    QStringList pathParts = path.split('.');
    QVariant current = state;
    
    for (const QString& part : pathParts) {
        if (current.type() == QVariant::Map) {
            QVariantMap map = current.toMap();
            current = map.value(part);
        } else {
            return QVariant();
        }
    }
    
    return current;
}

void StateStore::setValueByPath(QVariantMap& state, const QString& path, const QVariant& value)
{
    QStringList pathParts = path.split('.');
    QVariantMap* current = &state;
    
    for (int i = 0; i < pathParts.size() - 1; ++i) {
        const QString& part = pathParts[i];
        if (!current->contains(part) || current->value(part).type() != QVariant::Map) {
            (*current)[part] = QVariantMap();
        }
        QVariantMap nextMap = current->value(part).toMap();
        (*current)[part] = nextMap;
        current = &nextMap;
    }
    
    (*current)[pathParts.last()] = value;
}

QString StateStore::generateUniqueId() const
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

} // namespace RCS
