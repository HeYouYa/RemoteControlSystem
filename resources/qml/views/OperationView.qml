import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import QtGraphicalEffects 1.15
import "../components"
import "../components/operation"

/**
 * @brief 操作界面主视图（基于V1界面设计，优化适配V2架构）
 * 保留V1的界面布局和外观，优化代码结构
 */
Rectangle {
    id: root
    anchors.fill: parent
    
    // ==================== 信号定义 ====================
    signal backRequested()
    
    // ==================== 属性定义 ====================
    // 相机引用（V2架构）
    property var cam1: cameraTestViewModel
    property var cam2: cameraTestViewModel2  
    property int cam1Id: 1
    property int cam2Id: 2
    
    // 手柄控制属性
    property string leftControlType: ""  // "motor", "cylinder", "camera"
    property string leftControlId: ""
    property string rightControlType: ""
    property string rightControlId: ""
    
    // 手柄按键映射
    property var leftButtonMappings: []
    property var rightButtonMappings: []

    function refreshMappings() {
        if (typeof joystickViewModel === 'undefined' || typeof operationViewModel === 'undefined') {
            return
        }
        if (operationViewModel.leftJoystickId >= 0) {
            leftButtonMappings = joystickViewModel.getButtonMappingSnapshot(operationViewModel.leftJoystickId)
        } else {
            leftButtonMappings = []
        }
        if (operationViewModel.rightJoystickId >= 0) {
            rightButtonMappings = joystickViewModel.getButtonMappingSnapshot(operationViewModel.rightJoystickId)
        } else {
            rightButtonMappings = []
        }
    }

    Connections {
        target: joystickViewModel
        // 在自动模式下完全禁用手柄事件处理，避免访问不存在的UI对象
        enabled: typeof joystickViewModel !== 'undefined' &&
                 operationViewModel &&
                 operationViewModel.controlMode !== "Auto"
        
        function onButtonPressed(joystickId, button) {
            // 双重保护：即使enabled失效也要检查
            if (!operationViewModel || operationViewModel.controlMode === "Auto") {
                console.log("[手柄] 自动模式下忽略真实手柄输入", joystickId, button)
                return
            }
            
            // 将真实手柄按键映射到左右面板
            var idx = button // 假设按钮索引从0开始
            if (joystickId === operationViewModel.leftJoystickId) {
                if (idx >= 0 && idx < leftButtonMappings.length) {
                    var m = leftButtonMappings[idx]
                    leftControlType = m.type
                    leftControlId = m.id
                    // 安全检查：确保leftPanel存在
                    if (leftPanel) {
                        leftPanel.controlType = m.type
                        leftPanel.controlId = m.id
                    }
                    if (m.type === 'motor') motorTestViewModel.selectedMotorId = parseInt(m.id)
                }
            } else if (joystickId === operationViewModel.rightJoystickId) {
                if (idx >= 0 && idx < rightButtonMappings.length) {
                    var r = rightButtonMappings[idx]
                    rightControlType = r.type
                    rightControlId = r.id
                    // 安全检查：确保rightPanel存在
                    if (rightPanel) {
                        rightPanel.controlType = r.type
                        rightPanel.controlId = r.id
                    }
                }
            }
        }
        function onJoysticksChanged() { root.refreshMappings() }
        function onConnectedCountChanged() { root.refreshMappings() }
    }

    Connections {
        target: operationViewModel
        enabled: typeof operationViewModel !== 'undefined'
        function onJoystickAssignmentsChanged() { root.refreshMappings() }
    }
    
    // ==================== 生命周期 ====================
    Component.onCompleted: {
        console.log("[OperationView] 初始化")
        if (operationViewModel) {
            operationViewModel.setCameraIds(cam1Id, cam2Id)
            operationViewModel.initialize()
            root.refreshMappings()
        }
        
        // V1风格：使用函数调用方式绑定joystickViewModel
        if (typeof joystickViewModel !== 'undefined' && joystickViewModel) {
            console.log("[OperationView] 绑定joystickViewModel到GamepadButton")
            if (leftGamepad) {
                leftGamepad.bindToJoystickViewModel(joystickViewModel)
                console.log("[OperationView] 左手柄已绑定")
            }
            if (rightGamepad) {
                rightGamepad.bindToJoystickViewModel(joystickViewModel)
                console.log("[OperationView] 右手柄已绑定")
            }
        } else {
            console.log("[OperationView] ⚠️ joystickViewModel未定义或为null")
        }
    }
    
    Component.onDestruction: {
        console.log("[OperationView] 清理资源")
        if (operationViewModel) {
            operationViewModel.cleanup()
        }
    }
    
    // ==================== 1. 标题栏区域 ====================
    Rectangle {
        id: titleBar
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: 50
        color: "#2c3e50"
        
        RowLayout {
            anchors.fill: parent
            spacing: 15
            
            Button {
                Layout.leftMargin: 15
                text: "← 返回登录"
                flat: true
                onClicked: {
                    if (operationViewModel) {
                        operationViewModel.cleanup()
                    }
                    root.backRequested()
                }
                contentItem: Text {
                    text: parent.text
                    color: "white"
                    font.bold: true
                }
            }
            
            Text {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                text: operationViewModel && operationViewModel.controlMode === "Auto"
                      ? "自动操作界面" : "手动操作界面"
                font.bold: true
                font.pixelSize: 24
                color: "white"
            }
            
            Button {
                Layout.rightMargin: 15
                text: operationViewModel && operationViewModel.controlMode === "Auto"
                      ? "切换到手动模式"
                      : "切换到自动模式"
                flat: true
                onClicked: {
                    if (operationViewModel) {
                        var enableAuto = !(operationViewModel.controlMode === "Auto")
                        operationViewModel.setControlModeAuto(enableAuto)
                        console.log(enableAuto ? "切换到自动模式" : "切换到手动模式")
                    }
                }
                contentItem: Text {
                    text: parent.text
                    color: "白色" !== "白色" ? "white" : "white" // 保持原有样式
                    font.bold: true
                }
                ToolTip.visible: hovered
                ToolTip.text: operationViewModel && operationViewModel.controlMode === "Auto"
                              ? "当前为自动模式，点击切回手动模式"
                              : "当前为手动模式，点击切换为自动模式"
            }
        }
    }
    
    // ==================== 2. 状态栏（移到标题栏下方）====================
    Rectangle {
        id: statusBar
        anchors.top: titleBar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        height: 45
        
        // 渐变背景
        gradient: Gradient {
            GradientStop { position: 0.0; color: "#ecf0f1" }
            GradientStop { position: 1.0; color: "#d5dbdb" }
        }
        
        border.color: "#95a5a6"
        border.width: 2
        radius: 0
        
        // 添加阴影效果
        layer.enabled: true
        layer.effect: DropShadow {
            horizontalOffset: 0
            verticalOffset: 2
            radius: 4
            samples: 8
            color: "#40000000"
        }
        
        RowLayout {
            anchors.fill: parent
            anchors.margins: 8
            spacing: 15
            
            // 模式指示器 - 增强版
            Rectangle {
                Layout.preferredWidth: modeRow.implicitWidth + 20
                Layout.preferredHeight: 32
                
                gradient: Gradient {
                    GradientStop {
                        position: 0.0
                        color: operationViewModel && operationViewModel.controlMode === "Auto" ? "#3498db" : "#27ae60"
                    }
                    GradientStop {
                        position: 1.0
                        color: operationViewModel && operationViewModel.controlMode === "Auto" ? "#2980b9" : "#229954"
                    }
                }
                
                radius: 6
                border.color: "#ffffff"
                border.width: 2
                
                // 呼吸动画
                SequentialAnimation on opacity {
                    running: true
                    loops: Animation.Infinite
                    NumberAnimation { from: 1.0; to: 0.7; duration: 1500 }
                    NumberAnimation { from: 0.7; to: 1.0; duration: 1500 }
                }
                
                Row {
                    id: modeRow
                    anchors.centerIn: parent
                    spacing: 6
                    
                    Text {
                        text: operationViewModel && operationViewModel.controlMode === "Auto" ? "🤖" : "🎮"
                        color: "#ffffff"
                        font.pixelSize: 14
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    
                    Text {
                        text: operationViewModel && operationViewModel.controlMode === "Auto" ? "自动模式" : "手动模式"
                        color: "#ffffff"
                        font.pixelSize: 13
                        font.bold: true
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
            }
            
            // 分隔线
            Rectangle {
                width: 2
                Layout.fillHeight: true
                Layout.topMargin: 4
                Layout.bottomMargin: 4
                color: "#bdc3c7"
            }
            
            // 串口状态卡片
            Rectangle {
                Layout.preferredWidth: serialCard.implicitWidth + 16
                Layout.preferredHeight: 32
                color: serialTestViewModel && serialTestViewModel.isConnected ? "#d5f4e6" : "#fadbd8"
                radius: 6
                border.color: serialTestViewModel && serialTestViewModel.isConnected ? "#27ae60" : "#e74c3c"
                border.width: 2
                
                Row {
                    id: serialCard
                    anchors.centerIn: parent
                    spacing: 6
                    
                    Text {
                        text: "🔌"
                        font.pixelSize: 14
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    
                    Text {
                        text: "串口"
                        color: "#2c3e50"
                        font.pixelSize: 12
                        font.bold: true
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    
                    Text {
                        text: serialTestViewModel && serialTestViewModel.isConnected ? "已连接" : "未连接"
                        color: serialTestViewModel && serialTestViewModel.isConnected ? "#27ae60" : "#e74c3c"
                        font.pixelSize: 12
                        font.bold: true
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
            }
            
            // 电机连接数
            Rectangle {
                Layout.preferredWidth: motorCard.implicitWidth + 16
                Layout.preferredHeight: 32
                color: motorTestViewModel && motorTestViewModel.connectedMotorCount > 0 ? "#d5f4e6" : "#fadbd8"
                radius: 6
                border.color: motorTestViewModel && motorTestViewModel.connectedMotorCount > 0 ? "#27ae60" : "#e74c3c"
                border.width: 2
                
                Row {
                    id: motorCard
                    anchors.centerIn: parent
                    spacing: 6
                    
                    Text {
                        text: "⚙️"
                        font.pixelSize: 14
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    
                    Text {
                        text: "电机"
                        color: "#2c3e50"
                        font.pixelSize: 12
                        font.bold: true
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    
                    Text {
                        text: motorTestViewModel ? motorTestViewModel.connectedMotorCount + "/6" : "0/6"
                        color: motorTestViewModel && motorTestViewModel.connectedMotorCount > 0 ? "#27ae60" : "#e74c3c"
                        font.pixelSize: 12
                        font.bold: true
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
            }
            
            // 油缸连接数
            Rectangle {
                Layout.preferredWidth: cylinderCard.implicitWidth + 16
                Layout.preferredHeight: 32
                color: cylinderTestViewModel && cylinderTestViewModel.connectedCylinderCount > 0 ? "#d5f4e6" : "#fadbd8"
                radius: 6
                border.color: cylinderTestViewModel && cylinderTestViewModel.connectedCylinderCount > 0 ? "#27ae60" : "#e74c3c"
                border.width: 2
                
                Row {
                    id: cylinderCard
                    anchors.centerIn: parent
                    spacing: 6
                    
                    Text {
                        text: "🔧"
                        font.pixelSize: 14
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    
                    Text {
                        text: "油缸"
                        color: "#2c3e50"
                        font.pixelSize: 12
                        font.bold: true
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    
                    Text {
                        text: cylinderTestViewModel ? cylinderTestViewModel.connectedCylinderCount + "/6" : "0/6"
                        color: cylinderTestViewModel && cylinderTestViewModel.connectedCylinderCount > 0 ? "#27ae60" : "#e74c3c"
                        font.pixelSize: 12
                        font.bold: true
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
            }
            
            // 分隔线
            Rectangle {
                width: 2
                Layout.fillHeight: true
                Layout.topMargin: 4
                Layout.bottomMargin: 4
                color: "#bdc3c7"
            }
            
            // 左手柄状态
            Rectangle {
                Layout.preferredWidth: leftJoyCard.implicitWidth + 16
                Layout.preferredHeight: 32
                color: joystickViewModel && operationViewModel && operationViewModel.leftJoystickId >= 0 ? "#d5f4e6" : "#fadbd8"
                radius: 6
                border.color: joystickViewModel && operationViewModel && operationViewModel.leftJoystickId >= 0 ? "#27ae60" : "#e74c3c"
                border.width: 2
                
                Row {
                    id: leftJoyCard
                    anchors.centerIn: parent
                    spacing: 6
                    
                    Text {
                        text: "🎮"
                        font.pixelSize: 14
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    
                    Text {
                        text: "左手柄"
                        color: "#2c3e50"
                        font.pixelSize: 12
                        font.bold: true
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    
                    Text {
                        text: joystickViewModel && operationViewModel && operationViewModel.leftJoystickId >= 0 ? "在线" : "离线"
                        color: joystickViewModel && operationViewModel && operationViewModel.leftJoystickId >= 0 ? "#27ae60" : "#e74c3c"
                        font.pixelSize: 12
                        font.bold: true
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
            }
            
            // 右手柄状态
            Rectangle {
                Layout.preferredWidth: rightJoyCard.implicitWidth + 16
                Layout.preferredHeight: 32
                color: joystickViewModel && operationViewModel && operationViewModel.rightJoystickId >= 0 ? "#d5f4e6" : "#fadbd8"
                radius: 6
                border.color: joystickViewModel && operationViewModel && operationViewModel.rightJoystickId >= 0 ? "#27ae60" : "#e74c3c"
                border.width: 2
                
                Row {
                    id: rightJoyCard
                    anchors.centerIn: parent
                    spacing: 6
                    
                    Text {
                        text: "🎮"
                        font.pixelSize: 14
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    
                    Text {
                        text: "右手柄"
                        color: "#2c3e50"
                        font.pixelSize: 12
                        font.bold: true
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    
                    Text {
                        text: joystickViewModel && operationViewModel && operationViewModel.rightJoystickId >= 0 ? "在线" : "离线"
                        color: joystickViewModel && operationViewModel && operationViewModel.rightJoystickId >= 0 ? "#27ae60" : "#e74c3c"
                        font.pixelSize: 12
                        font.bold: true
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
            }
            
            // 分隔线
            Rectangle {
                width: 2
                Layout.fillHeight: true
                Layout.topMargin: 4
                Layout.bottomMargin: 4
                color: "#bdc3c7"
            }
            
            // 相机1状态
            Rectangle {
                Layout.preferredWidth: cam1Card.implicitWidth + 16
                Layout.preferredHeight: 32
                color: cam1 && (cam1.isVideoConnected || cam1.isControlConnected) ? "#d5f4e6" : "#fadbd8"
                radius: 6
                border.color: cam1 && (cam1.isVideoConnected || cam1.isControlConnected) ? "#27ae60" : "#e74c3c"
                border.width: 2
                
                Row {
                    id: cam1Card
                    anchors.centerIn: parent
                    spacing: 6
                    
                    Text {
                        text: "📷"
                        font.pixelSize: 14
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    
                    Text {
                        text: "相机1"
                        color: "#2c3e50"
                        font.pixelSize: 12
                        font.bold: true
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    
                    Text {
                        text: cam1 && (cam1.isVideoConnected || cam1.isControlConnected) ? "在线" : "离线"
                        color: cam1 && (cam1.isVideoConnected || cam1.isControlConnected) ? "#27ae60" : "#e74c3c"
                        font.pixelSize: 12
                        font.bold: true
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
            }
            
            // 相机2状态
            Rectangle {
                Layout.preferredWidth: cam2Card.implicitWidth + 16
                Layout.preferredHeight: 32
                color: cam2 && (cam2.isVideoConnected || cam2.isControlConnected) ? "#d5f4e6" : "#fadbd8"
                radius: 6
                border.color: cam2 && (cam2.isVideoConnected || cam2.isControlConnected) ? "#27ae60" : "#e74c3c"
                border.width: 2
                
                Row {
                    id: cam2Card
                    anchors.centerIn: parent
                    spacing: 6
                    
                    Text {
                        text: "📷"
                        font.pixelSize: 14
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    
                    Text {
                        text: "相机2"
                        color: "#2c3e50"
                        font.pixelSize: 12
                        font.bold: true
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    
                    Text {
                        text: cam2 && (cam2.isVideoConnected || cam2.isControlConnected) ? "在线" : "离线"
                        color: cam2 && (cam2.isVideoConnected || cam2.isControlConnected) ? "#27ae60" : "#e74c3c"
                        font.pixelSize: 12
                        font.bold: true
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
            }
            
            Item { Layout.fillWidth: true }  // 占位
            
            // 系统时间卡片
            Rectangle {
                Layout.preferredWidth: timeText.implicitWidth + 20
                Layout.preferredHeight: 32
                color: "#34495e"
                radius: 6
                border.color: "#2c3e50"
                border.width: 1
                
                RowLayout {
                    anchors.centerIn: parent
                    spacing: 6
                    
                    Text {
                        text: "🕐"
                        font.pixelSize: 12
                    }
                    
                    Text {
                        id: timeText
                        text: Qt.formatDateTime(new Date(), "hh:mm:ss")
                        color: "#ecf0f1"
                        font.pixelSize: 12
                        font.bold: true
                        
                        Timer {
                            interval: 1000
                            running: true
                            repeat: true
                            onTriggered: timeText.text = Qt.formatDateTime(new Date(), "hh:mm:ss")
                        }
                    }
                }
            }
        }
    }
    
    
    // ==================== 3. 主内容区域 - 上下布局 ====================
    ColumnLayout {
        id: mainContent
        anchors.top: statusBar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 12
        spacing: 8
        
        // 上部区域 - 双相机横向布局
        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: parent.height * 0.55
            spacing: 12
            
            // ========== 相机1区域 ==========
            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 8
                
                // 相机1视频显示区
                Rectangle {
                    id: cam1Video
                    Layout.fillWidth: true
                    Layout.preferredHeight: width * 9 / 16  // 16:9比例
                    color: "#101010"
                    border.color: "#3498db"
                    border.width: 2
                    radius: 8
                    
                    Behavior on border.color {
                        ColorAnimation { duration: 300 }
                    }
                    
                    // 视频显示
                    Image {
                        id: videoImage1
                        anchors.fill: parent
                        anchors.margins: 5
                        source: cam1 ? "image://videoframe/frame?ts=" + Date.now() : ""
                        fillMode: Image.PreserveAspectFit
                        cache: false
                        
                        Timer {
                            interval: 33  // 约30fps
                            running: cam1 && cam1.isStreaming
                            repeat: true
                            onTriggered: videoImage1.source = "image://videoframe/frame?ts=" + Date.now()
                        }
                        
                        // 相机ID标签
                        RowLayout {
                            anchors.top: parent.top
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.margins: 5
                            spacing: 8
                            
                            Rectangle {
                                width: 12
                                height: 12
                                radius: 6
                                color: cam1 && (cam1.isVideoConnected || cam1.isControlConnected) ? "#27ae60" : "#e74c3c"
                                border.width: 1
                                border.color: "#999"
                            }
                            
                            Text {
                                Layout.fillWidth: true
                                text: "📷 相机1" + (cam1 && cam1.isRecording ? " 🔴录制中" : "")
                                color: "#ffffff"
                                font.pixelSize: 12
                                font.bold: true
                            }
                        }
                        
                        // 相机参数覆盖显示
                        CameraParameterOverlay {
                            anchors.top: parent.top
                            anchors.left: parent.left
                            anchors.margins: 8
                            anchors.topMargin: 35
                            cameraViewModel: cam1
                            cameraTitle: "相机1"
                            position: "topLeft"
                            visible: cam1 !== null
                        }
                    }
                }
                
                // 相机1控制按钮区域
                CameraControlPanel {
                    id: cam1ControlPanel
                    Layout.fillWidth: true
                    Layout.preferredHeight: 60
                    visible: true
                    cameraViewModel: cam1
                    cameraId: cam1Id
                    
                    Behavior on Layout.preferredHeight {
                        NumberAnimation { duration: 300; easing.type: Easing.OutCubic }
                    }
                }
            }
            
            // ========== 相机2区域 ==========
            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 8
                
                Rectangle {
                    id: cam2Video
                    Layout.fillWidth: true
                    Layout.preferredHeight: width * 9 / 16
                    color: "#101010"
                    border.color: "#3498db"
                    border.width: 2
                    radius: 8
                    
                    Behavior on border.color {
                        ColorAnimation { duration: 300 }
                    }
                    
                    Image {
                        id: videoImage2
                        anchors.fill: parent
                        anchors.margins: 5
                        source: cam2 ? "image://videoframe2/frame?ts=" + Date.now() : ""
                        fillMode: Image.PreserveAspectFit
                        cache: false
                        
                        Timer {
                            interval: 33  // 约30fps
                            running: cam2 && cam2.isStreaming
                            repeat: true
                            onTriggered: videoImage2.source = "image://videoframe2/frame?ts=" + Date.now()
                        }
                        
                        RowLayout {
                            anchors.top: parent.top
                            anchors.right: parent.right
                            anchors.margins: 5
                            spacing: 8
                            
                            Text {
                                Layout.fillWidth: true
                                text: "📷 相机2" + (cam2 && cam2.isRecording ? " 🔴录制中" : "")
                                color: "#ffffff"
                                font.pixelSize: 12
                                font.bold: true
                                horizontalAlignment: Text.AlignRight
                            }
                            
                            Rectangle {
                                width: 12
                                height: 12
                                radius: 6
                                color: cam2 && (cam2.isVideoConnected || cam2.isControlConnected) ? "#27ae60" : "#e74c3c"
                                border.width: 1
                                border.color: "#999"
                            }
                        }
                        
                        CameraParameterOverlay {
                            anchors.top: parent.top
                            anchors.right: parent.right
                            anchors.margins: 8
                            anchors.topMargin: 35
                            cameraViewModel: cam2
                            cameraTitle: "相机2"
                            position: "topRight"
                            visible: cam2 !== null
                        }
                    }
                }
                
                // 相机2控制按钮区域
                CameraControlPanel {
                    id: cam2ControlPanel
                    Layout.fillWidth: true
                    Layout.preferredHeight: 60
                    visible: true
                    cameraViewModel: cam2
                    cameraId: cam2Id
                    
                    Behavior on Layout.preferredHeight {
                        NumberAnimation { duration: 300; easing.type: Easing.OutCubic }
                    }
                }
            }
        }
        
        // ==================== 4. 参数与手柄区 ====================
        Rectangle {
            id: paramArea
            Layout.fillWidth: true
            Layout.fillHeight: true
            color: "#f5f7fa"
            border.color: "#dcdde1"
            border.width: 1
            radius: 8
            
            // ========== 手动模式参数区域 ==========
            ColumnLayout {
                id: manualParamArea
                visible: operationViewModel && operationViewModel.controlMode === "Manual"
                anchors.fill: parent
                anchors.margins: 12
                spacing: 12
                
                RowLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: 18
                    
                    // 左手柄
                    GamepadButton {
                        id: leftGamepad
                        Layout.preferredWidth: Math.min(paramArea.height - 24, paramArea.width/4)
                        Layout.fillHeight: true
                        joystickId: operationViewModel ? operationViewModel.leftJoystickId : -1
                        useRealJoystick: true
                        
                        onButtonPressed: {
                            console.log("[手柄] 左手柄按键按下:", buttonIndex)
                            if (buttonIndex >= 0 && buttonIndex < leftButtonMappings.length) {
                                var mapping = leftButtonMappings[buttonIndex]
                                leftControlType = mapping.type
                                leftControlId = mapping.id
                                leftPanel.controlType = mapping.type
                                leftPanel.controlId = mapping.id
                                console.log("[手柄] 左手柄选中:", mapping.name)
                            }
                        }
                        onButtonReleased: {
                            console.log("[手柄] 左手柄按键释放:", buttonIndex)
                        }
                    }
                    
                    // 左侧参数显示
                    ParameterDisplayPanel {
                        id: leftPanel
                        Layout.preferredWidth: parent.width * 0.25
                        Layout.fillHeight: true
                        handSide: "L"
                        controlType: root.leftControlType
                        controlId: root.leftControlId
                        // 绑定真实数据源
                        motorViewModel: motorTestViewModel
                        cylinderViewModel: cylinderTestViewModel
                    }
                    
                    // 中间3D显示区域
                    Rectangle {
                        Layout.fillHeight: true
                        Layout.fillWidth: true
                        radius: 6
                        color: "#101010"
                        border.color: "#34495e"
                        border.width: 2
                        clip: true
                        
                        // 3D模型查看器（联动版）
                        OperationalThreeDView {
                            anchors.fill: parent
                            anchors.margins: 2
                            modelSource: "qrc:/models/MainAssembly_fixed.fbx"
                            mappingPath: "config/3d_mapping.json"
                        }
                        
                        // 控制提示
                        Text {
                            anchors.top: parent.top
                            anchors.horizontalCenter: parent.horizontalCenter
                            anchors.topMargin: 10
                            text: "3D模型 - 鼠标拖动旋转"
                            color: "#ffffff"
                            font.pixelSize: 11
                            opacity: 0.8
                        }
                    }
                    
                    // 右侧参数显示
                    ParameterDisplayPanel {
                        id: rightPanel
                        Layout.preferredWidth: parent.width * 0.25
                        Layout.fillHeight: true
                        handSide: "R"
                        controlType: root.rightControlType
                        controlId: root.rightControlId
                        // 绑定真实数据源
                        motorViewModel: motorTestViewModel
                        cylinderViewModel: cylinderTestViewModel
                    }
                    
                    // 右手柄
                    GamepadButton {
                        id: rightGamepad
                        Layout.preferredWidth: Math.min(paramArea.height - 24, paramArea.width/4)
                        Layout.fillHeight: true
                        joystickId: operationViewModel ? operationViewModel.rightJoystickId : -1
                        useRealJoystick: true
                        
                        onButtonPressed: {
                            console.log("[手柄] 右手柄按键按下:", buttonIndex)
                            if (buttonIndex >= 0 && buttonIndex < rightButtonMappings.length) {
                                var mapping = rightButtonMappings[buttonIndex]
                                rightControlType = mapping.type
                                rightControlId = mapping.id
                                rightPanel.controlType = mapping.type
                                rightPanel.controlId = mapping.id
                                console.log("[手柄] 右手柄选中:", mapping.name)
                            }
                        }
                        onButtonReleased: {
                            console.log("[手柄] 右手柄按键释放:", buttonIndex)
                        }
                    }
                }
                
                // 自动模式提示
                Text {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    visible: operationViewModel && operationViewModel.controlMode === "Auto"
                    text: "自动模式已启用：电机/油缸手动控制已锁定"
                    color: "#c0392b"
                    font.pixelSize: 12
                    font.bold: true
                }
            }
            
            // ========== 自动模式区域 ==========
            AutoControlPanel {
                id: autoControlPanel
                visible: operationViewModel && operationViewModel.controlMode === "Auto"
                anchors.fill: parent
                anchors.margins: 10
                
                // 传递AutoModeViewModel
                autoModeViewModel: typeof autoModeViewModel !== 'undefined' ? autoModeViewModel : null
                
                // 传递电机ViewModels
                motorViewModels: motorTestViewModel ? motorTestViewModel.getMotorViewModels() : []
                
                // 传递油缸ViewModels
                cylinderViewModels: cylinderTestViewModel ? cylinderTestViewModel.getCylinderViewModels() : []
            }
        }
    }
    
}
