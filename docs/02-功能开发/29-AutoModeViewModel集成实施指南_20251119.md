# AutoModeViewModel集成实施指南

> **文档日期**：2025-11-19  
> **目标**：将AutoModeViewModel集成到项目中，实现自动模式功能  
> **预计时间**：1-2小时

---

## 📋 前置条件

- ✅ AutoModeViewModel.h 已创建
- ✅ AutoModeViewModel.cpp 已创建
- ✅ 自动模式UI组件已创建（AutoModeParameterPanel、AutoFlowControlPanel等）

---

## 🎯 集成步骤

### Step 1：添加到CMakeLists.txt

**文件**：`src/CMakeLists.txt`

在viewmodels部分添加新文件：

```cmake
# ViewModels
set(VIEWMODEL_SOURCES
    viewmodels/LoginViewModel.cpp
    viewmodels/MotorTestViewModel.cpp
    viewmodels/CylinderTestViewModel.cpp
    viewmodels/CameraTestViewModel.cpp
    viewmodels/SerialTestViewModel.cpp
    viewmodels/UdpTestViewModel.cpp
    viewmodels/DeviceConfigTestViewModel.cpp
    viewmodels/JoystickViewModel.cpp
    viewmodels/UserManagementViewModel.cpp
    viewmodels/LogViewModel.cpp
    viewmodels/SystemStateViewModel.cpp
    viewmodels/OperationViewModel.cpp
    viewmodels/ThreeDViewModel.cpp
    viewmodels/ThreeDSceneAdapter.cpp
    viewmodels/VideoImageProvider.cpp
    viewmodels/AutoModeViewModel.cpp  # 新增
)

set(VIEWMODEL_HEADERS
    viewmodels/LoginViewModel.h
    viewmodels/MotorTestViewModel.h
    viewmodels/CylinderTestViewModel.h
    viewmodels/CameraTestViewModel.h
    viewmodels/SerialTestViewModel.h
    viewmodels/UdpTestViewModel.h
    viewmodels/DeviceConfigTestViewModel.h
    viewmodels/JoystickViewModel.h
    viewmodels/UserManagementViewModel.h
    viewmodels/LogViewModel.h
    viewmodels/SystemStateViewModel.h
    viewmodels/OperationViewModel.h
    viewmodels/ThreeDViewModel.h
    viewmodels/ThreeDSceneAdapter.h
    viewmodels/VideoImageProvider.h
    viewmodels/AutoModeViewModel.h  # 新增
)
```

### Step 2：在main.cpp中注册

**文件**：`src/main.cpp`

#### 2.1 添加头文件

```cpp
#include "viewmodels/AutoModeViewModel.h"
```

#### 2.2 创建实例（在创建其他ViewModel之后）

```cpp
// 在创建完 motorTestViewModel, cylinderTestViewModel 等之后
// 创建自动模式ViewModel
auto* autoModeViewModel = new RCS::AutoModeViewModel(&app);
qCInfo(mainLog) << "AutoModeViewModel 已创建";
```

#### 2.3 依赖注入

```cpp
// 注入依赖的ViewModel
autoModeViewModel->setMotorViewModel(motorTestViewModel);
autoModeViewModel->setCylinderViewModel(cylinderTestViewModel);
autoModeViewModel->setPrimaryCameraViewModel(cameraTestViewModel);
autoModeViewModel->setSecondaryCameraViewModel(cameraTestViewModel2);

// 注入核心服务
autoModeViewModel->setStateStore(stateStore);
autoModeViewModel->setEventBus(eventBus);

qCInfo(mainLog) << "AutoModeViewModel 依赖注入完成";
```

#### 2.4 注册到QML上下文

```cpp
// 注册到QML
engine.rootContext()->setContextProperty("autoModeViewModel", autoModeViewModel);
qCInfo(mainLog) << "AutoModeViewModel 已注册到QML";
```

#### 完整的main.cpp修改示例

在main.cpp中找到创建ViewModel的部分，添加以下代码：

