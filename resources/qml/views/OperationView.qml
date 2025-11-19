import QtQuick 2.15
import QtQuick.Window 2.15
import QtQuick.Layouts 1.15
import QtQuick.Controls 2.15
import QtQml 2.15
import "../components/operation"

Rectangle {
    id: root
    anchors.fill: parent

    signal backRequested()

    // 相机引用（直接使用已注册的CameraTestViewModel）
    property var cam1: cameraTestViewModel
    property var cam2: cameraTestViewModel2

    // 手柄引用（从JoystickViewModel获取）
    property var leftJoystick: null
    property var rightJoystick: null
    
    // ==================== 模式控制 ====================
    property bool manualMode: true
    property bool autoMode: false
    
    // ==================== 控制对象选择 ====================
    property string leftControlType: ""
    property string leftControlId: ""
    property string rightControlType: ""
    property string rightControlId: ""
    
    // ==================== 工具函数 ====================
    function extractNumericId(controlId) {
        if (!controlId) return 0
        var match = controlId.match(/\d+/)
        return match ? parseInt(match[0]) : 0
    }
    
    // 手柄按键映射（基于JoystickService的配置）
    property var leftButtonMappings: [
        { type: "motor", id: "motor1", name: "电机1" },
        { type: "motor", id: "motor2", name: "电机2" },
        { type: "motor", id: "motor3", name: "电机3" },
        { type: "motor", id: "motor4", name: "电机4" },
        { type: "motor", id: "motor5", name: "电机5" },
        { type: "motor", id: "motor6", name: "电机6" }
    ]
    
    property var rightButtonMappings: [
        { type: "cylinder", id: "cylinder1", name: "油缸1" },
        { type: "cylinder", id: "cylinder2", name: "油缸2" },
        { type: "cylinder", id: "cylinder3", name: "油缸3" },
        { type: "cylinder", id: "cylinder4", name: "油缸4" },
        { type: "cylinder", id: "cylinder5", name: "油缸5" },
        { type: "cylinder", id: "cylinder6", name: "油缸6" }
    ]
    
    // 处理左手柄按键
    function handleLeftButtonPressed(buttonIndex) {
        console.log("[OperationView] 左手柄按键按下:", buttonIndex)
        if (buttonIndex >= 0 && buttonIndex < leftButtonMappings.length) {
            var mapping = leftButtonMappings[buttonIndex]
            leftControlType = mapping.type
            leftControlId = mapping.id
            console.log("[OperationView] 左手柄选中:", mapping.name)
        }
    }
    
    function handleLeftButtonReleased(buttonIndex) {
        // 保持选中状态
    }
    
    // 处理右手柄按键
    function handleRightButtonPressed(buttonIndex) {
        console.log("[OperationView] 右手柄按键按下:", buttonIndex)
        if (buttonIndex >= 0 && buttonIndex < rightButtonMappings.length) {
            var mapping = rightButtonMappings[buttonIndex]
            rightControlType = mapping.type
            rightControlId = mapping.id
            console.log("[OperationView] 右手柄选中:", mapping.name)
        }
    }
    
    function handleRightButtonReleased(buttonIndex) {
        // 保持选中状态
    }
    
    // ==================== 模式切换函数 ====================
    
    /**
     * @brief 切换手动/自动模式
     */
    function toggleMode() {
        // 检查自动模式是否有动作正在执行
        if (autoControlPanel && autoControlPanel.currentActionStep > 0) {
            console.log("自动模式执行中，无法切换模式")
            return
        }
        
        if (root.manualMode) {
            // 切换到自动模式
            root.manualMode = false
            root.autoMode = true
            console.log("切换到自动模式")
        } else {
            // 切换到手动模式
            root.autoMode = false
            root.manualMode = true
            console.log("切换到手动模式")
        }
    }
    
    // ==================== 手柄分配更新函数 ====================
    
    // 更新手柄分配
    function updateJoystickAssignments() {
        if (!joystickViewModel) {
            leftJoystick = null
            rightJoystick = null
            return
        }
        
        var joysticks = joystickViewModel.joysticks
        if (!joysticks || joysticks.length === 0) {
            leftJoystick = null
            rightJoystick = null
            return
        }
        
        // 收集已连接的手柄
        var connectedJoysticks = []
        for (var i = 0; i < joysticks.length; i++) {
            if (joysticks[i].connected) {
                connectedJoysticks.push(joysticks[i])
            }
        }
        
        // 分配左右手柄
        leftJoystick = connectedJoysticks.length > 0 ? connectedJoysticks[0] : null
        rightJoystick = connectedJoysticks.length > 1 ? connectedJoysticks[1] : null
        
        console.log("[OperationView] 手柄分配: 左=", leftJoystick ? leftJoystick.id : "无",
                    ", 右=", rightJoystick ? rightJoystick.id : "无")
    }

    // 监听手柄变化
    Connections {
        target: joystickViewModel
        function onJoysticksChanged() {
            updateJoystickAssignments()
        }
        function onConnectedCountChanged() {
            updateJoystickAssignments()
        }
    }

    Component.onCompleted: {
        // 初始化手柄分配
        updateJoystickAssignments()
        
        // 初始化OperationViewModel
        if (operationViewModel) {
            operationViewModel.initialize()
        }
    }
    
    Component.onDestruction: {
        // 清理OperationViewModel
        if (operationViewModel) {
            operationViewModel.cleanup()
        }
    }

    // 1. 标题栏区域
    Rectangle {
        id: titleBar
        width: parent.width
        height: 50
        color: "#2c3e50"

        RowLayout {
            anchors.fill: parent
            spacing: 15

            Button {
                Layout.leftMargin: 15
                text: "← 返回"
                flat: true
                onClicked: {
                    // 尝试进行资源与绑定清理
                    try {
                        if (cam1) {
                            if (cam1.isRecording) cam1.stopRecording()
                            cam1.pausePlayer(true)
                        }
                        if (cam2) {
                            if (cam2.isRecording) cam2.stopRecording()
                            cam2.pausePlayer(true)
                        }
                        if (leftGamepad) leftGamepad.bindToJoystickViewModel(null)
                        if (rightGamepad) rightGamepad.bindToJoystickViewModel(null)
                    } catch (e) {
                        console.log("返回前清理异常:", e)
                    }

                    // 发出返回请求，由上层路由处理页面切换
                    root.backRequested()

                    // 若页面由 StackView 承载，尝试回退（可选）
                    try {
                        if (typeof StackView !== 'undefined') {
                            var view = StackView.view
                            if (view && view.depth > 1) view.pop()
                        }
                    } catch (e2) {}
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
                text: root.manualMode ? "手动操作界面" : "自动操作界面"
                font.bold: true
                font.pixelSize: 24
                color: "white"
            }

            Item { Layout.preferredWidth: 150 }  // 占位，保持标题居中
        }
    }

    // 2. 状态栏区域
    Rectangle {
        id: statusBar
        anchors.top: titleBar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: 0
        height: 40
        color: "#34495e"
        border.color: "#2c3e50"
        border.width: 1
        
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 15
            anchors.rightMargin: 15
            spacing: 15
            
            // 左侧：设备连接状态
            RowLayout {
                spacing: 20
                
                // 左手柄状态
                RowLayout {
                    spacing: 5
                    Rectangle {
                        width: 10
                        height: 10
                        radius: 5
                        color: leftJoystick ? "#27ae60" : "#e74c3c"
                    }
                    Text {
                        text: "左手柄"
                        color: leftJoystick ? "#27ae60" : "#e74c3c"
                        font.pixelSize: 13
                        font.bold: true
                    }
                }
                
                // 右手柄状态
                RowLayout {
                    spacing: 5
                    Rectangle {
                        width: 10
                        height: 10
                        radius: 5
                        color: rightJoystick ? "#27ae60" : "#e74c3c"
                    }
                    Text {
                        text: "右手柄"
                        color: rightJoystick ? "#27ae60" : "#e74c3c"
                        font.pixelSize: 13
                        font.bold: true
                    }
                }
                
                // 电机连接状态
                RowLayout {
                    spacing: 5
                    Rectangle {
                        width: 10
                        height: 10
                        radius: 5
                        color: motorTestViewModel && motorTestViewModel.connectedMotorCount > 0 ? "#27ae60" : "#e74c3c"
                    }
                    Text {
                        text: {
                            var count = motorTestViewModel ? motorTestViewModel.connectedMotorCount : 0
                            return "电机 (" + count + "/6)"
                        }
                        color: motorTestViewModel && motorTestViewModel.connectedMotorCount > 0 ? "#27ae60" : "#e74c3c"
                        font.pixelSize: 13
                        font.bold: true
                    }
                }
                
                // 油缸连接状态
                RowLayout {
                    spacing: 5
                    Rectangle {
                        width: 10
                        height: 10
                        radius: 5
                        color: cylinderTestViewModel && cylinderTestViewModel.connectedCylinderCount > 0 ? "#27ae60" : "#e74c3c"
                    }
                    Text {
                        text: {
                            var count = cylinderTestViewModel ? cylinderTestViewModel.connectedCylinderCount : 0
                            return "油缸 (" + count + "/6)"
                        }
                        color: cylinderTestViewModel && cylinderTestViewModel.connectedCylinderCount > 0 ? "#27ae60" : "#e74c3c"
                        font.pixelSize: 13
                        font.bold: true
                    }
                }
                
                // 相机1状态
                RowLayout {
                    spacing: 5
                    Rectangle {
                        width: 10
                        height: 10
                        radius: 5
                        color: {
                            if (!cam1) return "#e74c3c"
                            if (cam1.isVideoConnected && cam1.isControlConnected) return "#27ae60"
                            if (cam1.isVideoConnected || cam1.isControlConnected) return "#f39c12"
                            return "#e74c3c"
                        }
                    }
                    Text {
                        text: "相机1"
                        color: {
                            if (!cam1) return "#e74c3c"
                            if (cam1.isVideoConnected && cam1.isControlConnected) return "#27ae60"
                            if (cam1.isVideoConnected || cam1.isControlConnected) return "#f39c12"
                            return "#e74c3c"
                        }
                        font.pixelSize: 13
                        font.bold: true
                    }
                }
                
                // 相机2状态
                RowLayout {
                    spacing: 5
                    Rectangle {
                        width: 10
                        height: 10
                        radius: 5
                        color: {
                            if (!cam2) return "#e74c3c"
                            if (cam2.isVideoConnected && cam2.isControlConnected) return "#27ae60"
                            if (cam2.isVideoConnected || cam2.isControlConnected) return "#f39c12"
                            return "#e74c3c"
                        }
                    }
                    Text {
                        text: "相机2"
                        color: {
                            if (!cam2) return "#e74c3c"
                            if (cam2.isVideoConnected && cam2.isControlConnected) return "#27ae60"
                            if (cam2.isVideoConnected || cam2.isControlConnected) return "#f39c12"
                            return "#e74c3c"
                        }
                        font.pixelSize: 13
                        font.bold: true
                    }
                }
                
                // 串口状态
                RowLayout {
                    spacing: 5
                    Rectangle {
                        width: 10
                        height: 10
                        radius: 5
                        color: serialTestViewModel && serialTestViewModel.isConnected ? "#27ae60" : "#e74c3c"
                    }
                    Text {
                        text: "串口"
                        color: serialTestViewModel && serialTestViewModel.isConnected ? "#27ae60" : "#e74c3c"
                        font.pixelSize: 13
                        font.bold: true
                    }
                }
            }
            
            // 弹簧：将模式切换按钮推到最右边
            Item {
                Layout.fillWidth: true
            }
            
            // 右侧：模式切换按钮
            Rectangle {
                Layout.preferredWidth: 120
                height: 30
                color: root.manualMode ? "#27ae60" : "#e67e22"
                radius: 4
                border.color: root.manualMode ? "#229954" : "#d68910"
                border.width: 1
                
                Behavior on color {
                    ColorAnimation { duration: 300 }
                }
                
                Text {
                    anchors.centerIn: parent
                    text: root.manualMode ? "🎮 手动模式" : "🤖 自动模式"
                    color: "#ffffff"
                    font.pixelSize: 13
                    font.bold: true
                }
                
                MouseArea {
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.toggleMode()
                }
            }
        }
    }

    // 3. 主内容区域 - 上下布局
    ColumnLayout {
        id: mainContent
        anchors.top: statusBar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: 12
        spacing: 8

        // ==================== 相机显示区域 ====================
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 12
            
            // 相机1区域（显示+控制）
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
                    
                    // 视频显示
                    Image {
                        id: videoImage
                        anchors.fill: parent
                        anchors.margins: 5
                        source: {
                            if (cam1 && cam1.frameUrl) {
                                return cam1.frameUrl;
                            }
                            return "";
                        }
                        fillMode: Image.PreserveAspectFit

                        // 相机ID标签
                        RowLayout {
                            anchors.top: parent.top
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.margins: 5
                            spacing: 8
                            
                            Text {
                                Layout.fillWidth: true
                                text: {
                                    if (!cam1) return "无相机"
                                    var baseText = "📷 相机" + cam1.selectedCameraId
                                    if (cam1.isRecording) {
                                        baseText += " 🔴录制中"
                                    }
                                    return baseText
                                }
                                color: "#ffffff"
                                font.pixelSize: 12
                                font.bold: true
                            }
                            
                            Rectangle {
                                width: 12
                                height: 12
                                radius: 6
                                color: {
                                    if (!cam1) return "#bdc3c7"
                                    if (cam1.controlConnected && cam1.videoConnected) return "#27ae60"
                                    if (cam1.controlConnected || cam1.videoConnected) return "#f39c12"
                                    return "#e74c3c"
                                }
                                border.width: 1
                                border.color: "#999"
                            }
                        }
                        
                        // 相机1参数覆盖显示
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
                
                // 相机1控制面板（使用V2组件）
                CameraControlPanel {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 60
                    cameraViewModel: cam1
                    cameraId: 1
                }
            }
            
            // 相机2区域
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
                    
                    Image {
                        id: videoImage2
                        anchors.fill: parent
                        anchors.margins: 5
                        source: {
                            if (cam2 && cam2.frameUrl) {
                                return cam2.frameUrl;
                            }
                            return "";
                        }
                        fillMode: Image.PreserveAspectFit

                        // 相机ID标签（右上角，对称布局）
                        RowLayout {
                            anchors.top: parent.top
                            anchors.right: parent.right
                            anchors.margins: 5
                            spacing: 8
                            
                            Rectangle {
                                width: 12
                                height: 12
                                radius: 6
                                color: {
                                    if (!cam2) return "#bdc3c7"
                                    if (cam2.isVideoConnected && cam2.isControlConnected) return "#27ae60"
                                    if (cam2.isVideoConnected || cam2.isControlConnected) return "#f39c12"
                                    return "#e74c3c"
                                }
                                border.width: 1
                                border.color: "#999"
                            }
                            
                            Text {
                                text: {
                                    if (!cam2) return "无相机"
                                    var baseText = "📷 相机" + cam2.selectedCameraId
                                    if (cam2.isRecording) {
                                        baseText += " 🔴录制中"
                                    }
                                    return baseText
                                }
                                color: "#ffffff"
                                font.pixelSize: 12
                                font.bold: true
                                horizontalAlignment: Text.AlignRight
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
                
                // 相机2控制面板（使用V2组件）
                CameraControlPanel {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 60
                    cameraViewModel: cam2
                    cameraId: 2
                }
            }
        }
    }

    // 4. 参数与手柄区
    Rectangle {
        id: paramArea
        anchors.top: mainContent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 12
        color: "#f5f7fa"
        border.color: "#dcdde1"
        border.width: 1
        radius: 8
        
        RowLayout {
            anchors.fill: parent
            anchors.margins: 12
            spacing: 18
            
            // 左手柄 - 只在手动模式下显示
            GamepadButton {
                id: leftGamepad
                Layout.preferredWidth: Math.min(paramArea.height, paramArea.width/5)
                Layout.fillHeight: true
                visible: root.manualMode
                enabled: root.manualMode
                
                // 绑定到JoystickViewModel
                joystickViewModel: joystickViewModel
                joystickId: leftJoystick ? leftJoystick.id : -1
                useRealJoystick: leftJoystick !== null
                
                onButtonPressed: root.handleLeftButtonPressed(buttonIndex)
                onButtonReleased: root.handleLeftButtonReleased(buttonIndex)
            }

            // 左手柄参数面板 - 手动模式下显示
            ParameterDisplayPanel {
                id: leftParamPanel
                Layout.fillHeight: true
                Layout.fillWidth: true
                visible: root.manualMode
                
                handSide: "L"
                controlType: root.leftControlType
                controlId: root.leftControlId
                // 直接使用单例ViewModel，组件内部根据controlId获取对应设备状态
                motorViewModel: root.leftControlType === "motor" ? motorTestViewModel : null
                cylinderViewModel: root.leftControlType === "cylinder" ? cylinderTestViewModel : null
                
                // 监听controlId变化，更新ViewModel的选中设备
                Connections {
                    target: root
                    function onLeftControlIdChanged() {
                        if (root.leftControlType === "motor" && leftParamPanel.motorViewModel) {
                            leftParamPanel.motorViewModel.setSelectedMotorId(extractNumericId(root.leftControlId))
                        } else if (root.leftControlType === "cylinder" && leftParamPanel.cylinderViewModel) {
                            leftParamPanel.cylinderViewModel.setSelectedCylinderId(extractNumericId(root.leftControlId))
                        }
                    }
                }
                
                Component.onCompleted: {
                    // 初始化时设置选中的设备ID
                    if (root.leftControlType === "motor" && motorViewModel) {
                        motorViewModel.setSelectedMotorId(extractNumericId(root.leftControlId))
                    } else if (root.leftControlType === "cylinder" && cylinderViewModel) {
                        cylinderViewModel.setSelectedCylinderId(extractNumericId(root.leftControlId))
                    }
                }
            }
            
            // 中间3D视图 - 只在手动模式下显示
            Rectangle {
                Layout.fillHeight: true
                Layout.preferredWidth: Math.min(paramArea.height, paramArea.width/4)
                color: "#101010"
                border.color: "#34495e"
                border.width: 2
                radius: 6
                clip: true
                visible: root.manualMode
                
                OperationalThreeDView {
                    anchors.fill: parent
                }
            }
            
            // 右手柄参数面板 - 手动模式下显示
            ParameterDisplayPanel {
                id: rightParamPanel
                Layout.fillHeight: true
                Layout.fillWidth: true
                visible: root.manualMode
                
                handSide: "R"
                controlType: root.rightControlType
                controlId: root.rightControlId
                // 直接使用单例ViewModel，组件内部根据controlId获取对应设备状态
                motorViewModel: root.rightControlType === "motor" ? motorTestViewModel : null
                cylinderViewModel: root.rightControlType === "cylinder" ? cylinderTestViewModel : null
                
                // 监听controlId变化，更新ViewModel的选中设备
                Connections {
                    target: root
                    function onRightControlIdChanged() {
                        if (root.rightControlType === "motor" && rightParamPanel.motorViewModel) {
                            rightParamPanel.motorViewModel.setSelectedMotorId(extractNumericId(root.rightControlId))
                        } else if (root.rightControlType === "cylinder" && rightParamPanel.cylinderViewModel) {
                            rightParamPanel.cylinderViewModel.setSelectedCylinderId(extractNumericId(root.rightControlId))
                        }
                    }
                }
                
                Component.onCompleted: {
                    // 初始化时设置选中的设备ID
                    if (root.rightControlType === "motor" && motorViewModel) {
                        motorViewModel.setSelectedMotorId(extractNumericId(root.rightControlId))
                    } else if (root.rightControlType === "cylinder" && cylinderViewModel) {
                        cylinderViewModel.setSelectedCylinderId(extractNumericId(root.rightControlId))
                    }
                }
            }
            
            // 自动控制面板 - 自动模式下占据整个区域
            AutoControlPanel {
                id: autoControlPanel
                Layout.fillHeight: true
                Layout.fillWidth: true
                visible: root.autoMode
                
                // 绑定数据源（传递单例ViewModel）
                motorViewModel: motorTestViewModel
                cylinderViewModel: cylinderTestViewModel
                
                Behavior on opacity {
                    NumberAnimation { duration: 300; easing.type: Easing.OutCubic }
                }
                opacity: visible ? 1.0 : 0.0
            }
            
            // 右手柄 - 只在手动模式下显示
            GamepadButton {
                id: rightGamepad
                Layout.preferredWidth: Math.min(paramArea.height, paramArea.width/5)
                Layout.fillHeight: true
                visible: root.manualMode
                enabled: root.manualMode
                
                // 绑定到JoystickViewModel
                joystickViewModel: joystickViewModel
                joystickId: rightJoystick ? rightJoystick.id : -1
                useRealJoystick: rightJoystick !== null
                
                onButtonPressed: root.handleRightButtonPressed(buttonIndex)
                onButtonReleased: root.handleRightButtonReleased(buttonIndex)
            }
        }
    }
}
