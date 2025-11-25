import QtQuick 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12
import QtQuick.Window 2.12
import "qrc:/qml/views"
import "qrc:/qml/views/developer"
import "components/main"

ApplicationWindow {
    id: mainWindow
    
    // 窗口属性
    title: appName + " - " + appVersion
    width: 1920
    height: 1080
    minimumWidth: 1024
    minimumHeight: 768
    visible: true
    
    // 应用程序状态
    property bool isLoggedIn: false
    property string currentUser: ""
    property string currentView: "login"
    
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
                mainWindow.isLoggedIn = true
                mainWindow.currentUser = username
                
                // 基于用户角色进行导航
                console.log("用户登录成功，角色:", role)
                
                if (role === "operator" || role === "engineer") {
                    // 操作员和工程师进入操作界面
                    console.log("导航到操作员界面")
                    stackView.push(operationView)
                } else if (role === "developer") {
                    // 开发人员进入开发者界面
                    console.log("导航到开发者界面")
                    stackView.push(developerView)
                } else {
                    // 未知角色默认进入操作界面（安全考虑）
                    console.warn("未知用户角色:", role, "- 默认进入操作界面")
                    stackView.push(operationView)
                }
            }
        }
    }
    
    // 操作员界面
    Component {
        id: operationView
        OperationView {
            onBackRequested: {
                mainWindow.isLoggedIn = false
                mainWindow.currentUser = ""
                stackView.pop()
            }
        }
    }
    
    // 开发人员界面
    Component {
        id: developerView
        DeveloperView {
            onLogoutRequested: {
                mainWindow.isLoggedIn = false
                mainWindow.currentUser = ""
                stackView.pop()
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
        SettingsView {
            onBackRequested: {
                stackView.pop()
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
                text: isLoggedIn ? "用户: " + currentUser : "未登录"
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
        if (isLoggedIn) {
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
        enabled: typeof errorManager !== 'undefined'
        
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
}
