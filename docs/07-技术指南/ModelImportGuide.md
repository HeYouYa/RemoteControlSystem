# 远程遥控系统 3D 模型导入与使用流程（Qt 5.12 + Qt3D）

## 一、总体结论
- 当前运行环境：Qt 5.12 + Qt3D，支持 gltf、fbx（assimp 插件），不支持 glb。
- 推荐模型格式：FBX（二进制，7.4）。glTF 在 Qt 5.12 下与 qrc（资源内嵌）等组合存在兼容性问题。
- 交互与控制分工：QML 负责 UI，三维操作集中在后端 C++ 适配器 `ThreeDSceneAdapter`。

## 二、当前系统架构

### 1. 核心组件
```
┌─────────────────────────────────────────────────────────────────────┐
│                          QML 视图层                                  │
│  ┌──────────────────────┐    ┌─────────────────────────────────┐   │
│  │  ThreeDView.qml      │    │ OperationalThreeDView.qml       │   │
│  │  (开发者视图-完整)    │    │ (操作界面-精简)                  │   │
│  └──────────┬───────────┘    └────────────┬────────────────────┘   │
└─────────────┼─────────────────────────────┼─────────────────────────┘
              │                             │
              ▼                             ▼
┌─────────────────────────────────────────────────────────────────────┐
│                       ThreeDViewModel                               │
│  - 管理 ThreeDSceneAdapter                                          │
│  - 监听 MotorService / CylinderService 状态变化                      │
│  - 双层节流/合并机制（60FPS 刷新）                                    │
└────────────────────────────┬────────────────────────────────────────┘
                             │
                             ▼
┌─────────────────────────────────────────────────────────────────────┐
│                      ThreeDSceneAdapter                             │
│  - 加载 3d_mapping.json 映射配置                                     │
│  - 解析 FBX 模型节点树                                               │
│  - 将电机/油缸 ID 映射到 3D 节点                                     │
│  - 应用旋转(rotation)/平移(translation)变换                          │
└─────────────────────────────────────────────────────────────────────┘
```

### 2. 关键文件位置
| 文件 | 路径 | 说明 |
|------|------|------|
| 适配器头文件 | `src/viewmodels/ThreeDSceneAdapter.h` | 3D场景适配器定义 |
| 适配器实现 | `src/viewmodels/ThreeDSceneAdapter.cpp` | 3D场景适配器实现 |
| ViewModel头文件 | `src/viewmodels/ThreeDViewModel.h` | 3D视图ViewModel定义 |
| ViewModel实现 | `src/viewmodels/ThreeDViewModel.cpp` | 3D视图ViewModel实现 |
| 开发者3D视图 | `resources/qml/views/developer/ThreeDView.qml` | 完整调试功能 |
| 操作界面3D视图 | `resources/qml/components/operation/OperationalThreeDView.qml` | 精简版 |
| 映射配置 | `config/3d_mapping.json` | 电机/油缸→3D节点映射 |
| 模型文件 | `resources/models/MainAssembly_fixed.fbx` | 当前使用的FBX模型 |
| 资源清单 | `resources/qml.qrc` | Qt资源文件 |

### 3. 映射配置格式（3d_mapping.json）
```json
{
    "version": "1.0",
    "model": {
        "file": "qrc:/models/MainAssembly_fixed.fbx",
        "base_rotation": { "x": 90, "y": 0, "z": 0 }
    },
    "motors": {
        "1": {
            "node_name": "Pivot_RoboticArm_Shoulder",
            "transform_type": "rotation",
            "axis": "x",
            "scale": 1.0,
            "offset": 0.0,
            "min_value": -1000,
            "max_value": 1000,
            "comment": "电机1 - 肩关节旋转"
        }
    },
    "cylinders": {
        "1": {
            "node_name": "Cylinder1_Piston",
            "transform_type": "translation",
            "axis": "z",
            "scale": 0.01,
            "offset": 0.0,
            "min_value": 0.0,
            "max_value": 150.0,
            "comment": "油缸1 - 活塞伸缩"
        }
    }
}
```

**配置字段说明：**
| 字段 | 类型 | 说明 |
|------|------|------|
| `node_name` | string | 3D模型中的节点名称（必须与FBX中的节点名完全匹配） |
| `transform_type` | string | 变换类型：`rotation`（旋转）或 `translation`（平移） |
| `axis` | string | 变换轴：`x`、`y` 或 `z` |
| `scale` | double | 缩放系数（单位转换：如度→度、mm→m等） |
| `offset` | double | 偏移量（零位校正） |
| `min_value` | double | 最小限位值 |
| `max_value` | double | 最大限位值 |

