# 远程控制系统 - MVVM 架构设计

## 1. 架构概述

本系统采用 **MVVM (Model-View-ViewModel)** 架构模式，基于 Qt/QML 技术栈实现。在传统 MVVM 的基础上，对 Model 层进行了细分，形成了更清晰的职责划分。

## 2. MVVM 架构图

```
┌──────────────────────────────────────────────────────────────────────────┐
│                           MVVM 架构                                       │
│                                                                           │
│  ┌────────────────────────────────────────────────────────────────────┐  │
│  │                         View (视图层)                               │  │
│  │  ┌──────────┐ ┌──────────┐ ┌──────────┐ ┌──────────┐ ┌──────────┐ │  │
│  │  │main.qml  │ │Operation │ │ Login    │ │ Settings │ │ Developer│ │  │
│  │  │          │ │ View.qml │ │ View.qml │ │ View.qml │ │ View.qml │ │  │
│  │  └──────────┘ └──────────┘ └──────────┘ └──────────┘ └──────────┘ │  │
│  └────────────────────────────────┬───────────────────────────────────┘  │
│                                   │                                       │
│                    ┌──────────────┴──────────────┐                       │
│                    │  Qt 属性绑定 / 信号槽机制    │                       │
│                    │  Q_PROPERTY / Q_INVOKABLE   │                       │
│                    └──────────────┬──────────────┘                       │
│                                   │                                       │
│  ┌────────────────────────────────┴───────────────────────────────────┐  │
│  │                      ViewModel (视图模型层)                         │  │
│  │  ┌──────────┐ ┌──────────┐ ┌──────────┐ ┌──────────┐ ┌──────────┐ │  │
│  │  │ Motor    │ │Cylinder  │ │ Login    │ │Operation │ │ ThreeD   │ │  │
│  │  │ ViewModel│ │ViewModel │ │ViewModel │ │ViewModel │ │ ViewModel│ │  │
│  │  └──────────┘ └──────────┘ └──────────┘ └──────────┘ └──────────┘ │  │
│  │                        ↑ 继承 BaseViewModel                        │  │
│  └────────────────────────────────┬───────────────────────────────────┘  │
│                                   │                                       │
│  ┌────────────────────────────────┴───────────────────────────────────┐  │
│  │                        Model (模型层)                               │  │
│  │  ┏━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━┓  │  │
│  │  ┃                Application 层 (应用层)                       ┃  │  │
│  │  ┃  ApplicationBootstrap │ ConfigManager │ ErrorManager        ┃  │  │
│  │  ┃  LogManager │ PermissionManager │ ViewModelFactory          ┃  │  │
│  │  ┗━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━┛  │  │
│  │  ┏━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━┓  │  │
│  │  ┃                   Service 层 (服务层)                        ┃  │  │
│  │  ┃  MotorService │ CylinderService │ CameraService │ UserService┃  │  │
│  │  ┗━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━┛  │  │
│  │  ┏━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━┓  │  │
│  │  ┃                   Domain 层 (领域层)                         ┃  │  │
│  │  ┃  MotorCodec │ CylinderCodec │ CameraCodec (数据编解码)      ┃  │  │
│  │  ┗━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━┛  │  │
│  │  ┏━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━┓  │  │
│  │  ┃               Infrastructure 层 (基础设施层)                 ┃  │  │
│  │  ┃  SerialPortManager │ UdpManager │ UserRepository │ LogRepo  ┃  │  │
│  │  ┗━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━┛  │  │
│  │  ┏━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━┓  │  │
│  │  ┃                    Core 层 (核心层)                          ┃  │  │
│  │  ┃         EventBus (事件总线) │ ServiceContainer (DI容器)     ┃  │  │
│  │  ┗━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━┛  │  │
│  │  ┏━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━┓  │  │
│  │  ┃                   Common 层 (公共层)                         ┃  │  │
│  │  ┃  BaseService │ IEvent │ CoreTypes │ UserTypes (跨层共享)    ┃  │  │
│  │  ┗━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━┛  │  │
│  └────────────────────────────────────────────────────────────────────┘  │
│                                                                           │
└──────────────────────────────────────────────────────────────────────────┘
```

## 3. 各层职责汇总

### 3.0 各层职责一览表

