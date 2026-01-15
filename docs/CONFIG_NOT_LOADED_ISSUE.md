# 🐛 配置文件未生效问题

**问题**: 配置文件中设置 `"tracker_type": "csrt"`，但实际运行时使用的是 `KCF`

**日期**: 2026年1月15日

---

## 问题现象

### 配置文件内容
```json
{
    "ai_tracking": {
        "enabled": true,
        "type": "software",
        "tracker_type": "csrt"  // ← 配置的是 csrt
    }
}
```

### 实际运行日志
```
[INFO] 使用KCF跟踪器（推荐）  // ← 实际用的是 KCF
[PERF] 跟踪器类型= KCF        // ← 确认是 KCF
```

---

## 根本原因

**配置文件中的 `tracker_type` 字段没有被读取和传递到 `SoftwareTrackingConfig` 结构体！**

### 问题代码路径

1. **配置文件**: `config/device_config.json`
   ```json
   "tracker_type": "csrt"
   ```

2. **配置结构体**: `src/services/ai/AITrackingService.h`
   ```cpp
   struct SoftwareTrackingConfig {
       bool enabled = false;
       QString trackerType = "kcf";  // ← 默认值
   };
   ```

3. **配置读取**: ❌ **缺失！没有代码从 JSON 读取 `tracker_type` 到 `trackerType`**

4. **跟踪器创建**: `src/services/ai/AITrackingService.cpp`
   ```cpp
   // config.trackerType 永远是默认值 "kcf"
   if (config.trackerType.toLower() == "csrt") {
       tracker->setTrackerType(CSRT);  // 永远不会执行
   } else {
       tracker->setTrackerType(KCF);   // 总是执行这个
   }
   ```

---

## 缺失的代码

需要在相机注册时，从配置文件读取 `tracker_type` 并传递给 `SoftwareTrackingConfig`。

### 应该在哪里读取？

可能的位置：
1. `CameraService::registerCamera()` - 注册相机时读取配置
2. `CameraService::doInitialize()` - 初始化时批量读取所有相机配置
3. 某个配置解析函数 - 专门解析相机配置的地方

### 需要添加的代码示例

```cpp
// 伪代码：应该在某处添加
QJsonObject aiTracking = cameraConfig["ai_tracking"].toObject();
if (aiTracking["type"].toString() == "software") {
    SoftwareTrackingConfig config;
    config.enabled = aiTracking["enabled"].toBool();
    config.trackerType = aiTracking["tracker_type"].toString("kcf");  // ← 读取配置
    
    aiTrackingService->registerSoftwareTracker(cameraId, config);
}
```

---

## 临时解决方案

### 方案1: 修改默认值（已完成）

修改 `SoftwareTrackingConfig` 的默认值为 `"kcf"`，这样即使配置不生效，也会使用快速的 KCF。

```cpp
struct SoftwareTrackingConfig {
    QString trackerType = "kcf";  // 默认使用 KCF（快速）
};
```

**优点**: 立即生效，避免系统卡死  
**缺点**: 配置文件仍然不生效

### 方案2: 直接在代码中硬编码

在 `AITrackingService::registerSoftwareTracker()` 中强制使用 KCF：

```cpp
// 忽略配置，强制使用 KCF
tracker->setTrackerType(SoftwareAITracker::TrackerType::KCF);
```

**优点**: 简单直接  
**缺点**: 失去了配置灵活性

---

## 正确的解决方案

需要找到相机配置读取的代码，并添加 `tracker_type` 的读取逻辑。

### 步骤1: 找到相机配置读取的位置

搜索关键词：
- `registerCamera`
- `CameraParams`
- `ai_tracking`
- `QJsonObject.*camera`

### 步骤2: 添加配置读取代码

```cpp
// 读取 AI 跟踪配置
if (cameraJson.contains("ai_tracking")) {
    QJsonObject aiTracking = cameraJson["ai_tracking"].toObject();
    
    if (aiTracking["type"].toString() == "software") {
        SoftwareTrackingConfig config;
        config.enabled = aiTracking["enabled"].toBool(false);
        config.trackerType = aiTracking["tracker_type"].toString("kcf");  // ← 关键
        
        // 注册软件跟踪器
        m_aiTrackingService->registerSoftwareTracker(cameraId, config);
    }
    else if (aiTracking["type"].toString() == "hardware") {
        AITrackingConfig config;
        config.enabled = aiTracking["enabled"].toBool(false);
        config.aiModuleIp = aiTracking["ip"].toString();
        config.aiModulePort = aiTracking["port"].toInt(37260);
        
        // 注册硬件跟踪器
        m_aiTrackingService->registerHardwareTracker(cameraId, config);
    }
}
```

### 步骤3: 验证配置生效

重新编译运行后，应该看到：

```
// 配置 "csrt" 时
[WARN] 使用CSRT跟踪器，可能导致高CPU占用
[PERF] 跟踪器类型= CSRT

// 配置 "kcf" 时
[INFO] 使用KCF跟踪器（推荐）
[PERF] 跟踪器类型= KCF
```

---

## 为什么现在用的是 KCF？

因为我修改了两个地方：

1. **默认值改为 KCF**（刚才的修改）
   ```cpp
   QString trackerType = "kcf";  // 默认值
   ```

2. **判断逻辑**（之前的修改）
   ```cpp
   if (config.trackerType.toLower() == "csrt") {
       // 使用 CSRT
   } else {
       // 使用 KCF（默认）← 因为默认值是 "kcf"，所以走这里
   }
   ```

所以即使配置文件写的是 `"csrt"`，因为配置没有被读取，`config.trackerType` 仍然是默认值 `"kcf"`，所以最终使用的是 KCF。

---

## 下一步行动

### 紧急（今天）

✅ **已完成**: 修改默认值为 KCF，避免系统卡死

### 重要（本周）

⏳ **待完成**: 找到相机配置读取的代码，添加 `tracker_type` 读取逻辑

### 可选（下周）

- 添加配置验证
- 添加配置热重载
- 添加配置文档

---

## 如何验证配置是否生效？

### 测试步骤

1. 修改配置文件为 `"tracker_type": "csrt"`
2. 重新编译运行
3. 查看日志输出

### 预期结果

**配置生效**:
```
[WARN] 使用CSRT跟踪器，可能导致高CPU占用
```

**配置未生效**（当前状态）:
```
[INFO] 使用KCF跟踪器（推荐）
```

---

## 总结

| 问题 | 原因 | 状态 |
|------|------|------|
| 配置文件不生效 | 缺少配置读取代码 | ❌ 未修复 |
| 系统卡死 | 默认使用 CSRT | ✅ 已修复（改为 KCF） |
| 无法切换跟踪器 | 配置读取缺失 | ❌ 未修复 |

**当前状态**: 系统不会卡死了（因为强制使用 KCF），但配置文件仍然不生效。

**最终目标**: 找到并修复配置读取代码，让配置文件真正生效。

---

**报告人**: Kiro AI Assistant  
**日期**: 2026年1月15日
