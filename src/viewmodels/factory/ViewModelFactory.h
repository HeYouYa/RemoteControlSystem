#ifndef VIEWMODELFACTORY_H
#define VIEWMODELFACTORY_H

#include <QObject>
#include <QQmlApplicationEngine>
#include "../../common/types/UserTypes.h"

namespace RCS {

class ServiceContainer;
class OperationViewModel;
class UserManagementViewModel;
class LogViewModel;
class SystemStateViewModel;

// 通信 ViewModel 前向声明
class CommunicationStatusViewModel;
class ConnectionManagerViewModel;
class SerialPortsViewModel;
class UdpConnectionsViewModel;

// 设备 ViewModel 前向声明
class DeviceStatusViewModel;
class MotorsViewModel;
class CylindersViewModel;
class CamerasViewModel;
class JoysticksViewModel;

// 配置 ViewModel 前向声明
class DeviceConfigViewModel;

// 操作 ViewModel 前向声明
class ManualModeViewModel;
class AutoModeViewModel;

// 3D ViewModel 前向声明
class ThreeDViewModel;

/**
 * @brief ViewModel 工厂类
 * 
 * 职责：
 * 1. 根据用户角色创建对应的 ViewModels
 * 2. 为 ViewModels 注入依赖
 * 3. 将 ViewModels 注册到 QML 上下文
 * 4. 管理 ViewModels 的生命周期
 */
class ViewModelFactory : public QObject
{
    Q_OBJECT
    
public:
    /**
     * @brief 构造函数
     * @param container 服务容器（用于依赖注入）
     * @param parent 父对象
     */
    explicit ViewModelFactory(ServiceContainer* container, QObject* parent = nullptr);
    
    /**
     * @brief 析构函数
     */
    ~ViewModelFactory();
    
    /**
     * @brief 为指定角色创建 ViewModels
     * @param role 用户角色
     * @param engine QML 引擎
     * @return 是否成功
     */
    bool createViewModelsForRole(UserRole role, QQmlApplicationEngine* engine);
    
    /**
     * @brief 清理所有 ViewModels
     */
    void cleanupViewModels();
    
signals:
    /**
     * @brief ViewModels 创建完成信号
     * @param role 用户角色
     */
    void viewModelsCreated(UserRole role);
    
    /**
     * @brief ViewModels 创建失败信号
     * @param role 用户角色
     * @param error 错误信息
     */
    void viewModelsCreationFailed(UserRole role, const QString& error);
    
private:
    /**
     * @brief 创建开发人员 ViewModels
     * @param engine QML 引擎
     * @return 是否成功
     */
    bool createDeveloperViewModels(QQmlApplicationEngine* engine);
    
    /**
     * @brief 创建操作人员 ViewModels
     * @param engine QML 引擎
     * @return 是否成功
     */
    bool createOperatorViewModels(QQmlApplicationEngine* engine);
    
    /**
     * @brief 创建观察者 ViewModels
     * @param engine QML 引擎
     * @return 是否成功
     */
    bool createObserverViewModels(QQmlApplicationEngine* engine);
    
    /**
     * @brief 创建 OperationViewModel
     * @param engine QML 引擎
     * @return ViewModel 实例
     */
    OperationViewModel* createOperationViewModel(QQmlApplicationEngine* engine);
    
    /**
     * @brief 创建 UserManagementViewModel
     * @param engine QML 引擎
     * @return ViewModel 实例
     */
    UserManagementViewModel* createUserManagementViewModel(QQmlApplicationEngine* engine);
    
    /**
     * @brief 创建 LogViewModel
     * @param engine QML 引擎
     * @return ViewModel 实例
     */
    LogViewModel* createLogViewModel(QQmlApplicationEngine* engine);
    
    /**
     * @brief 创建 SystemStateViewModel
     * @param engine QML 引擎
     * @return ViewModel 实例
     */
    SystemStateViewModel* createSystemStateViewModel(QQmlApplicationEngine* engine);
    
    /**
     * @brief 创建 CommunicationStatusViewModel
     * @param engine QML 引擎
     * @return ViewModel 实例
     */
    CommunicationStatusViewModel* createCommunicationStatusViewModel(QQmlApplicationEngine* engine);
    
    /**
     * @brief 创建 ConnectionManagerViewModel（仅开发人员）
     * @param engine QML 引擎
     * @return ViewModel 实例
     */
    ConnectionManagerViewModel* createConnectionManagerViewModel(QQmlApplicationEngine* engine);
    
