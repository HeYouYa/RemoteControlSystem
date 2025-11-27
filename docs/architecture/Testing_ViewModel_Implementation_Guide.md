# 测试 ViewModel 实现指南

## 📋 概述

本文档说明如何正确实现测试类 ViewModel，确保它们继承对应的设备类 ViewModel。

---

## ⭐ 核心原则

**测试类 ViewModel 必须继承对应的设备类 ViewModel**

```cpp
// ✅ 正确
class MotorTestViewModel : public MotorViewModel

// ❌ 错误
class MotorTestViewModel : public BaseViewModel
```

---

## 📁 已实现的测试 ViewModel

### 1. MotorTestViewModel ✅

**文件位置：**
- `src/viewmodels/testing/MotorTestViewModel.h`
- `src/viewmodels/testing/MotorTestViewModel.cpp`

**继承关系：**
```cpp
class MotorTestViewModel : public MotorViewModel
```

**继承的功能：**
- ✅ motorId, targetSpeed, currentSpeed 等属性
- ✅ start(), stop(), emergencyStop() 等方法
- ✅ 设备连接状态管理
- ✅ 错误处理机制

**新增的测试功能：**
- ✅ 测试日志记录和导出
- ✅ 速度测试 (runSpeedTest)
- ✅ 位置测试 (runPositionTest)
- ✅ 力矩测试 (runTorqueTest)
- ✅ 测试统计（操作计数、错误计数）
- ✅ 测试进度跟踪
- ✅ 快速操作（quickStartWithSpeed, quickMoveToPosition）
- ✅ 测试预设（applyTestPreset）

**重写的父类方法：**
```cpp
void start() override;          // 增加日志记录
void stop() override;           // 增加日志记录
void emergencyStop() override;  // 增加日志记录
```

---

## 📝 待实现的测试 ViewModel

### 2. CylinderTestViewModel ⏳

**继承关系：**
```cpp
class CylinderTestViewModel : public CylinderViewModel
```

**前置条件：**
- ❌ 需要先实现 `CylinderViewModel`

**新增功能：**
- 往复测试 (runCycleTest)
- 耐久性测试 (runDurabilityTest)
- 压力测试 (runPressureTest)

---

### 3. CameraTestViewModel ⏳

**继承关系：**
```cpp
class CameraTestViewModel : public CameraViewModel
```

**前置条件：**
- ❌ 需要先实现 `CameraViewModel`

**新增功能：**
- 图像质量测试
- 帧率测试
- 曝光测试
- 对焦测试

---

### 4. SerialTestViewModel ⏳

**继承关系：**
```cpp
class SerialTestViewModel : public BaseDeviceViewModel
```

**说明：**
- 串口测试没有对应的设备类，直接继承 `BaseDeviceViewModel`

**新增功能：**
- 串口收发测试
- 波特率测试
- 数据校验测试

---

### 5. UdpTestViewModel ⏳

**继承关系：**
```cpp
class UdpTestViewModel : public BaseDeviceViewModel
```

**说明：**
- UDP测试没有对应的设备类，直接继承 `BaseDeviceViewModel`

**新增功能：**
- UDP收发测试
- 丢包率测试
- 延迟测试

---

### 6. DeviceConfigTestViewModel ⏳

**继承关系：**
```cpp
class DeviceConfigTestViewModel : public DeviceConfigViewModel
```

**前置条件：**
- ❌ 需要先实现 `DeviceConfigViewModel`

**新增功能：**
- 配置导入/导出测试
- 配置验证测试
- 配置回滚测试

---

## 🔨 实现步骤

### 步骤 1: 实现设备类 ViewModel

在实现测试类之前，必须先实现对应的设备类 ViewModel：

1. **CylinderViewModel** (devices/)
2. **CameraViewModel** (devices/)
3. **JoystickViewModel** (devices/)

### 步骤 2: 实现测试类 ViewModel

基于已有的设备类，实现测试类：

1. **CylinderTestViewModel** (testing/) - 继承 CylinderViewModel
2. **CameraTestViewModel** (testing/) - 继承 CameraViewModel
3. **SerialTestViewModel** (testing/) - 继承 BaseDeviceViewModel
4. **UdpTestViewModel** (testing/) - 继承 BaseDeviceViewModel

### 步骤 3: 实现配置类 ViewModel

1. **DeviceConfigViewModel** (configuration/)
2. **DeviceConfigTestViewModel** (testing/) - 继承 DeviceConfigViewModel

---

## 💡 实现模板

### 测试类头文件模板

