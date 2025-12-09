import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import QtGraphicalEffects 1.15

/**
 * 参数显示面板（通用组件 - 使用新 ViewModel 架构）
 * 
 * 数据源：
 * - motorsVM: MotorsViewModel - 电机状态和控制
 * - cylindersVM: CylindersViewModel - 油缸状态和控制
 */
Rectangle {
    id: root
    
    // 控制对象属性
    property string controlType: ""  // "motor", "cylinder", "camera"
    property string controlId: ""
    property string handSide: "L"   // "L" or "R"
    
    // 新的 ViewModel（用于状态和控制）
    property var motorsVM: null      // MotorsViewModel
    property var cylindersVM: null   // CylindersViewModel
    
    // 从 ViewModel 获取的状态
    property var motorState: motorsVM && controlId ? motorsVM.getMotorState(parseInt(controlId)) : ({})
    property var cylinderState: cylindersVM && controlId ? cylindersVM.getCylinderState(parseInt(controlId)) : ({})
    
    // 显示模式切换
    property bool showCurve: false
    
    signal curveToggled(bool enabled)
    
    // 样式属性
    color: "#ffffff"
    border.color: "#3498db"
    border.width: 3
    radius: 12
    
    layer.enabled: true
    layer.effect: DropShadow {
        horizontalOffset: 0
        verticalOffset: 4
        radius: 12
        samples: 24
        color: "#60000000"
    }
    
    // 辅助函数
    function getControlDisplayName() {
        switch (controlType) {
        case "motor": return "电机 " + controlId
        case "cylinder": return "油缸 " + controlId
        case "camera": return "相机 " + controlId
        default: return "未选择"
        }
    }

    // 控制模式文字映射 (Requirements 2.1)
    function getModeText(mode) {
        switch (mode) {
            case 0: return "点动"
            case 1: return "长动"
            case 2: return "力矩"
            default: return "点动"
        }
    }

    function getControlIcon() {
        switch (controlType) {
        case "motor": return "⚙️"
        case "cylinder": return "🔧"
        case "camera": return "📷"
        default: return "❓"
        }
    }
    
    function getStatusColor() {
        if (!controlType) return "#6c757d"
        
        if (controlType === "motor" && motorsVM && controlId) {
            if (!motorState.isConnected) return "#95a5a6"  // 灰色：未连接
            if (motorState.errorCode !== 0) return "#e74c3c"  // 红色：错误
            if (motorState.isRunning) return "#3498db"  // 蓝色：运行中
            return "#27ae60"  // 绿色：已连接停止
        }
        
        if (controlType === "cylinder" && cylindersVM && controlId) {
            if (!cylinderState.isConnected) return "#95a5a6"  // 灰色：未连接
            if (cylinderState.errorCode !== 0) return "#e74c3c"  // 红色：错误
            var state = cylinderState.state || ""
            if (state === "extending" || state === "retracting") return "#3498db"  // 蓝色：运动中
            if (state === "extended" || state === "retracted") return "#27ae60"  // 绿色：到位
            return "#27ae60"  // 绿色：已连接停止
        }
        
        return "#6c757d"
    }
    
    function getCylinderStateText(isConnected, state) {
        if (!isConnected) return "未连接"
        var stateMap = {
            "stopped": "停止",
            "extending": "伸出中",
            "retracting": "缩回中",
            "extended": "已伸出",
            "retracted": "已缩回",
            "error": "错误"
        }
        return stateMap[state] || state || "停止"
    }
    
    function getCylinderStateColor(isConnected, state) {
        if (!isConnected) return "#95a5a6"  // 灰色：未连接
        if (state === "error") return "#e74c3c"  // 红色：错误
        if (state === "extending" || state === "retracting") return "#3498db"  // 蓝色：运动中
        return "#27ae60"  // 绿色：停止/到位
    }
    
    // 格式化数值，避免显示 -0.0
    function formatValue(value, decimals) {
        if (value === undefined || value === null) return "--"
        // 处理 -0.0 的情况：如果绝对值小于精度阈值，显示为正零
        var threshold = Math.pow(10, -decimals) / 2
        if (Math.abs(value) < threshold) {
            return (0).toFixed(decimals)
        }
        return value.toFixed(decimals)
    }
    
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 0
        spacing: 0
        
        // 标题栏
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 55
            
            gradient: Gradient {
                GradientStop { position: 0.0; color: getStatusColor() }
                GradientStop { position: 1.0; color: Qt.darker(getStatusColor(), 1.3) }
            }
            
            Rectangle {
                anchors.fill: parent
                color: "transparent"
                radius: 12
                clip: true
                
                Rectangle {
                    anchors.fill: parent
                    anchors.bottomMargin: -radius
                    radius: parent.radius
                    gradient: parent.parent.gradient
                }
            }
            
            RowLayout {
                anchors.fill: parent
                anchors.margins: 5
                spacing: 12
                
                Rectangle {
                    width: 40; height: 40; radius: 20
                    color: "#ffffff"; opacity: 0.25
                    Text {
                        anchors.centerIn: parent
                        text: handSide
                        font.pixelSize: 20; color: "#ffffff"; font.bold: true
                    }
                }
                
                Text { text: getControlIcon(); font.pixelSize: 28 }
                
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Text {
                        text: controlType ? getControlDisplayName() : handSide + "手柄"
                        color: "#ffffff"; font.pixelSize: 20; font.bold: true
                    }
                    Text {
                        text: controlType ? "实时监控" : "等待选择"
                        color: "#ffffff"; font.pixelSize: 12; opacity: 0.8
                    }
                }
                
                Button {
                    visible: controlType === "motor"
                    Layout.preferredWidth: 80; Layout.preferredHeight: 32
                    background: Rectangle {
                        color: showCurve ? "#ffffff" : "transparent"
                        border.color: "#ffffff"; border.width: 2; radius: 16
                    }
                    contentItem: Row {
                        anchors.centerIn: parent; spacing: 4
                        Text { text: showCurve ? "📈" : "📊"; font.pixelSize: 14; anchors.verticalCenter: parent.verticalCenter }
                        Text { text: showCurve ? "曲线" : "数值"; color: showCurve ? getStatusColor() : "#ffffff"; font.pixelSize: 11; font.bold: true; anchors.verticalCenter: parent.verticalCenter }
                    }
                    onClicked: { showCurve = !showCurve; curveToggled(showCurve) }
                }
                
                // 控制模式切换按钮 (Requirements 3.1, 3.2, 3.3)
                Button {
                    id: controlModeButton
                    visible: controlType === "motor"
                    Layout.preferredWidth: 80
                    Layout.preferredHeight: 32
                    
                    property int currentMode: motorsVM ? motorsVM.getCurrentControlMode(parseInt(controlId)) : 0
                    
                    background: Rectangle {
                        color: "transparent"
                        border.color: "#ffffff"
                        border.width: 2
                        radius: 16
                    }
                    
                    contentItem: Text {
                        text: getModeText(controlModeButton.currentMode)
                        color: "#ffffff"
                        font.pixelSize: 11
                        font.bold: true
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    
                    onClicked: {
                        // 循环切换: 0(点动) -> 1(长动) -> 2(力矩) -> 0
                        var nextMode = (currentMode + 1) % 3
                        if (motorsVM) {
                            motorsVM.setCurrentControlMode(parseInt(controlId), nextMode)
                        }
                    }
                }
                
                Rectangle {
                    width: 18; height: 18; radius: 9
                    color: controlType ? "#ffffff" : "#bdc3c7"
                    border.width: 3; border.color: "#ffffff"
                    SequentialAnimation on opacity {
                        running: controlType !== ""; loops: Animation.Infinite
                        NumberAnimation { from: 1.0; to: 0.3; duration: 1000 }
                        NumberAnimation { from: 0.3; to: 1.0; duration: 1000 }
                    }
                }
            }
        }

        // 参数显示区域
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true
            
            // 电机参数数值显示 (Requirements 1.2: 数值显示模式)
            Rectangle {
                id: valueDisplayArea
                anchors.fill: parent
                anchors.margins: 15
                visible: controlType === "motor" && !showCurve
                color: "transparent"
                opacity: visible ? 1.0 : 0.0
                
                // 模式切换动画 (Requirements 1.3: 300ms内完成)
                Behavior on opacity {
                    NumberAnimation {
                        duration: 300
                        easing.type: Easing.InOutQuad
                    }
                }
                
                ColumnLayout {
                    anchors.fill: parent
                    spacing: 15
                    
                    // 状态栏
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 45
                        color: "#f8f9fa"; radius: 8
                        border.color: "#dee2e6"; border.width: 2
                        
                        RowLayout {
                            anchors.fill: parent
                            anchors.margins: 10
                            spacing: 12
                            
                            Text { text: "状态:"; font.pixelSize: 16; font.bold: true; color: "#495057" }
                            Text {
                                Layout.fillWidth: true
                                text: {
                                    if (!motorState.isConnected) return "未连接"
                                    if (motorState.errorCode !== 0) return "错误"
                                    if (motorState.isRunning) return "运行中"
                                    return "停止"
                                }
                                font.pixelSize: 16; font.bold: true
                                color: {
                                    if (!motorState.isConnected) return "#95a5a6"  // 灰色：未连接
                                    if (motorState.errorCode !== 0) return "#e74c3c"  // 红色：错误
                                    if (motorState.isRunning) return "#3498db"  // 蓝色：运行中
                                    return "#27ae60"  // 绿色：停止
                                }
                                horizontalAlignment: Text.AlignRight
                            }
                        }
                    }
                    
                    // 参数网格
                    GridLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        columns: 2
                        rowSpacing: 10
                        columnSpacing: 10
                        
                        // 速度
                        Rectangle {
                            Layout.fillWidth: true; Layout.fillHeight: true
                            color: "#e8f4fd"; radius: 8
                            border.color: "#3498db"; border.width: 2
                            RowLayout {
                                anchors.fill: parent; anchors.margins: 10; spacing: 8
                                Rectangle { width: 8; height: 8; radius: 4; color: "#3498db" }
                                Text { text: "速度"; font.pixelSize: 14; color: "#3498db"; font.bold: true }
                                Item { Layout.fillWidth: true }
                                Text {
                                    text: formatValue(motorState.speed, 0)
                                    font.pixelSize: 24; color: "#2c3e50"; font.bold: true
                                }
                                Text { text: "RPM"; font.pixelSize: 12; color: "#6c757d"; font.bold: true }
                            }
                        }
                        
                        // 位置
                        Rectangle {
                            Layout.fillWidth: true; Layout.fillHeight: true
                            color: "#fff3cd"; radius: 8
                            border.color: "#ffc107"; border.width: 2
                            RowLayout {
                                anchors.fill: parent; anchors.margins: 10; spacing: 8
                                Rectangle { width: 8; height: 8; radius: 4; color: "#ffc107" }
                                Text { text: "位置"; font.pixelSize: 14; color: "#f39c12"; font.bold: true }
                                Item { Layout.fillWidth: true }
                                Text {
                                    text: formatValue(motorState.position, 1)
                                    font.pixelSize: 24; color: "#2c3e50"; font.bold: true
                                }
                                Text { text: "度"; font.pixelSize: 12; color: "#6c757d"; font.bold: true }
                            }
                        }
                        
                        // 扭矩
                        Rectangle {
                            Layout.fillWidth: true; Layout.fillHeight: true
                            color: "#d4edda"; radius: 8
                            border.color: "#28a745"; border.width: 2
                            RowLayout {
                                anchors.fill: parent; anchors.margins: 10; spacing: 8
                                Rectangle { width: 8; height: 8; radius: 4; color: "#28a745" }
                                Text { text: "扭矩"; font.pixelSize: 14; color: "#28a745"; font.bold: true }
                                Item { Layout.fillWidth: true }
                                Text {
                                    text: formatValue(motorState.torque, 1)
                                    font.pixelSize: 24; color: "#2c3e50"; font.bold: true
                                }
                                Text { text: "Nm"; font.pixelSize: 12; color: "#6c757d"; font.bold: true }
                            }
                        }
                        
                        // 电压
                        Rectangle {
                            Layout.fillWidth: true; Layout.fillHeight: true
                            color: "#f8d7da"; radius: 8
                            border.color: "#dc3545"; border.width: 2
                            RowLayout {
                                anchors.fill: parent; anchors.margins: 10; spacing: 8
                                Rectangle { width: 8; height: 8; radius: 4; color: "#dc3545" }
                                Text { text: "电压"; font.pixelSize: 14; color: "#dc3545"; font.bold: true }
                                Item { Layout.fillWidth: true }
                                Text {
                                    text: formatValue(motorState.voltage, 1)
                                    font.pixelSize: 24; color: "#2c3e50"; font.bold: true
                                }
                                Text { text: "V"; font.pixelSize: 12; color: "#6c757d"; font.bold: true }
                            }
                        }
                    }
                }
            }
            
            // 电机参数曲线显示 (Requirements 1.1, 2.1, 2.4)
            MotorCurveDisplay {
                id: motorCurveDisplay
                anchors.fill: parent
                anchors.margins: 2              // 最小边距
                visible: controlType === "motor" && showCurve
                opacity: visible ? 1.0 : 0.0
                
                // 模式切换动画 (Requirements 1.3: 300ms内完成)
                Behavior on opacity {
                    NumberAnimation {
                        duration: 300
                        easing.type: Easing.InOutQuad
                    }
                }
                
                motorState: root.motorState
                motorId: controlId ? parseInt(controlId) : -1
                isConnected: motorState.isConnected || false
            }
            
            // 监听 controlId 变化，清空曲线数据 (Requirements 5.1, 5.2)
            Connections {
                target: root
                function onControlIdChanged() {
                    if (motorCurveDisplay) {
                        motorCurveDisplay.clearAllData()
                    }
                }
            }
            
            // 监听 controlType 变化，清空曲线数据 (Requirements 5.3)
            Connections {
                target: root
                function onControlTypeChanged() {
                    if (motorCurveDisplay) {
                        motorCurveDisplay.clearAllData()
                    }
                }
            }

            // 油缸参数显示
            Rectangle {
                anchors.fill: parent
                anchors.margins: 15
                visible: controlType === "cylinder"
                color: "transparent"
                
                ColumnLayout {
                    anchors.fill: parent
                    spacing: 15
                    
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 45
                        color: "#f8f9fa"; radius: 8
                        border.color: "#dee2e6"; border.width: 2
                        
                        RowLayout {
                            anchors.fill: parent; anchors.margins: 5; spacing: 12
                            Text { text: "状态:"; font.pixelSize: 16; font.bold: true; color: "#495057" }
                            Text {
                                Layout.fillWidth: true
                                text: getCylinderStateText(cylinderState.isConnected, cylinderState.state)
                                font.pixelSize: 16; font.bold: true
                                color: getCylinderStateColor(cylinderState.isConnected, cylinderState.state)
                                horizontalAlignment: Text.AlignRight
                            }
                        }
                    }
                    
                    Rectangle {
                        Layout.fillWidth: true; Layout.fillHeight: true
                        color: "#e8f4fd"; radius: 8
                        border.color: "#3498db"; border.width: 2
                        
                        RowLayout {
                            anchors.fill: parent; anchors.margins: 10; spacing: 8
                            Rectangle { width: 8; height: 8; radius: 4; color: "#3498db" }
                            Text { text: "位置"; font.pixelSize: 14; color: "#3498db"; font.bold: true }
                            Item { Layout.fillWidth: true }
                            Text {
                                text: formatValue(cylinderState.position, 1)
                                font.pixelSize: 24; color: "#2c3e50"; font.bold: true
                            }
                            Text { text: "%"; font.pixelSize: 12; color: "#6c757d"; font.bold: true }
                        }
                    }
                }
            }
            
            // 相机控制提示
            Rectangle {
                anchors.fill: parent; anchors.margins: 15
                visible: controlType === "camera"
                color: "transparent"
                
                Rectangle {
                    anchors.centerIn: parent
                    width: parent.width * 0.85; height: parent.height * 0.7
                    color: "#e8f4fd"; border.color: "#3498db"; border.width: 3; radius: 12
                    
                    ColumnLayout {
                        anchors.centerIn: parent; spacing: 20
                        Text { Layout.alignment: Qt.AlignHCenter; text: "📷"; font.pixelSize: 64 }
                        Text { Layout.alignment: Qt.AlignHCenter; text: "相机控制模式"; color: "#2c3e50"; font.pixelSize: 24; font.bold: true }
                        Rectangle {
                            Layout.alignment: Qt.AlignHCenter
                            width: 200; height: 40; color: "#3498db"; radius: 20
                            Text { anchors.centerIn: parent; text: "使用摇杆控制"; color: "#ffffff"; font.pixelSize: 16; font.bold: true }
                        }
                    }
                }
            }
            
            // 未选择提示
            Rectangle {
                anchors.fill: parent; anchors.margins: 15
                visible: !controlType
                color: "transparent"
                
                Rectangle {
                    anchors.centerIn: parent
                    width: parent.width * 0.85; height: parent.height * 0.75
                    color: "#f8f9fa"; border.color: "#dee2e6"; border.width: 3; radius: 12
                    
                    ColumnLayout {
                        anchors.centerIn: parent; spacing: 20
                        Text { Layout.alignment: Qt.AlignHCenter; text: "🎮"; font.pixelSize: 64 }
                        Text { Layout.alignment: Qt.AlignHCenter; text: handSide + "手柄控制"; color: "#495057"; font.pixelSize: 24; font.bold: true }
                        Rectangle {
                            Layout.alignment: Qt.AlignHCenter
                            width: 220; height: 70; color: "#6c757d"; radius: 12
                            Text { anchors.centerIn: parent; text: "按下手柄按键\n选择控制对象"; color: "#ffffff"; font.pixelSize: 16; font.bold: true; horizontalAlignment: Text.AlignHCenter; lineHeight: 1.4 }
                        }
                    }
                }
            }
        }
    }
    
    // 状态更新连接
    Connections {
        target: motorsVM
        enabled: motorsVM !== null && controlType === "motor"
        function onMotorStateChanged(motorId) {
            if (controlId && parseInt(controlId) === motorId) {
                motorState = motorsVM.getMotorState(motorId)
            }
        }
        function onMotorStatesChanged() {
            if (controlId) {
                motorState = motorsVM.getMotorState(parseInt(controlId))
            }
        }
        function onControlModeChanged(motorId, mode) {
            // 更新控制模式按钮显示
            if (controlId && parseInt(controlId) === motorId) {
                controlModeButton.currentMode = mode
            }
        }
    }
    
    Connections {
        target: cylindersVM
        enabled: cylindersVM !== null && controlType === "cylinder"
        function onCylinderStateChanged(cylinderId) {
            if (controlId && parseInt(controlId) === cylinderId) {
                cylinderState = cylindersVM.getCylinderState(cylinderId)
            }
        }
        function onCylinderStatesChanged() {
            if (controlId) {
                cylinderState = cylindersVM.getCylinderState(parseInt(controlId))
            }
        }
    }
}