```cpp
// ==================== 创建ViewModels ====================
// ... 其他ViewModel创建代码 ...

// 创建操作界面ViewModel
auto* operationViewModel = new RCS::OperationViewModel(&app);
operationViewModel->setPrimaryCameraViewModel(cameraTestViewModel);
operationViewModel->setSecondaryCameraViewModel(cameraTestViewModel2);
operationViewModel->setMotorViewModel(motorTestViewModel);
operationViewModel->setCylinderViewModel(cylinderTestViewModel);
operationViewModel->setJoystickViewModel(joystickViewModel);
operationViewModel->setThreeDViewModel(threeDViewModel);

// 【新增】创建自动模式ViewModel
auto* autoModeViewModel = new RCS::AutoModeViewModel(&app);
autoModeViewModel->setMotorViewModel(motorTestViewModel);
autoModeViewModel->setCylinderViewModel(cylinderTestViewModel);
autoModeViewModel->setPrimaryCameraViewModel(cameraTestViewModel);
autoModeViewModel->setSecondaryCameraViewModel(cameraTestViewModel2);
autoModeViewModel->setStateStore(stateStore);
autoModeViewModel->setEventBus(eventBus);
qCInfo(mainLog) << "AutoModeViewModel 已创建并注入依赖";

// ==================== 注册到QML ====================
// ... 其他ViewModel注册代码 ...

engine.rootContext()->setContextProperty("operationViewModel", operationViewModel);
engine.rootContext()->setContextProperty("autoModeViewModel", autoModeViewModel);  // 【新增】
```

### Step 3：更新OperationView.qml

**文件**：`resources/qml/views/OperationView.qml`

#### 3.1 替换自动模式占位文本

找到第940-950行的占位文本，替换为：

```qml
// ========== 自动模式参数区域 ==========
ColumnLayout {
    id: autoParamArea
    visible: operationViewModel && operationViewModel.controlMode === "Auto"
    anchors.fill: parent
    anchors.margins: 12
    spacing: 12
    
    // 全局参数监控面板
    AutoModeParameterPanel {
        Layout.fillWidth: true
        Layout.fillHeight: true
        motorViewModel: motorTestViewModel
        cylinderViewModel: cylinderTestViewModel
    }
    
    // 自动流程控制面板
    AutoFlowControlPanel {
        Layout.fillWidth: true
        Layout.preferredHeight: 150
        operationViewModel: autoModeViewModel  // 使用autoModeViewModel
    }
}
```

### Step 4：更新AutoFlowControlPanel.qml

**文件**：`resources/qml/components/operation/AutoFlowControlPanel.qml`

#### 4.1 修改属性绑定

将内部状态改为从autoModeViewModel获取：

```qml
Rectangle {
    id: root
    
    // 【修改】从autoModeViewModel获取状态
    property string flowState: autoModeViewModel ? autoModeViewModel.flowState : "Idle"
    property int flowProgress: autoModeViewModel ? autoModeViewModel.flowProgress : 0
    property string currentStep: autoModeViewModel ? autoModeViewModel.currentStep : "等待启动"
    property string errorMessage: autoModeViewModel ? autoModeViewModel.errorMessage : ""
    
    // 【删除】移除内部状态变量
    // property string flowState: "Idle"  // 删除
    // property int flowProgress: 0       // 删除
    // ...
```

#### 4.2 修改按钮点击事件

```qml
Button {
    id: startButton
    text: "▶️ 启动流程"
    enabled: flowState === "Idle" || flowState === "Completed"
    
    onClicked: {
        // 【修改】调用autoModeViewModel的方法
        if (autoModeViewModel) {
            autoModeViewModel.startAutoFlow()
        }
    }
}

Button {
    id: pauseButton
    text: flowState === "Paused" ? "▶️ 恢复" : "⏸️ 暂停"
    enabled: flowState === "Running" || flowState === "Paused"
    
    onClicked: {
        // 【修改】调用autoModeViewModel的方法
        if (autoModeViewModel) {
            if (flowState === "Running") {
                autoModeViewModel.pauseAutoFlow()
            } else if (flowState === "Paused") {
                autoModeViewModel.resumeAutoFlow()
            }
        }
    }
}

Button {
    id: stopButton
    text: "⏹️ 停止"
    enabled: flowState === "Running" || flowState === "Paused"
    
    onClicked: {
        // 【修改】调用autoModeViewModel的方法
        if (autoModeViewModel) {
            autoModeViewModel.stopAutoFlow()
        }
    }
}

Button {
    id: emergencyButton
    text: "🚨 紧急停止"
    enabled: flowState === "Running" || flowState === "Paused"
    
    onClicked: {
        // 【修改】调用autoModeViewModel的方法
        if (autoModeViewModel) {
            autoModeViewModel.emergencyStop()
        }
    }
}
```

#### 4.3 删除模拟进度更新Timer

```qml
// 【删除】移除模拟进度更新Timer（第387-413行）
// Timer {
//     id: progressTimer
//     ...
// }
```

---

## 🧪 测试步骤

### 1. 编译项目

```bash
cd /home/vip/Qt_project/RemoteControlSystem_V2
./build_qmake.sh
```

**预期结果**：
- ✅ 编译成功，无错误
- ✅ AutoModeViewModel.cpp 被编译
- ✅ 生成可执行文件

### 2. 启动应用

```bash
./RemoteControlSystem_V2
```

