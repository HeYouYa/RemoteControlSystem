# ViewModel 层架构设计文档

## 1. 概述

本文档定义了 RemoteControlSystem V2 项目的 ViewModel 层架构设计。

**核心原则：测试类 ViewModel 继承对应的设备类 ViewModel**

---

## 2. 目录结构

```
src/viewmodels/
├── base/                           # 基类
│   ├── BaseViewModel.h/cpp        # 所有 ViewModel 的基类
│   └── BaseDeviceViewModel.h/cpp  # 设备类 ViewModel 的基类
│
├── devices/                       # 🔥 设备完整功能（状态 + 控制）
│   ├── MotorViewModel.h/cpp      # 单个电机 ViewModel
│   ├── CylinderViewModel.h/cpp   # 单个气缸 ViewModel
│   ├── CameraViewModel.h/cpp     # 单个摄像头 ViewModel
│   └── JoystickViewModel.h/cpp   # 手柄 ViewModel
│
├── testing/                       # ⭐ 测试控制（继承 devices/）
│   ├── MotorTestViewModel.h/cpp          # 继承 MotorViewModel
│   ├── CylinderTestViewModel.h/cpp       # 继承 CylinderViewModel
│   ├── CameraTestViewModel.h/cpp         # 继承 CameraViewModel
│   ├── SerialTestViewModel.h/cpp         # 继承 BaseDeviceViewModel
│   ├── UdpTestViewModel.h/cpp            # 继承 BaseDeviceViewModel
│   └── DeviceConfigTestViewModel.h/cpp   # 继承 DeviceConfigViewModel
│
├── operation/                     # 业务流程编排
│   ├── OperationViewModel.h/cpp
│   ├── ManualModeViewModel.h/cpp
│   └── AutoModeViewModel.h/cpp
│
├── auth/                          # 认证授权
│   ├── LoginViewModel.h/cpp
│   └── UserManagementViewModel.h/cpp
│
├── configuration/                 # 配置管理
│   ├── DeviceConfigViewModel.h/cpp
│   └── SystemConfigViewModel.h/cpp
│
├── communication/                 # 通信状态
│   ├── CommunicationStatusViewModel.h/cpp
│   └── ConnectionManagerViewModel.h/cpp
│
├── visualization/                 # 可视化
│   ├── ThreeDViewModel.h/cpp
│   ├── ThreeDSceneAdapter.h/cpp
│   └── VideoImageProvider.h/cpp
│
└── system/                        # 系统级
    ├── SystemStateViewModel.h/cpp
    └── LogViewModel.h/cpp
```

---

## 3. 继承层次结构

```
QObject
  └── BaseViewModel (通用基类)
        │
        ├── BaseDeviceViewModel (设备专用基类)
        │     │
        │     ├── MotorViewModel (devices/)
        │     │     └── MotorTestViewModel (testing/) ⭐
        │     │
        │     ├── CylinderViewModel (devices/)
        │     │     └── CylinderTestViewModel (testing/) ⭐
        │     │
        │     ├── CameraViewModel (devices/)
        │     │     └── CameraTestViewModel (testing/) ⭐
        │     │
        │     ├── JoystickViewModel (devices/)
        │     │
        │     ├── SerialTestViewModel (testing/) ⭐
        │     │
        │     └── UdpTestViewModel (testing/) ⭐
        │
        ├── DeviceConfigViewModel (configuration/)
        │     └── DeviceConfigTestViewModel (testing/) ⭐
        │
        ├── operation/ (业务流程)
        │     ├── OperationViewModel
        │     ├── ManualModeViewModel
        │     └── AutoModeViewModel
        │
        ├── auth/ (认证模块)
        │     ├── LoginViewModel
        │     └── UserManagementViewModel
        │
        └── system/ (系统级)
              ├── SystemStateViewModel
              └── LogViewModel
```

**⭐ 标记：测试类 ViewModel，继承对应的设备类或配置类**

---

## 4. 测试类 ViewModel 设计原则 ⭐

### 4.1 核心原则

**测试类 ViewModel 继承对应的设备类 ViewModel**

