# ViewModel 层快速参考

## 🎯 核心原则

> **⭐ 测试类 ViewModel 继承对应的设备类 ViewModel**

---

## 📋 继承关系速查

| 测试类 ViewModel | 继承自 | 状态 |
|-----------------|--------|------|
| MotorTestViewModel | MotorViewModel | ✅ 已实现 |
| CylinderTestViewModel | CylinderViewModel | ⏳ 待实现 |
| CameraTestViewModel | CameraViewModel | ⏳ 待实现 |
| SerialTestViewModel | BaseDeviceViewModel | ⏳ 待实现 |
| UdpTestViewModel | BaseDeviceViewModel | ⏳ 待实现 |
| DeviceConfigTestViewModel | DeviceConfigViewModel | ⏳ 待实现 |

---

## 🔨 实现模板

### 头文件 (.h)

```cpp
#ifndef RCS_XXX_TEST_VIEWMODEL_H
#define RCS_XXX_TEST_VIEWMODEL_H

#include "../devices/XxxViewModel.h"  // ⭐ 包含设备类

namespace RCS {

class XxxTestViewModel : public XxxViewModel  // ⭐ 继承设备类
{
    Q_OBJECT
    
    // 测试专用属性
    Q_PROPERTY(QString testDataLog READ testDataLog NOTIFY testDataLogChanged)
    Q_PROPERTY(int operationCount READ operationCount NOTIFY operationCountChanged)
    
public:
    explicit XxxTestViewModel(quint8 deviceId = 1, QObject* parent = nullptr);
    
public slots:
    // 重写父类方法（增加日志）
    void someMethod() override;
    
    // 测试专用方法
    void clearLog();
    void runTest();
    
signals:
    void testDataLogChanged();
    void operationCountChanged();
    
private:
    QString m_testDataLog;
    int m_operationCount;
};

} // namespace RCS

#endif
```

### 实现文件 (.cpp)

```cpp
#include "XxxTestViewModel.h"

namespace RCS {

XxxTestViewModel::XxxTestViewModel(quint8 deviceId, QObject* parent)
    : XxxViewModel(deviceId, parent)  // ⭐ 调用父类构造函数
    , m_operationCount(0)
{
}

void XxxTestViewModel::someMethod()
{
    // 记录日志
    appendLog("执行操作");
    
    // 调用父类方法
    XxxViewModel::someMethod();  // ⭐ 调用父类方法
    
    // 增加计数
    m_operationCount++;
    emit operationCountChanged();
}

} // namespace RCS
```

---

## 📊 目录结构

```
src/viewmodels/
├── base/                   # 基类
│   ├── BaseViewModel
│   └── BaseDeviceViewModel
│
├── devices/                # 设备基础功能
│   ├── MotorViewModel      ✅
│   ├── CylinderViewModel   ⏳
│   └── CameraViewModel     ⏳
│
└── testing/                # 测试辅助功能
    ├── MotorTestViewModel          ✅ : MotorViewModel
    ├── CylinderTestViewModel       ⏳ : CylinderViewModel
    ├── CameraTestViewModel         ⏳ : CameraViewModel
    ├── SerialTestViewModel         ⏳ : BaseDeviceViewModel
    └── UdpTestViewModel            ⏳ : BaseDeviceViewModel
```

---

## ✅ 实现检查清单

- [ ] 继承了正确的父类
- [ ] 调用了父类构造函数
- [ ] 重写了需要增加日志的方法
- [ ] 在重写方法中调用了父类方法
- [ ] 实现了测试日志功能
- [ ] 实现了测试统计功能
- [ ] 添加了文档注释

---

## 🎓 示例：MotorTestViewModel

### 继承关系
```cpp
class MotorTestViewModel : public MotorViewModel
```

### 继承的功能
- motorId, targetSpeed, currentSpeed
- start(), stop(), emergencyStop()
- 设备连接状态管理

### 新增的功能
- 测试日志记录
- runSpeedTest() - 速度测试
- runPositionTest() - 位置测试
- runTorqueTest() - 力矩测试

### 重写的方法
```cpp
void start() override {
    appendLog("启动电机");
    MotorViewModel::start();  // 调用父类
    incrementOperationCount();
}
```

---

## 📚 相关文档

- [完整架构文档](./architecture/ViewModel_Architecture_Design.md)
- [实现指南](./architecture/Testing_ViewModel_Implementation_Guide.md)
- [实现状态](./IMPLEMENTATION_STATUS.md)

---

**版本：** 1.0  
**日期：** 2025-11-27

