#pragma once

#include <QObject>
#include <memory>
#include "container/ServiceContainer.h"
#include "../common/interfaces/IEvent.h"


namespace RCS {

// 前向声明
class EventBus;

/**
 * @brief 核心架构管理器
 * 
 * 负责初始化和管理所有核心架构组件
 */
class CoreArchitecture : public QObject {
    Q_OBJECT
    
public:
    explicit CoreArchitecture(QObject* parent = nullptr);
    virtual ~CoreArchitecture();
    
    /**
     * @brief 初始化核心架构
     * @return 初始化是否成功
     */
    bool initialize();
    
    /**
     * @brief 关闭核心架构
     */
    void shutdown();
    
    /**
     * @brief 获取服务容器
     * @return 服务容器实例
     */
    ServiceContainer* getServiceContainer() { return &m_container; }
    
    /**
     * @brief 获取事件总线
     * @return 事件总线实例
     */
    std::shared_ptr<IEventBus> getEventBus() const { return m_eventBus; }

    
    /**
     * @brief 检查是否已初始化
     * @return 如果已初始化返回true
     */
    bool isInitialized() const { return m_isInitialized; }
    
    /**
     * @brief 运行架构自检
     * @return 自检是否通过
     */
    bool runSelfTest();

signals:
    /**
     * @brief 架构初始化完成信号
     */
    void initialized();
    
    /**
     * @brief 架构关闭信号
     */
    void shutdownSignal();
    
    /**
     * @brief 架构错误信号
     * @param error 错误信息
     */
    void error(const QString& error);

private:
    // 服务容器
    ServiceContainer m_container;
    
    // 核心组件
    std::shared_ptr<IEventBus> m_eventBus;
    
    // 状态
    bool m_isInitialized = false;
    
    /**
     * @brief 创建核心组件
     */
    void createCoreComponents();
    
    /**
     * @brief 配置组件依赖
     */
    void configureComponentDependencies();
    
    /**
     * @brief 注册核心服务
     */
    void registerCoreServices();
    
    /**
     * @brief 测试事件总线
     * @return 测试是否通过
     */
    bool testEventBus();

};

} // namespace RCS
