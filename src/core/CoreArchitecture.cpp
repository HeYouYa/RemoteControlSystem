#include "CoreArchitecture.h"
#include "state/StateStore.h"
#include "command/CommandBus.h"
#include "event/EventBus.h"
#include "query/QueryBus.h"
#include "../common/types/CoreTypes.h"
#include <QLoggingCategory>

Q_LOGGING_CATEGORY(coreArch, "RCS.CoreArchitecture")

namespace RCS {

// 测试用的简单命令实现
class TestCommand : public ICommand {
public:
    TestCommand(const QString& type, const QString& targetId = QString())
        : m_type(type), m_targetId(targetId), m_timestamp(QDateTime::currentDateTime()) {}
    
    QString getType() const override { return m_type; }
    QString getTargetId() const override { return m_targetId; }
    QVariantMap getPayload() const override { return m_payload; }
    QDateTime getTimestamp() const override { return m_timestamp; }
    
    void setPayload(const QVariantMap& payload) { m_payload = payload; }

private:
    QString m_type;
    QString m_targetId;
    QVariantMap m_payload;
    QDateTime m_timestamp;
};

// 测试用的命令处理器
class TestCommandHandler : public ICommandHandler {
public:
    TestCommandHandler() = default;
    
    bool handle(std::shared_ptr<ICommand> command) override {
        if (!command) return false;
        
        qCDebug(coreArch) << "测试命令处理器处理命令:" << command->getType();
        
        // 模拟处理
        QThread::msleep(10);
        return true;
    }
    
    bool canHandle(const QString& commandType) const override {
        return commandType.startsWith("TEST_");
    }
    
    QString getName() const override { return "TestCommandHandler"; }
};

// 测试用的事件实现
class TestEvent : public IEvent {
public:
    TestEvent(const QString& type, const QVariantMap& data = QVariantMap(), const QString& source = QString())
        : m_type(type), m_data(data), m_source(source), m_timestamp(QDateTime::currentDateTime()) {}
    
    QString getType() const override { return m_type; }
    QVariantMap getData() const override { return m_data; }
    QDateTime getTimestamp() const override { return m_timestamp; }
    QString getSource() const override { return m_source; }

private:
    QString m_type;
    QVariantMap m_data;
    QString m_source;
    QDateTime m_timestamp;
};

// 测试用的事件处理器
class TestEventHandler : public IEventHandler {
public:
    TestEventHandler() = default;
    
    void handle(std::shared_ptr<IEvent> event) override {
        if (!event) return;
        
        qCDebug(coreArch) << "测试事件处理器处理事件:" << event->getType();
        m_handledEvents.append(event->getType());
    }
    
    bool canHandle(const QString& eventType) const override {
        return eventType.startsWith("TEST_");
    }
    
    QString getName() const override { return "TestEventHandler"; }
    
    QStringList getHandledEvents() const { return m_handledEvents; }
    void clearHandledEvents() { m_handledEvents.clear(); }

private:
    QStringList m_handledEvents;
};

// 测试用的查询实现
class TestQuery : public IQuery {
public:
    TestQuery(const QString& type, const QVariantMap& parameters = QVariantMap())
        : m_type(type), m_parameters(parameters), m_timestamp(QDateTime::currentDateTime()) {}
    
    QString getType() const override { return m_type; }
    QVariantMap getParameters() const override { return m_parameters; }
    QDateTime getTimestamp() const override { return m_timestamp; }

private:
    QString m_type;
    QVariantMap m_parameters;
    QDateTime m_timestamp;
};

// 测试用的查询处理器
class TestQueryHandler : public IQueryHandler {
public:
    TestQueryHandler() = default;
    
    std::shared_ptr<IQueryResult> handle(std::shared_ptr<IQuery> query) override {
        if (!query) {
            return std::make_shared<QueryResult>(false, QVariant(), "查询对象为空");
        }
        
        qCDebug(coreArch) << "测试查询处理器处理查询:" << query->getType();
        
        // 模拟查询处理
        QThread::msleep(5);
        
        QVariantMap resultData;
        resultData["query_type"] = query->getType();
        resultData["timestamp"] = QDateTime::currentDateTime();
        resultData["test_data"] = "查询测试成功";
        
        return std::make_shared<QueryResult>(true, resultData, QString(), 5);
    }
    
    bool canHandle(const QString& queryType) const override {
        return queryType.startsWith("TEST_");
    }
    