## 三、SolidWorks 模型预处理流程

### 1. 简化（Simplify）
- 删除与运动学无关的零部件：螺栓、螺母、垫片、标识贴、线束等装饰件。
- 将永不相对运动的零件合并为一个子装配体（如壳体、底座、支撑板），以降低层级与面数。
- 统一单位为毫米，清除负缩放与非均匀缩放。

### 2. 改名（Rename）
- 全部使用英文名称并加统一前缀（中文名称会乱码）；名称用于在 Qt 中按名查找与控制部件。
- **当前系统命名规范：**

| 前缀 | 用途 | 示例 |
|------|------|------|
| `Pivot_` | 旋转关节/电机驱动件 | `Pivot_Shoulder`, `Pivot_Elbow`, `Pivot_Wrist` |
| `Motor{N}_Joint` | 通用电机关节（备选） | `Motor1_Joint`, `Motor2_Joint` |
| `Cylinder{N}_Piston` | 油缸活塞/直线运动件 | `Cylinder1_Piston`, `Cylinder2_Piston` |
| `Cylinder{N}_Body` | 油缸缸体（静态参考） | `Cylinder1_Body` |
| `Static_` | 静态件/不运动部件 | `Static_Base`, `Static_Frame` |
| `Assembly_` | 子装配体/组件 | `Assembly_Arm`, `Assembly_Gripper` |

### 3. 分层（Hierarchy）— 运动学层级设计

**核心原则：** "父驱动子"的运动学关系

```
Assembly_Root (根装配体)
├── Static_Base (固定底座)
├── Pivot_Shoulder (电机1驱动 - 肩关节)
│   ├── Static_Arm_Upper (上臂静态件)
│   ├── Cylinder1_Body (油缸1缸体)
│   │   └── Cylinder1_Piston (油缸1活塞 - 伸缩)
│   └── Pivot_Elbow (电机2驱动 - 肘关节)
│       ├── Static_Arm_Lower (下臂静态件)
│       ├── Cylinder2_Body (油缸2缸体)
│       │   └── Cylinder2_Piston (油缸2活塞)
│       └── Pivot_Wrist (电机3驱动 - 腕关节)
│           └── Assembly_Gripper (夹爪组件)
└── ...
```

**层级设计要点：**
1. 每个 `Pivot_` 节点下仅包含"该关节实际运动的几何体"
2. 子节点会继承父节点的变换（随动效果）
3. 静态件与其依附的运动件放在同一父节点下
4. 油缸的"缸体"与"活塞"分离，活塞作为缸体的子节点

### 4. 建系（Coordinate Setup）
- 为每个运动件（`Pivot_`）建立局部坐标系，原点与轴向对齐真实机构：
  - **旋转关节：** 原点在转轴中心；局部旋转轴（通常是 X/Y/Z 之一）严格对齐实际轴向
  - **直线关节：** 原点在行程零位；沿局部轴定义正向位移

- **建系流程示例（以机械臂肩关节为例）：**
  1. 以电机内部圆柱面为参考设置基准轴
  2. 以连杆前后两面为参考设置基准面
  3. 基准轴与基准面相交点即为转轴中心，设为原点
  4. 建立坐标系：旋转轴取基准轴方向，按右手定则确定其他轴
  5. 命名坐标系：`CS_Pivot_Shoulder`

### 5. 导出（面向 Qt）
- 目标：保留装配层级、节点名、父子关系、局部坐标、枢轴（Pivot）、单位与坐标系
- 不推荐 OBJ：OBJ 基本是"纯网格"，没有装配树，关节信息难以还原

- **推荐导出链：**
  1. **SolidWorks → STEP（AP214/AP242）：** 保留 NURBS/精确几何、装配结构、命名、颜色、单位
  2. **FreeCAD 导入 STEP 并导出 glTF：**
     - 勾选"使用 LinkGroup"
     - 展开"复合体形状"
     - CodePage 选择 `UTF-8`
     - 模式选择"单个文档"
  3. **assimp 将 glTF 转换为 FBX 7.4（二进制）：**
     ```bash
     sudo apt-get update && sudo apt-get install -y assimp-utils
     assimp export input.gltf output.fbx -f fbx
     ```

