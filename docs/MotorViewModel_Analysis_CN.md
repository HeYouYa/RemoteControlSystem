# 电机 ViewModel 多电机支持分析

## 📊 问题分析

### 你的问题
1. 电机有6个，需要同时显示6个电机的数据
2. 当前的 MotorViewModel 能否实现？
3. MotorService 能否实现？
4. 是否需要修改？

## ✅ 分析结果

### 1. MotorService **完全支持多电机** ✅

**无需任何修改！**

```cpp
// MotorService.h - 已有的接口

// 注册电机 (支持 motorId 1-6)
bool registerMotor(quint8 motorId, const MotorParams& params);

// 控制电机 (带 motorId 参数)
bool controlMotor(quint8 motorId, MotorControlType controlType, qint16 value);

// 停止电机 (带 motorId 参数)
bool stopMotor(quint8 motorId);

// 获取电机状态 (带 motorId 参数)
MotorInfo getMotorState(quint8 motorId) const;

// 信号也带 motorId 区分
signals:
    void motorStateChanged(quint8 motorId, const MotorInfo& info);
    void motorError(quint8 motorId, const QString& error);
```

**结论：你的 MotorService 设计非常完善，已经完美支持6个电机！**

---

### 2. MotorViewModel **原来不支持多电机** ❌

**问题：**
- ❌ 没有 `motorId` 属性
- ❌ 无法区分是哪个电机
- ❌ 调用 Service 时无法传递 `motorId`

**解决方案：已完成修改** ✅

```cpp
// 修改后的 MotorViewModel

class MotorViewModel : public BaseDeviceViewModel
{
    Q_OBJECT
    
    // ✅ 新增：电机ID属性
    Q_PROPERTY(quint8 motorId READ motorId WRITE setMotorId NOTIFY motorIdChanged)
    
public:
    // ✅ 修改：构造函数接受 motorId
    explicit MotorViewModel(quint8 motorId = 1, QObject* parent = nullptr);
    
    // ✅ 所有 Service 调用都带上 motorId
    void start() {
        m_motorService->controlMotor(m_motorId, MotorControlType::Speed, m_targetSpeed);
    }
    
private:
    quint8 m_motorId;  // ✅ 电机ID (1-6)
};
```

---

## 🎯 推荐方案：**直接使用多个 MotorViewModel 实例**

### 为什么不需要 MotorListViewModel？

| 对比项 | 多实例方案 | ListViewModel方案 |
|--------|-----------|------------------|
| **复杂度** | ✅ 简单 | ❌ 复杂 |
| **灵活性** | ✅ 高（每个独立） | ❌ 低（必须通过List） |
| **维护成本** | ✅ 低 | ❌ 高（多一个类） |
| **QML使用** | ✅ 直观 | ❌ 需要额外封装 |
| **是否过度设计** | ✅ 否 | ❌ 是（6个电机不需要） |

---

## 🔧 实现方式

### 方式1：在 ApplicationBootstrap 中创建

```cpp
void ApplicationBootstrap::registerViewModels()
{
    auto motorService = m_container->resolve<MotorService>();
    
    // 创建6个电机 ViewModel
    for (quint8 i = 1; i <= 6; ++i) {
        auto motorVM = new MotorViewModel(i, this);
        motorVM->setMotorService(motorService);
        motorVM->initialize();
        motorVM->connectDevice();
        
        // 暴露给 QML
        QString qmlName = QString("motor%1ViewModel").arg(i);
        m_qmlEngine->rootContext()->setContextProperty(qmlName, motorVM);
    }
}
```

### 方式2：在 QML 中使用

```qml
// MotorControlPanel.qml

ColumnLayout {
    // 电机1
    MotorCard {
        motorViewModel: motor1ViewModel
    }
    
    // 电机2
    MotorCard {
        motorViewModel: motor2ViewModel
    }
    
    // ... 电机3-6
}
```

### 方式3：使用 ListView

