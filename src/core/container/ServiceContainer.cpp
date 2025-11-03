#include "ServiceContainer.h"

namespace RCS {

ServiceContainer::ServiceContainer(QObject* parent)
    : QObject(parent)
{
    qDebug() << "创建服务容器";
}

ServiceContainer::~ServiceContainer()
{
    clear();
    qDebug() << "销毁服务容器";
}

void ServiceContainer::clear()
{
    qDebug() << "清除所有服务，当前服务数量:" << getServiceCount();
    
    m_services.clear();
    m_factories.clear();
    m_transientFactories.clear();
    
    qDebug() << "服务容器已清空";
}

int ServiceContainer::getServiceCount() const
{
    QSet<QString> allServices;
    
    // 合并所有服务名称
    for (auto it = m_services.begin(); it != m_services.end(); ++it) {
        allServices.insert(it.key());
    }
    
    for (auto it = m_factories.begin(); it != m_factories.end(); ++it) {
        allServices.insert(it.key());
    }
    
    for (auto it = m_transientFactories.begin(); it != m_transientFactories.end(); ++it) {
        allServices.insert(it.key());
    }
    
    return allServices.size();
}

QStringList ServiceContainer::getRegisteredServices() const
{
    QSet<QString> allServices;
    
    // 合并所有服务名称
    for (auto it = m_services.begin(); it != m_services.end(); ++it) {
        allServices.insert(it.key());
    }
    
    for (auto it = m_factories.begin(); it != m_factories.end(); ++it) {
        allServices.insert(it.key());
    }
    
    for (auto it = m_transientFactories.begin(); it != m_transientFactories.end(); ++it) {
        allServices.insert(it.key());
    }
    
    // Qt5兼容：将QSet转换为QList
    return QStringList(allServices.begin(), allServices.end());
}

} // namespace RCS