```cpp
// ✅ 正确：MotorTestViewModel 继承 MotorViewModel
class MotorTestViewModel : public MotorViewModel
{
    Q_OBJECT
    
public:
    explicit MotorTestViewModel(quint8 motorId = 1, QObject* parent = nullptr);
    
    // 继承了 MotorViewModel 的所有功能：
    // - motorId, targetSpeed, currentSpeed 等属性
    // - start(), stop(), emergencyStop() 等方法
    // - 设备连接状态管理
    
    // 新增测试专用功能：
    Q_PROPERTY(QString motorDataLog READ motorDataLog NOTIFY motorDataLogChanged)
    
public slots:
    void clearLog();
    void exportLog();
    void runSpeedTest(int startSpeed, int endSpeed, int step);
};
```

### 4.2 测试类 ViewModel 的职责

在继承设备类的基础上，**增加**以下功能：

1. **测试日志记录** - 记录设备操作历史、状态变化、提供日志导出
2. **高级测试功能** - 批量测试、参数扫描、性能测试
3. **数据可视化** - 实时数据图表、历史数据回放
4. **测试辅助功能** - 快速参数设置、测试场景保存/加载

---

## 5. 继承关系示例

### 5.1 MotorTestViewModel

```cpp
// devices/MotorViewModel.h
class MotorViewModel : public BaseDeviceViewModel
{
    Q_OBJECT
    Q_PROPERTY(quint8 motorId READ motorId)
    Q_PROPERTY(int targetSpeed READ targetSpeed WRITE setTargetSpeed)
    Q_PROPERTY(double currentSpeed READ currentSpeed)
    
public:
    void start();
    void stop();
};

// testing/MotorTestViewModel.h
class MotorTestViewModel : public MotorViewModel  // ⭐ 继承 MotorViewModel
{
    Q_OBJECT
    Q_PROPERTY(QString motorDataLog READ motorDataLog)
    
public:
    explicit MotorTestViewModel(quint8 motorId = 1, QObject* parent = nullptr);
    
    // 继承了父类的所有功能，可以直接使用
    // 新增测试专用方法
public slots:
    void clearLog();
    void exportLog();
    void runSpeedTest(int startSpeed, int endSpeed, int step);
};
```

---

## 6. 使用示例

### 6.1 创建测试 ViewModel

```cpp
// 创建测试 ViewModel
auto motorTestVM = new MotorTestViewModel(1, this);  // 测试电机1
motorTestVM->setMotorService(m_motorService);
motorTestVM->initialize();

// 可以使用继承的方法
motorTestVM->setTargetSpeed(1000);  // 继承自 MotorViewModel
motorTestVM->start();               // 继承自 MotorViewModel
motorTestVM->clearLog();            // 测试专用方法
```

### 6.2 在 QML 中使用

```qml
MotorTestPanel {
    viewModel: motorTestVM
    
    // 使用继承的属性
    Text { text: "速度: " + viewModel.currentSpeed }
    
    // 使用继承的方法
    Button {
        text: "启动"
        onClicked: viewModel.start()
    }
    
    // 使用测试专用功能
    TextArea { text: viewModel.motorDataLog }
    Button {
        text: "清空日志"
        onClicked: viewModel.clearLog()
    }
}
```

---

## 7. 重写父类方法

测试类可以重写父类方法以增加日志记录：

```cpp
void MotorTestViewModel::start()
{
    // 记录日志
    appendLog(QString("启动电机 %1").arg(motorId()));
    
    // 调用父类方法
    MotorViewModel::start();
}
```

---

## 8. 最佳实践

### 8.1 继承原则

1. **设备测试 ViewModel 继承对应的设备 ViewModel**
   - `MotorTestViewModel : public MotorViewModel`
   - `CylinderTestViewModel : public CylinderViewModel`

2. **通用测试 ViewModel 继承 BaseDeviceViewModel**
   - `SerialTestViewModel : public BaseDeviceViewModel`
   - `UdpTestViewModel : public BaseDeviceViewModel`

### 8.2 职责分离

- **设备 ViewModel (devices/)**：基础控制功能
- **测试 ViewModel (testing/)**：测试辅助功能
- **操作 ViewModel (operation/)**：业务流程编排

### 8.3 代码复用

通过继承，测试类自动获得：
- 所有设备属性和方法
- 设备连接状态管理
- 错误处理机制

只需增加测试专用功能即可。

---

**文档版本：** 2.0  
**创建日期：** 2025-11-27  
**核心变更：** 明确测试类 ViewModel 继承对应的设备类 ViewModel
