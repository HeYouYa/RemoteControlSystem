import QtQuick 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12
import QtGraphicalEffects 1.12

Rectangle {
    id: loginView
    color: "#f5f5f5"
    
    // 绑定LoginViewModel
    property var viewModel: loginViewModel
    
    // 信号定义
    signal loginSuccess(string username)
    
    // 监听ViewModel的登录状态
    Connections {
        target: loginViewModel
        
        function onLoginSucceeded() {
            console.log("QML: 收到loginSucceeded信号，用户名:", loginViewModel ? loginViewModel.currentUsername : "null")
            console.log("QML: 发出loginSuccess信号")
            loginSuccess(loginViewModel ? loginViewModel.currentUsername : "")
        }
        
        function onLoginFailed(error) {
            console.log("QML: 收到loginFailed信号，错误:", error)
            showMessage(error, true)
        }
        
        function onErrorMessageChanged() {
            if (viewModel && viewModel.errorMessage !== "") {
                showMessage(viewModel.errorMessage, true)
            }
        }
    }
    
    // 组件加载时检查自动登录
    Component.onCompleted: {
        console.log("LoginView: Component.onCompleted, viewModel:", viewModel)
        console.log("LoginView: loginViewModel:", loginViewModel)
        console.log("LoginView: Connections target:", loginViewModel)
        if (viewModel && viewModel.checkAutoLogin()) {
            console.log("自动登录成功")
            loginSuccess(viewModel.currentUsername)
        }
    }
    
    // 背景渐变
    gradient: Gradient {
        GradientStop { position: 0.0; color: "#e3f2fd" }
        GradientStop { position: 1.0; color: "#bbdefb" }
    }
    
    // 主要内容区域
    Rectangle {
        id: loginPanel
        width: 400
        height: 700
        anchors.centerIn: parent
        color: "white"
        radius: 10
        border.color: "#e0e0e0"
        border.width: 1
        
        // 阴影效果
        layer.enabled: true
        layer.effect: DropShadow {
            transparentBorder: true
            horizontalOffset: 0
            verticalOffset: 4
            radius: 8.0
            samples: 17
            color: "#40000000"
        }
        
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 40
            spacing: 20
            
            // 标题区域
            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: 100
                
                Column {
                    anchors.centerIn: parent
                    spacing: 10
                    
                    Image {
                        id: logoImage
                        width: 64
                        height: 64
                        anchors.horizontalCenter: parent.horizontalCenter
                        source: "qrc:/images/logo.png"
                        fillMode: Image.PreserveAspectFit
                        
                        // 如果没有logo图片，显示默认图标
                        Rectangle {
                            anchors.fill: parent
                            color: "#2196f3"
                            radius: 32
                            visible: logoImage.status !== Image.Ready
                            
                            Text {
                                anchors.centerIn: parent
                                text: "RCS"
                                color: "white"
                                font.pixelSize: 20
                                font.bold: true
                            }
                        }
                    }
                    
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: "远程控制系统 V2"
                        font.pixelSize: 24
                        font.bold: true
                        color: "#333333"
                    }
                    
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: "四分裂间隔棒安装机器人"
                        font.pixelSize: 14
                        color: "#666666"
                    }
                }
            }
            
            // 登录表单
            GroupBox {
                Layout.fillWidth: true
                title: "用户登录"
                
                ColumnLayout {
                    anchors.fill: parent
                    spacing: 15
                    
                    // 用户名输入
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 5
                        
                        Label {
                            text: "用户名:"
                            font.pixelSize: 14
                        }
                        
                        TextField {
                            id: usernameField
                            Layout.fillWidth: true
                            placeholderText: "请输入用户名"
                            text: ""
                            selectByMouse: true
                            enabled: !viewModel || !viewModel.isLoggingIn
                            
                            Keys.onReturnPressed: passwordField.forceActiveFocus()
                        }
                    }
                    
                    // 密码输入
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 5
                        
                        Label {
                            text: "密码:"
                            font.pixelSize: 14
                        }
                        
                        TextField {
                            id: passwordField
                            Layout.fillWidth: true
                            placeholderText: "请输入密码"
                            text: ""
                            echoMode: TextInput.Password
                            selectByMouse: true
                            enabled: !viewModel || !viewModel.isLoggingIn
                            
                            Keys.onReturnPressed: loginButton.clicked()
                        }
                    }
                    
                    // 记住我选项
                    CheckBox {
                        id: rememberCheckBox
                        text: "记住我"
                        checked: viewModel ? viewModel.rememberMe : false
                        enabled: !viewModel || !viewModel.isLoggingIn
                        
                        onCheckedChanged: {
                            if (viewModel) {
                                viewModel.rememberMe = checked
                            }
                        }
                    }
                }
            }
            
            // 登录按钮
            Button {
                id: loginButton
                Layout.fillWidth: true
                Layout.preferredHeight: 45
                text: viewModel && viewModel.isLoggingIn ? "登录中..." : "登录"
                font.pixelSize: 16
                font.bold: true
                enabled: !viewModel || !viewModel.isLoggingIn
                
                background: Rectangle {
                    color: loginButton.enabled ? (loginButton.pressed ? "#1976d2" : "#2196f3") : "#cccccc"
                    radius: 5
                    border.color: loginButton.enabled ? "#1976d2" : "#999999"
                    border.width: 1
                }
                
                contentItem: Text {
                    text: loginButton.text
                    font: loginButton.font
                    color: "white"
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
                
                onClicked: {
                    if (validateInput()) {
                        performLogin()
                    }
                }
            }
            
            // 底部信息
            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true
                
                Column {
                    anchors.bottom: parent.bottom
                    anchors.horizontalCenter: parent.horizontalCenter
                    spacing: 5
                    
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: "版本: 2.0.0"
                        font.pixelSize: 12
                        color: "#999999"
                    }
                    
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: "© 2024 RCS Development Team"
                        font.pixelSize: 10
                        color: "#cccccc"
                    }
                }
            }
        }
    }
    
    // 加载指示器
    BusyIndicator {
        id: loadingIndicator
        anchors.centerIn: parent
        visible: viewModel && viewModel.isLoggingIn
        running: visible
    }
    
    // 消息提示
    Rectangle {
        id: messageBox
        width: parent.width * 0.8
        height: 60
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.topMargin: 50
        color: messageIsError ? "#f44336" : "#4caf50"
        radius: 5
        visible: false
        
        property bool messageIsError: true
        
        Text {
            id: messageText
            anchors.centerIn: parent
            anchors.margins: 10
            width: parent.width - 20
            color: "white"
            font.pixelSize: 14
            wrapMode: Text.WordWrap
            horizontalAlignment: Text.AlignHCenter
        }
        
        Timer {
            id: messageTimer
            interval: 3000
            onTriggered: messageBox.visible = false
        }
    }
    
    // 验证输入
    function validateInput() {
        if (usernameField.text.trim() === "") {
            showMessage("请输入用户名")
            usernameField.forceActiveFocus()
            return false
        }
        
        if (passwordField.text.trim() === "") {
            showMessage("请输入密码")
            passwordField.forceActiveFocus()
            return false
        }
        
        return true
    }
    
    // 执行登录
    function performLogin() {
        if (!viewModel) {
            showMessage("系统未初始化", true)
            return
        }
        
        // 调用ViewModel的login方法
        viewModel.login(usernameField.text, passwordField.text)
    }
    
    // 显示消息
    function showMessage(message, isError) {
        messageText.text = message
        messageBox.messageIsError = isError !== undefined ? isError : true
        messageBox.visible = true
        messageTimer.start()
    }
}
