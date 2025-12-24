# 远程控制系统架构图 (Mermaid)

> 可以在 VS Code 中安装 Mermaid 插件预览，或复制到 https://mermaid.live/ 在线渲染导出

## 1. 系统分层架构图

```mermaid
graph TB
    subgraph View["🖥️ View Layer (视图层)"]
        direction LR
        V1["main.qml"]
        V2["OperationView"]
        V3["LoginView"]
        V4["SettingsView"]
    end
    
    subgraph ViewModel["📊 ViewModel Layer (视图模型层)"]
        direction LR
        VM1["MotorViewModel"]
        VM2["CylinderViewModel"]
        VM3["OperationViewModel"]
        VM4["LoginViewModel"]
        VM5["ThreeDViewModel"]
    end
    
    subgraph Service["⚙️ Service Layer (服务层)"]
        direction LR
        S1["MotorService"]
        S2["CylinderService"]
        S3["CameraService"]
        S4["UserService"]
        S5["CommunicationService"]
    end
    
    subgraph Infra["🔧 Infrastructure Layer (基础设施层)"]
        direction LR
        I1["SerialPortManager"]
        I2["UdpManager"]
        I3["UserRepository"]
        I4["LogRepository"]
    end
    
    subgraph Core["🎯 Core Layer (核心层)"]
        direction LR
        C1["EventBus"]
        C2["ServiceContainer"]
        C3["CoreArchitecture"]
    end
    
    View <-->|"数据绑定"| ViewModel
    ViewModel -->|"服务调用"| Service
    Service -->|"基础设施"| Infra
    Service <-.->|"事件通信"| Core
    ViewModel <-.->|"依赖注入"| Core
```

## 2. MVVM 数据流图

```mermaid
flowchart LR
    subgraph View["View (QML)"]
        UI["用户界面"]
    end
    
    subgraph ViewModel["ViewModel (C++)"]
        Props["Q_PROPERTY<br/>属性"]
        Methods["Q_INVOKABLE<br/>方法"]
    end
    
    subgraph Model["Model (Service)"]
        Logic["业务逻辑"]
        State["状态管理"]
    end
    
    UI -->|"用户操作"| Methods
    Methods -->|"调用服务"| Logic
    Logic -->|"状态变化"| State
    State -->|"事件通知"| Props
    Props -->|"属性绑定"| UI
    
    style View fill:#E3F2FD
    style ViewModel fill:#E8F5E9
    style Model fill:#FFF3E0
```

## 3. 组件依赖关系图

```mermaid
flowchart TB
    Bootstrap["ApplicationBootstrap<br/>应用启动器"]
    
    Bootstrap --> CoreArch["CoreArchitecture<br/>核心架构"]
    Bootstrap --> VMFactory["ViewModelFactory<br/>ViewModel工厂"]
    Bootstrap --> SvcMgr["ServiceLifecycleManager<br/>服务生命周期"]
    
    CoreArch --> EventBus["EventBus<br/>事件总线"]
    CoreArch --> Container["ServiceContainer<br/>依赖注入容器"]
    
    VMFactory --> |"创建"| VMs["ViewModels"]
    SvcMgr --> |"管理"| Svcs["Services"]
    
    Container -.-> |"注入依赖"| VMs
    Container -.-> |"注入依赖"| Svcs
    EventBus -.-> |"事件通信"| VMs
    EventBus -.-> |"事件通信"| Svcs
    
    style Bootstrap fill:#FFFDE7
    style CoreArch fill:#F3E5F5
    style VMFactory fill:#E8F5E9
    style SvcMgr fill:#FFF3E0
```

## 4. 设备控制时序图

```mermaid
sequenceDiagram
    participant User as 用户
    participant QML as QML View
    participant VM as ViewModel
    participant Svc as Service
    participant Comm as Communication
    participant HW as 硬件设备
    
    User->>QML: 点击"启动电机"
    QML->>VM: startMotor()
    VM->>Svc: controlMotor(id, START)
    Svc->>Comm: sendCommand()
    Comm->>HW: 串口发送指令
    
    HW-->>Comm: 返回状态数据
    Comm-->>Svc: onDataReceived()
    Svc-->>VM: EventBus.publish(状态事件)
    VM-->>QML: 属性变化通知
    QML-->>User: UI更新显示
```

## 5. 类继承关系图

```mermaid
classDiagram
    class QObject {
        <<Qt Base>>
    }
    
    class BaseViewModel {
        +QString errorMessage
        +bool isLoading
        +bool isInitialized
        +initialize()
        +cleanup()
    }
    
    class MotorViewModel {
        +int motorId
        +int speed
        +start()
        +stop()
    }
    
    class CylinderViewModel {
        +int cylinderId
        +int position
        +extend()
        +retract()
    }
    
    class ThreeDViewModel {
        +QList motors
        +updateScene()
        +render()
    }
    
    class LoginViewModel {
        +QString username
        +login()
        +logout()
    }
    
    class OperationViewModel {
        +QString mode
        +startOperation()
        +stopOperation()
    }
    
    QObject <|-- BaseViewModel
    BaseViewModel <|-- MotorViewModel
    BaseViewModel <|-- CylinderViewModel
    BaseViewModel <|-- ThreeDViewModel
    BaseViewModel <|-- LoginViewModel
    BaseViewModel <|-- OperationViewModel
```

## 6. 服务层架构图

```mermaid
flowchart TB
    subgraph DeviceServices["设备服务"]
        Motor["MotorService<br/>电机服务"]
        Cylinder["CylinderService<br/>气缸服务"]
        Camera["CameraService<br/>相机服务"]
    end
    
    subgraph CommServices["通信服务"]
        Comm["CommunicationService<br/>通信管理"]
        Serial["SerialConnection<br/>串口连接"]
        UDP["UdpConnection<br/>UDP连接"]
    end
    
    subgraph UserServices["用户服务"]
        User["UserService<br/>用户管理"]
        Perm["PermissionManager<br/>权限管理"]
    end
    
    subgraph InputServices["输入服务"]
        Joy["JoystickService<br/>手柄服务"]
        AI["AITrackingService<br/>AI追踪"]
    end
    
    Motor --> Comm
    Cylinder --> Comm
    Camera --> Comm
    
    Comm --> Serial
    Comm --> UDP
    
    style DeviceServices fill:#FFF3E0
    style CommServices fill:#E3F2FD
    style UserServices fill:#E8F5E9
    style InputServices fill:#FCE4EC
```

---

## 导出方法

1. **VS Code**: 安装 "Markdown Preview Mermaid Support" 插件
2. **在线工具**: 复制代码到 https://mermaid.live/
3. **导出格式**: PNG, SVG, PDF 均可