    /**
     * @brief 创建 SerialPortsViewModel（仅开发人员）
     * @param engine QML 引擎
     * @return ViewModel 实例
     */
    SerialPortsViewModel* createSerialPortsViewModel(QQmlApplicationEngine* engine);
    
    /**
     * @brief 创建 UdpConnectionsViewModel（仅开发人员）
     * @param engine QML 引擎
     * @return ViewModel 实例
     */
    UdpConnectionsViewModel* createUdpConnectionsViewModel(QQmlApplicationEngine* engine);
    
    /**
     * @brief 创建 DeviceStatusViewModel
     * @param engine QML 引擎
     * @return ViewModel 实例
     */
    DeviceStatusViewModel* createDeviceStatusViewModel(QQmlApplicationEngine* engine);
    
    /**
     * @brief 创建 MotorsViewModel
     * @param engine QML 引擎
     * @return ViewModel 实例
     */
    MotorsViewModel* createMotorsViewModel(QQmlApplicationEngine* engine);
    
    /**
     * @brief 创建 CylindersViewModel
     * @param engine QML 引擎
     * @return ViewModel 实例
     */
    CylindersViewModel* createCylindersViewModel(QQmlApplicationEngine* engine);
    
    /**
     * @brief 创建 CamerasViewModel
     * @param engine QML 引擎
     * @return ViewModel 实例
     */
    CamerasViewModel* createCamerasViewModel(QQmlApplicationEngine* engine);
    
    /**
     * @brief 创建 JoysticksViewModel
     * @param engine QML 引擎
     * @return ViewModel 实例
     */
    JoysticksViewModel* createJoysticksViewModel(QQmlApplicationEngine* engine);
    
    /**
     * @brief 创建 DeviceConfigViewModel
     * @param engine QML 引擎
     * @return ViewModel 实例
     */
    DeviceConfigViewModel* createDeviceConfigViewModel(QQmlApplicationEngine* engine);
    
    /**
     * @brief 创建 ManualModeViewModel
     * @param engine QML 引擎
     * @return ViewModel 实例
     * @note Requirements 6.2, 6.3, 6.4: 注入 MotorsViewModel, CylindersViewModel, JoysticksViewModel
     */
    ManualModeViewModel* createManualModeViewModel(QQmlApplicationEngine* engine);
    
    /**
     * @brief 创建 AutoModeViewModel
     * @param engine QML 引擎
     * @return ViewModel 实例
     * @note 注入 MotorsViewModel, CylindersViewModel
     */
    AutoModeViewModel* createAutoModeViewModel(QQmlApplicationEngine* engine);
    
    /**
     * @brief 创建 ThreeDViewModel
     * @param engine QML 引擎
     * @return ViewModel 实例
     * @note Requirements 4.1, 4.2, 4.3: 注入 MotorService, CylinderService
     */
    ThreeDViewModel* createThreeDViewModel(QQmlApplicationEngine* engine);
    
    /**
     * @brief 为 ViewModel 注入依赖
     * @param viewModel ViewModel 实例
     */
    void injectDependencies(QObject* viewModel);
    
    /**
     * @brief 将 ViewModel 注册到 QML 上下文
     * @param engine QML 引擎
     * @param name 上下文属性名称
     * @param viewModel ViewModel 实例
     */
    void registerToQmlContext(QQmlApplicationEngine* engine, const QString& name, QObject* viewModel);
    
    /**
     * @brief 跟踪 ViewModel（用于生命周期管理）
     * @param viewModel ViewModel 实例
     */
    void trackViewModel(QObject* viewModel);
    
private:
    ServiceContainer* m_container;           ///< 服务容器
    QQmlApplicationEngine* m_engine;         ///< QML 引擎
    QList<QObject*> m_createdViewModels;     ///< 已创建的 ViewModels 列表
    
    // 缓存设备 ViewModels 用于 ManualModeViewModel 依赖注入
    MotorsViewModel* m_motorsViewModel = nullptr;
    CylindersViewModel* m_cylindersViewModel = nullptr;
    JoysticksViewModel* m_joysticksViewModel = nullptr;
    
    // 缓存 ThreeDViewModel 用于生命周期管理
    ThreeDViewModel* m_threeDViewModel = nullptr;
};

} // namespace RCS

#endif // VIEWMODELFACTORY_H