| 层次 | 目录 | 核心职责 | 主要组件 | 设计模式 |
|-----|------|---------|---------|---------|
| **View** | `resources/qml/` | 用户界面展示与交互 | main.qml, OperationView, LoginView | 声明式 UI |
| **ViewModel** | `src/viewmodels/` | UI 状态管理、数据转换 | MotorViewModel, LoginViewModel, ThreeDViewModel | MVVM |
| **Application** | `src/application/` | 应用生命周期、配置、权限 | ApplicationBootstrap, ConfigManager, ErrorManager | 启动器模式 |
| **Service** | `src/services/` | 业务逻辑、设备控制 | MotorService, CylinderService, UserService | 服务层模式 |
| **Domain** | `src/domain/` | 领域模型、数据编解码 | MotorCodec, CylinderCodec | 编解码器模式 |
| **Infrastructure** | `src/infrastructure/` | 通信、持久化、硬件接口 | SerialPortManager, UdpManager, UserRepository | 仓储模式 |
| **Core** | `src/core/` | 事件通信、依赖注入 | EventBus, ServiceContainer | 发布订阅、IoC |
| **Common** | `src/common/` | 跨层共享的基类和类型 | BaseService, IEvent, CoreTypes | 模板方法 |

### 3.1 View 层 (视图层)
- **目录**: `resources/qml/`
- **技术实现**: QML
- **职责**: 
  - 用户界面展示
  - 用户交互响应
  - 通过属性绑定自动更新 UI

### 3.2 ViewModel 层 (视图模型层)
- **目录**: `src/viewmodels/`
- **技术实现**: C++ (继承 QObject)
- **职责**:
  - 暴露 UI 所需的数据属性 (Q_PROPERTY)
  - 提供 UI 可调用的命令方法 (Q_INVOKABLE)
  - 协调 View 和 Model 之间的数据流
  - 处理 UI 逻辑和状态管理

### 3.3 Model 层 (模型层) - 细分为 4 个子层

#### Application 层 (应用层)
- **目录**: `src/application/`
- **职责**: 应用生命周期管理、全局配置、启动流程编排
- **组件**:
  - ApplicationBootstrap: 应用启动器，负责初始化和组装各层
  - ConfigurationManager: 配置管理
  - ErrorManager: 全局错误处理
  - LogManager: 日志管理
  - PermissionManager: 权限管理
  - ViewModelFactory: ViewModel 工厂，按角色创建 ViewModel
- **特点**: 是"胶水层"，负责把各层组装起来

#### Service 层 (服务层/业务逻辑层)
- **目录**: `src/services/`
- **职责**: 封装核心业务逻辑
- **组件**: 
  - MotorService: 电机控制、状态管理、速度/位置控制
  - CylinderService: 气缸控制、伸缩操作
  - CameraService: 相机控制、视频流管理
  - UserService: 用户认证、会话管理
  - JoystickService: 手柄输入处理、映射转换
  - AITrackingService: AI 目标追踪
  - CommunicationService: 通信连接管理
- **特点**: 不依赖 UI，可独立测试，继承 BaseService

#### Infrastructure 层 (基础设施层)
- **目录**: `src/infrastructure/`
- **职责**: 提供技术基础设施
- **组件**: 
  - 通信: SerialPortManager, UdpManager
  - 持久化: UserRepository, LogRepository
  - 硬件: JoystickHardware
- **特点**: 可替换实现，便于适配不同硬件

#### Domain 层 (领域层)
- **目录**: `src/domain/`
- **职责**: 定义领域模型和数据编解码
- **组件**:
  - MotorCodec: 电机数据编解码器
  - CylinderCodec: 气缸数据编解码器
  - CameraCodec: 相机数据编解码器
- **特点**: 纯领域逻辑，不依赖框架

#### Core 层 (核心层)
- **目录**: `src/core/`
- **职责**: 提供架构级支撑
- **组件**:
  - EventBus: 组件间松耦合通信 (发布/订阅模式)
  - ServiceContainer: 依赖注入容器
  - CoreArchitecture: 核心架构管理器
- **特点**: 全局单例，贯穿整个应用

#### Common 层 (公共层)
- **目录**: `src/common/`
- **职责**: 提供跨层共享的基础组件
- **组件**:
  - base/: BaseService, BaseEvent 等基类
  - interfaces/: IEvent 等接口定义
  - types/: CoreTypes, UserTypes 等类型定义
- **特点**: 被所有层依赖，定义公共契约

## 4. MVVM 数据流

