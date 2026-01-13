import QtQuick 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12
import QtQuick.Window 2.12
import QtQuick.VirtualKeyboard 2.15
import QtQuick.VirtualKeyboard.Settings 2.15
import "qrc:/qml/views"
import "qrc:/qml/views/developer"
import "qrc:/qml/views/settings"
import "components/main"

ApplicationWindow {
    id: mainWindow
    
    // 窗口属性
    title: appName + " - " + appVersion
    
    // 虚拟键盘设置：只支持英文和中文，默认小写
    Component.onCompleted: {
        VirtualKeyboardSettings.activeLocales = ["en_US", "zh_CN"]
        VirtualKeyboardSettings.locale = "en_US"
    }
    width: 1920
    height: 1080
    minimumWidth: 1024
    minimumHeight: 768
    visible: true
    
    // ========== MVVM 架构：绑定 RootViewModel ==========
    
    // ✅ 正确的做法：View 只与 ViewModel 交互
    property var viewModel: typeof rootViewModel !== 'undefined' ? rootViewModel : null
    
    // 监听 RootViewModel 的 currentView 变化
    Connections {
        target: viewModel
        enabled: viewModel !== null
        
        function onCurrentViewChanged() {
            var newView = viewModel.currentView
            console.log("[main.qml] 当前视图已更改为:", newView)
            
            // 根据 ViewModel 的状态切换视图
            if (newView === "login") {
                // 返回登录界面
                if (stackView.depth > 1) {
                    stackView.pop(null)
                }
            } else if (newView === "operation") {
                // 进入操作员界面
                stackView.push(operationView)
            } else if (newView === "engineer") {
                // 进入工程师界面（配置模式 - 参数设置界面）
                stackView.push(settingsView)
            } else if (newView === "developer") {
                // 进入开发者界面
                stackView.push(developerView)
            } else if (newView === "admin") {
                // 进入管理员界面（暂时使用开发者界面）
                stackView.push(developerView)
            } else {
                console.warn("[main.qml] 未知视图:", newView)
            }
        }
    }
    
    // 主要内容区域
    StackView {
        id: stackView
        anchors.fill: parent
        
        // 初始页面
        initialItem: loginView
        
        // 页面切换动画
        pushEnter: Transition {
            PropertyAnimation {
                property: "opacity"
                from: 0
                to: 1
                duration: 300
            }
        }
        
        pushExit: Transition {
            PropertyAnimation {
                property: "opacity"
                from: 1
                to: 0
                duration: 300
            }
        }
        
        popEnter: Transition {
            PropertyAnimation {
                property: "opacity"
                from: 0
                to: 1
                duration: 300
            }
        }
        
        popExit: Transition {
            PropertyAnimation {
                property: "opacity"
                from: 1
                to: 0
                duration: 300
            }
        }
    }
    
    // 登录视图
    Component {
        id: loginView
        LoginView {
            onLoginSuccess: {
                console.log("[main.qml] LoginView 登录成功信号已收到")
                // 注意：实际的界面切换由 ApplicationBootstrap 通过 roleViewModelsReady 信号处理
                // LoginView 只负责显示登录界面和处理登录逻辑
            }
        }
    }
    
    // 操作员界面
    Component {
        id: operationView
        OperationView {
            onBackRequested: {
                if (loginViewModel) {
                    loginViewModel.logout()
                }
            }
            onSettingsRequested: {
                stackView.push(settingsView)
            }
        }
    }
    
    // 开发人员界面
    Component {
        id: developerView
        DeveloperView {
            onLogoutRequested: {
                if (loginViewModel) {
                    loginViewModel.logout()
                }
            }
            onSettingsRequested: {
                stackView.push(settingsView)
            }
            onThreeDViewRequested: {
                stackView.push(threeDView)
            }
            onSerialTestRequested: {
                stackView.push(serialTestView)
            }
            onMotorTestRequested: {
                stackView.push(motorTestView)
            }
            onDeviceConfigTestRequested: {
                stackView.push(deviceConfigTestView)
            }
            onUserManagementRequested: {
                stackView.push(userManagementView)
            }
            onLogViewerRequested: {
                stackView.push(logViewerComponent)
            }
            
            onJoystickTestRequested: {
                stackView.push(joystickTestComponent)
            }
            onUdpTestRequested: {
                stackView.push(udpTestComponent)
            }
            onCylinderTestRequested: {
                stackView.push(cylinderTestComponent)
            }
            onCameraTestRequested: {
                stackView.push(cameraTestComponent)
            }
            onSystemStateRequested: {
                stackView.push(systemStateComponent)
            }
        }
    }
    
    // 设置视图
    Component {
        id: settingsView
        SettingsPage {
            onBackRequested: {
                // 如果是工程师角色，返回意味着登出
                if (viewModel && viewModel.currentUserRole === 1) {
                    // 工程师角色，执行登出
                    if (loginViewModel) {
                        loginViewModel.logout()
                    }
                } else {
                    // 其他角色，返回上一页
                    stackView.pop()
                }
            }
        }
    }
    
    // 3D视图
    Component {
        id: threeDView
        ThreeDView {
            onBackRequested: {
                stackView.pop()
            }
        }
    }
    
    // 串口测试视图
    Component {
        id: serialTestView
        SerialTestView {
            onBackRequested: {
                stackView.pop()
            }
        }
    }
    
    // 电机测试视图
    Component {
        id: motorTestView
        MotorTestView {
            onBackRequested: {
                stackView.pop()
            }
        }
    }
    
    // 设备配置测试视图
    Component {
        id: deviceConfigTestView
        DeviceConfigTestView {
            onBackRequested: {
                stackView.pop()
            }
        }
    }
    
    // 用户管理视图
    Component {
        id: userManagementView
        UserManagementView {
            onBackRequested: {
                stackView.pop()
            }
        }
    }
    
    // 日志查看器
    Component {
        id: logViewerComponent
        LogViewer {
            onBackRequested: {
                stackView.pop()
            }
        }
    }
    
    // 手柄测试
    Component {
        id: joystickTestComponent
        JoystickTestView {
            onBackRequested: {
                stackView.pop()
            }
        }
    }

    // UDP 测试
    Component {
        id: udpTestComponent
        UdpTestView {
            onBackRequested: stackView.pop()
        }
    }

    // 油缸测试
    Component {
        id: cylinderTestComponent
        CylinderTestView {
            onBackRequested: stackView.pop()
        }
    }
    
    // 相机测试
    Component {
        id: cameraTestComponent
        CameraTestView {
            onBackRequested: stackView.pop()
        }
    }

    // 系统状态
    Component {
        id: systemStateComponent
        SystemStateView {
            onBackRequested: stackView.pop()
        }
    }
    
    // 状态栏
    footer: Rectangle {
        height: 30
        color: "#f0f0f0"
        border.color: "#d0d0d0"
        border.width: 1
        
        RowLayout {
            anchors.fill: parent
            anchors.margins: 5
            
            Text {
                text: viewModel && viewModel.isLoggedIn ? "用户: " + viewModel.currentUsername : "未登录"
                font.pixelSize: 12
                color: "#333333"
            }
            
            Item { Layout.fillWidth: true }
            
            Text {
                text: Qt.formatDateTime(new Date(), "yyyy-MM-dd hh:mm:ss")
                font.pixelSize: 12
                color: "#666666"
                
                Timer {
                    interval: 1000
                    running: true
                    repeat: true
                    onTriggered: parent.text = Qt.formatDateTime(new Date(), "yyyy-MM-dd hh:mm:ss")
                }
            }
        }
    }
    
    // 窗口关闭确认
    onClosing: {
        if (viewModel && viewModel.isLoggedIn) {
            close.accepted = false
            confirmDialog.open()
        }
    }
    
    // 确认对话框
    Dialog {
        id: confirmDialog
        title: "确认退出"
        modal: true
        anchors.centerIn: parent
        
        Label {
            text: "确定要退出远程控制系统吗？"
        }
        
        standardButtons: Dialog.Yes | Dialog.No
        
        onAccepted: {
            Qt.quit()
        }
    }
    
    // ==================== 全局通知Dialog ====================
    NotificationDialog {
        id: globalNotificationDialog
    }
    
    // 监听ErrorManager的errorOccurred信号（QML友好）
    Connections {
        target: errorManager
        // 只在用户已登录时显示错误通知，避免登出时显示设备断开等错误
        enabled: typeof errorManager !== 'undefined' && viewModel && viewModel.isLoggedIn
        
        function onErrorOccurred(errorData) {
            console.log("[GlobalNotification] 收到错误报告:", errorData.message)
            
            // 从QVariantMap中提取错误信息
            var code = errorData.errorCode || ""
            var level = errorData.errorLevel || ""
            var message = errorData.message || "未知错误"
            var context = errorData.context || ""
            
            // 根据错误级别显示不同类型的通知
            if (level === "Fatal") {
                globalNotificationDialog.showFatalError(code, level, message, context)
            } else if (level === "Critical") {
                globalNotificationDialog.showCriticalError(code, level, message, context)
            } else if (level === "Warning") {
                globalNotificationDialog.showWarning(message, message, context)
            } else {
                globalNotificationDialog.showError(code, level, message, context)
            }
        }
    }
    
    // ==================== Qt 虚拟键盘 ====================
    // 当 TextField/TextInput 获得焦点时自动弹出，失去焦点时自动隐藏
    
    InputPanel {
        id: virtualKeyboard
        z: 1000
        width: mainWindow.width * 0.65
        anchors.horizontalCenter: parent.horizontalCenter
        y: active ? mainWindow.height - height : mainWindow.height
        
        transform: Scale {
            origin.x: virtualKeyboard.width / 2
            origin.y: virtualKeyboard.height
            xScale: 0.65
            yScale: 0.65
        }
        
        Behavior on y {
            NumberAnimation {
                duration: 200
                easing.type: Easing.InOutQuad
            }
        }
    }
    
    // 点击键盘外部区域时隐藏键盘
    MouseArea {
        id: keyboardDismissArea
        anchors.fill: parent
        visible: virtualKeyboard.active
        z: 999
        propagateComposedEvents: true
        onPressed: function(mouse) {
            // 隐藏键盘，但让事件继续传递给下面的控件
            Qt.inputMethod.hide()
            mouse.accepted = false
        }
    }
}
