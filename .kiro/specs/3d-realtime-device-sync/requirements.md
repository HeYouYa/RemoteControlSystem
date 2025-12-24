# Requirements Document

## Introduction

本功能实现3D模型与实际设备（电机、油缸）反馈数据的实时同步。当设备状态发生变化时，3D模型中对应的节点将自动更新其Transform（旋转/平移），实现数字孪生效果。

目前 `ThreeDViewModel` 已具备基础架构（映射配置加载、节点缓存、60FPS刷新定时器），但缺少与 `MotorService`/`CylinderService` 的信号连接，无法接收实际设备数据。

## Glossary

- **ThreeDViewModel**: 3D视图的ViewModel，负责管理3D场景适配器和设备状态监听
- **ThreeDSceneAdapter**: 3D场景适配器，负责将设备数据转换为3D模型的Transform变换
- **MotorService**: 电机服务，管理电机设备状态，发布 `motorStateChanged(quint8 motorId, const MotorInfo& info)` 信号
- **CylinderService**: 油缸服务，管理油缸设备状态，发布 `cylinderPositionChanged(quint8 cylinderId, float position)` 信号
- **MotorInfo**: 电机状态信息结构体（14字节），包含 `position`（度）、`speed_rpm`（RPM）、`temperature`（℃）等字段
- **ServiceContainer**: 依赖注入容器，用于获取服务实例
- **ViewModelFactory**: ViewModel工厂，负责创建和注入ViewModel依赖
- **NodeMapping**: 3D节点映射配置，包含 `node_name`、`transform_type`、`axis`、`scale`、`offset`、`min_value`、`max_value` 等参数

## Requirements

### Requirement 1

**User Story:** As a developer, I want ThreeDViewModel to receive MotorService and CylinderService instances through dependency injection, so that it can connect to device signals directly.

#### Acceptance Criteria

1. WHEN ThreeDViewModel is created THEN the ViewModelFactory SHALL inject MotorService and CylinderService dependencies via setter methods
2. WHEN dependencies are injected THEN ThreeDViewModel SHALL store references to MotorService and CylinderService
3. IF MotorService or CylinderService is null THEN ThreeDViewModel SHALL log a warning and continue operating in manual-only mode

### Requirement 2

**User Story:** As a user, I want the 3D model to automatically update when motor positions change, so that I can see real-time device movement.

#### Acceptance Criteria

1. WHEN ThreeDViewModel starts monitoring THEN the ThreeDViewModel SHALL connect to MotorService::motorStateChanged signal
2. WHEN MotorService emits motorStateChanged signal THEN ThreeDViewModel SHALL extract position from MotorInfo and store it in pending queue
3. WHEN flush timer fires THEN ThreeDViewModel SHALL batch update all pending motor positions to ThreeDSceneAdapter
4. WHEN autoUpdate is disabled THEN ThreeDViewModel SHALL disconnect from MotorService signal

### Requirement 3

**User Story:** As a user, I want the 3D model to automatically update when cylinder positions change, so that I can see real-time cylinder movement.

#### Acceptance Criteria

1. WHEN ThreeDViewModel starts monitoring THEN the ThreeDViewModel SHALL connect to CylinderService::cylinderPositionChanged signal
2. WHEN CylinderService emits cylinderPositionChanged signal THEN ThreeDViewModel SHALL store position directly in pending queue
3. WHEN flush timer fires THEN ThreeDViewModel SHALL batch update all pending cylinder positions to ThreeDSceneAdapter
4. WHEN autoUpdate is disabled THEN ThreeDViewModel SHALL disconnect from CylinderService signal

### Requirement 4

**User Story:** As a developer, I want ThreeDViewModel to be properly integrated into the ViewModelFactory, so that it can be used in the developer view.

#### Acceptance Criteria

1. WHEN ViewModelFactory creates developer ViewModels THEN the ViewModelFactory SHALL create ThreeDViewModel instance
2. WHEN ThreeDViewModel is created THEN the ViewModelFactory SHALL inject MotorService and CylinderService from ServiceContainer
3. WHEN ThreeDViewModel is created THEN the ViewModelFactory SHALL register it to QML context as "threeDViewModel"

### Requirement 5

**User Story:** As a user, I want to synchronize all device states to the 3D model on demand, so that I can ensure the model reflects current device positions.

#### Acceptance Criteria

1. WHEN syncAllFromState is called THEN ThreeDViewModel SHALL query current positions from MotorService for all registered motors
2. WHEN syncAllFromState is called THEN ThreeDViewModel SHALL query current positions from CylinderService for all registered cylinders
3. WHEN positions are queried THEN ThreeDViewModel SHALL update ThreeDSceneAdapter with all current positions

### Requirement 6

**User Story:** As a developer, I want to validate and update the 3D mapping configuration, so that node names match the actual FBX model structure.

#### Acceptance Criteria

1. WHEN mapping configuration is loaded THEN ThreeDSceneAdapter SHALL validate each node_name exists in the FBX model
2. WHEN a node_name is not found THEN ThreeDSceneAdapter SHALL emit nodeNotFound signal with the missing node name
3. WHEN mapping validation completes THEN ThreeDSceneAdapter SHALL report the count of successfully mapped motors and cylinders
4. WHEN user updates mapping configuration THEN ThreeDSceneAdapter SHALL support hot-reload without restarting the application

### Requirement 7

**User Story:** As a developer, I want to adjust scale and offset parameters in the mapping configuration, so that device data ranges correctly map to 3D model transforms.

#### Acceptance Criteria

1. WHEN motor position is received THEN ThreeDSceneAdapter SHALL apply the formula: transformedValue = position * scale + offset
2. WHEN cylinder position is received THEN ThreeDSceneAdapter SHALL apply the formula: transformedValue = position * scale + offset
3. WHEN transformedValue exceeds min_value or max_value THEN ThreeDSceneAdapter SHALL clamp the value to the configured range
4. WHEN scale is negative THEN ThreeDSceneAdapter SHALL correctly reverse the direction of movement
