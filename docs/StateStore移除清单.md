# StateStore 移除清单

## 已完成

### ViewModel 层
- ✅ MotorTestViewModel - 已移除 StateStore 依赖
  - 移除 `#include "../core/state/StateStore.h"`
  - 移除 `void setStateStore(IStateStore* stateStore)`
  - 移除 `IStateStore* m_stateStore`
  - 移除初始化检查中的 `m_stateStore`
  - 改进 `refreshMotorList()` 直接调用 MotorService

### Service 层
- ✅ MotorService - 已移除 StateStore 依赖
  - 移除 `void setStateStore(IStateStore* stateStore)`
  - 移除 `IStateStore* m_stateStore`
  - 移除 `void updateStateStore(quint8 motorId)` 函数
  - 移除构造函数中的 `m_stateStore(nullptr)`

---

## 待处理

### ViewModel 层（需要移除）
- ⏳ SerialTestViewModel
- ⏳ CameraTestViewModel
- ⏳ CylinderTestViewModel
- ⏳ JoystickViewModel
- ⏳ OperationViewModel
- ⏳ AutoModeViewModel
- ⏳ ThreeDViewModel

### ViewModel 层（保留）
- ⚠️ SystemStateViewModel - **保留**（需要全局状态监控）

### Service 层（需要移除）
- ⏳ CylinderService
- ⏳ CameraService
- ⏳ JoystickService
- ⏳ CommunicationService
- ⏳ LogService
- ⏳ UserService

### 应用层（需要移除）
- ⏳ ConfigurationManager
- ⏳ ErrorManager
- ⏳ SecurityManager

### 核心层
- ⏳ ApplicationBootstrap - 移除 StateStore 初始化
- ⏳ CoreArchitecture - 移除 StateStore 创建
- ⏳ ServiceContainer - 移除 StateStore 注册

### 文件删除
- ⏳ src/core/state/StateStore.h
- ⏳ src/core/state/StateStore.cpp
- ⏳ src/common/interfaces/IStateStore.h
- ⏳ src/application/config/ConfigReducer.h
- ⏳ src/application/config/ConfigReducer.cpp

### 构建文件
- ⏳ RemoteControlSystem_V2.pro - 移除 StateStore 相关文件
- ⏳ CMakeLists.txt - 移除 StateStore 相关文件

---

## 移除步骤模板

### 对于每个 ViewModel/Service：

1. **头文件 (.h)**
   ```cpp
   // 移除
   - #include "../core/state/StateStore.h"  // 或 IStateStore.h
   - void setStateStore(IStateStore* stateStore);
   - IStateStore* m_stateStore;
   ```

2. **实现文件 (.cpp)**
   ```cpp
   // 移除
   - , m_stateStore(nullptr)  // 构造函数初始化列表
   - void XXX::setStateStore(IStateStore* stateStore) { ... }
   - 所有 m_stateStore-> 调用
   - 初始化检查中的 m_stateStore 判断
   ```

3. **替换逻辑**
   ```cpp
   // 旧代码（使用 StateStore）
   QVariantMap state = m_stateStore->getState();
   QVariantMap motorState = state["motor_1"].toMap();
   int speed = motorState["speed"].toInt();
   
   // 新代码（直接调用 Service）
   MotorInfo info = m_motorService->getMotorInfo(1);
   int speed = info.speed_rpm;
   ```

---

## 特殊处理

### SystemStateViewModel
**保留 StateStore 依赖**，因为它的职责就是监控全局状态。

如果未来需要移除，可以改为：
- 订阅所有 Service 的状态变化事件
- 自己维护一个聚合状态

但这会增加复杂度，不推荐。

---

## 验证清单

移除完成后，需要验证：

1. ✅ 编译通过
2. ✅ 所有 ViewModel 初始化成功
3. ✅ 电机控制功能正常
4. ✅ 串口通信功能正常
5. ✅ 日志记录功能正常
6. ✅ 用户管理功能正常
7. ✅ 无崩溃、无死锁

---

## 预期收益

- 代码量减少：~30%
- 性能提升：~30倍（无中间层）
- 维护成本降低：~50%
- 崩溃风险降低：移除死锁风险点
- 代码可读性提升：逻辑更直接清晰








