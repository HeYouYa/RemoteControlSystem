#pragma once

#include <QObject>
#include <QMap>
#include <QString>
#include <QStringList>
#include <memory>
#include "../../common/types/CoreTypes.h"
#include "../../common/types/UserTypes.h"

namespace RCS {

// 前向声明
class ServiceContainer;
class PermissionManager;
class ConfigurationManager;
class BaseService;
class CommunicationService;
class MotorService;
class CylinderService;
class CameraService;
class JoystickService;
class AITrackingService;

/**
 * @brief 服务生命周期状态
 */
enum class ServiceLifecycleState {
    NotCreated,      // 未创建
    Created,         // 已创建但未初始化
    Initialized,     // 已初始化但未启动
    Running,         // 运行中
    Paused,          // 暂停
    Stopped,         // 已停止
    Error            // 错误状态
};

/**
 * @brief 服务信息
 */
struct ServiceInfo {
    std::shared_ptr<BaseService> service;    // 服务实例
    ServiceLifecycleState state;             // 当前状态
    bool requiresPermission;                 // 是否需要权限
    UserRole minimumRole;                    // 最低角色要求
    Permissions requiredPermissions;         // 所需权限
    QString configKey;                       // 配置键名
    QStringList dependencies;                // 依赖的其他服务
    QString errorMessage;                    // 错误信息
    
    ServiceInfo()
        : state(ServiceLifecycleState::NotCreated)
        , requiresPermission(false)
        , minimumRole(UserRole::Operator)
        , requiredPermissions(Permission::None)
    {}
};

/**
 * @brief 服务生命周期管理器
 * 
 * 职责：
 * 1. 管理业务服务的创建、初始化、启动、停止
 * 2. 根据用户权限决定启动哪些服务
 * 3. 加载服务相关的配置
 * 4. 处理服务依赖关系
 */
class ServiceLifecycleManager : public QObject {
    Q_OBJECT
    
public:
    explicit ServiceLifecycleManager(
        ServiceContainer* container,
        PermissionManager* permissionManager,
        QObject* parent = nullptr
    );
    
    ~ServiceLifecycleManager();
    
    /**
     * @brief 注册业务服务定义（不创建实例）
     */
    void registerBusinessServiceDefinitions();
    
    /**
     * @brief 根据用户角色和权限启动业务服务
     * @param role 用户角色
     * @param permissions 用户权限
     * @return 是否成功启动所有服务
     */
    bool startBusinessServices(UserRole role, Permissions permissions);
    
    /**
     * @brief 停止所有业务服务
     */
    void stopBusinessServices();
    
    /**
     * @brief 停止指定服务
     * @param serviceName 服务名称
     */
    void stopService(const QString& serviceName);
    
    /**
     * @brief 获取服务状态
     * @param serviceName 服务名称
     * @return 服务状态
     */
    ServiceLifecycleState getServiceState(const QString& serviceName) const;
    
    /**
     * @brief 检查服务是否正在运行
     * @param serviceName 服务名称
     * @return 是否正在运行
     */
    bool isServiceRunning(const QString& serviceName) const;
    
    /**
     * @brief 获取所有正在运行的服务列表
     * @return 服务名称列表
     */
    QStringList getRunningServices() const;
    
    /**
     * @brief 获取服务错误信息
     * @param serviceName 服务名称
     * @return 错误信息
     */
    QString getServiceError(const QString& serviceName) const;
    
signals:
    /**
     * @brief 服务启动成功
     */
    void serviceStarted(const QString& serviceName);
    
    /**
     * @brief 服务停止
     */
    void serviceStopped(const QString& serviceName);
    
    /**
     * @brief 服务错误
     */
    void serviceError(const QString& serviceName, const QString& error);
    
    /**
     * @brief 所有服务启动完成
     */
    void allServicesStarted();
    
    /**
     * @brief 服务启动进度
     * @param current 当前进度
     * @param total 总数
     * @param serviceName 当前服务名称
     */
    void startupProgress(int current, int total, const QString& serviceName);
    
private:
    ServiceContainer* m_container;
    PermissionManager* m_permissionManager;
    ConfigurationManager* m_configManager;
    
    // 服务定义（服务名 -> 服务信息）
    QMap<QString, ServiceInfo> m_serviceDefinitions;
    
    // 已创建的服务实例（服务名 -> 服务实例）
    QMap<QString, std::shared_ptr<BaseService>> m_runningServices;
    
    /**
     * @brief 检查服务权限
     * @param info 服务信息
     * @param role 用户角色
     * @param permissions 用户权限
     * @return 是否有权限
     */
    bool checkServicePermission(
        const ServiceInfo& info,
        UserRole role,
        Permissions permissions
    ) const;
    
    /**
     * @brief 加载服务配置
     * @param serviceName 服务名称
     * @param configKey 配置键名
     * @return 是否成功
     */
    bool loadServiceConfiguration(
        const QString& serviceName,
        const QString& configKey
    );
    
    /**
     * @brief 创建服务实例
     * @param serviceName 服务名称
     * @return 服务实例
     */
    std::shared_ptr<BaseService> createServiceInstance(const QString& serviceName);
    
    /**
     * @brief 解析服务依赖顺序
     * @param serviceNames 要启动的服务名称列表
     * @return 按依赖顺序排列的服务名称列表
     */
    QStringList resolveDependencyOrder(const QStringList& serviceNames);
    
    /**
     * @brief 启动单个服务
     * @param serviceName 服务名称
     * @param info 服务信息
     * @return 是否成功
     */
    bool startSingleService(const QString& serviceName, ServiceInfo& info);
    
    /**
     * @brief 停止单个服务
     * @param serviceName 服务名称
     */
    void stopSingleService(const QString& serviceName);
    
    /**
     * @brief 注册服务定义
     * @param serviceName 服务名称
     * @param minimumRole 最低角色
     * @param requiredPermissions 所需权限
     * @param configKey 配置键名
     * @param dependencies 依赖列表
     */
    void registerServiceDefinition(
        const QString& serviceName,
        UserRole minimumRole,
        Permissions requiredPermissions,
        const QString& configKey,
        const QStringList& dependencies = QStringList()
    );
};

} // namespace RCS

