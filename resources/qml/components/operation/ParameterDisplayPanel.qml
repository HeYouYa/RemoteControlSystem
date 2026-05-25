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
    
    // 从 ViewModel 获取的状态（响应式绑定 - 使用三元表达式以正确追踪依赖）
    // 注意：JavaScript 块 {...} 可能导致 QML 无法追踪依赖，需使用三元表达式
    property int motorIndex: controlId ? parseInt(controlId) - 1 : -1  // motorId 1-6 → index 0-5
    property int cylinderIndex: controlId ? parseInt(controlId) - 1 : -1  // cylinderId 1-6 → index 0-5

    property var motorState: (motorsVM && motorsVM.motorStates && motorIndex >= 0)
                             ? motorsVM.motorStates[motorIndex] : ({})

    // ⭐ 油缸状态：直接使用数组索引绑定，与自动面板保持一致
    property var cylinderState: (cylindersVM && cylindersVM.cylinderStates && cylinderIndex >= 0)
                                ? cylindersVM.cylinderStates[cylinderIndex] : null
    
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
            case 0: return "长动"
            case 1: return "点动"
            case 2: return "力矩"
            default: return "长动"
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
                    gradient: Gradient {
                        GradientStop { position: 0.0; color: getStatusColor() }
                        GradientStop { position: 1.0; color: Qt.darker(getStatusColor(), 1.3) }
                    }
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
                
                // 控制模式切换按钮
                Button {
                    id: controlModeButton
                    visible: controlType === "motor"
                    Layout.preferredWidth: 80
                    Layout.preferredHeight: 32
                    
                    property int currentMode: (motorsVM && controlId && parseInt(controlId) > 0) 
                                            ? motorsVM.getCurrentControlMode(parseInt(controlId)) 
                                            : 0
                    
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
                        // 循环切换: 0(长动) -> 1(点动) -> 2(力矩) -> 0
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
            
            // 电机参数数值显示
            Rectangle {
                id: valueDisplayArea
                anchors.fill: parent
                anchors.margins: 15
                visible: controlType === "motor" && !showCurve
                color: "transparent"
                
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
                    
                    // 参数网格（电机和油缸统一设计）
                    GridLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        columns: 2
                        rowSpacing: 10
                        columnSpacing: 10
                        
                        property bool isConnected: motorState.isConnected || false
                        
                        // 速度（蓝色）
                        Rectangle {
                            Layout.fillWidth: true; Layout.fillHeight: true
                            color: parent.isConnected ? "#e8f4fd" : "#f8f9fa"; radius: 8
                            border.color: parent.isConnected ? "#3498db" : "#dee2e6"; border.width: 2
                            opacity: parent.isConnected ? 1.0 : 0.6
                            RowLayout {
                                anchors.fill: parent; anchors.margins: 10; spacing: 8
                                Rectangle { width: 8; height: 8; radius: 4; color: parent.parent.parent.isConnected ? "#3498db" : "#95a5a6" }
                                Text { text: "速度"; font.pixelSize: 14; color: parent.parent.parent.isConnected ? "#3498db" : "#95a5a6"; font.bold: true }
                                Item { Layout.fillWidth: true }
                                Text {
                                    text: parent.parent.parent.isConnected ? formatValue(motorState.speed, 0) : "(无)"
                                    font.pixelSize: parent.parent.parent.isConnected ? 24 : 14; color: parent.parent.parent.isConnected ? "#2c3e50" : "#bdc3c7"; font.bold: true
                                }
                                Text { visible: parent.parent.parent.isConnected; text: "RPM"; font.pixelSize: 12; color: "#6c757d"; font.bold: true }
                            }
                        }
                        
                        // 位置（黄色）
                        Rectangle {
                            Layout.fillWidth: true; Layout.fillHeight: true
                            color: parent.isConnected ? "#fff3cd" : "#f8f9fa"; radius: 8
                            border.color: parent.isConnected ? "#ffc107" : "#dee2e6"; border.width: 2
                            opacity: parent.isConnected ? 1.0 : 0.6
                            RowLayout {
                                anchors.fill: parent; anchors.margins: 10; spacing: 8
                                Rectangle { width: 8; height: 8; radius: 4; color: parent.parent.parent.isConnected ? "#ffc107" : "#95a5a6" }
                                Text { text: "位置"; font.pixelSize: 14; color: parent.parent.parent.isConnected ? "#f39c12" : "#95a5a6"; font.bold: true }
                                Item { Layout.fillWidth: true }
                                Text {
                                    text: parent.parent.parent.isConnected ? formatValue(motorState.position, 1) : "(无)"
                                    font.pixelSize: parent.parent.parent.isConnected ? 24 : 14; color: parent.parent.parent.isConnected ? "#2c3e50" : "#bdc3c7"; font.bold: true
                                }
                                Text { visible: parent.parent.parent.isConnected; text: "度"; font.pixelSize: 12; color: "#6c757d"; font.bold: true }
                            }
                        }
                        
                        // 扭矩（绿色）
                        Rectangle {
                            Layout.fillWidth: true; Layout.fillHeight: true
                            color: parent.isConnected ? "#d4edda" : "#f8f9fa"; radius: 8
                            border.color: parent.isConnected ? "#28a745" : "#dee2e6"; border.width: 2
                            opacity: parent.isConnected ? 1.0 : 0.6
                            RowLayout {
                                anchors.fill: parent; anchors.margins: 10; spacing: 8
                                Rectangle { width: 8; height: 8; radius: 4; color: parent.parent.parent.isConnected ? "#28a745" : "#95a5a6" }
                                Text { text: "扭矩"; font.pixelSize: 14; color: parent.parent.parent.isConnected ? "#28a745" : "#95a5a6"; font.bold: true }
                                Item { Layout.fillWidth: true }
                                Text {
                                    text: parent.parent.parent.isConnected ? formatValue(motorState.torque, 1) : "(无)"
                                    font.pixelSize: parent.parent.parent.isConnected ? 24 : 14; color: parent.parent.parent.isConnected ? "#2c3e50" : "#bdc3c7"; font.bold: true
                                }
                                Text { visible: parent.parent.parent.isConnected; text: "Nm"; font.pixelSize: 12; color: "#6c757d"; font.bold: true }
                            }
                        }
                        
                        // 电压（红色）
                        Rectangle {
                            Layout.fillWidth: true; Layout.fillHeight: true
                            color: parent.isConnected ? "#f8d7da" : "#f8f9fa"; radius: 8
                            border.color: parent.isConnected ? "#dc3545" : "#dee2e6"; border.width: 2
                            opacity: parent.isConnected ? 1.0 : 0.6
                            RowLayout {
                                anchors.fill: parent; anchors.margins: 10; spacing: 8
                                Rectangle { width: 8; height: 8; radius: 4; color: parent.parent.parent.isConnected ? "#dc3545" : "#95a5a6" }
                                Text { text: "电压"; font.pixelSize: 14; color: parent.parent.parent.isConnected ? "#dc3545" : "#95a5a6"; font.bold: true }
                                Item { Layout.fillWidth: true }
                                Text {
                                    text: parent.parent.parent.isConnected ? formatValue(motorState.voltage, 1) : "(无)"
                                    font.pixelSize: parent.parent.parent.isConnected ? 24 : 14; color: parent.parent.parent.isConnected ? "#2c3e50" : "#bdc3c7"; font.bold: true
                                }
                                Text { visible: parent.parent.parent.isConnected; text: "V"; font.pixelSize: 12; color: "#6c757d"; font.bold: true }
                            }
                        }
                    }
                }
            }
            
            // 电机参数曲线显示 - 使用 Loader 延迟加载（避免 QtCharts 初始化阻塞 UI）
            Loader {
                id: motorCurveLoader
                anchors.fill: parent
                anchors.margins: 2
                // 只有显示曲线时才加载 QtCharts 组件
                active: controlType === "motor" && showCurve
                asynchronous: true  // 异步加载
                
                sourceComponent: MotorCurveDisplay {
                    id: motorCurveDisplay
                    
                    opacity: 1.0
                    
                    motorState: root.motorState
                    motorId: controlId ? parseInt(controlId) : -1
                    isConnected: motorState.isConnected || false
                }
            }
            
            // 监听 controlId 变化，清空曲线数据 (Requirements 5.1, 5.2)
            Connections {
                target: root
                function onControlIdChanged() {
                    if (motorCurveLoader.item) {
                        motorCurveLoader.item.clearAllData()
                    }
                }
            }
            
            // 监听 controlType 变化，清空曲线数据 (Requirements 5.3)
            Connections {
                target: root
                function onControlTypeChanged() {
                    if (motorCurveLoader.item) {
                        motorCurveLoader.item.clearAllData()
                    }
                }
            }

            // 油缸参数显示
            Rectangle {
                id: cylinderParamContainer
                anchors.fill: parent
                anchors.margins: 15
                visible: controlType === "cylinder"
                color: "transparent"

                // ⭐ 直接从 cylindersVM.cylinderStates[cylinderIndex] 获取，与自动面板一致
                property var rawCylinderState: (root.cylindersVM && root.cylindersVM.cylinderStates && root.cylinderIndex >= 0)
                                                ? (root.cylindersVM.cylinderStates[root.cylinderIndex] || null) : null

                // 传感器类型（与 DeviceStatusItem 一致）
                property bool hasProximitySensor: rawCylinderState ? (rawCylinderState.hasProximitySensor || false) : false
                property bool hasDistanceSensor: rawCylinderState ? (rawCylinderState.hasDistanceSensor || false) : false
                property bool hasPositionSensor: rawCylinderState ? (rawCylinderState.hasPositionSensor || false) : false
                // 传感器数据
                property bool proximityTriggered: rawCylinderState ? (rawCylinderState.proximityTriggered || false) : false
                property int distanceValue: rawCylinderState ? (rawCylinderState.distanceValue || 0) : 0
                property int positionAdc: rawCylinderState ? (rawCylinderState.positionAdc || 0) : 0
                // 连接状态
                property bool isConnected: rawCylinderState ? (rawCylinderState.isConnected || false) : false
                // 油缸运动状态
                property string state: rawCylinderState ? (rawCylinderState.state || "stopped") : "stopped"
                property string stateText: rawCylinderState ? (rawCylinderState.stateText || "停止") : "停止"

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 10

                    // 状态栏
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 45
                        color: "#f8f9fa"; radius: 8
                        border.color: "#dee2e6"; border.width: 2

                        RowLayout {
                            anchors.fill: parent; anchors.margins: 8; spacing: 12
                            Text { text: "状态:"; font.pixelSize: 16; font.bold: true; color: "#495057" }
                            Text {
                                Layout.fillWidth: true
                                // 使用 stateText 显示状态文本
                                text: cylinderParamContainer.isConnected ? cylinderParamContainer.stateText : "未连接"
                                font.pixelSize: 16; font.bold: true
                                color: {
                                    if (!cylinderParamContainer.isConnected) return "#95a5a6"
                                    var st = cylinderParamContainer.state
                                    if (st === "error") return "#e74c3c"
                                    if (st === "extending" || st === "retracting") return "#3498db"
                                    return "#27ae60"
                                }
                                horizontalAlignment: Text.AlignRight
                            }
                        }
                    }

                    // 传感器数据网格（与 DeviceStatusItem 一致）
                    GridLayout {
                        id: cylinderSensorGrid
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        columns: 2
                        rowSpacing: 10
                        columnSpacing: 10

                        // 接近开关
                        Rectangle {
                            Layout.fillWidth: true; Layout.fillHeight: true
                            color: cylinderParamContainer.isConnected ? "#e8f4fd" : "#f8f9fa"
                            border.color: cylinderParamContainer.isConnected ? "#3498db" : "#dee2e6"
                            border.width: 2; radius: 8
                            opacity: cylinderParamContainer.isConnected ? 1.0 : 0.6
                            RowLayout {
                                anchors.fill: parent; anchors.margins: 10; spacing: 8
                                Rectangle { width: 8; height: 8; radius: 4; color: cylinderParamContainer.isConnected ? "#3498db" : "#95a5a6" }
                                Text { text: "接近"; font.pixelSize: 14; color: cylinderParamContainer.isConnected ? "#3498db" : "#95a5a6"; font.bold: true }
                                Item { Layout.fillWidth: true }
                                Text {
                                    // 与 DeviceStatusItem 保持一致的逻辑
                                    text: {
                                        if (!cylinderParamContainer.hasProximitySensor) return "无"
                                        if (!cylinderParamContainer.isConnected) return "(无)"
                                        return cylinderParamContainer.proximityTriggered ? "是" : "否"
                                    }
                                    font.pixelSize: (cylinderParamContainer.hasProximitySensor && cylinderParamContainer.isConnected) ? 24 : 14
                                    color: {
                                        if (!cylinderParamContainer.hasProximitySensor || !cylinderParamContainer.isConnected) return "#bdc3c7"
                                        return cylinderParamContainer.proximityTriggered ? "#28a745" : "#2c3e50"
                                    }
                                    font.bold: true
                                }
                            }
                        }

                        // 距离传感器
                        Rectangle {
                            Layout.fillWidth: true; Layout.fillHeight: true
                            color: cylinderParamContainer.isConnected ? "#fff3cd" : "#f8f9fa"
                            border.color: cylinderParamContainer.isConnected ? "#ffc107" : "#dee2e6"
                            border.width: 2; radius: 8
                            opacity: cylinderParamContainer.isConnected ? 1.0 : 0.6
                            RowLayout {
                                anchors.fill: parent; anchors.margins: 10; spacing: 8
                                Rectangle { width: 8; height: 8; radius: 4; color: cylinderParamContainer.isConnected ? "#ffc107" : "#95a5a6" }
                                Text { text: "距离"; font.pixelSize: 14; color: cylinderParamContainer.isConnected ? "#f39c12" : "#95a5a6"; font.bold: true }
                                Item { Layout.fillWidth: true }
                                Text {
                                    text: {
                                        if (!cylinderParamContainer.hasDistanceSensor) return "无"
                                        if (!cylinderParamContainer.isConnected) return "(无)"
                                        return cylinderParamContainer.distanceValue.toString()
                                    }
                                    font.pixelSize: (cylinderParamContainer.hasDistanceSensor && cylinderParamContainer.isConnected) ? 24 : 14
                                    color: (cylinderParamContainer.hasDistanceSensor && cylinderParamContainer.isConnected) ? "#2c3e50" : "#bdc3c7"
                                    font.bold: true
                                }
                            }
                        }

                        // 位移传感器
                        Rectangle {
                            Layout.fillWidth: true; Layout.fillHeight: true
                            color: cylinderParamContainer.isConnected ? "#d4edda" : "#f8f9fa"
                            border.color: cylinderParamContainer.isConnected ? "#28a745" : "#dee2e6"
                            border.width: 2; radius: 8
                            opacity: cylinderParamContainer.isConnected ? 1.0 : 0.6
                            RowLayout {
                                anchors.fill: parent; anchors.margins: 10; spacing: 8
                                Rectangle { width: 8; height: 8; radius: 4; color: cylinderParamContainer.isConnected ? "#28a745" : "#95a5a6" }
                                Text { text: "位移"; font.pixelSize: 14; color: cylinderParamContainer.isConnected ? "#28a745" : "#95a5a6"; font.bold: true }
                                Item { Layout.fillWidth: true }
                                Text {
                                    text: {
                                        if (!cylinderParamContainer.hasPositionSensor) return "无"
                                        if (!cylinderParamContainer.isConnected) return "(无)"
                                        return cylinderParamContainer.positionAdc.toString()
                                    }
                                    font.pixelSize: (cylinderParamContainer.hasPositionSensor && cylinderParamContainer.isConnected) ? 24 : 14
                                    color: (cylinderParamContainer.hasPositionSensor && cylinderParamContainer.isConnected) ? "#2c3e50" : "#bdc3c7"
                                    font.bold: true
                                }
                            }
                        }

                        // 预留
                        Rectangle {
                            Layout.fillWidth: true; Layout.fillHeight: true
                            color: cylinderParamContainer.isConnected ? "#f8d7da" : "#f8f9fa"
                            border.color: cylinderParamContainer.isConnected ? "#dc3545" : "#dee2e6"
                            border.width: 2; radius: 8
                            opacity: cylinderParamContainer.isConnected ? 1.0 : 0.6
                            RowLayout {
                                anchors.fill: parent; anchors.margins: 10; spacing: 8
                                Rectangle { width: 8; height: 8; radius: 4; color: cylinderParamContainer.isConnected ? "#dc3545" : "#95a5a6" }
                                Text { text: "预留"; font.pixelSize: 14; color: cylinderParamContainer.isConnected ? "#dc3545" : "#95a5a6"; font.bold: true }
                                Item { Layout.fillWidth: true }
                                Text {
                                    text: cylinderParamContainer.isConnected ? "--" : "(无)"
                                    font.pixelSize: 14; color: "#bdc3c7"; font.bold: true
                                }
                            }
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
    
    // 电机状态已通过 motorState 的响应式绑定自动更新
    // motorState 绑定到 motorsVM.motorStates[idx]，会自动响应 motorStatesChanged 信号
    // 只保留控制模式变化的处理
    Connections {
        target: motorsVM
        enabled: motorsVM !== null && controlType === "motor"
        function onControlModeChanged(motorId, mode) {
            // 更新控制模式按钮显示
            if (controlId && parseInt(controlId) === motorId) {
                controlModeButton.currentMode = mode
            }
        }
    }
    
    // 油缸状态监听：当 cylindersVM.cylinderStates 数组变化时刷新
    Connections {
        target: cylindersVM
        enabled: cylindersVM !== null && cylinderIndex >= 0
        function onCylinderStatesChanged() {
            // 强制刷新 cylinderState 属性
            cylinderState = (cylindersVM && cylindersVM.cylinderStates && cylinderIndex >= 0)
                           ? cylindersVM.cylinderStates[cylinderIndex] : null
            // 调试：确认数据更新
            if (cylinderState) {
                console.log("[Manual] cylinderStatesChanged: idx=" + cylinderIndex
                    + " connected=" + cylinderState.isConnected
                    + " proximity=" + cylinderState.proximityTriggered
                    + " distance=" + cylinderState.distanceValue
                    + " position=" + cylinderState.positionAdc)
            }
        }
    }
}