```mermaid
flowchart LR
    subgraph View["View (QML)"]
        UI["用户界面"]
    end
    
    subgraph ViewModel["ViewModel (C++)"]
        Props["属性<br/>Q_PROPERTY"]
        Cmds["命令<br/>Q_INVOKABLE"]
    end
    
    subgraph Model["Model"]
        Svc["Service<br/>业务逻辑"]
        Infra["Infrastructure<br/>基础设施"]
    end
    
    UI -->|"1. 用户操作"| Cmds
    Cmds -->|"2. 调用服务"| Svc
    Svc -->|"3. 访问基础设施"| Infra
    Infra -->|"4. 返回结果"| Svc
    Svc -->|"5. 更新状态"| Props
    Props -->|"6. 自动绑定"| UI
    
    style View fill:#E3F2FD
    style ViewModel fill:#E8F5E9
    style Model fill:#FFF3E0
```

## 5. 层间交互关系图

```
┌─────────────────────────────────────────────────────────────────────────────┐
│                              层间交互关系                                    │
│                                                                              │
│   ┌─────────────┐                                                           │
│   │    View     │ ←─────────────────────────────────────────────────────┐   │
│   │   (QML)     │                                                       │   │
│   └──────┬──────┘                                                       │   │
│          │ ① 属性绑定 (Q_PROPERTY)                                      │   │
│          │ ② 命令调用 (Q_INVOKABLE)                                     │   │
│          ↓                                                              │   │
│   ┌─────────────┐         ┌─────────────┐                               │   │
│   │  ViewModel  │────────→│ Application │  ③ 获取配置/权限              │   │
│   │             │←────────│    层       │  ④ 错误上报/日志              │   │
│   └──────┬──────┘         └──────┬──────┘                               │   │
│          │                       │                                       │   │
│          │ ⑤ 调用业务方法        │ ⑥ 创建/管理服务                      │   │
│          ↓                       ↓                                       │   │
│   ┌─────────────┐         ┌─────────────┐                               │   │
│   │   Service   │←───────→│   Domain    │  ⑦ 数据编解码                 │   │
│   │     层      │         │     层      │                               │   │
│   └──────┬──────┘         └─────────────┘                               │   │
│          │                                                               │   │
│          │ ⑧ 访问基础设施                                                │   │
│          ↓                                                               │   │
│   ┌─────────────┐                                                       │   │
│   │Infrastructure│──────→ [串口/UDP/数据库/硬件]                         │   │
│   │     层      │                                                       │   │
│   └──────┬──────┘                                                       │   │
│          │                                                               │   │
│          │ ⑨ 事件发布                    ⑩ 事件订阅                      │   │
│          ↓                                   ↑                           │   │
│   ┌─────────────────────────────────────────────────────────────────┐   │   │
│   │                        Core 层                                   │   │   │
│   │  ┌───────────────┐              ┌───────────────┐               │   │   │
│   │  │   EventBus    │←────────────→│ServiceContainer│              │   │   │
│   │  │  (事件总线)    │              │  (依赖注入)    │              │   │   │
│   │  └───────────────┘              └───────────────┘               │   │   │
│   └─────────────────────────────────────────────────────────────────┘   │   │
│                                   ↑                                      │   │
│                                   │ ⑪ 继承基类/实现接口                  │   │
│   ┌─────────────────────────────────────────────────────────────────┐   │   │
│   │                       Common 层 (跨层共享)                       │───┘   │
│   │  BaseService │ BaseViewModel │ IEvent │ CoreTypes │ UserTypes   │       │
│   └─────────────────────────────────────────────────────────────────┘       │
│                                                                              │
└─────────────────────────────────────────────────────────────────────────────┘
```

### 交互说明

| 编号 | 交互关系 | 说明 |
|-----|---------|------|
| ① | View → ViewModel | QML 通过 Q_PROPERTY 绑定 ViewModel 属性，自动更新 UI |
| ② | View → ViewModel | QML 调用 Q_INVOKABLE 方法执行用户命令 |
| ③ | ViewModel → Application | 获取配置信息、检查用户权限 |
| ④ | ViewModel → Application | 上报错误、记录日志 |
| ⑤ | ViewModel → Service | 调用业务方法 (如 motorService.controlMotor()) |
| ⑥ | Application → Service | 创建、初始化、管理服务生命周期 |
| ⑦ | Service ↔ Domain | 使用 Codec 进行数据编解码 |
| ⑧ | Service → Infrastructure | 访问串口、UDP、数据库等基础设施 |
| ⑨ | Infrastructure → Core | 通过 EventBus 发布硬件事件 |
| ⑩ | ViewModel ← Core | 订阅 EventBus 事件，更新 UI 状态 |
| ⑪ | 所有层 → Common | 继承基类、实现接口、使用类型定义 |

