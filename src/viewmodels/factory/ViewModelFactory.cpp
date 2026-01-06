#include "ViewModelFactory.h"
#include "../../core/container/ServiceContainer.h"
#include "../OperationViewModel.h"
#include "../UserManagementViewModel.h"
#include "../LogViewModel.h"
#include "../SystemStateViewModel.h"
// 通信 ViewModel
#include "../communication/CommunicationStatusViewModel.h"
#include "../communication/ConnectionManagerViewModel.h"
#include "../communication/SerialPortsViewModel.h"
#include "../communication/UdpConnectionsViewModel.h"
// 设备 ViewModel
#include "../devices/DeviceStatusViewModel.h"
#include "../devices/MotorsViewModel.h"
#include "../devices/CylindersViewModel.h"
#include "../devices/CamerasViewModel.h"
#include "../devices/JoysticksViewModel.h"
// 配置 ViewModel
#include "../configuration/DeviceConfigViewModel.h"
// 操作 ViewModel
#include "../operation/ManualModeViewModel.h"
#include "../operation/AutoModeViewModel.h"
// 3D ViewModel
#include "../ThreeDViewModel.h"
// 服务（ServiceContainer模板实例化需要完整类型定义）
#include "../../services/communication/CommunicationService.h"
#include "../../services/device/MotorService.h"
#include "../../services/device/CylinderService.h"
#include "../../services/device/CameraService.h"
#include "../../services/input/JoystickService.h"
#include "../../services/user/UserService.h"
#include "../../application/security/PermissionManager.h"
#include "../../application/log/LogManager.h"
#include "../../application/config/ConfigurationManager.h"
#include "../../application/error/ErrorManager.h"
#include "../../core/event/EventBus.h"
#include "../../common/interfaces/IEvent.h"
// Repository（ServiceContainer自动注入需要完整类型定义）
#include "../../infrastructure/database/UserRepository.h"
#include <QQmlContext>
#include <QLoggingCategory>

Q_LOGGING_CATEGORY(viewModelFactoryLog, "RCS.ViewModelFactory")

