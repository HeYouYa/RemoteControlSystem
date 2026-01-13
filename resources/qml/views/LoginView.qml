import QtQuick 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12
import QtGraphicalEffects 1.12

Rectangle {
    id: loginView
    color: "#f5f5f5"
    
    // 绑定LoginViewModel
    property var viewModel: loginViewModel
    
    // 信号定义 - 注意：登录成功后由ApplicationBootstrap处理角色跳转
    // LoginView不再需要知道用户名和角色
    signal loginSuccess()
    
    // 监听ViewModel的登录状态
    Connections {
        target: viewModel
        
        function onLoginSucceeded() {
            console.log("[LoginView] 登录成功信号已收到")
            // 发出简化的登录成功信号
            loginSuccess()
        }
        
        function onLoginFailed(error) {
            console.log("[LoginView] 登录失败:", error)
            showMessage(error, true)
        }
        
        function onErrorMessageChanged() {
            if (viewModel && viewModel.errorMessage !== "") {
                showMessage(viewModel.errorMessage, true)
            }
        }
    }
    
    // 组件加载时初始化ViewModel并加载保存的用户名
    Component.onCompleted: {
        console.log("[LoginView] 组件加载完成")
        if (viewModel) {
            // 初始化ViewModel
            viewModel.initialize()
            
            // 如果有保存的用户名，自动填充
            if (viewModel.savedUsername !== "") {
                usernameField.text = viewModel.savedUsername
                console.log("[LoginView] 已加载保存的用户名:", viewModel.savedUsername)
            }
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
        height: 750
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
                            // 禁用自动大写和自动补全
                            inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
                            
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
                            echoMode: showPasswordCheckBox.checked ? TextInput.Normal : TextInput.Password
                            selectByMouse: true
                            enabled: !viewModel || !viewModel.isLoggingIn
                            // 禁用自动大写和自动补全
                            inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
                            
                            Keys.onReturnPressed: loginButton.clicked()
                        }
                    }
                    
                    // 权限选择
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 5
                        
                        Label {
                            text: "登录模式:"
                            font.pixelSize: 14
                        }
                        
                        ComboBox {
                            id: roleComboBox
                            Layout.fillWidth: true
                            model: ["操作人员", "工程师", "开发人员"]
                            currentIndex: 0
                            enabled: !viewModel || !viewModel.isLoggingIn
                            
                            // 角色说明提示
                            ToolTip.visible: hovered
                            ToolTip.delay: 500
                            ToolTip.text: {
                                switch (currentIndex) {
                                    case 0: return "操作模式：设备实时控制，手柄操作"
                                    case 1: return "配置模式：参数设置，日志查看"
                                    case 2: return "开发模式：系统管理，调试工具"
                                    default: return ""
                                }
                            }
                        }
                    }
                    
                    // 选项区域
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 15
                        
                        // 显示密码选项
                        CheckBox {
                            id: showPasswordCheckBox
                            text: "显示密码"
                            checked: false
                            enabled: !viewModel || !viewModel.isLoggingIn
                        }
                        
                        Item {
                            Layout.fillWidth: true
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
            
            // 错误提示区域（放在登录按钮和版本号之间）
            Rectangle {
                id: errorMessageBox
                Layout.fillWidth: true
                Layout.preferredHeight: 60
                color: "#ffebee"
                radius: 5
                border.color: "#f44336"
                border.width: 1
                visible: false
                
                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 10
                    spacing: 10
                    
                    Text {
                        text: "✖"
                        color: "#f44336"
                        font.pixelSize: 16
                        font.bold: true
                    }
                    
                    Text {
                        id: errorMessageText
                        Layout.fillWidth: true
                        color: "#d32f2f"
                        font.pixelSize: 13
                        wrapMode: Text.WordWrap
                        verticalAlignment: Text.AlignVCenter
                    }
                }
                
                Timer {
                    id: errorMessageTimer
                    interval: 5000
                    onTriggered: errorMessageBox.visible = false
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
        
        // 清除之前的错误提示
        errorMessageBox.visible = false
        
        // 调用ViewModel的login方法，传递用户名、密码和选择的角色
        viewModel.login(usernameField.text, passwordField.text, roleComboBox.currentIndex)
        
        // 延迟检查登录结果（给ViewModel时间处理）
        Qt.callLater(function() {
            if (viewModel && viewModel.errorMessage !== "") {
                showMessage(viewModel.errorMessage, true)
            }
        })
    }
    
    // 显示消息（错误提示）
    function showMessage(message, isError) {
        if (isError === undefined || isError === true) {
            // 显示错误消息在登录面板内
            errorMessageText.text = message
            errorMessageBox.visible = true
            errorMessageTimer.restart()
        }
    }
}
