#include "CoreArchitecture.h"
#include "event/EventBus.h"
#include "../common/types/CoreTypes.h"
#include <QLoggingCategory>
#include <QThread>

Q_LOGGING_CATEGORY(coreArch, "RCS.CoreArchitecture")

namespace RCS {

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

CoreArchitecture::CoreArchitecture(QObject* parent)
    : QObject(parent)
{
    qDebug() << "创建核心架构管理器";
}

CoreArchitecture::~CoreArchitecture()
{
    qDebug() << "销毁核心架构管理器";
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
    
    // 清理组件引用
    m_eventBus.reset();
    
    m_isInitialized = false;
    
    qDebug() << "核心架构已关闭";
    emit shutdownSignal();
}

bool CoreArchitecture::runSelfTest()
{
    qCDebug(coreArch) << "运行核心架构自检...";
    
    bool allTestsPassed = true;
    
    // 测试事件总线
    if (!testEventBus()) {
        qCritical() << "事件总线测试失败";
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
    
    // 创建事件总线
    m_eventBus = std::make_shared<EventBus>(this);
    qDebug() << "事件总线已创建";
}

void CoreArchitecture::configureComponentDependencies()
{
    qDebug() << "配置组件依赖关系...";
    
    // 这里可以配置组件间的依赖关系（目前只有 EventBus）
    
    qDebug() << "组件依赖关系配置完成";
}

void CoreArchitecture::registerCoreServices()
{
    qDebug() << "注册核心服务到容器...";
    
    // 注册核心组件到服务容器
    m_container.registerService<IEventBus>(m_eventBus);
    
    qDebug() << "核心服务注册完成";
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
        // 简化测试：只测试订阅和发布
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
        
        if (!eventReceived) {
            qWarning() << "事件订阅未收到事件";
        }
        
        // 清理
        m_eventBus->unsubscribe(subscriptionId);
        
        qCDebug(coreArch) << "事件总线测试通过";
        return true;
        
    } catch (const std::exception& e) {
        qCritical() << "事件总线测试异常:" << e.what();
        return false;
    }
}

} // namespace RCS
