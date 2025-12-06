import QtQuick 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12

Rectangle {
    id: root
    color: "#f5f5f5"
    
    property var viewModel: userManagementViewModel
    property string selectedUserId: ""  // 当前选中的用户ID
    
    // 信号定义
    signal backRequested()
    
    Component.onCompleted: {
        if (viewModel) {
            viewModel.loadUsers()
        }
    }
    
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 10
        spacing: 10
        
        // 标题栏
        Rectangle {
            Layout.fillWidth: true
            height: 60
            color: "#2196F3"
            radius: 8
            
            RowLayout {
                anchors.fill: parent
                anchors.margins: 10
                
                Button {
                    text: "← 返回"
                    implicitWidth: 100
                    implicitHeight: 45
                    font.pixelSize: 16
                    background: Rectangle {
                        color: parent.pressed ? "#757575" : "#9E9E9E"
                        radius: 4
                    }
                    onClicked: {
                        root.backRequested()
                    }
                }
                
                Item { width: 20 }
                
                Text {
                    text: "用户管理"
                    font.pixelSize: 26
                    font.bold: true
                    color: "white"
                }
                
                Item { Layout.fillWidth: true }
                
                Button {
                    text: "刷新"
                    implicitWidth: 100
                    implicitHeight: 45
                    font.pixelSize: 16
                    background: Rectangle {
                        color: parent.pressed ? "#7B1FA2" : "#9C27B0"
                        radius: 4
                    }
                    onClicked: {
                        if (viewModel) {
                            viewModel.loadUsers()
                        }
                    }
                }
                
                Button {
                    text: "登录日志"
                    implicitWidth: 120
                    implicitHeight: 45
                    font.pixelSize: 16
                    background: Rectangle {
                        color: parent.pressed ? "#FF9800" : "#FFC107"
                        radius: 4
                    }
                    onClicked: {
                        loginLogsDialog.open()
                    }
                }
                
                Button {
                    text: "添加用户"
                    implicitWidth: 120
                    implicitHeight: 45
                    font.pixelSize: 16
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
                    font.pixelSize: 16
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
                    font.pixelSize: 16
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
                    font.pixelSize: 16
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
            
            Flickable {
                id: userListFlickable
                anchors.fill: parent
                anchors.margins: 10
                clip: true
                
                // 支持触摸式拖动滚动
                interactive: true
                boundsBehavior: Flickable.StopAtBounds
                contentWidth: userListView.width
                contentHeight: userListView.contentHeight
                
                // 滚动优化参数
                flickableDirection: Flickable.VerticalFlick
                maximumFlickVelocity: 2500
                flickDeceleration: 1500
                
                // 滚动条
                ScrollBar.vertical: ScrollBar {
                    policy: ScrollBar.AsNeeded
                }
                
                ListView {
                    id: userListView
                    width: userListFlickable.width
                    height: contentHeight
                    model: viewModel ? viewModel.filteredUsers : null
                    spacing: 5
                    interactive: false
                    
                    delegate: Rectangle {
                        id: userDelegate
                        width: userListView.width
                        height: 120
                        color: root.selectedUserId === modelData.userId ? "#E3F2FD" : "#f9f9f9"
                        radius: 6
                        border.color: root.selectedUserId === modelData.userId ? "#2196F3" : "#BDBDBD"
                        border.width: root.selectedUserId === modelData.userId ? 3 : 1
                        
                        MouseArea {
                            anchors.fill: parent
                            onClicked: {
                                root.selectedUserId = modelData.userId
                            }
                            z: -1
                        }
                        
                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 15
                            anchors.rightMargin: 15
                            anchors.topMargin: 15
                            anchors.bottomMargin: 15
                            spacing: 0
                            
                            // 左侧固定间距
                            Item {
                                width: 20
                            }
                            
                            // 用户头像
                            Rectangle {
                                width: 60
                                height: 60
                                radius: 30
                                color: getRoleColor(modelData.role)
                                Layout.alignment: Qt.AlignVCenter
                                
                                Text {
                                    anchors.centerIn: parent
                                    text: getRoleInitial(modelData.role)
                                    font.pixelSize: 20
                                    font.bold: true
                                    color: "white"
                                }
                            }
                            
                            // 用户信息
                            Column {
                                Layout.fillWidth: true
                                Layout.maximumWidth: 300
                                spacing: 5
                                
                                Text {
                                    text: modelData.username
                                    font.pixelSize: 18
                                    font.bold: true
                                }
                                
                                Text {
                                    text: modelData.displayName || "未设置姓名"
                                    font.pixelSize: 16
                                    color: "#666"
                                }
                                
                                Row {
                                    spacing: 10
                                    
                                    Text {
                                        text: "角色: " + getRoleText(modelData.role)
                                        font.pixelSize: 14
                                        color: "#666"
                                    }
                                    
                                    Text {
                                        text: "状态: " + (modelData.isActive ? "活跃" : "禁用")
                                        font.pixelSize: 14
                                        color: modelData.isActive ? "#4CAF50" : "#F44336"
                                    }
                                    
                                    Text {
                                        text: "最后登录: " + (modelData.lastLoginTime || "从未登录")
                                        font.pixelSize: 14
                                        color: "#666"
                                    }
                                }
                            }
                            
                            // 编辑按钮
                            Button {
                                text: "编辑"
                                implicitWidth: 110
                                implicitHeight: 50
                                font.pixelSize: 16
                                Layout.alignment: Qt.AlignVCenter
                                Layout.rightMargin: 8
                                background: Rectangle {
                                    color: parent.pressed ? "#1976D2" : "#2196F3"
                                    radius: 6
                                }
                                onClicked: {
                                    editUserDialog.userId = modelData.userId
                                    editUserDialog.username = modelData.username
                                    editUserDialog.displayName = modelData.displayName || ""
                                    editUserDialog.role = modelData.role
                                    editUserDialog.isActive = modelData.isActive
                                    editUserDialog.open()
                                }
                            }
                            
                            // 禁用/启用按钮
                            Button {
                                text: modelData.isActive ? "禁用" : "启用"
                                implicitWidth: 110
                                implicitHeight: 50
                                font.pixelSize: 16
                                Layout.alignment: Qt.AlignVCenter
                                Layout.rightMargin: 8
                                background: Rectangle {
                                    color: {
                                        if (modelData.isActive) {
                                            return parent.pressed ? "#D32F2F" : "#F44336"  // 红色 - 禁用
                                        } else {
                                            return parent.pressed ? "#388E3C" : "#4CAF50"  // 绿色 - 启用
                                        }
                                    }
                                    radius: 6
                                }
                                onClicked: {
                                    if (viewModel) {
                                        viewModel.toggleUserStatus(modelData.userId)
                                    }
                                }
                            }
                            
                            // 删除按钮
                            Button {
                                text: "删除"
                                implicitWidth: 110
                                implicitHeight: 50
                                font.pixelSize: 16
                                Layout.alignment: Qt.AlignVCenter
                                background: Rectangle {
                                    color: parent.pressed ? "#D32F2F" : "#F44336"
                                    radius: 6
                                }
                                onClicked: {
                                    deleteConfirmDialog.userId = modelData.userId
                                    deleteConfirmDialog.username = modelData.username
                                    deleteConfirmDialog.open()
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
        width: 400
        height: 400
        modal: true
        anchors.centerIn: parent
        parent: root
        
        header: Rectangle {
            height: 50
            color: "#4CAF50"
            
            Text {
                anchors.centerIn: parent
                text: "添加用户"
                font.pixelSize: 18
                font.bold: true
                color: "white"
            }
        }
        
        contentItem: Item {
            implicitWidth: 380
            implicitHeight: 380
            
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 10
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
                    implicitWidth: 100
                    implicitHeight: 40
                    font.pixelSize: 15
                    onClicked: addUserDialog.close()
                }
                
                Button {
                    text: "确定"
                    implicitWidth: 100
                    implicitHeight: 40
                    font.pixelSize: 15
                    background: Rectangle {
                        color: parent.pressed ? "#388E3C" : "#4CAF50"
                        radius: 4
                    }
                    onClicked: {
                        // 验证输入
                        if (!newUsername.text) {
                            showMessage("请输入用户名", true)
                            return
                        }
                        if (!newPassword.text) {
                            showMessage("请输入密码", true)
                            return
                        }
                        if (newPassword.text.length < 6) {
                            showMessage("密码长度至少6位", true)
                            return
                        }
                        
                        if (viewModel) {
                            // 先关闭对话框，避免阻塞UI
                            addUserDialog.close()
                            
                            // 延迟执行创建操作，让UI先响应
                            Qt.callLater(function() {
                                console.log("开始创建用户:", newUsername.text)
                                viewModel.createUser(
                                    newUsername.text,
                                    newDisplayName.text,
                                    newPassword.text,
                                    getRoleFromText(newRole.currentText),
                                    newIsActive.checked
                                )
                                
                                // 清空输入框
                                newUsername.text = ""
                                newDisplayName.text = ""
                                newPassword.text = ""
                            })
                        }
                    }
                }
            }
            }
        }
    }
    
    // 编辑用户对话框
    Dialog {
        id: editUserDialog
        width: 400
        height: 400
        modal: true
        anchors.centerIn: parent
        parent: root
        
        header: Rectangle {
            height: 50
            color: "#2196F3"
            
            Text {
                anchors.centerIn: parent
                text: "编辑用户"
                font.pixelSize: 18
                font.bold: true
                color: "white"
            }
        }
        
        property string userId: ""
        property string username: ""
        property string displayName: ""
        property int role: 0
        property bool isActive: true
        
        contentItem: Item {
            implicitWidth: 380
            implicitHeight: 380
            
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 10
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
                    implicitWidth: 100
                    implicitHeight: 40
                    font.pixelSize: 15
                    onClicked: editUserDialog.close()
                }
                
                Button {
                    text: "确定"
                    implicitWidth: 100
                    implicitHeight: 40
                    font.pixelSize: 15
                    background: Rectangle {
                        color: parent.pressed ? "#1976D2" : "#2196F3"
                        radius: 4
                    }
                    onClicked: {
                        // 验证输入
                        if (!editUsername.text) {
                            showMessage("请输入用户名", true)
                            return
                        }
                        if (editPassword.text && editPassword.text.length < 6) {
                            showMessage("密码长度至少6位", true)
                            return
                        }
                        
                        if (viewModel) {
                            viewModel.updateUser(
                                editUserDialog.userId,
                                editUsername.text,
                                editDisplayName.text,
                                editPassword.text,
                                getRoleFromText(editRole.currentText),
                                editIsActive.checked
                            )
                            // 清空密码输入
                            editPassword.text = ""
                            // 关闭对话框
                            editUserDialog.close()
                        }
                    }
                }
            }
            }
        }
    }
    
    // 删除确认对话框
    Dialog {
        id: deleteConfirmDialog
        width: 400
        height: 200
        modal: true
        anchors.centerIn: parent
        parent: root
        
        header: Rectangle {
            height: 50
            color: "#F44336"
            
            Text {
                anchors.centerIn: parent
                text: "确认删除"
                font.pixelSize: 18
                font.bold: true
                color: "white"
            }
        }
        
        property string userId: ""
        property string username: ""
        
        contentItem: Item {
            implicitWidth: 380
            implicitHeight: 180
            
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 10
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
                    implicitWidth: 100
                    implicitHeight: 40
                    font.pixelSize: 15
                    onClicked: deleteConfirmDialog.close()
                }
                
                Button {
                    text: "删除"
                    implicitWidth: 100
                    implicitHeight: 40
                    font.pixelSize: 15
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
        
        function onOperationFailed(errorMsg) {
            showMessage(errorMsg, true)
        }
        
        function onOperationSucceeded(msg) {
            showMessage(msg, false)
        }
    }
    
    // 登录日志对话框
    Dialog {
        id: loginLogsDialog
        width: 800
        height: 500
        modal: true
        anchors.centerIn: parent
        parent: root
        
        property string selectedLogId: ""  // 当前选中的日志ID
        
        header: Rectangle {
            height: 50
            color: "#FF9800"
            
            Text {
                anchors.centerIn: parent
                text: "用户登录日志"
                font.pixelSize: 18
                font.bold: true
                color: "white"
            }
        }
        
        contentItem: Item {
            implicitWidth: 780
            implicitHeight: 480
            
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 10
                spacing: 10
                
                // 筛选栏
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10
                
                Text {
                    text: "用户筛选:"
                    font.pixelSize: 14
                }
                
                ComboBox {
                    id: logUserFilter
                    Layout.fillWidth: true
                    model: {
                        var users = ["全部用户"];
                        if (viewModel && viewModel.users) {
                            for (var i = 0; i < viewModel.users.length; i++) {
                                users.push(viewModel.users[i].username);
                            }
                        }
                        return users;
                    }
                    onCurrentTextChanged: {
                        if (viewModel) {
                            // 通过用户名查找userId
                            var userId = "";
                            if (currentText !== "全部用户") {
                                for (var i = 0; i < viewModel.users.length; i++) {
                                    if (viewModel.users[i].username === currentText) {
                                        userId = viewModel.users[i].userId;
                                        break;
                                    }
                                }
                            }
                            viewModel.loadActivities(userId)
                        }
                    }
                }
                
                Button {
                    text: "刷新"
                    implicitWidth: 100
                    implicitHeight: 40
                    font.pixelSize: 15
                    onClicked: {
                        if (viewModel) {
                            // 通过用户名查找userId
                            var userId = "";
                            if (logUserFilter.currentText !== "全部用户") {
                                for (var i = 0; i < viewModel.users.length; i++) {
                                    if (viewModel.users[i].username === logUserFilter.currentText) {
                                        userId = viewModel.users[i].userId;
                                        break;
                                    }
                                }
                            }
                            viewModel.loadActivities(userId)
                            
                            // 跳转到顶部
                            loginLogsFlickable.contentY = 0
                        }
                    }
                }
            }
            
            // 日志列表
            Flickable {
                id: loginLogsFlickable
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredHeight: 350
                clip: true
                
                // 支持触摸式拖动滚动
                interactive: true
                boundsBehavior: Flickable.StopAtBounds
                contentWidth: loginLogsListView.width
                contentHeight: loginLogsListView.contentHeight
                
                // 滚动优化参数
                flickableDirection: Flickable.VerticalFlick
                maximumFlickVelocity: 2500
                flickDeceleration: 1500
                
                // 滚动条
                ScrollBar.vertical: ScrollBar {
                    policy: ScrollBar.AsNeeded
                }
                
                ListView {
                    id: loginLogsListView
                    width: loginLogsFlickable.width
                    height: contentHeight
                    model: viewModel ? viewModel.activities : null
                    spacing: 5
                    interactive: false
                    
                    delegate: Rectangle {
                        width: loginLogsListView.width
                        height: 100
                        color: loginLogsDialog.selectedLogId === modelData.activityId ? "#FFF3E0" : (index % 2 === 0 ? "#fafafa" : "white")
                        radius: 4
                        border.color: loginLogsDialog.selectedLogId === modelData.activityId ? "#FF9800" : "#BDBDBD"
                        border.width: loginLogsDialog.selectedLogId === modelData.activityId ? 3 : 1
                        
                        MouseArea {
                            anchors.fill: parent
                            onClicked: {
                                loginLogsDialog.selectedLogId = modelData.activityId
                            }
                            propagateComposedEvents: true
                            z: -1
                        }
                        
                        RowLayout {
                            anchors.fill: parent
                            anchors.margins: 15
                            spacing: 15
                            
                            // 状态图标
                            Rectangle {
                                width: 40
                                height: 40
                                radius: 20
                                color: modelData.success ? "#4CAF50" : "#F44336"
                                Layout.alignment: Qt.AlignVCenter
                                
                                Text {
                                    anchors.centerIn: parent
                                    text: modelData.success ? "✓" : "✗"
                                    font.pixelSize: 18
                                    font.bold: true
                                    color: "white"
                                }
                            }
                            
                            // 日志信息
                            ColumnLayout {
                                Layout.fillWidth: true
                                Layout.alignment: Qt.AlignVCenter
                                spacing: 6
                                
                                Text {
                                    text: modelData.username + " - " + (modelData.success ? "登录成功" : "登录失败")
                                    font.pixelSize: 16
                                    font.bold: true
                                    color: "#333"
                                    Layout.fillWidth: true
                                }
                                
                                Text {
                                    text: "时间: " + modelData.timestamp + " | IP: " + (modelData.ipAddress || "未知")
                                    font.pixelSize: 13
                                    color: "#666"
                                    Layout.fillWidth: true
                                }
                                
                                Text {
                                    text: modelData.errorMessage || ""
                                    font.pixelSize: 12
                                    color: "#F44336"
                                    visible: !modelData.success && modelData.errorMessage
                                    wrapMode: Text.WordWrap
                                    Layout.fillWidth: true
                                    Layout.maximumHeight: 30
                                }
                            }
                        }
                    }
                }
            }
            
                // 关闭按钮
                RowLayout {
                    Layout.fillWidth: true
                    
                    Item { Layout.fillWidth: true }
                    
                    Button {
                        text: "关闭"
                        implicitWidth: 100
                        implicitHeight: 40
                        font.pixelSize: 15
                        onClicked: loginLogsDialog.close()
                    }
                }
            }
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
        modal: true
        anchors.centerIn: parent
        parent: root
        
        property bool isError: false
        property string text: ""
        
        contentItem: Text {
            text: messageDialog.text
            color: messageDialog.isError ? "#F44336" : "#4CAF50"
            font.bold: true
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
    }
}
