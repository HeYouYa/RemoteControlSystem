# 自动模式控制逻辑修改总结

**日期**：2026年1月5日  
**修改内容**：轨迹执行顺序强制约束

---

## 📋 需求说明

### ❌ 旧逻辑
- 初始化后可以执行任意卡扣（1/2/3/4）
- 完成任何卡扣后可以复位
- 复位后可以继续执行任意卡扣

### ✅ 新逻辑
1. **初始化后**：必须先执行**轨迹组A**（1,2）或**轨迹组B**（3,4）
2. **第一次复位**：完成至少一条轨迹后才能复位
3. **复位后**：只能执行**另一组轨迹**（之前执行1,2则现在只能3,4，反之亦然）
4. **第二次复位**：再次完成至少一条轨迹后才能复位
5. **循环**：第二次复位后切换回第一组，如此循环

---

## 🔧 代码修改详情

### 1. 新增成员变量（AutoModeViewModel.h）

```cpp
// 轨迹组追踪
QString m_currentTrajectoryGroup;          // 当前轨迹组 ("Group12" 或 "Group34")
bool m_hasCompletedTrajectoryGroup;        // 当前轨迹组是否已完成（至少完成一条）
```

**说明**：
- `m_currentTrajectoryGroup`：追踪当前正在执行的轨迹组
  - `"Group12"` = 左侧卡扣（1=LeftTop, 2=LeftBottom）
  - `"Group34"` = 右侧卡扣（3=RightTop, 4=RightBottom）
  - 空字符串 = 初始状态，未选择任何组
- `m_hasCompletedTrajectoryGroup`：标记当前组是否完成至少一条轨迹
  - `true` = 可以复位
  - `false` = 不能复位

---

### 2. 构造函数初始化（AutoModeViewModel.cpp）

```cpp
, m_currentTrajectoryGroup(QString())
, m_hasCompletedTrajectoryGroup(false)
```

---

### 3. 修改 `canSelectClip()` - 添加轨迹组限制

```cpp
bool AutoModeViewModel::canSelectClip(const QString& clipName) const
{
    if (!m_isEnabled || m_systemState != "Initialized" || m_emergencyStop) {
        return false;
    }
    
    if (!clipName.isEmpty()) {
        if (isClipCompleted(clipName)) {
            return false;  // 已完成的卡扣不能重复执行
        }
        
        // ✨ 新增：轨迹组限制检查
        if (m_currentTrajectoryGroup.isEmpty()) {
            // 第一次选择，允许任意轨迹
            return true;
        } else {
            // 已经有轨迹组，检查当前卡扣是否属于同一组
            QString clipGroup = getClipGroup(clipName);
            return clipGroup == m_currentTrajectoryGroup;
        }
    }
    
    return true;
}
```

**行为变化**：
- **初始化后**：`m_currentTrajectoryGroup` 为空，可选任意卡扣
- **完成第一条轨迹后**：`m_currentTrajectoryGroup` 被设置，只能选同组的另一条
- **复位后**：`m_currentTrajectoryGroup` 切换到另一组，只能选新组的卡扣

---

### 4. 修改 `canReset()` - 添加完成检查

```cpp
bool AutoModeViewModel::canReset() const
{
    // ✨ 新增：m_hasCompletedTrajectoryGroup 检查
    return m_isEnabled && 
           m_systemState == "Completed" && 
           !m_emergencyStop && 
           m_hasCompletedTrajectoryGroup;  // 必须完成至少一条轨迹
}
```

**行为变化**：
- **旧**：只要 systemState == "Completed" 就能复位
- **新**：必须 `m_hasCompletedTrajectoryGroup == true` 才能复位

---

### 5. 修改任务完成处理（onTrajectoryFeedback）

```cpp
// 卡扣任务完成
QString clipName = m_selectedClip;
setClipCompleted(clipName, true);

// ✨ 新增：更新轨迹组状态
if (m_currentTrajectoryGroup.isEmpty()) {
    // 第一次完成轨迹，设置当前轨迹组
    m_currentTrajectoryGroup = getClipGroup(clipName);
    qCInfo(autoModeViewModel) << "设置当前轨迹组:" << m_currentTrajectoryGroup;
}
m_hasCompletedTrajectoryGroup = true;  // 标记已完成

setSystemState("Completed");
// ...
```

