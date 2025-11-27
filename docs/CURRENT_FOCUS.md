# 当前开发重点

## 🎯 当前阶段：电机测试模块

> **策略：** 先把电机测试 ViewModel 调试好，验证架构设计，再扩展到其他模块

---

## ✅ 已完成

### 1. 基础架构
- ✅ BaseViewModel
- ✅ BaseDeviceViewModel

### 2. 电机模块
- ✅ MotorViewModel (devices/)
- ✅ MotorTestViewModel (testing/)

---

## 📁 当前文件结构

```
src/viewmodels/
├── base/
│   ├── BaseViewModel.h/cpp           ✅
│   └── BaseDeviceViewModel.h/cpp     ✅
│
├── devices/
│   └── MotorViewModel.h/cpp          ✅
│
└── testing/
    └── MotorTestViewModel.h/cpp      ✅
```

---

## 🔨 MotorTestViewModel 功能清单

### 继承自 MotorViewModel 的功能
- ✅ motorId - 电机ID
- ✅ targetSpeed - 目标速度
- ✅ targetPosition - 目标位置
- ✅ targetTorque - 目标力矩
- ✅ controlMode - 控制模式
- ✅ currentSpeed - 当前速度
- ✅ currentPosition - 当前位置
- ✅ currentTorque - 当前力矩
- ✅ isRunning - 运行状态
- ✅ start() - 启动电机
- ✅ stop() - 停止电机
- ✅ emergencyStop() - 急停

### 新增的测试功能
- ✅ motorDataLog - 测试日志
- ✅ autoScroll - 自动滚动
- ✅ testStartTime - 测试开始时间
- ✅ testDuration - 测试持续时间
- ✅ operationCount - 操作计数
- ✅ errorCount - 错误计数
- ✅ isTestRunning - 测试运行状态
- ✅ currentTestType - 当前测试类型
- ✅ testProgress - 测试进度

### 测试方法
- ✅ clearLog() - 清空日志
- ✅ exportLog() - 导出日志
- ✅ startTestSession() - 开始测试会话
- ✅ endTestSession() - 结束测试会话
- ✅ stopCurrentTest() - 停止当前测试
- ✅ runSpeedTest() - 速度测试
- ✅ runPositionTest() - 位置测试
- ✅ runTorqueTest() - 力矩测试
- ✅ runComprehensiveTest() - 综合测试
- ✅ quickStartWithSpeed() - 快速启动
- ✅ quickMoveToPosition() - 快速移动
- ✅ applyTestPreset() - 应用预设

---

## 🧪 调试计划

### 阶段 1: 基础功能验证
- [ ] 创建 MotorTestViewModel 实例
- [ ] 验证属性绑定
- [ ] 验证继承的方法调用
- [ ] 验证日志记录功能

### 阶段 2: 测试功能验证
- [ ] 测试 clearLog()
- [ ] 测试 exportLog()
- [ ] 测试 startTestSession() / endTestSession()
- [ ] 测试操作计数和错误计数

### 阶段 3: 高级测试功能
- [ ] 测试 runSpeedTest()
- [ ] 测试 runPositionTest()
- [ ] 测试 runTorqueTest()
- [ ] 测试 stopCurrentTest()

### 阶段 4: UI 集成
- [ ] 在 QML 中使用 MotorTestViewModel
- [ ] 绑定所有属性
- [ ] 测试所有交互功能
- [ ] 性能优化

---

## [object Object]n
### 1. 依赖注入
```cpp
// 需要确保正确设置 MotorService
motorTestVM->setMotorService(m_motorService);
```

### 2. 信号连接
```cpp
// 需要连接 MotorService 的信号到 ViewModel
connect(m_motorService, &MotorService::motorStateChanged,
        this, &MotorViewModel::onMotorStateChanged);
```

### 3. 测试定时器
```cpp
// 确保测试定时器正确工作
m_testTimer->start(duration);
```

---

## 🎓 使用示例

### C++ 端
```cpp
// 创建实例
auto motorTestVM = new MotorTestViewModel(1, this);

// 设置服务
motorTestVM->setMotorService(m_motorService);

// 初始化
motorTestVM->initialize();

// 开始测试会话
motorTestVM->startTestSession();

// 运行速度测试
motorTestVM->runSpeedTest(0, 3000, 100, 500);

// 结束测试会话
motorTestVM->endTestSession();
```

### QML 端
```qml
MotorTestView {
    motorTestViewModel: motorTestVM
    
    // 使用继承的属性
    targetSpeed: motorTestViewModel.targetSpeed
    currentSpeed: motorTestViewModel.currentSpeed
    isRunning: motorTestViewModel.isRunning
    
    // 使用测试专用属性
    testLog: motorTestViewModel.motorDataLog
    testProgress: motorTestViewModel.testProgress
    
    // 调用方法
    onStartClicked: motorTestViewModel.start()
    onRunTestClicked: motorTestViewModel.runSpeedTest(0, 3000, 100, 500)
}
```

---

## 🚀 下一步（电机模块完成后）

1. **总结经验**
   - 记录遇到的问题和解决方案
   - 优化架构设计
   - 更新文档

2. **扩展到其他模块**
   - CylinderViewModel + CylinderTestViewModel
   - CameraViewModel + CameraTestViewModel
   - 其他设备...

3. **创建通用工具**
   - 测试日志基类
   - 测试统计基类
   - 测试报告生成器

---

## 📚 相关文档

- [ViewModel 架构设计](./architecture/ViewModel_Architecture_Design.md)
- [测试 ViewModel 实现指南](./architecture/Testing_ViewModel_Implementation_Guide.md)
- [快速参考](./QUICK_REFERENCE.md)

---

**版本：** 1.0  
**创建日期：** 2025-11-27  
**最后更新：** 2025-11-27  
**当前状态：** 🔨 开发中 - 专注电机测试模块

