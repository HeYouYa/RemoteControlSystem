# Design Document

## Overview

本设计文档描述AI跟踪功能的UI和ViewModel层集成方案。基于已完成的AITrackingService、HardwareAITracker和CameraService跟踪方法，本阶段将实现：
1. CamerasViewModel的跟踪控制接口扩展
2. AITrackingOverlay状态栏组件（视频画面右上角）
3. CameraControlPanel的框选跟踪功能

## Architecture

```
┌─────────────────────────────────────────────────────────────┐
│                      QML UI层                                │
│  ┌──────────────────────────────────────────────────────┐   │
│  │              CameraControlPanel (扩展)                │   │
│  │  - 视频显示区域                                        │   │
│  │  - 框选交互（MouseArea）                              │   │
│  │  - 跟踪框绘制（Rectangle）                            │   │
│  │  - AITrackingOverlay（右上角状态栏）                  │   │
│  │  - CameraParameterOverlay（左上角，已有）             │   │
│  └──────────────────────────────────────────────────────┘   │
│                              ↓                               │
│  ┌──────────────────────────────────────────────────────┐   │
│  │              AITrackingOverlay (新增)                 │   │
│  │  - 跟踪状态显示                                        │   │
│  │  - 启动/停止/取消按钮                                 │   │
│  │  - 目标信息显示                                        │   │
│  └──────────────────────────────────────────────────────┘   │
└─────────────────────────────────────────────────────────────┘
                              ↓
┌─────────────────────────────────────────────────────────────┐
│                    ViewModel层                               │
│  ┌──────────────────────────────────────────────────────┐   │
│  │              CamerasViewModel (扩展)                  │   │
│  │  - startTracking(cameraId, bbox)                      │   │
│  │  - stopTracking(cameraId)                             │   │
│  │  - trackingUpdated信号                                │   │
│  │  - trackingLost信号                                   │   │
│  │  - 跟踪状态属性                                        │   │
│  └──────────────────────────────────────────────────────┘   │
└─────────────────────────────────────────────────────────────┘
                              ↓
┌─────────────────────────────────────────────────────────────┐
│                    Service层 (已实现)                        │
│  ┌──────────────────────────────────────────────────────┐   │
│  │                   CameraService                       │   │
│  │  - startTracking() ✅                                 │   │
│  │  - stopTracking() ✅                                  │   │
│  │  - trackingUpdated信号 ✅                             │   │
│  │  - trackingLost信号 ✅                                │   │
│  └──────────────────────────────────────────────────────┘   │
│                              ↓                               │
│  ┌──────────────────────────────────────────────────────┐   │
│  │              AITrackingService (已实现)               │   │
│  └──────────────────────────────────────────────────────┘   │
└─────────────────────────────────────────────────────────────┘
```

## Components and Interfaces

### 1. CamerasViewModel扩展

**文件**: `src/viewmodels/devices/CamerasViewModel.h/cpp`

```cpp
class CamerasViewModel : public BaseMultiDeviceViewModel
{
    Q_OBJECT
    
    // 新增属性
    Q_PROPERTY(bool isSelectionMode READ isSelectionMode NOTIFY selectionModeChanged)
    
public:
    // 新增方法
    
    /**
     * @brief 启动AI跟踪
     * @param cameraId 相机ID (1-2)
     * @param x 框选区域左上角X坐标
     * @param y 框选区域左上角Y坐标
     * @param width 框选区域宽度
     * @param height 框选区域高度
     * @return 是否成功启动
     */
    Q_INVOKABLE bool startTracking(int cameraId, qreal x, qreal y, qreal width, qreal height);
    
    /**
     * @brief 停止AI跟踪
     * @param cameraId 相机ID (1-2)
     * @return 是否成功停止
     */
    Q_INVOKABLE bool stopTracking(int cameraId);
    
    /**
     * @brief 进入框选模式
     * @param cameraId 相机ID
     */
    Q_INVOKABLE void enterSelectionMode(int cameraId);
    
    /**
     * @brief 退出框选模式
     * @param cameraId 相机ID
     */
    Q_INVOKABLE void exitSelectionMode(int cameraId);
    
    /**
     * @brief 检查是否在框选模式
     */
    bool isSelectionMode() const;
    
    /**
     * @brief 获取跟踪状态
     * @param cameraId 相机ID
     * @return 跟踪状态字符串 (idle/selecting/tracking/lost)
     */
    Q_INVOKABLE QString getTrackingState(int cameraId) const;
    
    /**
     * @brief 获取跟踪框坐标
     * @param cameraId 相机ID
     * @return 跟踪框 {x, y, width, height}
     */
    Q_INVOKABLE QVariantMap getTrackingBox(int cameraId) const;
    
signals:
    /**
     * @brief 跟踪目标更新信号
     * @param cameraId 相机ID
     * @param box 跟踪框 {x, y, width, height, confidence}
     */
    void trackingUpdated(int cameraId, QVariantMap box);
    
    /**
     * @brief 跟踪丢失信号
     * @param cameraId 相机ID
     */
    void trackingLost(int cameraId);
    
    /**
     * @brief 框选模式变化信号
     */
    void selectionModeChanged();
    
    /**
     * @brief 跟踪状态变化信号
     * @param cameraId 相机ID
     * @param state 新状态
     */
    void trackingStateChanged(int cameraId, QString state);
    
private slots:
    void onTrackingUpdated(quint8 cameraId, const TrackingTarget& target);
    void onTrackingLost(quint8 cameraId);
    
private:
    // 跟踪状态
    QMap<int, QString> m_trackingStates;  // cameraId -> state
    QMap<int, QVariantMap> m_trackingBoxes;  // cameraId -> box
    int m_selectionModeCameraId = -1;  // 当前框选模式的相机ID，-1表示无
};
```

