# Requirements Document

## Introduction

本功能为操作界面的电机参数状态区域添加数据曲线显示功能。用户可以通过点击"数据曲线切换按钮"在数值显示模式和曲线显示模式之间切换。数值模式显示当前电机的实时参数（速度、位置、扭矩、电压），曲线模式则以实时折线图的形式展示这些参数的历史变化趋势。

## Glossary

- **ParameterDisplayPanel**: 参数显示面板组件，用于显示电机或油缸的实时参数
- **MotorsViewModel**: 电机视图模型，提供电机状态数据和控制接口
- **Motor State**: 电机状态对象，包含 speed（速度）、position（位置）、torque（扭矩）、voltage（电压）等属性
- **Curve Display Mode**: 曲线显示模式，以折线图形式展示电机参数的历史变化
- **Value Display Mode**: 数值显示模式，以数字形式展示电机参数的当前值
- **Data History Buffer**: 数据历史缓冲区，存储一定时间范围内的电机参数数据用于曲线绘制

## Requirements

### Requirement 1

**User Story:** As an operator, I want to toggle between value display and curve display modes, so that I can monitor motor parameters in the most suitable format for my current task.

#### Acceptance Criteria

1. WHEN the user clicks the curve toggle button in value display mode THEN THE ParameterDisplayPanel SHALL switch to curve display mode and show real-time parameter curves
2. WHEN the user clicks the curve toggle button in curve display mode THEN THE ParameterDisplayPanel SHALL switch back to value display mode and show current parameter values
3. WHEN the display mode changes THEN THE ParameterDisplayPanel SHALL animate the transition smoothly within 300 milliseconds
4. WHEN the curve toggle button is in curve mode THEN THE button SHALL display a filled background to indicate the active state

### Requirement 2

**User Story:** As an operator, I want to see real-time curves of motor parameters, so that I can observe trends and detect anomalies in motor behavior.

#### Acceptance Criteria

1. WHEN curve display mode is active THEN THE ParameterDisplayPanel SHALL display a 2x2 grid layout with four compact curve charts for speed, position, torque, and voltage parameters
2. WHEN new motor data arrives THEN THE curve display SHALL update within 100 milliseconds to reflect the latest values
3. WHEN displaying curves THEN THE system SHALL maintain a rolling history of the last 30 seconds of data to fit the compact display area
4. WHEN the motor is not connected THEN THE curve display SHALL show a flat line at zero with a "未连接" indicator

### Requirement 3

**User Story:** As an operator, I want each parameter curve to be visually distinct, so that I can quickly identify which parameter I am observing.

#### Acceptance Criteria

1. WHEN displaying the speed curve THEN THE system SHALL use blue color (#3498db) consistent with the value display styling
2. WHEN displaying the position curve THEN THE system SHALL use yellow/amber color (#ffc107) consistent with the value display styling
3. WHEN displaying the torque curve THEN THE system SHALL use green color (#28a745) consistent with the value display styling
4. WHEN displaying the voltage curve THEN THE system SHALL use red color (#dc3545) consistent with the value display styling
5. WHEN displaying any curve THEN THE system SHALL show a compact header with parameter name and current value with unit

### Requirement 4

**User Story:** As an operator, I want the curve display to auto-scale based on actual data, so that I can see meaningful variations regardless of parameter ranges.

#### Acceptance Criteria

1. WHEN displaying curves THEN THE system SHALL auto-calculate Y-axis range based on the min and max values in the current data buffer with 10% padding
2. WHEN all values in the buffer are identical THEN THE system SHALL use a default range centered on that value
3. WHEN displaying curves THEN THE system SHALL show 2-3 horizontal gridlines for scale reference
4. WHEN the data range changes significantly THEN THE system SHALL smoothly animate the Y-axis scale transition within 200 milliseconds

### Requirement 5

**User Story:** As an operator, I want the curve display to reset when switching motors, so that I can see fresh data for the newly selected motor without confusion from previous motor data.

#### Acceptance Criteria

1. WHEN the user switches to a different motor THEN THE system SHALL clear the curve history and start fresh data collection for the new motor
2. WHEN the motor ID changes THEN THE curve display SHALL reset within 100 milliseconds
3. WHEN the control type changes from motor to another type THEN THE system SHALL clear the curve data buffer