### 6. 元数据映射表（供 Qt 驱动）

根据当前系统配置，维护以下映射表：

**电机映射（旋转关节）：**
| 电机ID | 节点名称 | 变换类型 | 轴 | 缩放 | 限位 | 说明 |
|--------|----------|----------|-----|------|------|------|
| 1 | Pivot_RoboticArm_Shoulder | rotation | x | 1.0 | ±1000° | 肩关节 |
| 2 | Motor2_Joint | rotation | y | 1.0 | ±1000° | 俯仰关节 |
| 3 | Motor3_Joint | rotation | x | 1.0 | ±1000° | 电机3 |
| 4 | Motor4_Joint | rotation | z | 1.0 | ±1000° | 电机4 |
| 5 | Motor5_Joint | rotation | y | 1.0 | ±1000° | 电机5 |
| 6 | Motor6_Joint | rotation | x | 1.0 | ±1000° | 电机6 |

**油缸映射（直线运动）：**
| 油缸ID | 节点名称 | 变换类型 | 轴 | 缩放 | 限位 | 说明 |
|--------|----------|----------|-----|------|------|------|
| 1 | Cylinder1_Piston | translation | z | 0.01 | 0~150mm | 油缸1活塞 |
| 2 | Cylinder2_Piston | translation | z | 0.01 | 0~150mm | 油缸2活塞 |
| 3 | Cylinder3_Piston | translation | z | 0.01 | 0~150mm | 油缸3活塞 |
| 4 | Cylinder4_Piston | translation | y | 0.01 | 0~150mm | 油缸4活塞 |
| 5 | Cylinder5_Piston | translation | y | 0.01 | 0~150mm | 油缸5活塞 |
| 6 | Cylinder6_Piston | translation | x | 0.01 | 0~150mm | 油缸6活塞 |

## 四、加入到项目并加载

### 1) 放置文件
- 将 FBX（及贴图，如未嵌入）放到 `resources/models/`

### 2) 加入资源
- 在 `resources/qml.qrc` 追加：
  ```xml
  <file>models/YourModel.fbx</file>
  ```
  - 若有贴图且未嵌入，也要一并加入 qrc

### 3) 更新映射配置
- 修改 `config/3d_mapping.json`：
  ```json
  {
      "model": {
          "file": "qrc:/models/YourModel.fbx",
          "base_rotation": { "x": 90, "y": 0, "z": 0 }
      },
      "motors": { ... },
      "cylinders": { ... }
  }
  ```

### 4) 验证节点名称
- 运行程序，打开开发者视图中的"三维视图"
- 查看控制台输出的节点树，确认节点名称与映射配置匹配
- 使用 `threeDSceneAdapter.getAvailableNodes()` 获取可用节点列表
- 使用 `threeDSceneAdapter.debugPrintNodeTree()` 打印完整节点树

## 五、QML 接口参考

### ThreeDSceneAdapter 接口

```qml
// 属性
property bool isReady           // 是否就绪
property string status          // 当前状态描述
property int motorCount         // 已映射电机数量
property int cylinderCount      // 已映射油缸数量

// 方法
function loadMappingConfig(configPath: string): bool   // 加载映射配置
function setRootEntity(rootEntity: Entity): void       // 设置根实体
function updateMotorPosition(motorId: int, position: double): void    // 更新电机位置
function updateCylinderPosition(cylinderId: int, position: double): void  // 更新油缸位置
function getAvailableNodes(): QStringList              // 获取可用节点列表
function debugPrintNodeTree(): void                    // 打印节点树

// 信号
signal mappingLoaded(success: bool, message: string)   // 映射加载完成
signal nodeNotFound(nodeName: string)                  // 节点未找到
```

### ThreeDViewModel 接口

```qml
// 属性
property ThreeDSceneAdapter sceneAdapter  // 场景适配器
property bool autoUpdate                  // 是否自动更新
property string status                    // 状态描述

// 方法
function initialize(): void                                    // 初始化
function startMonitoring(): void                               // 开始监听设备状态
function stopMonitoring(): void                                // 停止监听
function manualUpdateMotor(motorId: int, position: double): void    // 手动更新电机
function manualUpdateCylinder(cylinderId: int, position: double): void  // 手动更新油缸
function loadMapping(path: string): bool                       // 加载映射
function syncAllFromState(): void                              // 同步所有状态

// 信号
signal initialized()  // 初始化完成
```