```qml
ListView {
    model: ListModel {
        Component.onCompleted: {
            append({ "vm": motor1ViewModel })
            append({ "vm": motor2ViewModel })
            append({ "vm": motor3ViewModel })
            append({ "vm": motor4ViewModel })
            append({ "vm": motor5ViewModel })
            append({ "vm": motor6ViewModel })
        }
    }
    
    delegate: MotorCard {
        motorViewModel: model.vm
    }
}
```

---

## 🔄 信号处理机制

每个 MotorViewModel 会自动过滤只处理自己的 motorId：

```cpp
// MotorViewModel::setMotorService()

connect(m_motorService, &MotorService::motorStateChanged,
        this, [this](quint8 motorId, const MotorInfo& info) {
    // ✅ 只处理自己的 motorId
    if (motorId == m_motorId) {
        onMotorStateChanged(info);
    }
});
```

**流程：**
```
MotorService 发送信号
  ↓
motorStateChanged(motorId=3, info)
  ↓
6个 MotorViewModel 都收到信号
  ↓
MotorViewModel(motorId=1) → 忽略 ❌
MotorViewModel(motorId=2) → 忽略 ❌
MotorViewModel(motorId=3) → 处理 ✅  ← 只有这个处理
MotorViewModel(motorId=4) → 忽略 ❌
MotorViewModel(motorId=5) → 忽略 ❌
MotorViewModel(motorId=6) → 忽略 ❌
```

---

## 📋 修改清单

### ✅ 已完成的修改

1. **MotorViewModel.h**
   - ✅ 添加 `Q_PROPERTY(quint8 motorId ...)`
   - ✅ 添加 `quint8 motorId()` getter
   - ✅ 添加 `void setMotorId(quint8 id)` setter
   - ✅ 添加 `void motorIdChanged()` 信号
   - ✅ 修改构造函数 `MotorViewModel(quint8 motorId, ...)`
   - ✅ 添加 `void onMotorStateChanged(const MotorInfo& info)` 方法
   - ✅ 添加 `quint8 m_motorId` 成员变量

2. **MotorViewModel.cpp**
   - ✅ 修改构造函数初始化 `m_motorId`
   - ✅ 实现 `setMotorId()` 方法
   - ✅ 修改 `setMotorService()` 连接信号并过滤 motorId
   - ✅ 修改 `start()` 调用 `controlMotor(m_motorId, ...)`
   - ✅ 修改 `stop()` 调用 `stopMotor(m_motorId)`
   - ✅ 修改 `emergencyStop()` 调用 `stopMotor(m_motorId)`
   - ✅ 修改 `connectDevice()` 调用 `isMotorRegistered(m_motorId)`
   - ✅ 修改 `updateStatus()` 调用 `getMotorState(m_motorId)`
   - ✅ 实现 `onMotorStateChanged()` 处理电机状态更新

### ❌ 无需修改

1. **MotorService.h** - 无需修改 ✅
2. **MotorService.cpp** - 无需修改 ✅

---

## 🎉 总结

### 最终答案

**问题1：我的电机服务需要修改吗？**
- ✅ **不需要！** MotorService 已经完美支持多电机

**问题2：直接修改 MotorViewModel 支持多电机更好吗？**
- ✅ **是的！** 这是最简单、最直接的方案

**问题3：需要创建 MotorListViewModel 吗？**
- ❌ **不需要！** 对于6个电机来说是过度设计

### 优势

1. ✅ **MotorService 无需修改** - 已完美支持
2. ✅ **改动最小** - 只修改 MotorViewModel
3. ✅ **架构清晰** - 1个 ViewModel = 1个电机
4. ✅ **易于理解** - 符合单一职责原则
5. ✅ **QML 友好** - 可灵活控制每个电机
6. ✅ **信号自动过滤** - 每个 ViewModel 只处理自己的数据

### 使用示例

```cpp
// 创建6个电机
for (quint8 i = 1; i <= 6; ++i) {
    auto motor = new MotorViewModel(i, this);
    motor->setMotorService(motorService);
    motor->initialize();
}

// 独立控制
motor1->setTargetSpeed(1000);
motor1->start();

motor2->setTargetSpeed(-500);
motor2->start();
```

**完美！[object Object]