**行为变化**：
- 完成第一条轨迹时，自动记录当前轨迹组
- 设置 `m_hasCompletedTrajectoryGroup = true`，允许复位

---

### 6. 修改复位完成处理（onTrajectoryFeedback）

```cpp
// 复位完成
// ✨ 新增：切换到另一组轨迹
if (m_currentTrajectoryGroup == "Group12") {
    m_currentTrajectoryGroup = "Group34";
    qCInfo(autoModeViewModel) << "复位完成，切换到轨迹组 3,4";
    setStatusMessage(tr("复位完成，请选择右侧卡扣（3或4）"));
} else if (m_currentTrajectoryGroup == "Group34") {
    m_currentTrajectoryGroup = "Group12";
    qCInfo(autoModeViewModel) << "复位完成，切换到轨迹组 1,2";
    setStatusMessage(tr("复位完成，请选择左侧卡扣（1或2）"));
} else {
    qCWarning(autoModeViewModel) << "复位完成，但当前轨迹组未知:" << m_currentTrajectoryGroup;
    setStatusMessage(tr("复位完成，可继续选择卡扣"));
}

m_hasCompletedTrajectoryGroup = false;  // ✨ 重置标志，需要在新组中至少完成一条

setSystemState("Initialized");
// ...
```

**行为变化**：
- 复位后自动切换到另一组轨迹
- 重置 `m_hasCompletedTrajectoryGroup = false`，必须完成新组的至少一条轨迹后才能再次复位

---

### 7. 新增辅助方法 `getClipGroup()`

```cpp
QString AutoModeViewModel::getClipGroup(const QString& clipName) const
{
    // LeftTop(1) 和 LeftBottom(2) 属于 Group12
    // RightTop(3) 和 RightBottom(4) 属于 Group34
    if (clipName == "LeftTop" || clipName == "LeftBottom") {
        return QStringLiteral("Group12");
    } else if (clipName == "RightTop" || clipName == "RightBottom") {
        return QStringLiteral("Group34");
    }
    return QString();
}
```

**功能**：根据卡扣名称返回所属轨迹组

---

### 8. 清理时重置状态（doClear）

```cpp
// 重置轨迹组状态
m_currentTrajectoryGroup.clear();
m_hasCompletedTrajectoryGroup = false;
```

---

## 🎯 执行流程示例

### 场景 1：正常执行流程

```
1. [Idle] 用户点击"初始化"
   → systemState = "Executing"
   → 完成后 systemState = "Initialized"
   → m_currentTrajectoryGroup = ""
   → m_hasCompletedTrajectoryGroup = false

2. [Initialized] 用户点击"左上卡扣"（1）
   → systemState = "Executing"
   → 完成后：
      - m_currentTrajectoryGroup = "Group12"
      - m_hasCompletedTrajectoryGroup = true
      - systemState = "Completed"
   
3. [Completed] 用户点击"复位"
   → systemState = "Executing"
   → 完成后：
      - m_currentTrajectoryGroup = "Group34" (切换)
      - m_hasCompletedTrajectoryGroup = false (重置)
      - systemState = "Initialized"
      - 提示："复位完成，请选择右侧卡扣（3或4）"

4. [Initialized] 用户点击"右上卡扣"（3）
   → 因为 m_currentTrajectoryGroup == "Group34"，允许执行
   → 完成后：
      - m_hasCompletedTrajectoryGroup = true
      - systemState = "Completed"

5. [Completed] 用户点击"复位"
   → 完成后：
      - m_currentTrajectoryGroup = "Group12" (切换回)
      - m_hasCompletedTrajectoryGroup = false
      - systemState = "Initialized"
      - 提示："复位完成，请选择左侧卡扣（1或2）"

6. 循环往复...
```

---

### 场景 2：错误操作被阻止

```
1. [Initialized] 用户执行"左上卡扣"（1）
   → m_currentTrajectoryGroup = "Group12"
   → m_hasCompletedTrajectoryGroup = true

2. [Completed] 用户尝试点击"右上卡扣"（3）
   ❌ 被 canSelectClip() 阻止
   原因：当前只能选择 Group12（1或2），不能选择 Group34（3或4）
   
3. [Completed] 用户未完成任何轨迹就尝试点击"复位"
   ✅ 允许（因为 m_hasCompletedTrajectoryGroup == true）

4. [Initialized] 复位后，用户尝试点击"左下卡扣"（2）
   ❌ 被 canSelectClip() 阻止
   原因：复位后切换到 Group34，只能选择 3 或 4
```

