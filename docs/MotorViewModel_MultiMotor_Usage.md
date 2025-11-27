# MotorViewModel 多电机使用指南

## 📋 概述

`MotorViewModel` 现已支持多电机场景，可以同时管理6个电机。每个 `MotorViewModel` 实例对应一个电机。

## ✅ 架构说明

### 服务层 (MotorService)
- ✅ **无需修改**，已完美支持多电机
- 所有接口都带 `motorId` 参数 (1-6)
- 信号也带 `motorId` 区分不同电机

### ViewModel 层 (MotorViewModel)
- ✅ **已完成修改**，支持多实例
- 每个实例绑定一个 `motorId`
- 自动过滤只处理自己的 `motorId` 的信号

## 🔧 使用方法

### 方法1: 在 C++ 中创建多个实例

```cpp
// 在应用启动时创建6个电机 ViewModel
class MotorManager : public QObject
{
    Q_OBJECT
    
public:
    MotorManager(MotorService* motorService, QObject* parent = nullptr)
        : QObject(parent)
    {
        // 创建6个电机 ViewModel
        for (quint8 i = 1; i <= 6; ++i) {
            auto motorVM = new MotorViewModel(i, this);
            motorVM->setMotorService(motorService);
            motorVM->setDeviceName(QString("电机%1").arg(i));
            motorVM->initialize();
            
            m_motors.append(motorVM);
        }
    }
    
    // 获取指定电机的 ViewModel
    MotorViewModel* getMotor(quint8 motorId) const {
        if (motorId >= 1 && motorId <= 6) {
            return m_motors[motorId - 1];
        }
        return nullptr;
    }
    
    // 获取所有电机
    QList<MotorViewModel*> getAllMotors() const {
        return m_motors;
    }
    
private:
    QList<MotorViewModel*> m_motors;
};
```

### 方法2: 在 ApplicationBootstrap 中注册

```cpp
// ApplicationBootstrap.cpp

void ApplicationBootstrap::registerViewModels()
{
    // ... 其他 ViewModel 注册 ...
    
    // 注册6个电机 ViewModel
    auto motorService = m_container->resolve<MotorService>();
    
    for (quint8 i = 1; i <= 6; ++i) {
        auto motorVM = new MotorViewModel(i, this);
        motorVM->setMotorService(motorService);
        motorVM->initialize();
        
        // 注册到容器（可选）
        QString vmName = QString("MotorViewModel_%1").arg(i);
        m_container->registerInstance<MotorViewModel>(motorVM, vmName);
        
        // 暴露给 QML
        QString qmlName = QString("motor%1ViewModel").arg(i);
        m_qmlEngine->rootContext()->setContextProperty(qmlName, motorVM);
    }
}
```

### 方法3: 在 QML 中使用

```qml
// MotorControlPanel.qml

import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

Item {
    id: root
    
    // 6个电机 ViewModel 通过 context property 注入
    // motor1ViewModel, motor2ViewModel, ..., motor6ViewModel
    
    ColumnLayout {
        anchors.fill: parent
        spacing: 10
        
        // 电机1
        MotorCard {
            motorViewModel: motor1ViewModel
            Layout.fillWidth: true
        }
        
        // 电机2
        MotorCard {
            motorViewModel: motor2ViewModel
            Layout.fillWidth: true
        }
        
        // 电机3
        MotorCard {
            motorViewModel: motor3ViewModel
            Layout.fillWidth: true
        }
        
        // 电机4
        MotorCard {
            motorViewModel: motor4ViewModel
            Layout.fillWidth: true
        }
        
        // 电机5
        MotorCard {
            motorViewModel: motor5ViewModel
            Layout.fillWidth: true
        }
        
        // 电机6
        MotorCard {
            motorViewModel: motor6ViewModel
            Layout.fillWidth: true
        }
    }
}
```

### 方法4: 使用 Repeater 动态创建

```qml
// MotorControlPanel.qml (更优雅的方式)

import QtQuick 2.15
import QtQuick.Controls 2.15

ListView {
    id: motorListView
    
    model: ListModel {
        id: motorModel
        
        Component.onCompleted: {
            // 添加6个电机
            append({ "viewModel": motor1ViewModel })
            append({ "viewModel": motor2ViewModel })
            append({ "viewModel": motor3ViewModel })
            append({ "viewModel": motor4ViewModel })
            append({ "viewModel": motor5ViewModel })
            append({ "viewModel": motor6ViewModel })
        }
    }
    
    delegate: MotorCard {
        width: motorListView.width
        motorViewModel: model.viewModel
    }
    
    spacing: 10
}
```

## 📦 MotorCard 组件示例

