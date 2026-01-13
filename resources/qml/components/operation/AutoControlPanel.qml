import QtQuick 2.12
import QtQml 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12
import QtGraphicalEffects 1.12

/**
 * @brief 自动控制操作面板
 * 
 * 布局：左操作栏 | 中间状态显示 | 右操作栏
 * 
 * 左操作栏：初始化、左上卡扣、左下卡扣、重置
 * 右操作栏：复位、右上卡扣、右下卡扣、急停
 * 
 * 状态机：
 * - Idle: 空闲，只能点初始化
 * - Initialized: 已初始化，可选择4个卡扣位置
 * - Executing: 执行中，所有按钮禁用（除急停）
 * - Completed: 执行完成，只能点复位
 * - Emergency: 急停状态
 */
Rectangle {
    id: root
    
    // ==================== 数据源属性 ====================
    // autoModeViewModel、motorsViewModel 和 cylindersViewModel 是全局注入的
    // 不再定义局部属性，直接使用全局上下文中的 ViewModel
    // 如果需要局部覆盖，可以通过父组件显式传入
    
    // 移除局部属性定义，改用别名或直接引用全局 ViewModel
    // property var motorsViewModel: null  // 已删除：会遮蔽全局的 motorsViewModel
    // property var cylindersViewModel: null  // 已删除：会遮蔽全局的 cylindersViewModel
    
    // ==================== 从 ViewModel 绑定状态 ====================
    // 注：autoModeViewModel 是全局注入的，由 ViewModelFactory 注册到 QML 上下文
    
    // 直接绑定到全局 autoModeViewModel（全局注入，无需传参）
    property string systemState: autoModeViewModel ? autoModeViewModel.systemState : "Idle"
    property string selectedClip: autoModeViewModel ? autoModeViewModel.selectedClip : ""
    property bool isEnabled: autoModeViewModel ? autoModeViewModel.isEnabled : false
    property bool emergencyStop: autoModeViewModel ? autoModeViewModel.emergencyStop : false
    property var clipCompletedStates: autoModeViewModel ? autoModeViewModel.clipCompletedStates : ({})
    property int progress: autoModeViewModel ? autoModeViewModel.progress : 0
    property string statusMessage: autoModeViewModel ? autoModeViewModel.statusMessage : ""
    
    // 状态更新计数器（用于触发状态刷新）
    property int motorStateUpdateCounter: 0
    property int cylinderStateUpdateCounter: 0
    
    function getMotorStateAt(index) {
        if (motorsViewModel && motorsViewModel.motorStates && index < motorsViewModel.motorStates.length) {
            return motorsViewModel.motorStates[index]
        }
        return null
    }
    
    function getCylinderStateAt(index) {
        if (cylindersViewModel && cylindersViewModel.cylinderStates && index < cylindersViewModel.cylinderStates.length) {
            return cylindersViewModel.cylinderStates[index]
        }
        return null
    }
    
    Connections {
        target: motorsViewModel
        enabled: motorsViewModel !== null
        function onMotorStatesChanged() { motorStateUpdateCounter++ }
        function onMotorStateChanged(motorId) { motorStateUpdateCounter++ }
    }
    
    Connections {
        target: cylindersViewModel
        enabled: cylindersViewModel !== null
        function onCylinderStatesChanged() { cylinderStateUpdateCounter++ }
        function onCylinderStateChanged(cylinderId) { cylinderStateUpdateCounter++ }
    }
    
    Component.onCompleted: {
        motorStateUpdateCounter++
        cylinderStateUpdateCounter++
    }
    
    Component.onDestruction: {
        // 不在这里禁用，由 OperationView 统一管理
    }
    
    // 监听全局 autoModeViewModel 的信号
    Connections {
        target: autoModeViewModel
        enabled: autoModeViewModel !== null
        
        function onSystemStateChanged() {
            console.log("[AutoControl] systemState 已更新:", autoModeViewModel.systemState, "| isEnabled:", autoModeViewModel.isEnabled)
        }
        
        function onIsEnabledChanged() {
            console.log("[AutoControl] isEnabled 已更新:", autoModeViewModel.isEnabled)
        }
        
        function onInitializeCompleted(success) {
            console.log("[AutoControl] 初始化完成:", success, "| systemState:", autoModeViewModel.systemState)
        }
        
        function onClipTaskCompleted(clipName, success) {
            console.log("[AutoControl] 卡扣任务完成:", clipName, success)
        }
        
        function onResetCompleted(success) {
            console.log("[AutoControl] 复位完成:", success)
        }
    }
    
    function isClipCompleted(clipName) {
        return clipCompletedStates[clipName] || false
    }
    
    // ==================== 样式属性 ====================
    
    property color backgroundColor: "#f8f9fa"
    property color borderColor: "#4a90e2"
    property color activeColor: "#27ae60"
    property color inactiveColor: "#95a5a6"
    property color warningColor: "#f39c12"
    property color dangerColor: "#e74c3c"
    property color completedColor: "#2ecc71"
    property color runningColor: "#3498db"
    
    color: backgroundColor
    border.color: borderColor
    border.width: 1
    radius: 6
    
    // ==================== 动作执行函数 ====================
    
    function doInitialize() {
        if (!autoModeViewModel) return
        console.log("[AutoControl] 执行初始化")
        autoModeViewModel.doInitialize()
    }
    
    function doClipTask(clipName) {
        if (!autoModeViewModel) return
        console.log("[AutoControl] 执行卡扣任务:", clipName)
        autoModeViewModel.doClipTask(clipName)
    }
    
    function doReset() {
        if (!autoModeViewModel) return
        console.log("[AutoControl] 执行复位")
        autoModeViewModel.doReset()
    }
    
    function doClear() {
        if (!autoModeViewModel) return
        console.log("[AutoControl] 重置系统")
        autoModeViewModel.doClear()
    }
    
    function doEmergencyStop() {
        if (!autoModeViewModel) return
        console.log("[AutoControl] 急停!")
        autoModeViewModel.doEmergencyStop()
    }
    
    // ==================== 辅助函数 ====================
    
    function getStateText() {
        if (emergencyStop) return "急停"
        switch (systemState) {
            case "Idle": return "待机"
            case "Initialized": return "就绪"
            case "Executing": return selectedClip ? "执行: " + getClipDisplayName(selectedClip) : "执行中"
            case "Completed": return "完成"
            default: return "未知"
        }
    }
    
    function getClipDisplayName(clip) {
        switch (clip) {
            case "LeftTop": return "左上卡扣"
            case "LeftBottom": return "左下卡扣"
            case "RightTop": return "右上卡扣"
            case "RightBottom": return "右下卡扣"
            default: return clip
        }
    }
    
    function getStateColor() {
        if (emergencyStop) return dangerColor
        switch (systemState) {
            case "Idle": return inactiveColor
            case "Initialized": return activeColor
            case "Executing": return runningColor
            case "Completed": return completedColor
            default: return inactiveColor
        }
    }
    
    // ==================== 主布局 ====================
    
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 6
        spacing: 8
        
        // ==================== 标题栏 ====================
        
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 40
            radius: 4
            color: "#3498db"
            
            RowLayout {
                anchors.fill: parent
                anchors.margins: 6
                spacing: 8
                
                Text {
                    text: "🤖"
                    font.pixelSize: 18
                    color: "#ffffff"
                }
                
                Text {
                    Layout.fillWidth: true
                    text: "自动控制面板"
                    color: "#ffffff"
                    font.pixelSize: 16
                    font.bold: true
                }
                
                Rectangle {
                    width: 16
                    height: 16
                    radius: 8
                    color: getStateColor()
                    border.width: 1
                    border.color: "#ffffff"
                    Behavior on color { ColorAnimation { duration: 300 } }
                }
                
                Text {
                    text: getStateText()
                    color: "#ffffff"
                    font.pixelSize: 16
                    font.bold: true
                }
            }
        }
        
        // ==================== 主控制区域 ====================
        
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 8
            
            // ========== 左操作栏 ==========
            Rectangle {
                Layout.preferredWidth: 100
                Layout.fillHeight: true
                color: "#ffffff"
                border.color: "#dee2e6"
                border.width: 1
                radius: 6
                
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 6
                    spacing: 6
                    
                    // 初始化按钮
                    Button {
                        id: initButton
                        Layout.fillWidth: true
                        Layout.preferredHeight: 40
                        text: "🚀 初始化"
                        enabled: autoModeViewModel ? autoModeViewModel.canInitializeButton : false
                        property bool isExecuting: systemState === "Executing" && selectedClip === ""
                        onClicked: doInitialize()
                        
                        background: Rectangle {
                            id: initBtnBg
                            color: !parent.enabled ? "#bdc3c7" : (parent.isExecuting ? runningColor : "#3498db")
                            radius: 6
                            border.width: parent.hovered ? 2 : 0
                            border.color: "#ffffff"
                            Behavior on color { ColorAnimation { duration: 200 } }
                            SequentialAnimation {
                                running: initButton.isExecuting
                                loops: Animation.Infinite
                                PropertyAnimation { target: initBtnBg; property: "opacity"; from: 1.0; to: 0.5; duration: 500 }
                                PropertyAnimation { target: initBtnBg; property: "opacity"; from: 0.5; to: 1.0; duration: 500 }
                                onRunningChanged: if (!running) initBtnBg.opacity = 1.0
                            }
                        }
                        contentItem: Text {
                            text: parent.text; color: "#ffffff"; font.pixelSize: 12; font.bold: true
                            horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
                        }
                    }
                    
                    // 左上卡扣
                    Button {
                        id: leftTopBtn
                        Layout.fillWidth: true
                        Layout.preferredHeight: 40
                        enabled: autoModeViewModel ? autoModeViewModel.canSelectLeftTopButton : false
                        property bool isExecuting: selectedClip === "LeftTop" && systemState === "Executing"
                        property bool isCompleted: isClipCompleted("LeftTop")
                        onClicked: doClipTask("LeftTop")
                        
                        background: Rectangle {
                            id: leftTopBtnBg
                            // 运行中显示蓝色，完成显示绿色，禁用显示灰色
                            color: leftTopBtn.isExecuting ? runningColor : (leftTopBtn.isCompleted ? completedColor : (!parent.enabled ? "#bdc3c7" : "#27ae60"))
                            radius: 6
                            border.width: parent.hovered && !leftTopBtn.isCompleted ? 2 : 0
                            border.color: "#ffffff"
                            Behavior on color { ColorAnimation { duration: 200 } }
                            SequentialAnimation {
                                running: leftTopBtn.isExecuting
                                loops: Animation.Infinite
                                PropertyAnimation { target: leftTopBtnBg; property: "opacity"; from: 1.0; to: 0.5; duration: 500 }
                                PropertyAnimation { target: leftTopBtnBg; property: "opacity"; from: 0.5; to: 1.0; duration: 500 }
                                onRunningChanged: if (!running) leftTopBtnBg.opacity = 1.0
                            }
                        }
                        contentItem: Text {
                            text: leftTopBtn.isCompleted ? "✓ 左上卡扣" : "◈ 左上卡扣"
                            color: "#ffffff"; font.pixelSize: 12; font.bold: true
                            horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
                        }
                    }
                    
                    // 左下卡扣
                    Button {
                        id: leftBottomBtn
                        Layout.fillWidth: true
                        Layout.preferredHeight: 40
                        enabled: autoModeViewModel ? autoModeViewModel.canSelectLeftBottomButton : false
                        property bool isExecuting: selectedClip === "LeftBottom" && systemState === "Executing"
                        property bool isCompleted: isClipCompleted("LeftBottom")
                        onClicked: doClipTask("LeftBottom")
                        
                        background: Rectangle {
                            id: leftBottomBtnBg
                            // 运行中显示蓝色，完成显示绿色，禁用显示灰色
                            color: leftBottomBtn.isExecuting ? runningColor : (leftBottomBtn.isCompleted ? completedColor : (!parent.enabled ? "#bdc3c7" : "#27ae60"))
                            radius: 6
                            border.width: parent.hovered && !leftBottomBtn.isCompleted ? 2 : 0
                            border.color: "#ffffff"
                            Behavior on color { ColorAnimation { duration: 200 } }
                            SequentialAnimation {
                                running: leftBottomBtn.isExecuting
                                loops: Animation.Infinite
                                PropertyAnimation { target: leftBottomBtnBg; property: "opacity"; from: 1.0; to: 0.5; duration: 500 }
                                PropertyAnimation { target: leftBottomBtnBg; property: "opacity"; from: 0.5; to: 1.0; duration: 500 }
                                onRunningChanged: if (!running) leftBottomBtnBg.opacity = 1.0
                            }
                        }
                        contentItem: Text {
                            text: leftBottomBtn.isCompleted ? "✓ 左下卡扣" : "◈ 左下卡扣"
                            color: "#ffffff"; font.pixelSize: 12; font.bold: true
                            horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
                        }
                    }
                    
                    Item { Layout.fillHeight: true }
                    
                    // 重置按钮
                    Button {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 40
                        text: "🔄 重置"
                        enabled: autoModeViewModel ? autoModeViewModel.canClearButton : false
                        onClicked: doClear()
                        background: Rectangle {
                            color: parent.enabled ? "#7f8c8d" : "#bdc3c7"
                            radius: 6
                            border.width: parent.hovered ? 2 : 0
                            border.color: "#ffffff"
                            Behavior on color { ColorAnimation { duration: 200 } }
                        }
                        contentItem: Text {
                            text: parent.text; color: "#ffffff"; font.pixelSize: 12; font.bold: true
                            horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
                        }
                    }
                }
            }
            
            // ========== 中间状态显示区域 ==========
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: "#ffffff"
                border.color: "#3498db"
                border.width: 2
                radius: 6
                
                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 8
                    spacing: 8
                    
                    // 电机状态区域
                    GridLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        columns: 3
                        rows: 2
                        rowSpacing: 4
                        columnSpacing: 4
                        
                        Repeater {
                            model: 6
                            DeviceStatusItem {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                Layout.minimumHeight: 50
                                deviceType: "motor"
                                deviceId: "motor" + (index + 1)
                                deviceName: "电机" + (index + 1)
                                property var motorState: { var _ = motorStateUpdateCounter; return getMotorStateAt(index) }
                                isConnected: motorState ? motorState.isConnected : false
                                isRunning: motorState ? motorState.isRunning : false
                                hasError: motorState ? (motorState.errorCode !== 0) : false
                                isIdle: motorState ? (!motorState.isRunning && motorState.errorCode === 0) : true
                                position: motorState ? motorState.position : 0.0
                                speed: motorState ? motorState.speed : 0.0
                                torque: motorState ? motorState.torque : 0.0
                                voltage: motorState ? motorState.voltage : 0.0
                            }
                        }
                    }
                    
                    Rectangle { Layout.preferredWidth: 1; Layout.fillHeight: true; color: "#dee2e6" }
                    
                    // 油缸状态区域
                    GridLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        columns: 3
                        rows: 2
                        rowSpacing: 4
                        columnSpacing: 4
                        
                        Repeater {
                            model: 6
                            DeviceStatusItem {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                Layout.minimumHeight: 50
                                deviceType: "cylinder"
                                deviceId: "cylinder" + (index + 1)
                                deviceName: "油缸" + (index + 1)
                                property var cylinderState: { var _ = cylinderStateUpdateCounter; return getCylinderStateAt(index) }
                                isConnected: cylinderState ? cylinderState.isConnected : false
                                isRunning: cylinderState ? ((cylinderState.stateText || "") === "伸出中" || (cylinderState.stateText || "") === "缩回中") : false
                                hasError: cylinderState ? (cylinderState.errorCode !== 0) : false
                                isIdle: !isRunning && !hasError
                                position: (cylinderState && cylinderState.hasSensor) ? (cylinderState.position || 0.0) : 0.0
                            }
                        }
                    }
                }
            }
            
            // ========== 右操作栏 ==========
            Rectangle {
                Layout.preferredWidth: 100
                Layout.fillHeight: true
                color: "#ffffff"
                border.color: "#dee2e6"
                border.width: 1
                radius: 6
                
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 6
                    spacing: 6
                    
                    // 复位按钮
                    Button {
                        id: resetBtn
                        Layout.fillWidth: true
                        Layout.preferredHeight: 40
                        text: "⟲ 复位"
                        enabled: autoModeViewModel ? autoModeViewModel.canResetButton : false
                        property bool isExecuting: systemState === "Executing" && selectedClip === "__reset__"
                        onClicked: doReset()
                        
                        background: Rectangle {
                            id: resetBtnBg
                            color: !parent.enabled ? "#bdc3c7" : (resetBtn.isExecuting ? runningColor : "#f39c12")
                            radius: 6
                            border.width: parent.hovered ? 2 : 0
                            border.color: "#ffffff"
                            Behavior on color { ColorAnimation { duration: 200 } }
                            SequentialAnimation {
                                running: resetBtn.isExecuting
                                loops: Animation.Infinite
                                PropertyAnimation { target: resetBtnBg; property: "opacity"; from: 1.0; to: 0.5; duration: 500 }
                                PropertyAnimation { target: resetBtnBg; property: "opacity"; from: 0.5; to: 1.0; duration: 500 }
                                onRunningChanged: if (!running) resetBtnBg.opacity = 1.0
                            }
                        }
                        contentItem: Text {
                            text: parent.text; color: "#ffffff"; font.pixelSize: 12; font.bold: true
                            horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
                        }
                    }
                    
                    // 右上卡扣
                    Button {
                        id: rightTopBtn
                        Layout.fillWidth: true
                        Layout.preferredHeight: 40
                        enabled: autoModeViewModel ? autoModeViewModel.canSelectRightTopButton : false
                        property bool isExecuting: selectedClip === "RightTop" && systemState === "Executing"
                        property bool isCompleted: isClipCompleted("RightTop")
                        onClicked: doClipTask("RightTop")
                        
                        background: Rectangle {
                            id: rightTopBtnBg
                            // 运行中显示蓝色，完成显示绿色，禁用显示灰色
                            color: rightTopBtn.isExecuting ? runningColor : (rightTopBtn.isCompleted ? completedColor : (!parent.enabled ? "#bdc3c7" : "#27ae60"))
                            radius: 6
                            border.width: parent.hovered && !rightTopBtn.isCompleted ? 2 : 0
                            border.color: "#ffffff"
                            Behavior on color { ColorAnimation { duration: 200 } }
                            SequentialAnimation {
                                running: rightTopBtn.isExecuting
                                loops: Animation.Infinite
                                PropertyAnimation { target: rightTopBtnBg; property: "opacity"; from: 1.0; to: 0.5; duration: 500 }
                                PropertyAnimation { target: rightTopBtnBg; property: "opacity"; from: 0.5; to: 1.0; duration: 500 }
                                onRunningChanged: if (!running) rightTopBtnBg.opacity = 1.0
                            }
                        }
                        contentItem: Text {
                            text: rightTopBtn.isCompleted ? "✓ 右上卡扣" : "◈ 右上卡扣"
                            color: "#ffffff"; font.pixelSize: 12; font.bold: true
                            horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
                        }
                    }
                    
                    // 右下卡扣
                    Button {
                        id: rightBottomBtn
                        Layout.fillWidth: true
                        Layout.preferredHeight: 40
                        enabled: autoModeViewModel ? autoModeViewModel.canSelectRightBottomButton : false
                        property bool isExecuting: selectedClip === "RightBottom" && systemState === "Executing"
                        property bool isCompleted: isClipCompleted("RightBottom")
                        onClicked: doClipTask("RightBottom")
                        
                        background: Rectangle {
                            id: rightBottomBtnBg
                            // 运行中显示蓝色，完成显示绿色，禁用显示灰色
                            color: rightBottomBtn.isExecuting ? runningColor : (rightBottomBtn.isCompleted ? completedColor : (!parent.enabled ? "#bdc3c7" : "#27ae60"))
                            radius: 6
                            border.width: parent.hovered && !rightBottomBtn.isCompleted ? 2 : 0
                            border.color: "#ffffff"
                            Behavior on color { ColorAnimation { duration: 200 } }
                            SequentialAnimation {
                                running: rightBottomBtn.isExecuting
                                loops: Animation.Infinite
                                PropertyAnimation { target: rightBottomBtnBg; property: "opacity"; from: 1.0; to: 0.5; duration: 500 }
                                PropertyAnimation { target: rightBottomBtnBg; property: "opacity"; from: 0.5; to: 1.0; duration: 500 }
                                onRunningChanged: if (!running) rightBottomBtnBg.opacity = 1.0
                            }
                        }
                        contentItem: Text {
                            text: rightBottomBtn.isCompleted ? "✓ 右下卡扣" : "◈ 右下卡扣"
                            color: "#ffffff"; font.pixelSize: 12; font.bold: true
                            horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
                        }
                    }
                    
                    Item { Layout.fillHeight: true }
                    
                    // 急停按钮
                    Button {
                        id: emergencyBtn
                        Layout.fillWidth: true
                        Layout.preferredHeight: 44
                        onClicked: doEmergencyStop()
                        
                        background: Rectangle {
                            id: emergencyBtnBg
                            color: emergencyStop ? "#27ae60" : "#c0392b"
                            radius: 6
                            border.width: 3
                            border.color: emergencyStop ? "#2ecc71" : "#e74c3c"
                            Behavior on color { ColorAnimation { duration: 200 } }
                            SequentialAnimation {
                                running: emergencyStop
                                loops: Animation.Infinite
                                PropertyAnimation { target: emergencyBtnBg; property: "opacity"; from: 1.0; to: 0.6; duration: 400 }
                                PropertyAnimation { target: emergencyBtnBg; property: "opacity"; from: 0.6; to: 1.0; duration: 400 }
                                onRunningChanged: if (!running) emergencyBtnBg.opacity = 1.0
                            }
                        }
                        contentItem: Text {
                            text: emergencyStop ? "🟢 解除急停" : "🛑 急停"
                            color: "#ffffff"; font.pixelSize: 13; font.bold: true
                            horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
                        }
                    }
                }
            }
        }
    }
}