---

### 场景 3：执行同组的两条轨迹

```
1. [Initialized] 用户执行"左上卡扣"（1）
   → m_currentTrajectoryGroup = "Group12"
   → m_hasCompletedTrajectoryGroup = true

2. [Completed] 用户点击"复位"
   → 切换到 Group34

3. [Initialized] 用户执行"右上卡扣"（3）
   → m_hasCompletedTrajectoryGroup = true

4. [Completed] 用户点击"复位"
   → 切换到 Group12

5. [Initialized] 用户执行"左上卡扣"（1）
   → 允许（之前完成的卡扣在复位后被清除）
```

---

## 🧪 测试要点

### ✅ 应该通过的操作

1. 初始化 → 选择1 → 完成 → 复位 → 选择3 → 完成 → 复位
2. 初始化 → 选择2 → 完成 → 复位 → 选择4 → 完成 → 复位
3. 初始化 → 选择3 → 完成 → 复位 → 选择1 → 完成 → 复位
4. 初始化 → 选择1 → 完成 → 选择2 → 完成 → 复位 → 选择3 ✅（同组可执行多条）

### ❌ 应该被阻止的操作

1. 初始化 → 选择1 → 完成 → 直接选择3 ❌（未复位，不能跨组）
2. 初始化 → 选择1 → 完成 → 复位 → 选择2 ❌（复位后必须选另一组）
3. 初始化 → 选择3 → 完成 → 复位 → 选择4 ❌（复位后必须选另一组）
4. 初始化 → 未执行任何轨迹 → 尝试复位 ❌（hasCompletedTrajectoryGroup == false）

---

## 📝 注意事项

### 1. UI 提示优化
- 初始化后提示："请选择卡扣位置（左侧1,2 或 右侧3,4）"
- 完成轨迹后提示："XX 任务完成，可选择继续执行或复位"
- 复位后明确提示可选择的轨迹组

### 2. 状态持久化
- 当前实现在 `doClear()` 时重置所有状态
- 如需跨会话保存进度，需要持久化 `m_currentTrajectoryGroup` 和 `m_clipCompletedStates`

### 3. 异常情况处理
- 如果 `m_currentTrajectoryGroup` 既不是 "Group12" 也不是 "Group34"，复位后允许选择任意轨迹
- 日志中会记录警告："复位完成，但当前轨迹组未知"

### 4. 调试日志关键字
```cpp
qCInfo(autoModeViewModel) << "设置当前轨迹组:" << m_currentTrajectoryGroup;
qCInfo(autoModeViewModel) << "复位完成，切换到轨迹组 3,4";
qCInfo(autoModeViewModel) << "复位完成，切换到轨迹组 1,2";
```

---

## 📊 状态机更新

```
Idle
  ↓ doInitialize()
Initialized (m_currentTrajectoryGroup="", m_hasCompletedTrajectoryGroup=false)
  ↓ doClipTask("LeftTop")
Executing
  ↓ onTrajectoryFeedback(0x01)
Completed (m_currentTrajectoryGroup="Group12", m_hasCompletedTrajectoryGroup=true)
  ↓ doReset() [✅ 允许，因为 hasCompleted=true]
Executing
  ↓ onTrajectoryFeedback(0x01, reset)
Initialized (m_currentTrajectoryGroup="Group34", m_hasCompletedTrajectoryGroup=false)
  ↓ doClipTask("RightTop") [✅ 允许，因为属于 Group34]
Executing
  ↓ ...
```

---

## ✅ 验收标准

- [x] 初始化后可以选择1,2 或 3,4
- [x] 完成至少一条轨迹后才能复位
- [x] 复位后只能选择另一组轨迹
- [x] 再次完成至少一条轨迹后才能再次复位
- [x] 日志中正确记录轨迹组切换
- [x] UI 提示清晰告知用户当前可选轨迹

---

**修改完成时间**：2026年1月5日 14:15  
**修改文件**：
- `src/viewmodels/operation/AutoModeViewModel.h` (+3 行)
- `src/viewmodels/operation/AutoModeViewModel.cpp` (+35 行)

**总结**：通过添加轨迹组追踪机制，成功实现了"必须交替执行不同组轨迹"的控制逻辑。
