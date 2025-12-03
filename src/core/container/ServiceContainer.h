#pragma once

#include <QObject>
#include <QString>
#include <QMap>
#include <QDebug>
#include <memory>
#include <functional>
#include <typeinfo>
#include <stdexcept>

namespace RCS {

/**
 * @brief 轻量级依赖注入容器
 * 
 * 提供服务注册、解析和生命周期管理功能
 */
class ServiceContainer : public QObject {
    Q_OBJECT
    
public:
    explicit ServiceContainer(QObject* parent = nullptr);
    virtual ~ServiceContainer();
    
    /**
     * @brief 注册单例服务
     * @tparam T 服务类型
     * @param factory 服务工厂函数
     */
    template<typename T>
    void registerSingleton(std::function<std::shared_ptr<T>()> factory) {
        QString typeName = getTypeName<T>();
        
        if (m_services.contains(typeName)) {
            qWarning() << "服务已注册:" << typeName;
            return;
        }
        
        m_factories[typeName] = [factory]() -> std::shared_ptr<void> {
            return std::static_pointer_cast<void>(factory());
        };
        
        qDebug() << "注册单例服务:" << typeName;
    }
    
    /**
     * @brief 注册瞬态服务
     * @tparam T 服务类型
     * @param factory 服务工厂函数
     */
    template<typename T>
    void registerTransient(std::function<std::shared_ptr<T>()> factory) {
        QString typeName = getTypeName<T>();
        
        m_transientFactories[typeName] = [factory]() -> std::shared_ptr<void> {
            return std::static_pointer_cast<void>(factory());
        };
        
        qDebug() << "注册瞬态服务:" << typeName;
    }
    
    /**
     * @brief 注册服务实例
     * @tparam T 服务类型
     * @param instance 服务实例
     */
    template<typename T>
    void registerInstance(std::shared_ptr<T> instance) {
        QString typeName = getTypeName<T>();
        
        if (m_services.contains(typeName)) {
            qWarning() << "服务实例已注册:" << typeName;
            return;
        }
        
        m_services[typeName] = std::static_pointer_cast<void>(instance);
        qDebug() << "注册服务实例:" << typeName;
    }
    
    /**
     * @brief 注册服务实例（别名方法）
     * @tparam T 服务类型
     * @param instance 服务实例
     */
    template<typename T>
    void registerService(std::shared_ptr<T> instance) {
        registerInstance<T>(instance);
    }
    
    /**
     * @brief 获取服务实例
     * @tparam T 服务类型
     * @return 服务实例，如果不存在返回nullptr
     */
    template<typename T>
    std::shared_ptr<T> getService() {
        QString typeName = getTypeName<T>();
        
        // 检查是否已有实例
        auto it = m_services.find(typeName);
        if (it != m_services.end()) {
            return std::static_pointer_cast<T>(it.value());
        }
        
        // 检查是否有单例工厂
        auto factoryIt = m_factories.find(typeName);
        if (factoryIt != m_factories.end()) {
            auto instance = factoryIt.value()();
            m_services[typeName] = instance;
            qDebug() << "创建单例服务实例:" << typeName;
            
            // 自动注入通用依赖
            auto servicePtr = std::static_pointer_cast<T>(instance);
            injectCommonDependencies(servicePtr.get());
            
            return servicePtr;
        }
        
        // 检查是否有瞬态工厂
        auto transientIt = m_transientFactories.find(typeName);
        if (transientIt != m_transientFactories.end()) {
            auto instance = transientIt.value()();
            qDebug() << "创建瞬态服务实例:" << typeName;
            
            // 自动注入通用依赖
            auto servicePtr = std::static_pointer_cast<T>(instance);
            injectCommonDependencies(servicePtr.get());
            
            return servicePtr;
        }
        
        qWarning() << "未找到服务:" << typeName;
        return nullptr;
    }
    
    /**
     * @brief 手动触发依赖注入（用于已注册的实例）
     * @tparam T 服务类型
     */
    template<typename T>
    void injectDependencies(std::shared_ptr<T> service) {
        if (service) {
            injectCommonDependencies(service.get());
        }
    }
    
    /**
     * @brief 手动触发依赖注入（用于原始指针，如 QML 管理的对象）
     * @tparam T 服务类型
     */
    template<typename T>
    void injectDependencies(T* service) {
        if (service) {
            injectCommonDependencies(service);
        }
    }
    
    /**
     * @brief 检查服务是否已注册
     * @tparam T 服务类型
     * @return 如果已注册返回true，否则返回false
     */
    template<typename T>
    bool hasService() const {
        QString typeName = getTypeName<T>();
        return m_services.contains(typeName) || 
               m_factories.contains(typeName) || 
               m_transientFactories.contains(typeName);
    }
    
    /**
     * @brief 注销服务
     * @tparam T 服务类型
     */
    template<typename T>
    void unregisterService() {
        QString typeName = getTypeName<T>();
        
        m_services.remove(typeName);
        m_factories.remove(typeName);
        m_transientFactories.remove(typeName);
        
        qDebug() << "注销服务:" << typeName;
    }
    
    /**
     * @brief 清除所有服务
     */
    void clear();
    
    /**
     * @brief 获取已注册服务数量
     * @return 服务数量
     */
    int getServiceCount() const;
    
    /**
     * @brief 获取所有已注册的服务名称
     * @return 服务名称列表
     */
    QStringList getRegisteredServices() const;

signals:
    /**
     * @brief 服务注册信号
     * @param serviceName 服务名称
     */
    void serviceRegistered(const QString& serviceName);
    
    /**
     * @brief 服务创建信号
     * @param serviceName 服务名称
     */
    void serviceCreated(const QString& serviceName);
    
    /**
     * @brief 服务注销信号
     * @param serviceName 服务名称
     */
    void serviceUnregistered(const QString& serviceName);

private:
    // 服务实例存储
    QMap<QString, std::shared_ptr<void>> m_services;
    
    // 单例服务工厂
    QMap<QString, std::function<std::shared_ptr<void>()>> m_factories;
    
    // 瞬态服务工厂
    QMap<QString, std::function<std::shared_ptr<void>()>> m_transientFactories;
    
    /**
     * @brief 获取类型名称
     * @tparam T 类型
     * @return 类型名称字符串
     */
    template<typename T>
    QString getTypeName() const {
        return QString::fromStdString(typeid(T).name());
    }
    
    /**
     * @brief 自动注入通用依赖
     * @tparam T 服务类型
     * @param service 服务指针
     */
    template<typename T>
    void injectCommonDependencies(T* service);
};

} // namespace RCS

// 包含模板实现
#include "ServiceContainer_impl.h"