## 六、使用示例

### QML 中加载模型并绑定状态

```qml
import Qt3D.Core 2.0
import Qt3D.Render 2.0

Entity {
    id: machineEntity
    components: [
        Transform { id: machineXf },
        SceneLoader {
            id: loader
            source: "qrc:/models/MainAssembly_fixed.fbx"
            onStatusChanged: {
                if (status === SceneLoader.Ready) {
                    // 1. 矫正模型旋转（FBX Y-up → Qt Z-up）
                    machineXf.rotationX = 90
                    
                    // 2. 加载映射配置
                    threeDViewModel.loadMapping("config/3d_mapping.json")
                    
                    // 3. 设置根实体
                    threeDSceneAdapter.setRootEntity(machineEntity)
                    
                    // 4. 同步当前状态
                    threeDViewModel.syncAllFromState()
                }
            }
        }
    ]
}
```

### 手动测试电机/油缸

```qml
// 手动更新电机位置（用于调试）
Button {
    text: "电机1旋转90°"
    onClicked: threeDViewModel.manualUpdateMotor(1, 90)
}

// 手动更新油缸位置（用于调试）
Slider {
    from: 0; to: 150
    onValueChanged: threeDViewModel.manualUpdateCylinder(1, value)
}
```

## 七、故障排查（FAQ）

### 问题1：节点未找到
- **现象：** 控制台输出 `警告：未找到电机X的节点: NodeName`
- **排查：**
  1. 检查 `3d_mapping.json` 中的 `node_name` 是否与模型中的节点名称完全匹配（区分大小写）
  2. 调用 `threeDSceneAdapter.debugPrintNodeTree()` 查看实际节点名称
  3. 确认模型加载状态为 `SceneLoader.Ready` 后再设置映射

### 问题2：模型不运动或运动方向错误
- **排查：**
  1. 检查 `transform_type` 是否正确（rotation vs translation）
  2. 检查 `axis` 是否与模型坐标系一致
  3. 调整 `scale` 或添加负号反转方向
  4. 检查模型层级是否正确（父节点变换会影响子节点）

### 问题3：glTF 加载失败
- **现象：** Qt 5.12 + qrc 下报 "no default scene"
- **解决：** 使用 FBX 格式替代 glTF

### 问题4：模型显示方向不正确
- **解决：** 调整 `machineXf.rotationX = 90`（FBX 通常是 Y-up，Qt3D 是 Z-up）

### 问题5：自动更新不工作
- **排查：**
  1. 检查 `threeDViewModel.autoUpdate` 是否为 `true`
  2. 确认 MotorService/CylinderService 已正确注入
  3. 查看控制台是否有 `已连接 XXXService 信号` 的日志

## 八、当前模型分析与重构建议

### 现状分析
根据当前 `3d_mapping.json` 配置：
- 只有 `Pivot_RoboticArm_Shoulder` 使用了规范命名
- `Motor2_Joint` ~ `Motor6_Joint` 使用了通用命名，缺乏语义
- 油缸命名 `Cylinder{N}_Piston` 规范但缺乏功能描述

### 建议的节点重命名方案

**电机/旋转关节（根据实际机构功能命名）：**
| 旧名称 | 新名称建议 | 说明 |
|--------|------------|------|
| Pivot_RoboticArm_Shoulder | Pivot_Arm_Shoulder | 肩关节（保持） |
| Motor2_Joint | Pivot_Arm_Elbow | 肘关节 |
| Motor3_Joint | Pivot_Arm_Wrist | 腕关节 |
| Motor4_Joint | Pivot_Platform_Yaw | 平台偏航 |
| Motor5_Joint | Pivot_Platform_Pitch | 平台俯仰 |
| Motor6_Joint | Pivot_Gripper_Roll | 夹爪旋转 |

**油缸/直线运动（根据实际功能命名）：**
| 旧名称 | 新名称建议 | 说明 |
|--------|------------|------|
| Cylinder1_Piston | Cylinder_Arm_Extend_Piston | 手臂伸缩缸活塞 |
| Cylinder2_Piston | Cylinder_Lift_Piston | 升降缸活塞 |
| Cylinder3_Piston | Cylinder_Tilt_Piston | 倾斜缸活塞 |
| Cylinder4_Piston | Cylinder_Gripper_Open_Piston | 夹爪开合缸活塞 |
| Cylinder5_Piston | Cylinder_Support_Piston | 支撑缸活塞 |
| Cylinder6_Piston | Cylinder_Aux_Piston | 辅助缸活塞 |