### 2. AITrackingOverlay组件

**文件**: `resources/qml/components/operation/AITrackingOverlay.qml`

```qml
import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

/**
 * AI跟踪状态覆盖组件
 * 
 * 显示在视频画面右上角，提供：
 * - 跟踪状态显示
 * - 启动/停止/取消按钮
 * - 目标信息显示
 */
Rectangle {
    id: root
    
    // 必需属性
    property var camerasVM: null  // CamerasViewModel
    property int cameraId: 1
    
    // 状态
    property string trackingState: "idle"  // idle, selecting, tracking, lost
    property var trackingBox: ({})
    property real confidence: 0.0
    
    // 信号
    signal startTrackingClicked()
    signal stopTrackingClicked()
    signal cancelSelectionClicked()
    signal retryTrackingClicked()
    
    width: contentColumn.width + 16
    height: contentColumn.height + 12
    color: "#A0000000"
    radius: 6
    
    Column {
        id: contentColumn
        anchors.centerIn: parent
        spacing: 4
        
        // 标题
        Text {
            text: "AI跟踪"
            color: "#00BFFF"
            font.pixelSize: 12
            font.bold: true
        }
        
        // 状态显示
        Text {
            text: {
                switch(trackingState) {
                    case "idle": return "状态: 空闲"
                    case "selecting": return "状态: 请框选目标"
                    case "tracking": return "状态: 跟踪中"
                    case "lost": return "状态: 跟踪丢失"
                    default: return "状态: 未知"
                }
            }
            color: {
                switch(trackingState) {
                    case "tracking": return "#00FF00"
                    case "lost": return "#FF4444"
                    case "selecting": return "#FFD700"
                    default: return "#FFFFFF"
                }
            }
            font.pixelSize: 10
        }
        
        // 置信度（跟踪中显示）
        Text {
            text: "置信度: " + (confidence * 100).toFixed(0) + "%"
            color: "#FFFFFF"
            font.pixelSize: 10
            visible: trackingState === "tracking"
        }
        
        // 按钮区域
        Row {
            spacing: 4
            
            // 启动跟踪按钮（空闲状态）
            Button {
                text: "启动跟踪"
                visible: trackingState === "idle"
                onClicked: root.startTrackingClicked()
                // 样式...
            }
            
            // 停止跟踪按钮（跟踪中状态）
            Button {
                text: "停止跟踪"
                visible: trackingState === "tracking"
                onClicked: root.stopTrackingClicked()
            }
            
            // 取消按钮（框选模式）
            Button {
                text: "取消"
                visible: trackingState === "selecting"
                onClicked: root.cancelSelectionClicked()
            }
            
            // 重新跟踪按钮（丢失状态）
            Button {
                text: "重新跟踪"
                visible: trackingState === "lost"
                onClicked: root.retryTrackingClicked()
            }
        }
    }
    
    // 状态更新连接
    Connections {
        target: camerasVM
        enabled: camerasVM !== null
        
        function onTrackingStateChanged(camId, state) {
            if (camId === root.cameraId) {
                root.trackingState = state
            }
        }
        
        function onTrackingUpdated(camId, box) {
            if (camId === root.cameraId) {
                root.trackingBox = box
                root.confidence = box.confidence || 0
            }
        }
    }
}
```

### 3. CameraControlPanel框选功能扩展

**文件**: `resources/qml/components/operation/CameraControlPanel.qml` (扩展)