namespace RCS {

ViewModelFactory::ViewModelFactory(ServiceContainer* container, QObject* parent)
    : QObject(parent)
    , m_container(container)
    , m_engine(nullptr)
{
    qCInfo(viewModelFactoryLog) << "创建 ViewModel 工厂";
}

ViewModelFactory::~ViewModelFactory() {
    cleanupViewModels();
}

bool ViewModelFactory::createViewModelsForRole(UserRole role, QQmlApplicationEngine* engine) {
    qCInfo(viewModelFactoryLog) << "========== 为角色创建 ViewModels ==========";
    qCInfo(viewModelFactoryLog) << "用户角色:" << static_cast<int>(role);
    
    m_engine = engine;
    bool success = false;
    
    switch (role) {
        case UserRole::Developer:
            success = createDeveloperViewModels(engine);
            break;
            
        case UserRole::Operator:
            success = createOperatorViewModels(engine);
            break;
            
        case UserRole::Engineer:
            success = createObserverViewModels(engine);
            break;
            
        default:
            qCWarning(viewModelFactoryLog) << "未知的用户角色:" << static_cast<int>(role);
            emit viewModelsCreationFailed(role, "未知的用户角色");
            return false;
    }
    
    if (success) {
        qCInfo(viewModelFactoryLog) << "✓ ViewModels 创建成功，共" << m_createdViewModels.size() << "个";
        emit viewModelsCreated(role);
    } else {
        qCWarning(viewModelFactoryLog) << "✗ ViewModels 创建失败";
        emit viewModelsCreationFailed(role, "创建 ViewModels 失败");
    }
    
    return success;
}

bool ViewModelFactory::createDeveloperViewModels(QQmlApplicationEngine* engine) {
    qCInfo(viewModelFactoryLog) << "创建开发人员 ViewModels";
    
    try {
        // 先创建基础 ViewModels
        auto userMgmtViewModel = createUserManagementViewModel(engine);
        if (!userMgmtViewModel) {
            qCCritical(viewModelFactoryLog) << "创建 UserManagementViewModel 失败";
            return false;
        }
        
        auto logViewModel = createLogViewModel(engine);
        if (!logViewModel) {
            qCCritical(viewModelFactoryLog) << "创建 LogViewModel 失败";
            return false;
        }
        
        auto systemStateViewModel = createSystemStateViewModel(engine);
        if (!systemStateViewModel) {
            qCCritical(viewModelFactoryLog) << "创建 SystemStateViewModel 失败";
            return false;
        }
        
        // 创建通信 ViewModels（开发人员拥有所有通信功能）
        auto commStatusViewModel = createCommunicationStatusViewModel(engine);
        if (!commStatusViewModel) {
            qCCritical(viewModelFactoryLog) << "创建 CommunicationStatusViewModel 失败";
            return false;
        }
        
        auto connManagerViewModel = createConnectionManagerViewModel(engine);
        if (!connManagerViewModel) {
            qCCritical(viewModelFactoryLog) << "创建 ConnectionManagerViewModel 失败";
            return false;
        }
        
        auto serialPortsViewModel = createSerialPortsViewModel(engine);
        if (!serialPortsViewModel) {
            qCCritical(viewModelFactoryLog) << "创建 SerialPortsViewModel 失败";
            return false;
        }
        
        auto udpConnViewModel = createUdpConnectionsViewModel(engine);
        if (!udpConnViewModel) {
            qCCritical(viewModelFactoryLog) << "创建 UdpConnectionsViewModel 失败";
            return false;
        }
        
        // 创建设备状态 ViewModel
        auto deviceStatusViewModel = createDeviceStatusViewModel(engine);
        if (!deviceStatusViewModel) {
            qCCritical(viewModelFactoryLog) << "创建 DeviceStatusViewModel 失败";
            return false;
        }
        
        // 创建设备 ViewModels
        auto motorsViewModel = createMotorsViewModel(engine);
        if (!motorsViewModel) {
            qCCritical(viewModelFactoryLog) << "创建 MotorsViewModel 失败";
            return false;
        }
        
        auto cylindersViewModel = createCylindersViewModel(engine);
        if (!cylindersViewModel) {
            qCCritical(viewModelFactoryLog) << "创建 CylindersViewModel 失败";
            return false;
        }
        
        auto camerasViewModel = createCamerasViewModel(engine);
        if (!camerasViewModel) {
            qCCritical(viewModelFactoryLog) << "创建 CamerasViewModel 失败";
            return false;
        }
        
        auto joysticksViewModel = createJoysticksViewModel(engine);
        if (!joysticksViewModel) {
            qCCritical(viewModelFactoryLog) << "创建 JoysticksViewModel 失败";
            return false;
        }
        
        // 创建配置 ViewModel
        auto deviceConfigViewModel = createDeviceConfigViewModel(engine);
        if (!deviceConfigViewModel) {
            qCCritical(viewModelFactoryLog) << "创建 DeviceConfigViewModel 失败";
            return false;
        }
        
        // 创建手动模式 ViewModel 
        // 注意：必须在设备 ViewModels 创建之后创建，以便注入依赖
        auto manualModeViewModel = createManualModeViewModel(engine);
        if (!manualModeViewModel) {
            qCCritical(viewModelFactoryLog) << "创建 ManualModeViewModel 失败";
            return false;
        }
        
        // 创建自动模式 ViewModel
        // 注意：必须在设备 ViewModels 创建之后创建，以便注入依赖
        auto autoModeViewModel = createAutoModeViewModel(engine);
        if (!autoModeViewModel) {
            qCCritical(viewModelFactoryLog) << "创建 AutoModeViewModel 失败";
            return false;
        }
        
        // 创建 3D ViewModel (Requirements 4.1, 4.2, 4.3)
        // 注意：需要 MotorService 和 CylinderService 依赖注入
        auto threeDViewModel = createThreeDViewModel(engine);
        if (!threeDViewModel) {
            qCCritical(viewModelFactoryLog) << "创建 ThreeDViewModel 失败";
            return false;
        }
        
        qCInfo(viewModelFactoryLog) << "✓ 开发人员 ViewModels 创建完成";
        return true;
        
    } catch (const std::exception& e) {
        qCCritical(viewModelFactoryLog) << "创建开发人员 ViewModels 异常:" << e.what();
        return false;
    }
}

bool ViewModelFactory::createOperatorViewModels(QQmlApplicationEngine* engine) {
    qCInfo(viewModelFactoryLog) << "创建操作人员 ViewModels";
    
    try {
        auto operationViewModel = createOperationViewModel(engine);
        if (!operationViewModel) {
            qCCritical(viewModelFactoryLog) << "创建 OperationViewModel 失败";
            return false;
        }
        
        auto logViewModel = createLogViewModel(engine);
        if (!logViewModel) {
            qCCritical(viewModelFactoryLog) << "创建 LogViewModel 失败";
            return false;
        }
        
        auto systemStateViewModel = createSystemStateViewModel(engine);
        if (!systemStateViewModel) {
            qCCritical(viewModelFactoryLog) << "创建 SystemStateViewModel 失败";
            return false;
        }
        
        // 创建通信状态 ViewModel（操作人员只需要查看状态）
        auto commStatusViewModel = createCommunicationStatusViewModel(engine);
        if (!commStatusViewModel) {
            qCCritical(viewModelFactoryLog) << "创建 CommunicationStatusViewModel 失败";
            return false;
        }
        
        // 创建串口 ViewModel（设置界面需要）
        auto serialPortsViewModel = createSerialPortsViewModel(engine);
        if (!serialPortsViewModel) {
            qCCritical(viewModelFactoryLog) << "创建 SerialPortsViewModel 失败";
            return false;
        }
        
        // 创建设备状态 ViewModel
        auto deviceStatusViewModel = createDeviceStatusViewModel(engine);
        if (!deviceStatusViewModel) {
            qCCritical(viewModelFactoryLog) << "创建 DeviceStatusViewModel 失败";
            return false;
        }
        
        // 创建设备 ViewModels
        auto motorsViewModel = createMotorsViewModel(engine);
        if (!motorsViewModel) {
            qCCritical(viewModelFactoryLog) << "创建 MotorsViewModel 失败";
            return false;
        }
        
        auto cylindersViewModel = createCylindersViewModel(engine);
        if (!cylindersViewModel) {
            qCCritical(viewModelFactoryLog) << "创建 CylindersViewModel 失败";
            return false;
        }
        
        auto camerasViewModel = createCamerasViewModel(engine);
        if (!camerasViewModel) {
            qCCritical(viewModelFactoryLog) << "创建 CamerasViewModel 失败";
            return false;
        }
        
        auto joysticksViewModel = createJoysticksViewModel(engine);
        if (!joysticksViewModel) {
            qCCritical(viewModelFactoryLog) << "创建 JoysticksViewModel 失败";
            return false;
        }
        
        // 创建配置 ViewModel
        auto deviceConfigViewModel = createDeviceConfigViewModel(engine);
        if (!deviceConfigViewModel) {
            qCCritical(viewModelFactoryLog) << "创建 DeviceConfigViewModel 失败";
            return false;
        }
        
        // 创建手动模式 ViewModel (Requirements 6.2, 6.3, 6.4)
        // 注意：必须在设备 ViewModels 创建之后创建，以便注入依赖
        auto manualModeViewModel = createManualModeViewModel(engine);
        if (!manualModeViewModel) {
            qCCritical(viewModelFactoryLog) << "创建 ManualModeViewModel 失败";
            return false;
        }
        
        // 创建自动模式 ViewModel
        // 注意：必须在设备 ViewModels 创建之后创建，以便注入依赖
        auto autoModeViewModel = createAutoModeViewModel(engine);
        if (!autoModeViewModel) {
            qCCritical(viewModelFactoryLog) << "创建 AutoModeViewModel 失败";
            return false;
        }
        
        // 创建 3D ViewModel（用于操作界面的3D模型状态同步）
        auto threeDViewModel = createThreeDViewModel(engine);
        if (!threeDViewModel) {
            qCCritical(viewModelFactoryLog) << "创建 ThreeDViewModel 失败";
            return false;
        }
        
        qCInfo(viewModelFactoryLog) << "✓ 操作人员 ViewModels 创建完成";
        return true;
        
    } catch (const std::exception& e) {
        qCCritical(viewModelFactoryLog) << "创建操作人员 ViewModels 异常:" << e.what();
        return false;
    }
}

bool ViewModelFactory::createObserverViewModels(QQmlApplicationEngine* engine) {
    qCInfo(viewModelFactoryLog) << "创建观察者/工程师 ViewModels";
    
    try {
        auto logViewModel = createLogViewModel(engine);
        if (!logViewModel) {
            qCCritical(viewModelFactoryLog) << "创建 LogViewModel 失败";
            return false;
        }
        
        auto systemStateViewModel = createSystemStateViewModel(engine);
        if (!systemStateViewModel) {
            qCCritical(viewModelFactoryLog) << "创建 SystemStateViewModel 失败";
            return false;
        }
        
        // 创建通信状态 ViewModel
        auto commStatusViewModel = createCommunicationStatusViewModel(engine);
        if (!commStatusViewModel) {
            qCCritical(viewModelFactoryLog) << "创建 CommunicationStatusViewModel 失败";
            return false;
        }
        
        // 创建串口 ViewModel（设置界面需要）
        auto serialPortsViewModel = createSerialPortsViewModel(engine);
        if (!serialPortsViewModel) {
            qCCritical(viewModelFactoryLog) << "创建 SerialPortsViewModel 失败";
            return false;
        }
        
        // 创建设备状态 ViewModel
        auto deviceStatusViewModel = createDeviceStatusViewModel(engine);
        if (!deviceStatusViewModel) {
            qCCritical(viewModelFactoryLog) << "创建 DeviceStatusViewModel 失败";
            return false;
        }
        
        // 创建设备 ViewModels
        auto motorsViewModel = createMotorsViewModel(engine);
        if (!motorsViewModel) {
            qCCritical(viewModelFactoryLog) << "创建 MotorsViewModel 失败";
            return false;
        }
        
        auto cylindersViewModel = createCylindersViewModel(engine);
        if (!cylindersViewModel) {
            qCCritical(viewModelFactoryLog) << "创建 CylindersViewModel 失败";
            return false;
        }
        
        auto camerasViewModel = createCamerasViewModel(engine);
        if (!camerasViewModel) {
            qCCritical(viewModelFactoryLog) << "创建 CamerasViewModel 失败";
            return false;
        }
        
        auto joysticksViewModel = createJoysticksViewModel(engine);
        if (!joysticksViewModel) {
            qCCritical(viewModelFactoryLog) << "创建 JoysticksViewModel 失败";
            return false;
        }
        
        // 创建配置 ViewModel
        auto deviceConfigViewModel = createDeviceConfigViewModel(engine);
        if (!deviceConfigViewModel) {
            qCCritical(viewModelFactoryLog) << "创建 DeviceConfigViewModel 失败";
            return false;
        }
        
        qCInfo(viewModelFactoryLog) << "✓ 观察者/工程师 ViewModels 创建完成";
        return true;
        
    } catch (const std::exception& e) {
        qCCritical(viewModelFactoryLog) << "创建观察者/工程师 ViewModels 异常:" << e.what();
        return false;
    }
}

OperationViewModel* ViewModelFactory::createOperationViewModel(QQmlApplicationEngine* engine) {
    qCInfo(viewModelFactoryLog) << "创建 OperationViewModel";
    
    auto viewModel = new OperationViewModel(this);
    injectDependencies(viewModel);
    registerToQmlContext(engine, "operationViewModel", viewModel);
    trackViewModel(viewModel);
    
    qCInfo(viewModelFactoryLog) << "✓ OperationViewModel 创建完成";
    return viewModel;
}

UserManagementViewModel* ViewModelFactory::createUserManagementViewModel(QQmlApplicationEngine* engine) {
    qCInfo(viewModelFactoryLog) << "创建 UserManagementViewModel";
    
    auto viewModel = new UserManagementViewModel(this);
    
    // 显式注入 UserService 和 PermissionManager
    if (m_container) {
        auto userService = m_container->getService<UserService>();
        if (userService) {
            viewModel->setUserService(userService.get());
            qCInfo(viewModelFactoryLog) << "  ✓ 注入 UserService";
        } else {
            qCWarning(viewModelFactoryLog) << "  ✗ UserService 未找到";
        }
        
        auto permissionManager = m_container->getService<PermissionManager>();
        if (permissionManager) {
            viewModel->setPermissionManager(permissionManager.get());
            qCInfo(viewModelFactoryLog) << "  ✓ 注入 PermissionManager";
        } else {
            qCWarning(viewModelFactoryLog) << "  ✗ PermissionManager 未找到";
        }
    }
    
    injectDependencies(viewModel);
    registerToQmlContext(engine, "userManagementViewModel", viewModel);
    trackViewModel(viewModel);
    
    qCInfo(viewModelFactoryLog) << "✓ UserManagementViewModel 创建完成";
    return viewModel;
}

LogViewModel* ViewModelFactory::createLogViewModel(QQmlApplicationEngine* engine) {
    qCInfo(viewModelFactoryLog) << "创建 LogViewModel";
    
    auto viewModel = new LogViewModel(this);
    injectDependencies(viewModel);
    registerToQmlContext(engine, "logViewModel", viewModel);
    trackViewModel(viewModel);
    
    qCInfo(viewModelFactoryLog) << "✓ LogViewModel 创建完成";
    return viewModel;
}

SystemStateViewModel* ViewModelFactory::createSystemStateViewModel(QQmlApplicationEngine* engine) {
    qCInfo(viewModelFactoryLog) << "创建 SystemStateViewModel";
    
    auto viewModel = new SystemStateViewModel(this);
    injectDependencies(viewModel);
    registerToQmlContext(engine, "systemStateViewModel", viewModel);
    trackViewModel(viewModel);
    
    qCInfo(viewModelFactoryLog) << "✓ SystemStateViewModel 创建完成";
    return viewModel;
}

CommunicationStatusViewModel* ViewModelFactory::createCommunicationStatusViewModel(QQmlApplicationEngine* engine) {
    qCInfo(viewModelFactoryLog) << "创建 CommunicationStatusViewModel";
    
    auto viewModel = new CommunicationStatusViewModel(this);
    
    // 显式注入 CommunicationService（因为通用注入使用 QObject* 无法检测到 setter）
    if (m_container) {
        auto commService = m_container->getService<CommunicationService>();
        if (commService) {
            viewModel->setCommunicationService(commService.get());
            qCInfo(viewModelFactoryLog) << "  ✓ 注入 CommunicationService";
        } else {
            qCWarning(viewModelFactoryLog) << "  ✗ CommunicationService 未找到";
        }
    }
    
    injectDependencies(viewModel);
    registerToQmlContext(engine, "communicationStatusViewModel", viewModel);
    trackViewModel(viewModel);
    
    qCInfo(viewModelFactoryLog) << "✓ CommunicationStatusViewModel 创建完成";
    return viewModel;
}

ConnectionManagerViewModel* ViewModelFactory::createConnectionManagerViewModel(QQmlApplicationEngine* engine) {
    qCInfo(viewModelFactoryLog) << "创建 ConnectionManagerViewModel";
    
    auto viewModel = new ConnectionManagerViewModel(this);
    
    // 显式注入 CommunicationService
    if (m_container) {
        auto commService = m_container->getService<CommunicationService>();
        if (commService) {
            viewModel->setCommunicationService(commService.get());
            qCInfo(viewModelFactoryLog) << "  ✓ 注入 CommunicationService";
        } else {
            qCWarning(viewModelFactoryLog) << "  ✗ CommunicationService 未找到";
        }
    }
    
    injectDependencies(viewModel);
    registerToQmlContext(engine, "connectionManagerViewModel", viewModel);
    trackViewModel(viewModel);
    
    qCInfo(viewModelFactoryLog) << "✓ ConnectionManagerViewModel 创建完成";
    return viewModel;
}

SerialPortsViewModel* ViewModelFactory::createSerialPortsViewModel(QQmlApplicationEngine* engine) {
    qCInfo(viewModelFactoryLog) << "创建 SerialPortsViewModel";
    
    auto viewModel = new SerialPortsViewModel(SerialPortsViewModel::DEFAULT_MAX_CONNECTIONS, this);
    
    // 显式注入 CommunicationService
    if (m_container) {
        auto commService = m_container->getService<CommunicationService>();
        if (commService) {
            viewModel->setCommunicationService(commService.get());
            qCInfo(viewModelFactoryLog) << "  ✓ 注入 CommunicationService";
        } else {
            qCWarning(viewModelFactoryLog) << "  ✗ CommunicationService 未找到";
        }
    }
    
    injectDependencies(viewModel);
    registerToQmlContext(engine, "serialPortsViewModel", viewModel);
    trackViewModel(viewModel);
    
    // 初始化 ViewModel
    viewModel->initialize();
    
    qCInfo(viewModelFactoryLog) << "✓ SerialPortsViewModel 创建完成";
    return viewModel;
}

UdpConnectionsViewModel* ViewModelFactory::createUdpConnectionsViewModel(QQmlApplicationEngine* engine) {
    qCInfo(viewModelFactoryLog) << "创建 UdpConnectionsViewModel";
    
    auto viewModel = new UdpConnectionsViewModel(UdpConnectionsViewModel::DEFAULT_MAX_CONNECTIONS, this);
    
    // 显式注入 CommunicationService
    if (m_container) {
        auto commService = m_container->getService<CommunicationService>();
        if (commService) {
            viewModel->setCommunicationService(commService.get());
            qCInfo(viewModelFactoryLog) << "  ✓ 注入 CommunicationService";
        } else {
            qCWarning(viewModelFactoryLog) << "  ✗ CommunicationService 未找到";
        }
    }
    
    injectDependencies(viewModel);
    registerToQmlContext(engine, "udpConnectionsViewModel", viewModel);
    trackViewModel(viewModel);
    
    // 初始化 ViewModel
    viewModel->initialize();
    
    qCInfo(viewModelFactoryLog) << "✓ UdpConnectionsViewModel 创建完成";
    return viewModel;
}

DeviceStatusViewModel* ViewModelFactory::createDeviceStatusViewModel(QQmlApplicationEngine* engine) {
    qCInfo(viewModelFactoryLog) << "创建 DeviceStatusViewModel";
    
    auto viewModel = new DeviceStatusViewModel(this);
    
    // 显式注入设备服务
    if (m_container) {
        auto motorService = m_container->getService<MotorService>();
        if (motorService) {
            viewModel->setMotorService(motorService.get());
            qCInfo(viewModelFactoryLog) << "  ✓ 注入 MotorService";
        } else {
            qCWarning(viewModelFactoryLog) << "  ✗ MotorService 未找到";
        }
        
        auto cylinderService = m_container->getService<CylinderService>();
        if (cylinderService) {
            viewModel->setCylinderService(cylinderService.get());
            qCInfo(viewModelFactoryLog) << "  ✓ 注入 CylinderService";
        } else {
            qCWarning(viewModelFactoryLog) << "  ✗ CylinderService 未找到";
        }
        
        auto cameraService = m_container->getService<CameraService>();
        if (cameraService) {
            viewModel->setCameraService(cameraService.get());
            qCInfo(viewModelFactoryLog) << "  ✓ 注入 CameraService";
        } else {
            qCWarning(viewModelFactoryLog) << "  ✗ CameraService 未找到";
        }
        
        auto joystickService = m_container->getService<JoystickService>();
        if (joystickService) {
            viewModel->setJoystickService(joystickService.get());
            qCInfo(viewModelFactoryLog) << "  ✓ 注入 JoystickService";
        } else {
            qCWarning(viewModelFactoryLog) << "  ✗ JoystickService 未找到";
        }
    }
    
    injectDependencies(viewModel);
    registerToQmlContext(engine, "deviceStatusViewModel", viewModel);
    trackViewModel(viewModel);
    
    // 初始化 ViewModel
    viewModel->initialize();
    
    qCInfo(viewModelFactoryLog) << "✓ DeviceStatusViewModel 创建完成";
    return viewModel;
}

MotorsViewModel* ViewModelFactory::createMotorsViewModel(QQmlApplicationEngine* engine) {
    qCInfo(viewModelFactoryLog) << "创建 MotorsViewModel";
    
    auto viewModel = new MotorsViewModel(this);
    
    // 显式注入 MotorService
    if (m_container) {
        auto motorService = m_container->getService<MotorService>();
        if (motorService) {
            viewModel->setMotorService(motorService.get());
            qCInfo(viewModelFactoryLog) << "  ✓ 注入 MotorService";
        } else {
            qCWarning(viewModelFactoryLog) << "  ✗ MotorService 未找到";
        }
    }
    
    injectDependencies(viewModel);
    registerToQmlContext(engine, "motorsViewModel", viewModel);
    trackViewModel(viewModel);
    
    // 初始化 ViewModel
    viewModel->initialize();
    
    // 缓存用于 ManualModeViewModel 依赖注入
    m_motorsViewModel = viewModel;
    
    qCInfo(viewModelFactoryLog) << "✓ MotorsViewModel 创建完成";
    return viewModel;
}

CylindersViewModel* ViewModelFactory::createCylindersViewModel(QQmlApplicationEngine* engine) {
    qCInfo(viewModelFactoryLog) << "创建 CylindersViewModel";
    
    auto viewModel = new CylindersViewModel(this);
    
    // 显式注入 CylinderService
    if (m_container) {
        auto cylinderService = m_container->getService<CylinderService>();
        if (cylinderService) {
            viewModel->setCylinderService(cylinderService.get());
            qCInfo(viewModelFactoryLog) << "  ✓ 注入 CylinderService";
        } else {
            qCWarning(viewModelFactoryLog) << "  ✗ CylinderService 未找到";
        }
    }
    
    injectDependencies(viewModel);
    registerToQmlContext(engine, "cylindersViewModel", viewModel);
    trackViewModel(viewModel);
    
    // 初始化 ViewModel
    viewModel->initialize();
    
    // 缓存用于 ManualModeViewModel 依赖注入
    m_cylindersViewModel = viewModel;
    
    qCInfo(viewModelFactoryLog) << "✓ CylindersViewModel 创建完成";
    return viewModel;
}

CamerasViewModel* ViewModelFactory::createCamerasViewModel(QQmlApplicationEngine* engine) {
    qCInfo(viewModelFactoryLog) << "创建 CamerasViewModel";
    
    auto viewModel = new CamerasViewModel(this);
    
    // 显式注入 CameraService
    if (m_container) {
        auto cameraService = m_container->getService<CameraService>();
        if (cameraService) {
            viewModel->setCameraService(cameraService.get());
            qCInfo(viewModelFactoryLog) << "  ✓ 注入 CameraService";
        } else {
            qCWarning(viewModelFactoryLog) << "  ✗ CameraService 未找到";
        }
    }
    
    injectDependencies(viewModel);
    registerToQmlContext(engine, "camerasViewModel", viewModel);
    trackViewModel(viewModel);
    
    // 初始化 ViewModel（需要 QML 引擎来注册 ImageProvider）
    viewModel->initialize(engine);
    
    qCInfo(viewModelFactoryLog) << "✓ CamerasViewModel 创建完成";
    return viewModel;
}

JoysticksViewModel* ViewModelFactory::createJoysticksViewModel(QQmlApplicationEngine* engine) {
    qCInfo(viewModelFactoryLog) << "创建 JoysticksViewModel";
    
    auto viewModel = new JoysticksViewModel(this);
    
    // 显式注入 JoystickService
    if (m_container) {
        auto joystickService = m_container->getService<JoystickService>();
        if (joystickService) {
            viewModel->setJoystickService(joystickService.get());
            qCInfo(viewModelFactoryLog) << "  ✓ 注入 JoystickService";
        } else {
            qCWarning(viewModelFactoryLog) << "  ✗ JoystickService 未找到";
        }
    }
    
    injectDependencies(viewModel);
    registerToQmlContext(engine, "joysticksViewModel", viewModel);
    trackViewModel(viewModel);
    
    // 初始化 ViewModel
    viewModel->initialize();
    
    // 缓存用于 ManualModeViewModel 依赖注入
    m_joysticksViewModel = viewModel;
    
    qCInfo(viewModelFactoryLog) << "✓ JoysticksViewModel 创建完成";
    return viewModel;
}

DeviceConfigViewModel* ViewModelFactory::createDeviceConfigViewModel(QQmlApplicationEngine* engine) {
    qCInfo(viewModelFactoryLog) << "创建 DeviceConfigViewModel";
    
    auto viewModel = new DeviceConfigViewModel(this);
    
    // 显式注入 ConfigurationManager 和 EventBus
    if (m_container) {
        auto configManager = m_container->getService<ConfigurationManager>();
        if (configManager) {
            viewModel->setConfigurationManager(configManager.get());
            qCInfo(viewModelFactoryLog) << "  ✓ 注入 ConfigurationManager";
        } else {
            qCWarning(viewModelFactoryLog) << "  ✗ ConfigurationManager 未找到";
        }
        
        auto eventBus = m_container->getService<IEventBus>();
        if (eventBus) {
            viewModel->setEventBus(eventBus.get());
            qCInfo(viewModelFactoryLog) << "  ✓ 注入 EventBus";
        } else {
            qCWarning(viewModelFactoryLog) << "  ✗ EventBus 未找到";
        }
    }
    
    injectDependencies(viewModel);
    registerToQmlContext(engine, "deviceConfigViewModel", viewModel);
    trackViewModel(viewModel);
    
    // 初始化 ViewModel
    viewModel->initialize();
    
    qCInfo(viewModelFactoryLog) << "✓ DeviceConfigViewModel 创建完成";
    return viewModel;
}

ManualModeViewModel* ViewModelFactory::createManualModeViewModel(QQmlApplicationEngine* engine) {
    qCInfo(viewModelFactoryLog) << "创建 ManualModeViewModel";
    
    auto viewModel = new ManualModeViewModel(this);
    
    // 注入设备 ViewModels (Requirements 6.2, 6.3, 6.4, 6.6)
    // 使用缓存的 ViewModel 实例，而非测试用 ViewModel 或直接服务依赖
    if (m_motorsViewModel) {
        viewModel->setMotorsViewModel(m_motorsViewModel);
        qCInfo(viewModelFactoryLog) << "  ✓ 注入 MotorsViewModel";
    } else {
        qCWarning(viewModelFactoryLog) << "  ✗ MotorsViewModel 未找到（需要先创建）";
    }
    
    if (m_cylindersViewModel) {
        viewModel->setCylindersViewModel(m_cylindersViewModel);
        qCInfo(viewModelFactoryLog) << "  ✓ 注入 CylindersViewModel";
    } else {
        qCWarning(viewModelFactoryLog) << "  ✗ CylindersViewModel 未找到（需要先创建）";
    }
    
    if (m_joysticksViewModel) {
        viewModel->setJoysticksViewModel(m_joysticksViewModel);
        qCInfo(viewModelFactoryLog) << "  ✓ 注入 JoysticksViewModel";
    } else {
        qCWarning(viewModelFactoryLog) << "  ✗ JoysticksViewModel 未找到（需要先创建）";
    }
    
    injectDependencies(viewModel);
    registerToQmlContext(engine, "manualModeViewModel", viewModel);
    trackViewModel(viewModel);
    
    qCInfo(viewModelFactoryLog) << "✓ ManualModeViewModel 创建完成";
    return viewModel;
}

AutoModeViewModel* ViewModelFactory::createAutoModeViewModel(QQmlApplicationEngine* engine) {
    qCInfo(viewModelFactoryLog) << "创建 AutoModeViewModel";
    
    auto viewModel = new AutoModeViewModel(this);
    
    // 注入设备 ViewModels（用于初始化流程和状态判断）
    if (m_motorsViewModel) {
        viewModel->setMotorsViewModel(m_motorsViewModel);
        qCInfo(viewModelFactoryLog) << "  ✓ 注入 MotorsViewModel";
    } else {
        qCWarning(viewModelFactoryLog) << "  ✗ MotorsViewModel 未找到";
    }
    
    if (m_cylindersViewModel) {
        viewModel->setCylindersViewModel(m_cylindersViewModel);
        qCInfo(viewModelFactoryLog) << "  ✓ 注入 CylindersViewModel";
    } else {
        qCWarning(viewModelFactoryLog) << "  ✗ CylindersViewModel 未找到";
    }
    
    // 注入 CommunicationService（用于发送轨迹命令到下位机）
    if (m_container) {
        auto commService = m_container->getService<CommunicationService>();
        if (commService) {
            viewModel->setCommunicationService(commService.get());
            
            // 连接轨迹反馈信号
            QObject::connect(commService.get(), &CommunicationService::trajectoryFeedbackReceived,
                             viewModel, &AutoModeViewModel::onTrajectoryFeedback,
                             Qt::QueuedConnection);
            
            qCInfo(viewModelFactoryLog) << "  ✓ 注入 CommunicationService 并连接轨迹反馈";
        } else {
            qCWarning(viewModelFactoryLog) << "  ✗ CommunicationService 未找到";
        }
        
        // 注入 ConfigurationManager（用于读取初始化配置）
        auto configManager = m_container->getService<ConfigurationManager>();
        if (configManager) {
            viewModel->setConfigurationManager(configManager.get());
            qCInfo(viewModelFactoryLog) << "  ✓ 注入 ConfigurationManager";
        } else {
            qCWarning(viewModelFactoryLog) << "  ✗ ConfigurationManager 未找到";
        }
    }
    
    injectDependencies(viewModel);
    registerToQmlContext(engine, "autoModeViewModel", viewModel);
    trackViewModel(viewModel);
    
    qCInfo(viewModelFactoryLog) << "✓ AutoModeViewModel 创建完成";
    return viewModel;
}

ThreeDViewModel* ViewModelFactory::createThreeDViewModel(QQmlApplicationEngine* engine) {
    qCInfo(viewModelFactoryLog) << "创建 ThreeDViewModel";
    
    auto viewModel = new ThreeDViewModel(this);
    
    // 显式注入 MotorService 和 CylinderService (Requirements 4.1, 4.2)
    if (m_container) {
        auto motorService = m_container->getService<MotorService>();
        if (motorService) {
            viewModel->setMotorService(motorService.get());
            qCInfo(viewModelFactoryLog) << "  ✓ 注入 MotorService";
        } else {
            qCWarning(viewModelFactoryLog) << "  ✗ MotorService 未找到";
        }
        
        auto cylinderService = m_container->getService<CylinderService>();
        if (cylinderService) {
            viewModel->setCylinderService(cylinderService.get());
            qCInfo(viewModelFactoryLog) << "  ✓ 注入 CylinderService";
        } else {
            qCWarning(viewModelFactoryLog) << "  ✗ CylinderService 未找到";
        }
    }
    
    injectDependencies(viewModel);
    registerToQmlContext(engine, "threeDViewModel", viewModel);
    trackViewModel(viewModel);
    
    // 缓存用于生命周期管理
    m_threeDViewModel = viewModel;
    
    qCInfo(viewModelFactoryLog) << "✓ ThreeDViewModel 创建完成";
    return viewModel;
}

void ViewModelFactory::injectDependencies(QObject* viewModel) {
    if (!viewModel) {
        qCWarning(viewModelFactoryLog) << "ViewModel 为空，无法注入依赖";
        return;
    }
    
    if (m_container) {
        qCDebug(viewModelFactoryLog) << "注入依赖到" << viewModel->metaObject()->className();
        m_container->injectDependencies(viewModel);
    } else {
        qCWarning(viewModelFactoryLog) << "ServiceContainer 未设置";
    }
}

void ViewModelFactory::registerToQmlContext(QQmlApplicationEngine* engine, const QString& name, QObject* viewModel) {
    if (!engine) {
        qCWarning(viewModelFactoryLog) << "QML 引擎为空，无法注册" << name;
        return;
    }
    
    if (!viewModel) {
        qCWarning(viewModelFactoryLog) << "ViewModel 为空，无法注册" << name;
        return;
    }
    
    QQmlContext* rootContext = engine->rootContext();
    if (rootContext) {
        rootContext->setContextProperty(name, viewModel);
        qCDebug(viewModelFactoryLog) << "✓ 注册到 QML 上下文:" << name;
    } else {
        qCWarning(viewModelFactoryLog) << "无法获取 QML 根上下文";
    }
}

void ViewModelFactory::trackViewModel(QObject* viewModel) {
    if (viewModel) {
        m_createdViewModels.append(viewModel);
        qCDebug(viewModelFactoryLog) << "跟踪 ViewModel，当前总数:" << m_createdViewModels.size();
    }
}

void ViewModelFactory::cleanupViewModels() {
    qCInfo(viewModelFactoryLog) << "清理 ViewModels，共" << m_createdViewModels.size() << "个";
    
    // 重置临时控制模式（Requirements 3.7: 登出时重置所有临时控制模式）
    if (m_motorsViewModel) {
        qCInfo(viewModelFactoryLog) << "重置电机临时控制模式";
        m_motorsViewModel->resetAllControlModes();
    }
    
    // 第一步：先调用所有 ViewModel 的 cleanup() 方法断开信号连接
    // 这样可以防止服务停止时发出的信号发送到已删除的 ViewModel
    for (QObject* viewModel : m_createdViewModels) {
        if (viewModel) {
            // 尝试调用 cleanup() 方法（如果存在）
            const QMetaObject* meta = viewModel->metaObject();
            int cleanupIndex = meta->indexOfMethod("cleanup()");
            if (cleanupIndex != -1) {
                qCDebug(viewModelFactoryLog) << "调用 cleanup():" << meta->className();
                QMetaObject::invokeMethod(viewModel, "cleanup", Qt::DirectConnection);
            }
        }
    }
    
    // 第二步：删除所有 ViewModel
    for (QObject* viewModel : m_createdViewModels) {
        if (viewModel) {
            qCDebug(viewModelFactoryLog) << "删除" << viewModel->metaObject()->className();
            viewModel->deleteLater();
        }
    }
    
    m_createdViewModels.clear();
    
    // 重置缓存的 ViewModel 指针
    m_motorsViewModel = nullptr;
    m_cylindersViewModel = nullptr;
    m_joysticksViewModel = nullptr;
    m_threeDViewModel = nullptr;
    
    qCInfo(viewModelFactoryLog) << "✓ ViewModels 清理完成";
}

} // namespace RCS