### Mermaid 交互流程图

```mermaid
flowchart TB
    subgraph View["View 层"]
        QML["QML Views"]
    end
    
    subgraph ViewModel["ViewModel 层"]
        VM["ViewModels"]
    end
    
    subgraph Application["Application 层"]
        Bootstrap["ApplicationBootstrap"]
        Config["ConfigManager"]
        Error["ErrorManager"]
        VMFactory["ViewModelFactory"]
    end
    
    subgraph Service["Service 层"]
        Motor["MotorService"]
        Cylinder["CylinderService"]
        User["UserService"]
    end
    
    subgraph Domain["Domain 层"]
        Codec["Codecs<br/>(编解码器)"]
    end
    
    subgraph Infrastructure["Infrastructure 层"]
        Serial["SerialPortManager"]
        UDP["UdpManager"]
        Repo["Repositories"]
    end
    
    subgraph Core["Core 层"]
        EventBus["EventBus"]
        Container["ServiceContainer"]
    end
    
    subgraph Common["Common 层"]
        Base["BaseService<br/>BaseViewModel<br/>Types"]
    end
    
    QML <-->|"属性绑定"| VM
    VM -->|"调用服务"| Motor
    VM -->|"调用服务"| Cylinder
    VM -->|"获取配置"| Config
    VM -->|"上报错误"| Error
    
    Bootstrap -->|"创建"| VMFactory
    VMFactory -->|"创建"| VM
    Bootstrap -->|"管理"| Motor
    Bootstrap -->|"管理"| Cylinder
    
    Motor -->|"编解码"| Codec
    Cylinder -->|"编解码"| Codec
    
    Motor -->|"通信"| Serial
    Cylinder -->|"通信"| Serial
    User -->|"持久化"| Repo
    
    Serial -->|"发布事件"| EventBus
    EventBus -->|"订阅事件"| VM
    
    Container -.->|"依赖注入"| Motor
    Container -.->|"依赖注入"| VM
    
    Base -.->|"继承"| VM
    Base -.->|"继承"| Motor
```

## 6. 与传统 MVVM 的对比

| 层次 | 传统 MVVM | 本系统设计 |
|-----|----------|-----------|
| View | 视图 | QML 视图组件 |
| ViewModel | 视图模型 | C++ ViewModel (BaseViewModel 继承体系) |
| Model | 数据模型 | **细分为 6 层**: Application + Service + Domain + Infrastructure + Core + Common |

## 6. 设计优势

1. **职责清晰**: Model 层细分后，每层职责单一明确
2. **可测试性**: Service 层不依赖 UI，可独立单元测试
3. **可维护性**: 基础设施层可替换，便于适配不同硬件
4. **松耦合**: EventBus 实现组件间解耦通信
5. **依赖管理**: ServiceContainer 统一管理依赖注入

## 7. 论文表述建议

> 本系统采用 MVVM (Model-View-ViewModel) 架构模式，基于 Qt 6 框架和 QML 技术实现。View 层使用 QML 声明式语言构建用户界面，ViewModel 层使用 C++ 实现，通过 Qt 的属性绑定机制 (Q_PROPERTY) 和信号槽机制实现 View 与 ViewModel 的双向数据绑定。
>
> 在 Model 层，本系统引入分层架构思想，将其细分为多个子层：
> - **应用层 (Application Layer)**: 负责应用生命周期管理、配置管理、启动流程编排
> - **服务层 (Service Layer)**: 封装设备控制、用户管理等核心业务逻辑
> - **领域层 (Domain Layer)**: 定义领域模型和设备数据编解码器
> - **基础设施层 (Infrastructure Layer)**: 提供串口通信、网络通信、数据持久化等技术基础设施
> - **核心层 (Core Layer)**: 提供事件总线和依赖注入容器等架构级支撑组件
> - **公共层 (Common Layer)**: 提供跨层共享的基类、接口和类型定义
>
> 这种设计在保持 MVVM 架构优势的同时，通过 Model 层的细分实现了更好的职责分离和代码复用。
