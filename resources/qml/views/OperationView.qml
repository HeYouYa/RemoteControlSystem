import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import QtGraphicalEffects 1.15
import "../components"
import "../components/operation"

/**
 * @brief 操作界面主视图
 */
Rectangle {
    id: root
    
    // ==================== 信号定义 ====================
    signal backRequested()
    signal settingsRequested()
    
    // ==================== 权限控制属性 ====================
    // 用户角色枚举值: Operator=0, Engineer=1, Developer=2
    // 只有 Engineer(1) 和 Developer(2) 可以访问设置
    property bool canAccessSettings: rootViewModel && rootViewModel.currentUserRole >= 1
    
    // ==================== 属性定义 ====================
    // 相机 ID
    property int cam1Id: 1
    property int cam2Id: 2
    // 相机状态（从 camerasViewModel 获取）
    property var cam1State: camerasViewModel ? camerasViewModel.getCameraState(cam1Id) : ({})
    property var cam2State: camerasViewModel ? camerasViewModel.getCameraState(cam2Id) : ({})
    
    // 手柄控制属性
    property string leftControlType: ""  // "motor", "cylinder", "camera"
    property string leftControlId: ""
    property string rightControlType: ""
    property string rightControlId: ""
    
    // 手柄按键映射
    property var leftButtonMappings: []
    property var rightButtonMappings: []

    function refreshMappings() {
        if (!joysticksViewModel) return
        
        if (joysticksViewModel.leftJoystickId >= 0) {
            leftButtonMappings = joysticksViewModel.getButtonMappings(joysticksViewModel.leftJoystickId)
        } else {
            leftButtonMappings = []
        }
        if (joysticksViewModel.rightJoystickId >= 0) {
            rightButtonMappings = joysticksViewModel.getButtonMappings(joysticksViewModel.rightJoystickId)
        } else {
            rightButtonMappings = []
        }
    }

    // 手柄事件处理函数
    function handleJoystickButtonPressed(joystickId, button) {
        if (!joysticksViewModel) return
        if (operationViewModel && operationViewModel.controlMode === "Auto") {
            console.log("[手柄] 自动模式下忽略真实手柄输入", joystickId, button)
            return
        }
        
        var idx = button
        if (joystickId === joysticksViewModel.leftJoystickId) {
            if (idx >= 0 && idx < leftButtonMappings.length) {
                var m = leftButtonMappings[idx]
                leftControlType = m.type
                leftControlId = m.id
                if (leftPanel) {
                    leftPanel.controlType = m.type
                    leftPanel.controlId = m.id
                }
            }
        } else if (joystickId === joysticksViewModel.rightJoystickId) {
            if (idx >= 0 && idx < rightButtonMappings.length) {
                var r = rightButtonMappings[idx]
                rightControlType = r.type
                rightControlId = r.id
                if (rightPanel) {
                    rightPanel.controlType = r.type
                    rightPanel.controlId = r.id
                }
            }
        }
    }

    // 连接 joysticksViewModel
    Connections {
        target: joysticksViewModel
        enabled: joysticksViewModel !== null && (!operationViewModel || operationViewModel.controlMode !== "Auto")
        
        function onButtonPressed(joystickId, button) {
            root.handleJoystickButtonPressed(joystickId, button)
        }
        function onJoystickStatesChanged() { root.refreshMappings() }
        function onConnectedCountChanged() { root.refreshMappings() }
        function onJoystickAssignmentsChanged() { root.refreshMappings() }
    }
    
    // 连接 camerasViewModel 更新相机状态
    Connections {
        target: camerasViewModel
        enabled: camerasViewModel !== null
        function onCameraStatesChanged() {
            cam1State = camerasViewModel.getCameraState(cam1Id)
            cam2State = camerasViewModel.getCameraState(cam2Id)
        }
        function onCameraStateChanged(cameraId) {
            if (cameraId === cam1Id) cam1State = camerasViewModel.getCameraState(cam1Id)
            if (cameraId === cam2Id) cam2State = camerasViewModel.getCameraState(cam2Id)
        }
    }
    
    // ==================== 生命周期 ====================
    Component.onCompleted: {
        console.log("[OperationView] 初始化")
        if (operationViewModel) {
            operationViewModel.initialize()
            root.refreshMappings()
        }
        
        // 启用手动模式控制（ManualModeViewModel 处理手柄→设备控制）
        if (manualModeViewModel) {
            manualModeViewModel.enable()
            console.log("[OperationView] ManualModeViewModel 已启用")
        }
        
        if (joysticksViewModel) {
            console.log("[OperationView] 绑定 joysticksViewModel 到 GamepadButton")
            if (leftGamepad) {
                leftGamepad.bindToJoystickViewModel(joysticksViewModel)
                console.log("[OperationView] 左手柄已绑定")
            }
            if (rightGamepad) {
                rightGamepad.bindToJoystickViewModel(joysticksViewModel)
                console.log("[OperationView] 右手柄已绑定")
            }
        } else {
            console.log("[OperationView] ⚠️ joysticksViewModel 未定义")
        }
    }
    
    Component.onDestruction: {
        console.log("[OperationView] 清理资源")
        // 注意：在销毁时 ViewModel 可能已经被设置为 null，需要安全检查
        try {
            if (typeof operationViewModel !== 'undefined' && operationViewModel !== null) {
                operationViewModel.cleanup()
            }
            // 禁用手动模式控制
            if (typeof manualModeViewModel !== 'undefined' && manualModeViewModel !== null) {
                manualModeViewModel.disable()
                console.log("[OperationView] ManualModeViewModel 已禁用")
            }
        } catch (e) {
            console.log("[OperationView] 清理时发生异常:", e)
        }
    }
    
    // 监听控制模式变化，启用/禁用手动模式和自动模式
    Connections {
        target: operationViewModel
        enabled: operationViewModel !== null
        function onControlModeChanged() {
            if (operationViewModel.controlMode === "Manual") {
                // 切换到手动模式
                if (autoModeViewModel) {
                    autoModeViewModel.disable()
                }
                if (manualModeViewModel) {
                    manualModeViewModel.enable()
                }
            } else {
                // 切换到自动模式
                if (manualModeViewModel) {
                    manualModeViewModel.disable()
                }
                if (autoModeViewModel) {
                    autoModeViewModel.enable()
                    console.log("[OperationView] AutoModeViewModel 已启用")
                }
            }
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
            
            // 模式切换防抖动定时器
            Timer {
                id: modeSwitchDebounce
                interval: 500  // 500ms 防抖动
                running: false
                repeat: false
            }
            
            Button {
                text: operationViewModel && operationViewModel.controlMode === "Auto"
                      ? "切换到手动模式"
                      : "切换到自动模式"
                flat: true
                enabled: !modeSwitchDebounce.running  // 防抖动期间禁用按钮
                onClicked: {
                    if (operationViewModel && !modeSwitchDebounce.running) {
                        modeSwitchDebounce.start()  // 启动防抖动
                        var enableAuto = !(operationViewModel.controlMode === "Auto")
                        operationViewModel.setControlModeAuto(enableAuto)
                        console.log(enableAuto ? "切换到自动模式" : "切换到手动模式")
                    }
                }
                contentItem: Text {
                    text: parent.text
                    color: parent.enabled ? "white" : "#888"
                    font.bold: true
                }
                ToolTip.visible: hovered
                ToolTip.text: operationViewModel && operationViewModel.controlMode === "Auto"
                              ? "当前为自动模式，点击切回手动模式"
                              : "当前为手动模式，点击切换为自动模式"
            }
            
            Button {
                Layout.rightMargin: 15
                text: "⚙️ 设置"
                flat: true
                visible: root.canAccessSettings
                onClicked: {
                    console.log("[OperationView] 打开设置界面")
                    root.settingsRequested()
                }
                contentItem: Text {
                    text: parent.text
                    color: "white"
                    font.bold: true
                }
                ToolTip.visible: hovered
                ToolTip.text: "打开参数设置界面"
            }
        }
    }
    
    // ==================== 2. 状态栏 ====================
    Rectangle {
        id: statusBar
        anchors.top: titleBar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        height: 46
        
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
            anchors.margins: 6
            spacing: 15
            
            // 模式指示器
            Rectangle {
                Layout.preferredWidth: modeRow.implicitWidth + 25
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
                        font.pixelSize: 14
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
            
            // 串口状态卡片 - 使用 CommunicationStatusViewModel
            Rectangle {
                Layout.preferredWidth: serialCard.implicitWidth + 16
                Layout.preferredHeight: 32
                color: communicationStatusViewModel && communicationStatusViewModel.serialConnected ? "#d5f4e6" : "#fadbd8"
                radius: 6
                border.color: communicationStatusViewModel && communicationStatusViewModel.serialConnected ? "#27ae60" : "#e74c3c"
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
                        font.pixelSize: 14
                        font.bold: true
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    
                    Text {
                        text: communicationStatusViewModel ? communicationStatusViewModel.serialStatus : "未连接"
                        color: communicationStatusViewModel && communicationStatusViewModel.serialConnected ? "#27ae60" : "#e74c3c"
                        font.pixelSize: 14
                        font.bold: true
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
            }
            
            // UDP 状态卡片 - 使用 CommunicationStatusViewModel
            Rectangle {
                Layout.preferredWidth: udpCard.implicitWidth + 16
                Layout.preferredHeight: 32
                color: communicationStatusViewModel && communicationStatusViewModel.udpConnected ? "#d5f4e6" : "#fadbd8"
                radius: 6
                border.color: communicationStatusViewModel && communicationStatusViewModel.udpConnected ? "#27ae60" : "#e74c3c"
                border.width: 2
                
                Row {
                    id: udpCard
                    anchors.centerIn: parent
                    spacing: 6
                    
                    Text {
                        text: "📡"
                        font.pixelSize: 14
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    
                    Text {
                        text: "UDP"
                        color: "#2c3e50"
                        font.pixelSize: 14
                        font.bold: true
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    
                    Text {
                        text: communicationStatusViewModel ? communicationStatusViewModel.udpStatus : "未连接"
                        color: communicationStatusViewModel && communicationStatusViewModel.udpConnected ? "#27ae60" : "#e74c3c"
                        font.pixelSize: 14
                        font.bold: true
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
            }
            
            // 左手柄状态 - 使用 DeviceStatusViewModel
            Rectangle {
                Layout.preferredWidth: leftJoyCard.implicitWidth + 16
                Layout.preferredHeight: 32
                color: deviceStatusViewModel && deviceStatusViewModel.leftJoystickConnected ? "#d5f4e6" : "#fadbd8"
                radius: 6
                border.color: deviceStatusViewModel && deviceStatusViewModel.leftJoystickConnected ? "#27ae60" : "#e74c3c"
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
                        font.pixelSize: 14
                        font.bold: true
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    
                    Text {
                        text: deviceStatusViewModel && deviceStatusViewModel.leftJoystickConnected ? "在线" : "离线"
                        color: deviceStatusViewModel && deviceStatusViewModel.leftJoystickConnected ? "#27ae60" : "#e74c3c"
                        font.pixelSize: 14
                        font.bold: true
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
            }
            
            // 右手柄状态 - 使用 DeviceStatusViewModel
            Rectangle {
                Layout.preferredWidth: rightJoyCard.implicitWidth + 16
                Layout.preferredHeight: 32
                color: deviceStatusViewModel && deviceStatusViewModel.rightJoystickConnected ? "#d5f4e6" : "#fadbd8"
                radius: 6
                border.color: deviceStatusViewModel && deviceStatusViewModel.rightJoystickConnected ? "#27ae60" : "#e74c3c"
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
                        font.pixelSize: 14
                        font.bold: true
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    
                    Text {
                        text: deviceStatusViewModel && deviceStatusViewModel.rightJoystickConnected ? "在线" : "离线"
                        color: deviceStatusViewModel && deviceStatusViewModel.rightJoystickConnected ? "#27ae60" : "#e74c3c"
                        font.pixelSize: 14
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

            // 电机连接数 - 使用 DeviceStatusViewModel
            Rectangle {
                Layout.preferredWidth: motorCard.implicitWidth + 16
                Layout.preferredHeight: 32
                color: deviceStatusViewModel && deviceStatusViewModel.connectedMotorCount > 0 ? "#d5f4e6" : "#fadbd8"
                radius: 6
                border.color: deviceStatusViewModel && deviceStatusViewModel.connectedMotorCount > 0 ? "#27ae60" : "#e74c3c"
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
                        font.pixelSize: 14
                        font.bold: true
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    
                    Text {
                        text: deviceStatusViewModel ? deviceStatusViewModel.connectedMotorCount + "/6" : "0/6"
                        color: deviceStatusViewModel && deviceStatusViewModel.connectedMotorCount > 0 ? "#27ae60" : "#e74c3c"
                        font.pixelSize: 14
                        font.bold: true
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
            }
            
            // 油缸连接数 - 使用 DeviceStatusViewModel
            Rectangle {
                Layout.preferredWidth: cylinderCard.implicitWidth + 16
                Layout.preferredHeight: 32
                color: deviceStatusViewModel && deviceStatusViewModel.connectedCylinderCount > 0 ? "#d5f4e6" : "#fadbd8"
                radius: 6
                border.color: deviceStatusViewModel && deviceStatusViewModel.connectedCylinderCount > 0 ? "#27ae60" : "#e74c3c"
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
                        font.pixelSize: 14
                        font.bold: true
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    
                    Text {
                        text: deviceStatusViewModel ? deviceStatusViewModel.connectedCylinderCount + "/6" : "0/6"
                        color: deviceStatusViewModel && deviceStatusViewModel.connectedCylinderCount > 0 ? "#27ae60" : "#e74c3c"
                        font.pixelSize: 14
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
            
            // 相机1状态 - 使用 DeviceStatusViewModel
            Rectangle {
                Layout.preferredWidth: cam1Card.implicitWidth + 16
                Layout.preferredHeight: 32
                color: deviceStatusViewModel && deviceStatusViewModel.camera1Connected ? "#d5f4e6" : "#fadbd8"
                radius: 6
                border.color: deviceStatusViewModel && deviceStatusViewModel.camera1Connected ? "#27ae60" : "#e74c3c"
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
                        font.pixelSize: 14
                        font.bold: true
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    
                    Text {
                        text: deviceStatusViewModel && deviceStatusViewModel.camera1Connected ? "在线" : "离线"
                        color: deviceStatusViewModel && deviceStatusViewModel.camera1Connected ? "#27ae60" : "#e74c3c"
                        font.pixelSize: 14
                        font.bold: true
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
            }
            
            // 相机2状态 - 使用 DeviceStatusViewModel
            Rectangle {
                Layout.preferredWidth: cam2Card.implicitWidth + 16
                Layout.preferredHeight: 32
                color: deviceStatusViewModel && deviceStatusViewModel.camera2Connected ? "#d5f4e6" : "#fadbd8"
                radius: 6
                border.color: deviceStatusViewModel && deviceStatusViewModel.camera2Connected ? "#27ae60" : "#e74c3c"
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
                        font.pixelSize: 14
                        font.bold: true
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    
                    Text {
                        text: deviceStatusViewModel && deviceStatusViewModel.camera2Connected ? "在线" : "离线"
                        color: deviceStatusViewModel && deviceStatusViewModel.camera2Connected ? "#27ae60" : "#e74c3c"
                        font.pixelSize: 14
                        font.bold: true
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
            }
            
            Item { Layout.fillWidth: true }  // 占位
            
            // 系统时间卡片
            Rectangle {
                Layout.preferredWidth: timeText.implicitWidth + 40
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
                        font.pixelSize: 14
                    }
                    
                    Text {
                        id: timeText
                        text: Qt.formatDateTime(new Date(), "hh:mm:ss")
                        color: "#ecf0f1"
                        font.pixelSize: 14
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
        anchors.margins: 10
        spacing: 8
        
        // 上部区域 - 双相机横向布局
        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 420  // 固定高度避免递归布局
            Layout.minimumHeight: 300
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
                    border.color: (deviceStatusViewModel && deviceStatusViewModel.camera1Connected) ? "#3498db" : "#e74c3c"
                    border.width: (deviceStatusViewModel && deviceStatusViewModel.camera1Connected) ? 2 : 3
                    radius: 8
                    
                    Behavior on border.color {
                        ColorAnimation { duration: 300 }
                    }
                    
                    // 视频显示 - 使用 CamerasViewModel 的 ImageProvider
                    Image {
                        id: videoImage1
                        anchors.fill: parent
                        anchors.margins: 5
                        source: camerasViewModel ? "image://camera1/frame?ts=" + Date.now() : ""
                        fillMode: Image.PreserveAspectFit
                        cache: false
                        
                        Timer {
                            interval: 33  // 约30fps
                            running: cam1State.isStreaming || false
                            repeat: true
                            onTriggered: videoImage1.source = "image://camera1/frame?ts=" + Date.now()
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
                                color: deviceStatusViewModel && deviceStatusViewModel.camera1Connected ? "#27ae60" : "#e74c3c"
                                border.width: 1
                                border.color: "#999"
                            }
                            
                            Text {
                                Layout.fillWidth: true
                                text: "📷 相机1" + (cam1State.isRecording ? " 🔴录制中" : "")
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
                            camerasVM: camerasViewModel
                            cameraId: cam1Id
                            cameraTitle: "相机1"
                            position: "topLeft"
                            visible: camerasViewModel !== null
                        }
                        
                        // AI跟踪视频覆盖层（框选、跟踪框、状态栏）
                        // Requirements: 1.1, 1.2, 1.3, 1.4, 1.5, 1.6, 2.1, 2.2, 2.3, 2.4, 3.1, 3.2, 3.3, 3.4
                        CameraVideoOverlay {
                            id: cam1VideoOverlay
                            anchors.fill: parent
                            camerasVM: camerasViewModel
                            cameraId: cam1Id
                            // 视频尺寸（用于坐标转换）
                            videoWidth: 1920
                            videoHeight: 1080
                        }
                        
                        // 离线状态覆盖层
                        Rectangle {
                            anchors.fill: parent
                            visible: deviceStatusViewModel && !deviceStatusViewModel.camera1Connected
                            color: "#80000000"  // 半透明黑色遮罩
                            radius: 4
                            
                            Column {
                                anchors.centerIn: parent
                                spacing: 10
                                
                                // 闪烁的警告图标
                                Text {
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    text: "⚠"
                                    font.pixelSize: 48
                                    color: "#e74c3c"
                                    
                                    SequentialAnimation on opacity {
                                        loops: Animation.Infinite
                                        NumberAnimation { to: 0.3; duration: 600 }
                                        NumberAnimation { to: 1.0; duration: 600 }
                                    }
                                }
                                
                                Text {
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    text: "相机1 离线"
                                    font.pixelSize: 18
                                    font.bold: true
                                    color: "#e74c3c"
                                }
                                
                                Text {
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    text: "请检查相机连接"
                                    font.pixelSize: 12
                                    color: "#bdc3c7"
                                }
                            }
                        }
                    }
                }
                
                // 相机1控制按钮区域
                CameraControlPanel {
                    id: cam1ControlPanel
                    Layout.fillWidth: true
                    Layout.preferredHeight: 60
                    visible: true
                    camerasVM: camerasViewModel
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
                    border.color: (deviceStatusViewModel && deviceStatusViewModel.camera2Connected) ? "#3498db" : "#e74c3c"
                    border.width: (deviceStatusViewModel && deviceStatusViewModel.camera2Connected) ? 2 : 3
                    radius: 8
                    
                    Behavior on border.color {
                        ColorAnimation { duration: 300 }
                    }
                    
                    // 视频显示 - 使用 CamerasViewModel 的 ImageProvider
                    Image {
                        id: videoImage2
                        anchors.fill: parent
                        anchors.margins: 5
                        source: camerasViewModel ? "image://camera2/frame?ts=" + Date.now() : ""
                        fillMode: Image.PreserveAspectFit
                        cache: false
                        
                        Timer {
                            interval: 33  // 约30fps
                            running: cam2State.isStreaming || false
                            repeat: true
                            onTriggered: videoImage2.source = "image://camera2/frame?ts=" + Date.now()
                        }
                        
                        // 相机ID标签（左上角，和相机1一样）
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
                                color: deviceStatusViewModel && deviceStatusViewModel.camera2Connected ? "#27ae60" : "#e74c3c"
                                border.width: 1
                                border.color: "#999"
                            }
                            
                            Text {
                                Layout.fillWidth: true
                                text: "📷 相机2" + (cam2State.isRecording ? " 🔴录制中" : "")
                                color: "#ffffff"
                                font.pixelSize: 12
                                font.bold: true
                            }
                        }
                        
                        // 相机参数覆盖显示（左上角，和相机1一样）
                        CameraParameterOverlay {
                            anchors.top: parent.top
                            anchors.left: parent.left
                            anchors.margins: 8
                            anchors.topMargin: 35
                            camerasVM: camerasViewModel
                            cameraId: cam2Id
                            cameraTitle: "相机2"
                            position: "topLeft"
                            visible: camerasViewModel !== null
                        }
                        
                        // AI跟踪视频覆盖层（框选、跟踪框、状态栏）
                        // Requirements: 1.1, 1.2, 1.3, 1.4, 1.5, 1.6, 2.1, 2.2, 2.3, 2.4, 3.1, 3.2, 3.3, 3.4
                        CameraVideoOverlay {
                            id: cam2VideoOverlay
                            anchors.fill: parent
                            camerasVM: camerasViewModel
                            cameraId: cam2Id
                            // 视频尺寸（用于坐标转换）
                            videoWidth: 1920
                            videoHeight: 1080
                        }
                        
                        // 离线状态覆盖层
                        Rectangle {
                            anchors.fill: parent
                            visible: deviceStatusViewModel && !deviceStatusViewModel.camera2Connected
                            color: "#80000000"  // 半透明黑色遮罩
                            radius: 4
                            
                            Column {
                                anchors.centerIn: parent
                                spacing: 10
                                
                                // 闪烁的警告图标
                                Text {
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    text: "⚠"
                                    font.pixelSize: 48
                                    color: "#e74c3c"
                                    
                                    SequentialAnimation on opacity {
                                        loops: Animation.Infinite
                                        NumberAnimation { to: 0.3; duration: 600 }
                                        NumberAnimation { to: 1.0; duration: 600 }
                                    }
                                }
                                
                                Text {
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    text: "相机2 离线"
                                    font.pixelSize: 18
                                    font.bold: true
                                    color: "#e74c3c"
                                }
                                
                                Text {
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    text: "请检查相机连接"
                                    font.pixelSize: 12
                                    color: "#bdc3c7"
                                }
                            }
                        }
                    }
                }
                
                // 相机2控制按钮区域
                CameraControlPanel {
                    id: cam2ControlPanel
                    Layout.fillWidth: true
                    Layout.preferredHeight: 60
                    visible: true
                    camerasVM: camerasViewModel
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
                    
                    // 左手柄 - 宽度绑定自身高度形成正方形
                    GamepadButton {
                        id: leftGamepad
                        Layout.preferredWidth: height  // 绑定自身高度，接近面板高度
                        Layout.fillHeight: true
                        joystickId: joysticksViewModel ? joysticksViewModel.leftJoystickId : -1
                        useRealJoystick: true
                        
                        onButtonPressed: {
                            if (buttonIndex >= 0 && buttonIndex < leftButtonMappings.length) {
                                var mapping = leftButtonMappings[buttonIndex]
                                leftControlType = mapping.type
                                leftControlId = mapping.id
                                leftPanel.controlType = mapping.type
                                leftPanel.controlId = mapping.id
                            }
                        }
                    }
                    
                    // 左侧参数显示
                    ParameterDisplayPanel {
                        id: leftPanel
                        Layout.fillWidth: true  // 填充剩余空间
                        Layout.minimumWidth: 150
                        Layout.fillHeight: true
                        handSide: "L"
                        controlType: root.leftControlType
                        controlId: root.leftControlId
                        motorsVM: motorsViewModel
                        cylindersVM: cylindersViewModel
                    }
                    
                    // 中间3D显示区域 - 仅在手动模式下显示
                    Rectangle {
                        id: threeDContainer
                        Layout.fillHeight: true
                        Layout.preferredWidth: 300  // 适中宽度
                        Layout.minimumWidth: 250
                        radius: 6
                        color: "#101010"
                        border.color: "#34495e"
                        border.width: 2
                        clip: true
                        
                        // 只在手动模式下显示 3D 视图
                        visible: operationViewModel && operationViewModel.controlMode === "Manual"
                        
                        // 使用 Loader 按需加载 3D 视图
                        // 自动模式时完全卸载，避免 Scene3D 后台渲染消耗资源
                        Loader {
                            id: threeDViewLoader
                            anchors.fill: parent
                            anchors.margins: 2
                            // 只在手动模式且容器可见时激活
                            active: threeDContainer.visible
                            asynchronous: true
                            
                            sourceComponent: OperationalThreeDView {
                                modelSource: "qrc:/models/MainAssembly_fixed.fbx"
                                mappingPath: "config/3d_mapping.json"
                            }
                            
                            onActiveChanged: {
                                if (active) {
                                    console.log("[OperationView] 3D视图已加载（手动模式）")
                                } else {
                                    console.log("[OperationView] 3D视图已卸载（切换到自动模式）")
                                }
                            }
                        }
                        
                        // 加载中提示
                        Text {
                            anchors.centerIn: parent
                            text: "3D视图加载中..."
                            color: "#666"
                            font.pixelSize: 14
                            visible: threeDViewLoader.status === Loader.Loading
                        }
                        
                        // 控制提示
                        Text {
                            anchors.top: parent.top
                            anchors.horizontalCenter: parent.horizontalCenter
                            anchors.topMargin: 10
                            text: "3D模型 - 拖动旋转 / 双指缩放"
                            color: "#ffffff"
                            font.pixelSize: 11
                            opacity: 0.8
                            visible: threeDViewLoader.status === Loader.Ready
                        }
                    }
                    
                    // 右侧参数显示
                    ParameterDisplayPanel {
                        id: rightPanel
                        Layout.fillWidth: true  // 填充剩余空间
                        Layout.minimumWidth: 150
                        Layout.fillHeight: true
                        handSide: "R"
                        controlType: root.rightControlType
                        controlId: root.rightControlId
                        motorsVM: motorsViewModel
                        cylindersVM: cylindersViewModel
                    }
                    
                    // 右手柄 - 宽度绑定自身高度形成正方形
                    GamepadButton {
                        id: rightGamepad
                        Layout.preferredWidth: height  // 绑定自身高度，接近面板高度
                        Layout.fillHeight: true
                        joystickId: joysticksViewModel ? joysticksViewModel.rightJoystickId : -1
                        useRealJoystick: true
                        
                        onButtonPressed: {
                            if (buttonIndex >= 0 && buttonIndex < rightButtonMappings.length) {
                                var mapping = rightButtonMappings[buttonIndex]
                                rightControlType = mapping.type
                                rightControlId = mapping.id
                                rightPanel.controlType = mapping.type
                                rightPanel.controlId = mapping.id
                            }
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
            Loader {
                id: autoControlPanelLoader
                active: operationViewModel && operationViewModel.controlMode === "Auto"
                visible: active
                anchors.fill: parent
                anchors.margins: 10
                asynchronous: true  // 异步加载避免阻塞 UI
                
                sourceComponent: AutoControlPanel {
                    id: autoControlPanelInstance
                }
            }
        }
    }
    
}