```qml
// 在现有CameraControlPanel中添加

// 框选相关状态
property bool isSelecting: false
property point selectionStart: Qt.point(0, 0)
property rect selectionRect: Qt.rect(0, 0, 0, 0)

// 跟踪框
property var trackingBox: ({})
property string trackingState: "idle"

// 框选交互区域
MouseArea {
    id: selectionArea
    anchors.fill: videoDisplay
    enabled: isSelecting
    
    property point startPoint
    
    onPressed: {
        startPoint = Qt.point(mouse.x, mouse.y)
        selectionRect = Qt.rect(mouse.x, mouse.y, 0, 0)
    }
    
    onPositionChanged: {
        if (pressed) {
            var x = Math.min(startPoint.x, mouse.x)
            var y = Math.min(startPoint.y, mouse.y)
            var w = Math.abs(mouse.x - startPoint.x)
            var h = Math.abs(mouse.y - startPoint.y)
            selectionRect = Qt.rect(x, y, w, h)
        }
    }
    
    onReleased: {
        if (selectionRect.width >= 10 && selectionRect.height >= 10) {
            // 显示确认对话框
            confirmDialog.open()
        } else {
            // 框选区域太小
            errorTip.show("框选区域太小，请重新框选")
        }
    }
}

// 框选预览矩形
Rectangle {
    id: selectionPreview
    visible: isSelecting && selectionRect.width > 0
    x: selectionRect.x
    y: selectionRect.y
    width: selectionRect.width
    height: selectionRect.height
    color: "transparent"
    border.color: "#00BFFF"
    border.width: 2
}

// 跟踪框显示
Rectangle {
    id: trackingBoxDisplay
    visible: trackingState === "tracking" && trackingBox.width > 0
    x: trackingBox.x || 0
    y: trackingBox.y || 0
    width: trackingBox.width || 0
    height: trackingBox.height || 0
    color: "transparent"
    border.color: trackingState === "tracking" ? "#00FF00" : "#FFFF00"
    border.width: 2
    
    // 闪烁动画（间歇丢失时）
    SequentialAnimation on opacity {
        running: trackingState === "lost"
        loops: Animation.Infinite
        NumberAnimation { to: 0.3; duration: 500 }
        NumberAnimation { to: 1.0; duration: 500 }
    }
}

// 确认对话框
Dialog {
    id: confirmDialog
    title: "确认跟踪"
    standardButtons: Dialog.Ok | Dialog.Cancel
    
    Label {
        text: "是否开始跟踪选中的目标？"
    }
    
    onAccepted: {
        camerasVM.startTracking(cameraId, 
            selectionRect.x, selectionRect.y,
            selectionRect.width, selectionRect.height)
        isSelecting = false
    }
    
    onRejected: {
        // 保持框选模式，允许重新框选
        selectionRect = Qt.rect(0, 0, 0, 0)
    }
}

// AI跟踪状态栏（右上角）
AITrackingOverlay {
    id: aiTrackingOverlay
    anchors.top: parent.top
    anchors.right: parent.right
    anchors.margins: 8
    
    camerasVM: root.camerasVM
    cameraId: root.cameraId
    trackingState: root.trackingState
    trackingBox: root.trackingBox
    
    onStartTrackingClicked: {
        root.isSelecting = true
        camerasVM.enterSelectionMode(cameraId)
    }
    
    onStopTrackingClicked: {
        camerasVM.stopTracking(cameraId)
    }
    
    onCancelSelectionClicked: {
        root.isSelecting = false
        root.selectionRect = Qt.rect(0, 0, 0, 0)
        camerasVM.exitSelectionMode(cameraId)
    }
    
    onRetryTrackingClicked: {
        root.isSelecting = true
        camerasVM.enterSelectionMode(cameraId)
    }
}
```

## Data Models

### 跟踪状态枚举

```cpp
// 在CamerasViewModel中使用的跟踪状态
enum class TrackingUIState {
    Idle,       // 空闲，显示"启动跟踪"按钮
    Selecting,  // 框选模式，显示"请框选目标"
    Tracking,   // 跟踪中，显示跟踪框和"停止跟踪"
    Lost        // 跟踪丢失，显示"重新跟踪"
};
```

### 跟踪框数据结构

```qml
// QML中的跟踪框数据
{
    x: number,        // 左上角X坐标（视频坐标系）
    y: number,        // 左上角Y坐标
    width: number,    // 宽度
    height: number,   // 高度
    confidence: number // 置信度 (0.0-1.0)
}
```

## Correctness Properties