```qml
// MotorCard.qml - 单个电机控制卡片

import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

Rectangle {
    id: root
    
    property var motorViewModel: null
    
    width: parent.width
    height: 200
    color: "#2C2C2C"
    radius: 8
    border.color: motorViewModel?.isConnected ? "#4CAF50" : "#757575"
    border.width: 2
    
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 12
        
        // 标题栏
        RowLayout {
            Layout.fillWidth: true
            
            Label {
                text: motorViewModel?.deviceName || "未知电机"
                font.pixelSize: 18
                font.bold: true
                color: "#FFFFFF"
            }
            
            Item { Layout.fillWidth: true }
            
            Label {
                text: "ID: " + (motorViewModel?.motorId || 0)
                font.pixelSize: 14
                color: "#AAAAAA"
            }
            
            Rectangle {
                width: 12
                height: 12
                radius: 6
                color: motorViewModel?.isRunning ? "#4CAF50" : "#757575"
            }
        }
        
        // 状态显示
        GridLayout {
            Layout.fillWidth: true
            columns: 4
            rowSpacing: 8
            columnSpacing: 16
            
            Label {
                text: "速度:"
                color: "#AAAAAA"
            }
            Label {
                text: (motorViewModel?.currentSpeed || 0).toFixed(1) + " RPM"
                color: "#FFFFFF"
                font.bold: true
            }
            
            Label {
                text: "位置:"
                color: "#AAAAAA"
            }
            Label {
                text: (motorViewModel?.currentPosition || 0).toFixed(1) + "°"
                color: "#FFFFFF"
                font.bold: true
            }
            
            Label {
                text: "力矩:"
                color: "#AAAAAA"
            }
            Label {
                text: (motorViewModel?.currentTorque || 0).toFixed(2) + " N·m"
                color: "#FFFFFF"
                font.bold: true
            }
            
            Label {
                text: "温度:"
                color: "#AAAAAA"
            }
            Label {
                text: (motorViewModel?.currentTemperature || 0) + "°C"
                color: motorViewModel?.currentTemperature > 50 ? "#FF5252" : "#FFFFFF"
                font.bold: true
            }
        }
        
        // 控制按钮
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            
            SpinBox {
                id: speedInput
                from: -3000
                to: 3000
                value: motorViewModel?.targetSpeed || 0
                editable: true
                onValueChanged: {
                    if (motorViewModel) {
                        motorViewModel.targetSpeed = value
                    }
                }
            }
            
            Button {
                text: "启动"
                enabled: motorViewModel?.isConnected && !motorViewModel?.isRunning
                onClicked: motorViewModel?.start()
            }
            
            Button {
                text: "停止"
                enabled: motorViewModel?.isRunning
                onClicked: motorViewModel?.stop()
            }
            
            Button {
                text: "急停"
                enabled: motorViewModel?.isConnected
                onClicked: motorViewModel?.emergencyStop()
                background: Rectangle {
                    color: parent.pressed ? "#C62828" : "#F44336"
                    radius: 4
                }
            }
        }
    }
}
```

## 🔄 信号处理

每个 `MotorViewModel` 会自动过滤只处理自己的 `motorId` 的信号：

```cpp
// MotorViewModel.cpp - 自动过滤

connect(m_motorService, &MotorService::motorStateChanged,
        this, [this](quint8 motorId, const MotorInfo& info) {
    if (motorId == m_motorId) {  // ✅ 只处理自己的 motorId
        onMotorStateChanged(info);
    }
});

connect(m_motorService, &MotorService::motorError,
        this, [this](quint8 motorId, const QString& error) {
    if (motorId == m_motorId) {  // ✅ 只处理自己的 motorId
        emitFailure(QString("电机%1错误: %2").arg(m_motorId).arg(error));
    }
});
```

## 📊 完整示例：6个电机独立控制

```cpp
// main.cpp 或 ApplicationBootstrap.cpp

// 1. 创建服务
auto motorService = new MotorService(this);
motorService->setCommunicationService(communicationService);
motorService->initialize();
motorService->start();

// 2. 注册6个电机到服务
for (quint8 i = 1; i <= 6; ++i) {
    MotorParams params;
    params.device_id = i;
    params.max_speed = 3000;
    params.min_speed = -3000;
    params.max_temperature = 60;
    
    motorService->registerMotor(i, params);
}

// 3. 创建6个 ViewModel
QList<MotorViewModel*> motorViewModels;
for (quint8 i = 1; i <= 6; ++i) {
    auto motorVM = new MotorViewModel(i, this);
    motorVM->setMotorService(motorService);
    motorVM->initialize();
    motorVM->connectDevice();  // 连接到服务
    
    motorViewModels.append(motorVM);
    
    // 暴露给 QML
    QString qmlName = QString("motor%1ViewModel").arg(i);
    engine->rootContext()->setContextProperty(qmlName, motorVM);
}

// 4. 现在可以独立控制每个电机
motorViewModels[0]->setTargetSpeed(1000);  // 电机1 设置速度 1000 RPM
motorViewModels[0]->start();               // 电机1 启动

motorViewModels[1]->setTargetSpeed(-500);  // 电机2 设置速度 -500 RPM
motorViewModels[1]->start();               // 电机2 启动

// ... 其他电机类似
```

## ✅ 优势总结

1. **服务层无需修改** - `MotorService` 已完美支持多电机
2. **架构清晰** - 1个 ViewModel = 1个电机，符合单一职责
3. **易于维护** - 每个电机独立管理，互不干扰
4. **QML 友好** - 可以灵活绑定和控制每个电机
5. **信号自动过滤** - 每个 ViewModel 只处理自己的 motorId
6. **扩展性好** - 如需增加电机，只需创建新实例

## 🚫 不推荐方案3的原因

创建 `MotorListViewModel` 会：
- ❌ 增加不必要的复杂度
- ❌ 降低灵活性（必须通过 List 访问）
- ❌ 增加维护成本（多一个类）
- ❌ 对于6个电机来说是过度设计

**结论：直接使用多个 `MotorViewModel` 实例即可！**

