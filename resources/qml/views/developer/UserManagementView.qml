import QtQuick 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12
import QtQuick.Dialogs 1.3
import Qt.labs.platform 1.0

Rectangle {
    id: root
    color: "#f5f5f5"
    
    property var viewModel: userManagementViewModel
    
    // 信号定义
    signal backRequested()
    
    Component.onCompleted: {
        if (viewModel) {
            viewModel.loadUsers()
        }
    }
    
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 20
        
        // 标题栏
        Rectangle {
            Layout.fillWidth: true
            height: 60
            color: "#2196F3"
            radius: 8
            
            RowLayout {
                anchors.fill: parent
                anchors.margins: 15
                
                Text {
                    text: "用户管理"
                    font.pixelSize: 24
                    font.bold: true
                    color: "white"
                }
                
                Item { Layout.fillWidth: true }
                
                Button {
                    text: "返回"
                    background: Rectangle {
                        color: parent.pressed ? "#757575" : "#9E9E9E"
                        radius: 4
                    }
                    onClicked: {
                        root.backRequested()
                    }
                }
                
                Button {
                    text: "刷新"
                    background: Rectangle {
                        color: parent.pressed ? "#1976D2" : "#42A5F5"
                        radius: 4
                    }
                    onClicked: {
                        if (viewModel) {
                            viewModel.loadUsers()
                        }
                    }
                }
                
                Button {
                    text: "添加用户"
                    background: Rectangle {
                        color: parent.pressed ? "#388E3C" : "#4CAF50"
                        radius: 4
                    }
                    onClicked: {
                        addUserDialog.open()
                    }
                }
            }
        }
        
        // 搜索和筛选栏
        Rectangle {
            Layout.fillWidth: true
            height: 80
            color: "white"
            radius: 8
            border.color: "#e0e0e0"
            border.width: 1
            
            RowLayout {
                anchors.fill: parent
                anchors.margins: 15
                spacing: 15
                
                Text {
                    text: "搜索:"
                    font.pixelSize: 14
                }
                
                TextField {
                    id: searchField
                    Layout.fillWidth: true
                    placeholderText: "输入用户名或姓名进行搜索..."
                    onTextChanged: {
                        if (viewModel) {
                            viewModel.setSearchText(text)
                        }
                    }
                }
                
                Text {
                    text: "角色筛选:"
                    font.pixelSize: 14
                }
                
                ComboBox {
                    id: roleFilter
                    model: ["全部", "操作人员", "工程师", "开发人员"]
                    onCurrentTextChanged: {
                        if (viewModel) {
                            viewModel.setRoleFilter(currentText)
                        }
                    }
                }
                
                Text {
                    text: "状态筛选:"
                    font.pixelSize: 14
                }
                
                ComboBox {
                    id: statusFilter
                    model: ["全部", "活跃", "禁用"]
                    onCurrentTextChanged: {
                        if (viewModel) {
                            viewModel.setStatusFilter(currentText)
                        }
                    }
                }
            }
        }
        
        // 用户列表
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            color: "white"
            radius: 8
            border.color: "#e0e0e0"
            border.width: 1
            
            ScrollView {
                anchors.fill: parent
                anchors.margins: 10
                
                ListView {
                    id: userListView
                    model: viewModel ? viewModel.filteredUsers : null
                    spacing: 5
                    
                    delegate: Rectangle {
                        width: userListView.width
                        height: 80
                        color: index % 2 === 0 ? "#fafafa" : "white"
                        radius: 4
                        border.color: "#e0e0e0"
                        border.width: 1
                        
                        RowLayout {
                            anchors.fill: parent
                            anchors.margins: 15
                            spacing: 15
                            
                            // 用户头像
                            Rectangle {
                                width: 50
                                height: 50
                                radius: 25
                                color: getRoleColor(model.role)
                                
                                Text {
                                    anchors.centerIn: parent
                                    text: getRoleInitial(model.role)
                                    font.pixelSize: 18
                                    font.bold: true
                                    color: "white"
                                }
                            }
                            
                            // 用户信息
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 5
                                
                                Text {
                                    text: model.username
                                    font.pixelSize: 16
                                    font.bold: true
                                }
                                
                                Text {
                                    text: model.displayName || "未设置姓名"
                                    font.pixelSize: 14
                                    color: "#666"
                                }
                                
                                RowLayout {
                                    spacing: 10
                                    
                                    Text {
                                        text: "角色: " + getRoleText(model.role)
                                        font.pixelSize: 12
                                        color: "#666"
                                    }
                                    
                                    Text {
                                        text: "状态: " + (model.isActive ? "活跃" : "禁用")
                                        font.pixelSize: 12
                                        color: model.isActive ? "#4CAF50" : "#F44336"
                                    }
                                    
                                    Text {
                                        text: "最后登录: " + (model.lastLoginAt || "从未登录")
                                        font.pixelSize: 12
                                        color: "#666"
                                    }
                                }
                            }
                            
                            // 操作按钮
                            RowLayout {
                                spacing: 10
                                
                                Button {
                                    text: "编辑"
                                    background: Rectangle {
                                        color: parent.pressed ? "#1976D2" : "#2196F3"
                                        radius: 4
                                    }
                                    onClicked: {
                                        editUserDialog.userId = model.id
                                        editUserDialog.username = model.username
                                        editUserDialog.displayName = model.displayName || ""
                                        editUserDialog.role = model.role
                                        editUserDialog.isActive = model.isActive
                                        editUserDialog.open()
                                    }
                                }
                                
                                Button {
                                    text: model.isActive ? "禁用" : "启用"
                                    background: Rectangle {
                                        color: parent.pressed ? "#D32F2F" : "#F44336"
                                        radius: 4
                                    }
                                    onClicked: {
                                        if (viewModel) {
                                            viewModel.toggleUserStatus(model.id)
                                        }
                                    }
                                }
                                
                                Button {
                                    text: "删除"
                                    background: Rectangle {
                                        color: parent.pressed ? "#D32F2F" : "#F44336"
                                        radius: 4
                                    }
                                    onClicked: {
                                        deleteConfirmDialog.userId = model.id
                                        deleteConfirmDialog.username = model.username
                                        deleteConfirmDialog.open()
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    
    // 添加用户对话框
    Dialog {
        id: addUserDialog
        title: "添加用户"
        width: 400
        height: 300
        
        ColumnLayout {
            anchors.fill: parent
            spacing: 15
            
            TextField {
                id: newUsername
                Layout.fillWidth: true
                placeholderText: "用户名"
            }
            
            TextField {
                id: newDisplayName
                Layout.fillWidth: true
                placeholderText: "显示名称"
            }
            
            TextField {
                id: newPassword
                Layout.fillWidth: true
                placeholderText: "密码"
                echoMode: TextInput.Password
            }
            
            ComboBox {
                id: newRole
                Layout.fillWidth: true
                model: ["操作人员", "工程师", "开发人员"]
            }
            
            CheckBox {
                id: newIsActive
                text: "启用用户"
                checked: true
            }
            
            RowLayout {
                Layout.fillWidth: true
                
                Item { Layout.fillWidth: true }
                
                Button {
                    text: "取消"
                    onClicked: addUserDialog.close()
                }
                
                Button {
                    text: "确定"
                    background: Rectangle {
                        color: parent.pressed ? "#388E3C" : "#4CAF50"
                        radius: 4
                    }
                    onClicked: {
                        if (viewModel && newUsername.text && newPassword.text) {
                            viewModel.createUser(
                                newUsername.text,
                                newDisplayName.text,
                                newPassword.text,
                                getRoleFromText(newRole.currentText),
                                newIsActive.checked
                            )
                            addUserDialog.close()
                            newUsername.text = ""
                            newDisplayName.text = ""
                            newPassword.text = ""
                        }
                    }
                }
            }
        }
    }
    
    // 编辑用户对话框
    Dialog {
        id: editUserDialog
        title: "编辑用户"
        width: 400
        height: 300
        
        property int userId: 0
        property string username: ""
        property string displayName: ""
        property int role: 0
        property bool isActive: true
        
        ColumnLayout {
            anchors.fill: parent
            spacing: 15
            
            TextField {
                id: editUsername
                Layout.fillWidth: true
                placeholderText: "用户名"
                text: editUserDialog.username
            }
            
            TextField {
                id: editDisplayName
                Layout.fillWidth: true
                placeholderText: "显示名称"
                text: editUserDialog.displayName
            }
            
            TextField {
                id: editPassword
                Layout.fillWidth: true
                placeholderText: "新密码(留空则不修改)"
                echoMode: TextInput.Password
            }
            
            ComboBox {
                id: editRole
                Layout.fillWidth: true
                model: ["操作人员", "工程师", "开发人员"]
                currentIndex: editUserDialog.role
            }
            
            CheckBox {
                id: editIsActive
                text: "启用用户"
                checked: editUserDialog.isActive
            }
            
            RowLayout {
                Layout.fillWidth: true
                
                Item { Layout.fillWidth: true }
                
                Button {
                    text: "取消"
                    onClicked: editUserDialog.close()
                }
                
                Button {
                    text: "确定"
                    background: Rectangle {
                        color: parent.pressed ? "#1976D2" : "#2196F3"
                        radius: 4
                    }
                    onClicked: {
                        if (viewModel) {
                            viewModel.updateUser(
                                editUserDialog.userId,
                                editUsername.text,
                                editDisplayName.text,
                                editPassword.text,
                                getRoleFromText(editRole.currentText),
                                editIsActive.checked
                            )
                            editUserDialog.close()
                            editPassword.text = ""
                        }
                    }
                }
            }
        }
    }
    
    // 删除确认对话框
    Dialog {
        id: deleteConfirmDialog
        title: "确认删除"
        width: 300
        height: 150
        
        property int userId: 0
        property string username: ""
        
        ColumnLayout {
            anchors.fill: parent
            spacing: 15
            
            Text {
                text: "确定要删除用户 \"" + deleteConfirmDialog.username + "\" 吗？"
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }
            
            Text {
                text: "此操作不可撤销！"
                color: "#F44336"
                font.bold: true
                Layout.fillWidth: true
            }
            
            RowLayout {
                Layout.fillWidth: true
                
                Item { Layout.fillWidth: true }
                
                Button {
                    text: "取消"
                    onClicked: deleteConfirmDialog.close()
                }
                
                Button {
                    text: "删除"
                    background: Rectangle {
                        color: parent.pressed ? "#D32F2F" : "#F44336"
                        radius: 4
                    }
                    onClicked: {
                        if (viewModel) {
                            viewModel.deleteUser(deleteConfirmDialog.userId)
                        }
                        deleteConfirmDialog.close()
                    }
                }
            }
        }
    }
    
    // 辅助函数
    function getRoleColor(role) {
        switch(role) {
            case 0: return "#4CAF50"  // 操作人员 - 绿色
            case 1: return "#2196F3"  // 工程师 - 蓝色
            case 2: return "#FF9800"  // 开发人员 - 橙色
            default: return "#9E9E9E" // 默认 - 灰色
        }
    }
    
    function getRoleInitial(role) {
        switch(role) {
            case 0: return "操"
            case 1: return "工"
            case 2: return "开"
            default: return "?"
        }
    }
    
    function getRoleText(role) {
        switch(role) {
            case 0: return "操作人员"
            case 1: return "工程师"
            case 2: return "开发人员"
            default: return "未知"
        }
    }
    
    function getRoleFromText(text) {
        switch(text) {
            case "操作人员": return 0
            case "工程师": return 1
            case "开发人员": return 2
            default: return 0
        }
    }
    
    // 连接ViewModel信号
    Connections {
        target: viewModel
        
        function onUserCreated() {
            showMessage("用户创建成功", false)
        }
        
        function onUserUpdated() {
            showMessage("用户更新成功", false)
        }
        
        function onUserDeleted() {
            showMessage("用户删除成功", false)
        }
        
        function onUserStatusChanged() {
            showMessage("用户状态更新成功", false)
        }
        
        function onError(message) {
            showMessage(message, true)
        }
    }
    
    // 消息提示
    function showMessage(message, isError) {
        messageDialog.text = message
        messageDialog.isError = isError
        messageDialog.open()
    }
    
    // 消息对话框
    Dialog {
        id: messageDialog
        title: "提示"
        width: 300
        height: 100
        
        property bool isError: false
        
        Text {
            text: messageDialog.text
            color: messageDialog.isError ? "#F44336" : "#4CAF50"
            font.bold: true
            anchors.centerIn: parent
        }
    }
}