*A property is a characteristic or behavior that should hold true across all valid executions of a system-essentially, a formal statement about what the system should do. Properties serve as the bridge between human-readable specifications and machine-verifiable correctness guarantees.*

Based on the prework analysis, the following correctness properties have been identified:

### Property 1: Invalid bbox rejection
*For any* bbox with width < 10 pixels or height < 10 pixels, calling startTracking should return false and not change the tracking state.
**Validates: Requirements 1.6**

### Property 2: startTracking delegation
*For any* valid bbox (width >= 10 and height >= 10), calling CamerasViewModel.startTracking should invoke CameraService.startTracking with the same coordinates.
**Validates: Requirements 4.2**

### Property 3: trackingUpdated signal propagation
*For any* tracking update received from CameraService, CamerasViewModel should emit trackingUpdated signal with equivalent tracking box coordinates.
**Validates: Requirements 4.4**

## Error Handling

### 错误场景

1. **框选区域无效**：宽高小于10像素时，显示错误提示，保持框选模式
2. **相机未连接**：CameraService返回false，显示错误提示
3. **视频流未运行**：CameraService返回false，显示错误提示
4. **AI跟踪服务不可用**：CameraService使用占位实现，记录警告日志

### 错误提示

```qml
// 错误提示组件
ToolTip {
    id: errorTip
    timeout: 3000
    
    function show(message) {
        text = message
        visible = true
    }
}
```

## Testing Strategy

### Unit Testing

使用Qt Test框架进行单元测试：

1. **CamerasViewModel跟踪方法测试**
   - startTracking参数验证
   - stopTracking调用
   - 信号发射测试

2. **状态转换测试**
   - idle -> selecting -> tracking -> idle
   - tracking -> lost -> selecting

### Property-Based Testing

使用**RapidCheck**库进行属性测试：

```cpp
#include <rapidcheck.h>

// Property 1: 无效bbox拒绝
// **Feature: ai-tracking-ui-integration, Property 1: Invalid bbox rejection**
RC_GTEST_PROP(CamerasViewModel, InvalidBboxRejection, ()) {
    auto width = *rc::gen::inRange(0, 9);
    auto height = *rc::gen::inRange(0, 9);
    
    CamerasViewModel vm;
    // 设置mock CameraService
    
    bool result = vm.startTracking(1, 0, 0, width, height);
    
    RC_ASSERT(!result);
    RC_ASSERT(vm.getTrackingState(1) != "tracking");
}

// Property 2: startTracking委托
// **Feature: ai-tracking-ui-integration, Property 2: startTracking delegation**
RC_GTEST_PROP(CamerasViewModel, StartTrackingDelegation, ()) {
    auto x = *rc::gen::inRange(0, 1920);
    auto y = *rc::gen::inRange(0, 1080);
    auto width = *rc::gen::inRange(10, 200);
    auto height = *rc::gen::inRange(10, 200);
    
    CamerasViewModel vm;
    MockCameraService mockService;
    vm.setCameraService(&mockService);
    
    vm.startTracking(1, x, y, width, height);
    
    RC_ASSERT(mockService.startTrackingCalled);
    RC_ASSERT(mockService.lastBbox.x() == x);
    RC_ASSERT(mockService.lastBbox.y() == y);
}

// Property 3: trackingUpdated信号传播
// **Feature: ai-tracking-ui-integration, Property 3: trackingUpdated signal propagation**
RC_GTEST_PROP(CamerasViewModel, TrackingUpdatedPropagation, ()) {
    auto x = *rc::gen::inRange<quint16>(0, 1280);
    auto y = *rc::gen::inRange<quint16>(0, 720);
    auto width = *rc::gen::inRange<quint16>(10, 200);
    auto height = *rc::gen::inRange<quint16>(10, 200);
    
    CamerasViewModel vm;
    QSignalSpy spy(&vm, &CamerasViewModel::trackingUpdated);
    
    // 模拟CameraService发出trackingUpdated
    TrackingTarget target;
    target.boundingBox = QRectF(x, y, width, height);
    vm.onTrackingUpdated(1, target);
    
    RC_ASSERT(spy.count() == 1);
    QVariantMap box = spy.at(0).at(1).toMap();
    RC_ASSERT(qAbs(box["x"].toReal() - x) < 1.0);
    RC_ASSERT(qAbs(box["y"].toReal() - y) < 1.0);
}
```

每个属性测试配置运行**100次迭代**以确保覆盖足够的输入空间。

测试文件命名格式：`test_<component>_pbt.cpp`
属性测试注释格式：`// **Feature: ai-tracking-ui-integration, Property N: <property_text>**`