**预期结果**：
- ✅ 应用正常启动
- ✅ 控制台输出 "AutoModeViewModel 已创建"
- ✅ 控制台输出 "AutoModeViewModel 依赖注入完成"

### 3. 测试模式切换

1. 登录系统
2. 进入操作界面
3. 点击"切换到自动模式"按钮

**预期结果**：
- ✅ 标题栏文本变为"自动操作界面"
- ✅ 手柄和参数面板消失
- ✅ 显示AutoModeParameterPanel（12个设备卡片）
- ✅ 显示AutoFlowControlPanel（流程控制面板）

### 4. 测试流程控制

1. 在自动模式下
2. 点击"▶️ 启动流程"按钮

**预期结果**：
- ✅ 流程状态变为"运行中"（蓝色）
- ✅ 进度条开始更新
- ✅ 当前步骤文本更新（初始化设备 → 校准电机1-3 → ...）
- ✅ 控制台输出流程执行日志

### 5. 测试暂停/恢复

1. 流程运行中
2. 点击"⏸️ 暂停"按钮
3. 点击"▶️ 恢复"按钮

**预期结果**：
- ✅ 暂停后流程状态变为"已暂停"（橙色）
- ✅ 进度条停止更新
- ✅ 恢复后流程继续执行

### 6. 测试停止

1. 流程运行中
2. 点击"⏹️ 停止"按钮

**预期结果**：
- ✅ 流程状态变为"空闲"（灰色）
- ✅ 进度重置为0
- ✅ 当前步骤显示"已停止"

### 7. 测试紧急停止

1. 流程运行中
2. 点击"🚨 紧急停止"按钮

**预期结果**：
- ✅ 流程立即停止
- ✅ 所有设备停止（相机停止录制）
- ✅ 流程状态变为"空闲"
- ✅ 显示错误信息"用户触发紧急停止"
- ✅ 控制台输出紧急停止日志

### 8. 测试手柄拦截

1. 在自动模式下
2. 按手柄按键

**预期结果**：
- ✅ 控制台输出"自动模式下忽略手柄输入"
- ✅ 设备不响应手柄命令

---

## 🐛 常见问题

### 问题1：编译错误 "AutoModeViewModel.h: No such file"

**原因**：CMakeLists.txt未更新

**解决**：
1. 检查`src/CMakeLists.txt`是否添加了AutoModeViewModel
2. 重新运行cmake：`rm -rf build && mkdir build && cd build && cmake ..`

### 问题2：运行时错误 "autoModeViewModel is not defined"

**原因**：未在main.cpp中注册到QML

**解决**：
1. 检查main.cpp是否包含`#include "viewmodels/AutoModeViewModel.h"`
2. 检查是否调用了`engine.rootContext()->setContextProperty("autoModeViewModel", autoModeViewModel)`

### 问题3：点击按钮无反应

**原因**：AutoFlowControlPanel未正确绑定autoModeViewModel

**解决**：
1. 检查AutoFlowControlPanel.qml中的属性绑定
2. 检查按钮的onClicked事件是否调用了autoModeViewModel的方法
3. 查看控制台是否有错误日志

### 问题4：流程不执行

**原因**：设备未就绪检查失败

**解决**：
1. 确保串口已连接
2. 确保至少有一个电机连接
3. 确保至少有一个油缸连接
4. 查看控制台的"设备就绪检查"日志

---

## 📝 验收标准

- [ ] 编译成功，无错误
- [ ] 应用正常启动
- [ ] 可以切换到自动模式
- [ ] 显示12个设备卡片
- [ ] 显示流程控制面板
- [ ] 可以启动流程
- [ ] 进度条正常更新
- [ ] 步骤描述正常更新
- [ ] 可以暂停/恢复流程
- [ ] 可以停止流程
- [ ] 紧急停止正常工作
- [ ] 手柄输入被正确拦截
- [ ] 可以切换回手动模式

---

## 🎯 下一步工作

集成完成后，可以进行以下优化：

1. **实现具体的设备操作**
   - 在`executeStep()`中添加真实的设备控制逻辑
   - 调用MotorTestViewModel和CylinderTestViewModel的方法

2. **优化数据绑定**
   - 扩展MotorTestViewModel提供力矩、电压等参数
   - 扩展CylinderTestViewModel提供压力、流量、温度等参数
   - 更新AutoModeParameterPanel使用真实数据

3. **完善JoystickService拦截**
   - 在后端检查controlMode
   - 自动模式下拒绝手柄命令

4. **添加流程配置**
   - 支持从配置文件加载流程步骤
   - 支持自定义流程

---

> **预计完成时间**：按照本指南操作，1-2小时可完成集成和基本测试。