```cpp
#ifndef RCS_XXX_TEST_VIEWMODEL_H
#define RCS_XXX_TEST_VIEWMODEL_H

#include "../devices/XxxViewModel.h"  // ⭐ 包含对应的设备类
#include <QString>
#include <QDateTime>
#include <QTimer>

namespace RCS {

/**
 * @brief XXX 测试 ViewModel
 * 
 * ⭐ 继承自 XxxViewModel
 */
class XxxTestViewModel : public XxxViewModel  // ⭐ 继承设备类
{
    Q_OBJECT
    
    // 测试日志
    Q_PROPERTY(QString testDataLog READ testDataLog NOTIFY testDataLogChanged)
    Q_PROPERTY(bool autoScroll READ autoScroll WRITE setAutoScroll NOTIFY autoScrollChanged)
    
    // 测试统计
    Q_PROPERTY(int operationCount READ operationCount NOTIFY operationCountChanged)
    Q_PROPERTY(int errorCount READ errorCount NOTIFY errorCountChanged)
    
    // 测试状态
    Q_PROPERTY(bool isTestRunning READ isTestRunning NOTIFY isTestRunningChanged)
    Q_PROPERTY(int testProgress READ testProgress NOTIFY testProgressChanged)
    
public:
    explicit XxxTestViewModel(quint8 deviceId = 1, QObject* parent = nullptr);
    virtual ~XxxTestViewModel();
    
public slots:
    // 重写父类方法（增加日志记录）
    void someMethod() override;
    
    // 日志管理
    void clearLog();
    void exportLog();
    
    // 测试控制
    void startTestSession();
    void endTestSession();
    void stopCurrentTest();
    
    // 高级测试功能
    void runSomeTest(int param1, int param2);
    
signals:
    void testDataLogChanged();
    void autoScrollChanged();
    void operationCountChanged();
    void errorCountChanged();
    void isTestRunningChanged();
    void testProgressChanged();
    void testCompleted(const QString& testType, bool success, const QString& message);
    
protected:
    void appendLog(const QString& message, const QString& level = "INFO");
    void incrementOperationCount();
    void incrementErrorCount();
    
private:
    QString m_testDataLog;
    bool m_autoScroll;
    int m_operationCount;
    int m_errorCount;
    bool m_isTestRunning;
    int m_testProgress;
    QTimer* m_testTimer;
};

} // namespace RCS

#endif
```

### 测试类实现文件模板

```cpp
#include "XxxTestViewModel.h"
#include <QFile>
#include <QTextStream>
#include <QDateTime>

namespace RCS {

XxxTestViewModel::XxxTestViewModel(quint8 deviceId, QObject* parent)
    : XxxViewModel(deviceId, parent)  // ⭐ 调用父类构造函数
    , m_autoScroll(true)
    , m_operationCount(0)
    , m_errorCount(0)
    , m_isTestRunning(false)
    , m_testProgress(0)
    , m_testTimer(new QTimer(this))
{
    appendLog(QString("设备 %1 测试模块已创建").arg(deviceId));
}

XxxTestViewModel::~XxxTestViewModel()
{
    if (m_isTestRunning) {
        stopCurrentTest();
    }
}

// 重写父类方法（增加日志记录）
void XxxTestViewModel::someMethod()
{
    appendLog("执行操作: someMethod");
    
    // 调用父类方法
    XxxViewModel::someMethod();
    
    incrementOperationCount();
}

void XxxTestViewModel::appendLog(const QString& message, const QString& level)
{
    QString timestamp = QDateTime::currentDateTime().toString("HH:mm:ss.zzz");
    QString logLine = QString("[%1] [%2] %3\n").arg(timestamp).arg(level).arg(message);
    m_testDataLog.append(logLine);
    emit testDataLogChanged();
}

void XxxTestViewModel::incrementOperationCount()
{
    m_operationCount++;
    emit operationCountChanged();
}

} // namespace RCS
```

---

## ✅ 检查清单

在实现测试类 ViewModel 时，确保：

- [ ] 继承了正确的设备类 ViewModel
- [ ] 调用了父类构造函数
- [ ] 重写了需要增加日志的父类方法
- [ ] 在重写的方法中调用了父类方法
- [ ] 实现了日志记录功能
- [ ] 实现了测试统计功能
- [ ] 实现了至少一个高级测试功能
- [ ] 添加了详细的文档注释

---

## 📊 继承关系图

```
QObject
  └── BaseViewModel
        └── BaseDeviceViewModel
              ├── MotorViewModel
              │     └── MotorTestViewModel ⭐ (已实现)
              │
              ├── CylinderViewModel
              │     └── CylinderTestViewModel ⭐ (待实现)
              │
              ├── CameraViewModel
              │     └── CameraTestViewModel ⭐ (待实现)
              │
              ├── SerialTestViewModel ⭐ (待实现)
              │
              └── UdpTestViewModel ⭐ (待实现)
```

---

## 🎯 下一步工作

### 优先级 1: 实现基础设备类
1. CylinderViewModel (devices/)
2. CameraViewModel (devices/)
3. JoystickViewModel (devices/)

### 优先级 2: 实现对应的测试类
1. CylinderTestViewModel (testing/)
2. CameraTestViewModel (testing/)

### 优先级 3: 实现通用测试类
1. SerialTestViewModel (testing/)
2. UdpTestViewModel (testing/)

### 优先级 4: 实现配置测试类
1. DeviceConfigViewModel (configuration/)
2. DeviceConfigTestViewModel (testing/)

---

## 📚 参考资料

- [ViewModel 层架构设计文档](./ViewModel_Architecture_Design.md)
- [MotorTestViewModel 实现](../../src/viewmodels/testing/MotorTestViewModel.h)

---

**文档版本：** 1.0  
**创建日期：** 2025-11-27  
**最后更新：** 2025-11-27

