# SolidWorks 变换矩阵的坐标系基准说明

## 核心问题

**变换矩阵中的位置和方向信息，是基于：**
1. ❓ **你建立的坐标系**（如 CS_Pivot_Shoulder）
2. ❓ **零件的建模原点**（Part Origin）

## 答案：取决于你的装配方式

### 情况1：使用自定义坐标系装配（推荐）

```
SolidWorks 装配体
├── Pivot_Shoulder 零件
│   ├── 零件建模原点：Part_Origin（比如在零件中心）
│   └── 用户建立的坐标系：CS_Pivot_Shoulder（在转轴中心）
│
└── 装配约束
    └── 使用 CS_Pivot_Shoulder 作为装配参考
        └── 计算变换矩阵
```

**变换矩阵的含义：**
- 矩阵表示的是：**零件建模原点** 在装配体坐标系中的位置和方向
- 但是，如果你用 CS_Pivot_Shoulder 来装配，SolidWorks 会计算一个变换，使得：
  - **CS_Pivot_Shoulder 的位置** = 你在装配体中指定的位置
  - **CS_Pivot_Shoulder 的方向** = 你在装配体中指定的方向

**关键理解：**
- ❌ 变换矩阵的 localOrigin **不是** CS_Pivot_Shoulder 的位置
- ✅ 变换矩阵的 localOrigin 是**零件建模原点**在装配体中的位置
- ✅ 但是，如果你装配时使用了 CS_Pivot_Shoulder，那么：
  - 零件的变换矩阵 = 使得 CS_Pivot_Shoulder 到达指定位置的变换

### 情况2：直接使用建模原点装配

```
SolidWorks 装配体
├── Pivot_Shoulder 零件
│   └── 零件建模原点：Part_Origin（在某个位置）
│
└── 装配约束
    └── 直接使用 Part_Origin 作为装配参考
        └── 计算变换矩阵
```

**变换矩阵的含义：**
- 矩阵直接表示：**零件建模原点** 在装配体坐标系中的位置和方向

## 实际问题：你的代码中 localOrigin 是什么？

### 从代码看

```cpp
// 提取原始矩阵的平移部分（节点的局部原点位置，相对于父节点）
// 这个位置就是SolidWorks中设置的坐标系原点
QVector3D localOrigin = originalMatrix.column(3).toVector3D();
```

**代码注释说**：`localOrigin` 是"SolidWorks中设置的坐标系原点"

**但是，实际上：**
- `localOrigin` 是**变换矩阵第4列**，表示**零件建模原点**在父节点坐标系中的位置
- 如果你的装配方式使得零件的建模原点和 CS_Pivot_Shoulder 重合，那么：
  - ✅ `localOrigin` = CS_Pivot_Shoulder 的位置
- 如果零件的建模原点和 CS_Pivot_Shoulder **不重合**，那么：
  - ⚠️ `localOrigin` ≠ CS_Pivot_Shoulder 的位置
  - `localOrigin` = 零件建模原点的位置

## 关键结论

### 1. 变换矩阵始终基于零件建模原点

无论你在 SolidWorks 中如何装配：
- ✅ 变换矩阵的 localOrigin（第4列）= **零件建模原点**在装配体中的位置
- ❌ 变换矩阵的 localOrigin ≠ 你建立的坐标系（CS_Pivot_Shoulder）的位置

### 2. 你建立的坐标系的作用

如果你建立了坐标系 CS_Pivot_Shoulder：
- 这个坐标系定义了你在装配体中想要使用的"参考点"和"方向"
- SolidWorks 会计算一个变换，使得：
  - CS_Pivot_Shoulder 在装配体中的位置 = 你指定的位置
  - CS_Pivot_Shoulder 在装配体中的方向 = 你指定的方向
- 这个变换会应用到整个零件上

### 3. 如何让代码的 localOrigin 等于你的坐标系位置？

**方法：在 SolidWorks 中，将零件的建模原点移动到你的坐标系位置**

```
步骤：
1. 打开零件文件
2. 建立坐标系 CS_Pivot_Shoulder（在转轴中心）
3. 移动零件的建模原点（Part Origin）到 CS_Pivot_Shoulder 的位置
   - 方法：使用"移动/复制实体"特征，将整个零件相对于坐标系移动
   - 或者：重建零件，以坐标系位置作为建模原点
4. 保存零件
5. 在装配体中使用这个坐标系进行装配
```

这样，变换矩阵的 localOrigin 就会等于你的坐标系位置了！

## 验证方法

在代码中打印节点的变换信息，然后与 SolidWorks 中的位置对比：

```cpp
qDebug() << "节点:" << nodeName;
qDebug() << "localOrigin:" << localOrigin;  // 这个应该等于零件建模原点在装配体中的位置
```

**对比：**
- 在 SolidWorks 中，查看零件的建模原点在装配体中的位置
- 在 SolidWorks 中，查看 CS_Pivot_Shoulder 在装配体中的位置
- 看哪个与代码中的 `localOrigin` 匹配

## 实际建议

### 推荐做法（确保旋转中心正确）

1. **在零件文件中：**
   - 建立坐标系 CS_Pivot_Shoulder（在转轴中心）
   - 将零件的建模原点移动到坐标系位置
   - 确保零件的几何体相对于建模原点正确布局

2. **在装配体文件中：**
   - 使用这个坐标系进行装配
   - 这样，变换矩阵的 localOrigin 就是转轴中心的位置

3. **结果：**
   - ✅ 代码中的 `localOrigin` = 你建立的坐标系位置 = 转轴中心
   - ✅ 旋转会围绕正确的中心进行

### 当前代码的行为

即使零件的建模原点不在你的坐标系位置：
- 代码仍然可以工作（旋转会围绕建模原点进行）
- 但旋转中心可能不在你期望的位置（转轴中心）
- 需要根据实际情况调整配置