### 建议的装配层级结构

```
Assembly_Machine_Root
├── Static_Base (固定底座/安装座)
│
├── Assembly_Platform (平台组件)
│   ├── Pivot_Platform_Yaw (平台偏航 - 电机4)
│   │   └── Pivot_Platform_Pitch (平台俯仰 - 电机5)
│   │       └── Static_Platform_Top (平台顶面)
│   │
│   ├── Cylinder_Lift_Body (升降缸缸体)
│   │   └── Cylinder_Lift_Piston (升降缸活塞 - 油缸2)
│   │
│   └── Cylinder_Support_Body (支撑缸缸体)
│       └── Cylinder_Support_Piston (支撑缸活塞 - 油缸5)
│
├── Assembly_Arm (机械臂组件)
│   ├── Pivot_Arm_Shoulder (肩关节 - 电机1)
│   │   ├── Static_Arm_Upper (上臂)
│   │   │
│   │   ├── Cylinder_Arm_Extend_Body (伸缩缸缸体)
│   │   │   └── Cylinder_Arm_Extend_Piston (伸缩缸活塞 - 油缸1)
│   │   │
│   │   └── Pivot_Arm_Elbow (肘关节 - 电机2)
│   │       ├── Static_Arm_Lower (下臂)
│   │       │
│   │       ├── Cylinder_Tilt_Body (倾斜缸缸体)
│   │       │   └── Cylinder_Tilt_Piston (倾斜缸活塞 - 油缸3)
│   │       │
│   │       └── Pivot_Arm_Wrist (腕关节 - 电机3)
│   │           └── Assembly_EndEffector (末端执行器)
│
└── Assembly_Gripper (夹爪组件)
    ├── Pivot_Gripper_Roll (夹爪旋转 - 电机6)
    │   └── Static_Gripper_Frame (夹爪框架)
    │
    ├── Cylinder_Gripper_Open_Body (开合缸缸体)
    │   └── Cylinder_Gripper_Open_Piston (开合缸活塞 - 油缸4)
    │
    └── Cylinder_Aux_Body (辅助缸缸体)
        └── Cylinder_Aux_Piston (辅助缸活塞 - 油缸6)
```

## 九、实施步骤

### 步骤1：在建模软件中重命名和重组层级
1. 打开 SolidWorks 装配体
2. 按照上述建议重命名各零件/子装配体
3. 调整父子层级关系
4. 为每个运动件设置正确的局部坐标系

### 步骤2：导出新模型
```bash
# 1. SolidWorks 导出为 STEP
# 2. FreeCAD 转换为 glTF
# 3. assimp 转换为 FBX
assimp export model.gltf model_v2.fbx -f fbx
```

### 步骤3：更新配置文件
修改 `config/3d_mapping.json`：
```json
{
    "version": "2.0",
    "model": {
        "file": "qrc:/models/model_v2.fbx",
        "base_rotation": { "x": 90, "y": 0, "z": 0 }
    },
    "motors": {
        "1": {
            "node_name": "Pivot_Arm_Shoulder",
            "transform_type": "rotation",
            "axis": "x",
            "scale": 1.0,
            "offset": 0.0,
            "min_value": -170,
            "max_value": 170,
            "comment": "电机1 - 肩关节"
        },
        ...
    },
    "cylinders": {
        "1": {
            "node_name": "Cylinder_Arm_Extend_Piston",
            "transform_type": "translation",
            "axis": "z",
            "scale": 0.001,
            "offset": 0.0,
            "min_value": 0.0,
            "max_value": 150.0,
            "comment": "油缸1 - 手臂伸缩"
        },
        ...
    }
}
```

### 步骤4：测试验证
1. 启动应用，打开开发者视图 → 三维视图
2. 检查控制台，确认所有节点映射成功
3. 使用手动滑块测试各电机/油缸运动
4. 开启自动更新，连接实际设备验证

---

以上流程已在当前项目验证可用；若引入新材质类型导致改色无效，请告知材质类型名称，以便在适配器里补充支持。
