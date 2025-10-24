import QtQuick 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12
import QtGraphicalEffects 1.12

Rectangle {
    id: loginView
    color: "#f5f5f5"
    
    // 信号定义
    signal loginSuccess(string username)
    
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
                            text: "admin"  // 默认用户名
                            selectByMouse: true
                            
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
                            text: "123456"  // 默认密码
                            echoMode: TextInput.Password
                            selectByMouse: true
                            
                            Keys.onReturnPressed: loginButton.clicked()
                        }
                    }
                    
                    // 角色选择
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 5
                        
                        Label {
                            text: "用户角色:"
                            font.pixelSize: 14
                        }
                        
                        ComboBox {
                            id: roleComboBox
                            Layout.fillWidth: true
                            model: ["管理员", "工程师", "操作人员"]
                            currentIndex: 0
                        }
                    }
                    
                    // 记住密码选项
                    CheckBox {
                        id: rememberCheckBox
                        text: "记住密码"
                        checked: true
                    }
                }
            }
            
            // 登录按钮
            Button {
                id: loginButton
                Layout.fillWidth: true
                Layout.preferredHeight: 45
                text: "登录"
                font.pixelSize: 16
                font.bold: true
                
                background: Rectangle {
                    color: loginButton.pressed ? "#1976d2" : "#2196f3"
                    radius: 5
                    border.color: "#1976d2"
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
        visible: false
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
        color: "#f44336"
        radius: 5
        visible: false
        
        Text {
            id: messageText
            anchors.centerIn: parent
            color: "white"
            font.pixelSize: 14
            wrapMode: Text.WordWrap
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
        loadingIndicator.visible = true
        loginButton.enabled = false
        
        // 模拟登录过程
        loginTimer.start()
    }
    
    // 显示消息
    function showMessage(message) {
        messageText.text = message
        messageBox.visible = true
        messageTimer.start()
    }
    
    // 登录定时器（模拟异步登录）
    Timer {
        id: loginTimer
        interval: 1500
        onTriggered: {
            loadingIndicator.visible = false
            loginButton.enabled = true
            
            // 简单的登录验证
            if (usernameField.text === "admin" && passwordField.text === "123456") {
                loginSuccess(usernameField.text)
            } else {
                showMessage("用户名或密码错误")
            }
        }
    }
}