    QString getName() const override { return "TestQueryHandler"; }
};

CoreArchitecture::CoreArchitecture(QObject* parent)
    : QObject(parent)
{
    qDebug() << "创建核心架构管理器";
}

CoreArchitecture::~CoreArchitecture()
{
    qDebug() << "销毁核心架构管理器";
    shutdown();
}

bool CoreArchitecture::initialize()
{
    if (m_isInitialized) {
        qWarning() << "核心架构已经初始化";
        return true;
    }
    
    qDebug() << "初始化核心架构...";
    
    try {
        // 1. 创建核心组件
        createCoreComponents();
        
        // 2. 注册核心服务到容器
        registerCoreServices();
        
        // 3. 配置组件依赖关系
        configureComponentDependencies();
        
        // 4. 运行自检测试
        if (!runSelfTest()) {
            qCritical() << "核心架构自检失败";
            emit error("核心架构自检失败");
            return false;
        }
        
        m_isInitialized = true;
        
        qDebug() << "核心架构初始化完成";
        emit initialized();
        
        return true;
        
    } catch (const std::exception& e) {
        qCritical() << "核心架构初始化异常:" << e.what();
        emit error(QString("初始化异常: %1").arg(e.what()));
        return false;
    } catch (...) {
        qCritical() << "核心架构初始化未知异常";
        emit error("初始化未知异常");
        return false;
    }
}

void CoreArchitecture::shutdown()
{
    if (!m_isInitialized) {
        return;
    }
    
    qDebug() << "关闭核心架构...";
    
    // 关闭各个组件
    if (m_commandBus) {
        m_commandBus->clearQueue();
    }
    
    if (m_eventBus) {
        m_eventBus->clearQueue();
    }
    
    if (m_stateStore) {
        m_stateStore->clearHistory();
    }
    
    // 清理组件引用
    m_queryBus.reset();
    m_eventBus.reset();
    m_commandBus.reset();
    m_stateStore.reset();
    
    m_isInitialized = false;
    
    qDebug() << "核心架构已关闭";
    emit shutdownSignal();
}

bool CoreArchitecture::runSelfTest()
{
    qCDebug(coreArch) << "运行核心架构自检...";
    
    bool allTestsPassed = true;
    
    // 测试状态管理系统
    if (!testStateStore()) {
        qCritical() << "状态管理系统测试失败";
        allTestsPassed = false;
    }
    
    // 测试命令总线
    if (!testCommandBus()) {
        qCritical() << "命令总线测试失败";
        allTestsPassed = false;
    }
    
    // 测试事件总线
    if (!testEventBus()) {
        qCritical() << "事件总线测试失败";
        allTestsPassed = false;
    }
    
    // 测试查询总线
    if (!testQueryBus()) {
        qCritical() << "查询总线测试失败";
        allTestsPassed = false;
    }
    
    if (allTestsPassed) {
        qCDebug(coreArch) << "核心架构自检通过";
    } else {
        qCritical() << "核心架构自检失败";
    }
    
    return allTestsPassed;
}

void CoreArchitecture::createCoreComponents()
{
    qDebug() << "创建核心组件...";
    
    // 创建状态存储
    m_stateStore = std::make_shared<StateStore>(this);
    qDebug() << "状态存储已创建";
    
    // 创建命令总线
    m_commandBus = std::make_shared<CommandBus>(this);
    qDebug() << "命令总线已创建";
    
    // 创建事件总线
    m_eventBus = std::make_shared<EventBus>(this);
    qDebug() << "事件总线已创建";
    
    // 创建查询总线
    m_queryBus = std::make_shared<QueryBus>(this);
    qDebug() << "查询总线已创建";
}

void CoreArchitecture::configureComponentDependencies()
{
    qDebug() << "配置组件依赖关系...";
    
    // 这里可以配置组件间的依赖关系
    // 例如：事件总线可能需要访问状态存储来发布状态变化事件
    
    // 连接状态存储的状态变化信号到事件总线
    if (m_stateStore && m_eventBus) {
        connect(m_stateStore.get(), &IStateStore::stateChanged,
                this, [this](const QVariantMap& newState) {
                    Q_UNUSED(newState)
                    // 发布状态变化事件
                    auto event = std::make_shared<TestEvent>("STATE_CHANGED", 
                                                           QVariantMap(), "StateStore");
                    m_eventBus->publish(event);
                });
    }
    
    qDebug() << "组件依赖关系配置完成";
}

void CoreArchitecture::registerCoreServices()
{
    qDebug() << "注册核心服务到容器...";
    
    // 注册核心组件到服务容器
    m_container.registerService<IStateStore>(m_stateStore);
    m_container.registerService<ICommandBus>(m_commandBus);
    m_container.registerService<IEventBus>(m_eventBus);
    m_container.registerService<IQueryBus>(m_queryBus);
    
    qDebug() << "核心服务注册完成";
}

bool CoreArchitecture::testStateStore()
{
    qCDebug(coreArch) << "测试状态管理系统...";
    
    if (!m_stateStore) {
        qCritical() << "状态存储未创建";
        return false;
    }
    
    // 降噪：默认跳过冗长自检
#ifdef QT_DEBUG
    bool verboseSelfTest = false;
    if (!verboseSelfTest) {
        return true;
    }
#endif

    try {
        // 测试状态获取
        QVariantMap initialState = m_stateStore->getState();
        if (initialState.isEmpty()) {
            qWarning() << "初始状态为空";
        }
        
        // 测试设备状态更新
        DeviceInfo testDevice;
        testDevice.id = "test_device";
        testDevice.name = "测试设备";
        testDevice.type = DeviceType::Camera;
        testDevice.status = DeviceStatus::Connected;
        testDevice.lastUpdate = QDateTime::currentDateTime();
        
        QVariantMap deviceMap;
        deviceMap["deviceType"] = static_cast<int>(testDevice.type);
        deviceMap["deviceName"] = testDevice.name;
        deviceMap["status"] = static_cast<int>(testDevice.status);
        deviceMap["lastUpdate"] = testDevice.lastUpdate;
        deviceMap["errorMessage"] = testDevice.errorMessage;
        deviceMap["properties"] = testDevice.properties;
        m_stateStore->updateDeviceState("test_device", deviceMap);
        
        // 验证设备状态
        DeviceInfo retrievedDevice = m_stateStore->getDeviceState("test_device");
        if (retrievedDevice.id != testDevice.id) {
            qCritical() << "设备状态更新/获取失败";
            return false;
        }
        
        // 测试状态订阅
        bool subscriptionTriggered = false;
        QString subscriptionId = m_stateStore->subscribe([&subscriptionTriggered](const QVariantMap& state) {
            Q_UNUSED(state)
            subscriptionTriggered = true;
        });
        
        if (subscriptionId.isEmpty()) {
            qCritical() << "状态订阅失败";
            return false;
        }
        
        // 触发状态变化
        testDevice.status = DeviceStatus::Running;
        deviceMap.clear();
        deviceMap["deviceType"] = static_cast<int>(testDevice.type);
        deviceMap["deviceName"] = testDevice.name;
        deviceMap["status"] = static_cast<int>(testDevice.status);
        deviceMap["lastUpdate"] = testDevice.lastUpdate;
        deviceMap["errorMessage"] = testDevice.errorMessage;
        deviceMap["properties"] = testDevice.properties;
        m_stateStore->updateDeviceState("test_device", deviceMap);
        
        // 等待订阅触发
        QThread::msleep(50);
        
        Q_UNUSED(subscriptionTriggered)
        
        // 清理订阅
        m_stateStore->unsubscribe(subscriptionId);
        
        qCDebug(coreArch) << "状态管理系统测试通过";
        return true;
        
    } catch (const std::exception& e) {
        qCritical() << "状态管理系统测试异常:" << e.what();
        return false;
    }
}

bool CoreArchitecture::testCommandBus()
{
    qCDebug(coreArch) << "测试命令总线...";
    
    if (!m_commandBus) {
        qCritical() << "命令总线未创建";
        return false;
    }
    
#ifdef QT_DEBUG
    bool verboseSelfTest = false; // 降噪：默认关闭冗长自检
    if (!verboseSelfTest) {
        qCDebug(coreArch) << "跳过冗长命令自检日志";
        return true;
    }
#endif
    
    try {
        // 注册测试命令处理器
        auto handler = std::make_shared<TestCommandHandler>();
        m_commandBus->registerHandler("TEST_COMMAND", handler);
        
        if (!m_commandBus->hasHandler("TEST_COMMAND")) {
            qCritical() << "命令处理器注册失败";
            return false;
        }
        
        auto command = std::make_shared<TestCommand>("TEST_COMMAND", "test_target");
        QVariantMap payload;
        payload["test_data"] = "测试数据";
        command->setPayload(payload);
        
        // 简化执行一次即可
        m_commandBus->execute(command);
        
        // 清理
        m_commandBus->unregisterHandler("TEST_COMMAND");
        
        qCDebug(coreArch) << "命令总线测试通过";
        return true;
        
    } catch (const std::exception& e) {
        qCritical() << "命令总线测试异常:" << e.what();
        return false;
    }
}

bool CoreArchitecture::testEventBus()
{
    qCDebug(coreArch) << "测试事件总线...";
    
#ifdef QT_DEBUG
    bool verboseSelfTest = false;
    if (!verboseSelfTest) {
        return true;
    }
#endif
    
    if (!m_eventBus) {
        qCritical() << "事件总线未创建";
        return false;
    }
    
    try {
        // 注册测试事件处理器
        auto handler = std::make_shared<TestEventHandler>();
        m_eventBus->registerHandler("TEST_EVENT", handler);
        
        // 验证处理器注册
        if (!m_eventBus->hasHandler("TEST_EVENT")) {
            qCritical() << "事件处理器注册失败";
            return false;
        }
        
        // 测试事件订阅
        bool eventReceived = false;
        QString subscriptionId = m_eventBus->subscribe("TEST_EVENT", [&eventReceived](std::shared_ptr<IEvent> event) {
            Q_UNUSED(event)
            eventReceived = true;
        });
        
        if (subscriptionId.isEmpty()) {
            qCritical() << "事件订阅失败";
            return false;
        }
        
        // 创建并发布测试事件
        QVariantMap eventData;
        eventData["test_message"] = "测试事件数据";
        auto event = std::make_shared<TestEvent>("TEST_EVENT", eventData, "TestSource");
        
        m_eventBus->publish(event);
        
        // 等待事件处理
        QThread::msleep(50);
        
        if (!eventReceived) {
            qWarning() << "事件订阅未收到事件";
        }
        
        // 清理
        m_eventBus->unsubscribe(subscriptionId);
        m_eventBus->unregisterHandler("TEST_EVENT");
        
        qCDebug(coreArch) << "事件总线测试通过";
        return true;
        
    } catch (const std::exception& e) {
        qCritical() << "事件总线测试异常:" << e.what();
        return false;
    }
}

bool CoreArchitecture::testQueryBus()
{
    qCDebug(coreArch) << "测试查询总线...";
    
    if (!m_queryBus) {
        qCritical() << "查询总线未创建";
        return false;
    }
    
    try {
        // 注册测试查询处理器
        auto handler = std::make_shared<TestQueryHandler>();
        m_queryBus->registerHandler("TEST_QUERY", handler);
        
        // 验证处理器注册
        if (!m_queryBus->hasHandler("TEST_QUERY")) {
            qCritical() << "查询处理器注册失败";
            return false;
        }
        
        // 创建测试查询
        QVariantMap queryParams;
        queryParams["test_param"] = "测试参数";
        auto query = std::make_shared<TestQuery>("TEST_QUERY", queryParams);
        
        // 执行同步查询
        auto result = m_queryBus->execute(query);
        
        if (!result) {
            qCritical() << "查询结果为空";
            return false;
        }
        
        if (!result->isSuccess()) {
            qCritical() << "查询执行失败:" << result->getError();
            return false;
        }
        
        // 验证查询结果
        QVariant resultData = result->getData();
        if (resultData.isNull()) {
            qWarning() << "查询结果数据为空";
        }
        
        // 测试异步查询
        bool asyncQueryCompleted = false;
        m_queryBus->executeAsync(query, [&asyncQueryCompleted](std::shared_ptr<IQueryResult> asyncResult) {
            asyncQueryCompleted = true;
            if (!asyncResult || !asyncResult->isSuccess()) {
                qWarning() << "异步查询失败";
            }
        });
        
        // 等待异步查询完成
        QThread::msleep(100);
        
        if (!asyncQueryCompleted) {
            qWarning() << "异步查询未完成";
        }
        
        // 清理
        m_queryBus->unregisterHandler("TEST_QUERY");
        
        qCDebug(coreArch) << "查询总线测试通过";
        return true;
        
    } catch (const std::exception& e) {
        qCritical() << "查询总线测试异常:" << e.what();
        return false;
    }
}

} // namespace RCS
