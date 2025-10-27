import QtQuick 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12

Rectangle {
    id: root
    color: "#f5f5f5"
    
    signal backRequested()
    
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 15
        
        // ========== 标题栏 ==========
        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            
            Button {
                text: "← 返回"
                onClicked: root.backRequested()
            }
            
            Text {
                text: "设备配置测试"
                font.pixelSize: 24
                font.bold: true
                Layout.fillWidth: true
            }
            
            // 连接状态
            RowLayout {
                spacing: 8
                Layout.alignment: Qt.AlignRight
                
                Rectangle {
                    width: 12
                    height: 12
                    radius: 6
                    color: deviceConfigTestViewModel.isModified ? "#ff9800" : "#4caf50"
                }
                
                Text {
                    text: deviceConfigTestViewModel.isModified ? "已修改" : "未修改"
                    font.pixelSize: 13
                    color: "#666"
                }
            }
        }
        
        // ========== 操作栏 ==========
        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            
            Button {
                text: "加载配置"
                highlighted: true
                onClicked: {
                    deviceConfigTestViewModel.loadConfig()
                    // 重置滚动位置到顶部，恢复所有展开状态
                    motorConfigContainer.scrollView.contentY = 0
                    motorConfigContainer.motorExpandedStates = [true, true, true, true, true, true]
                }
            }
            
            Button {
                text: "保存配置"
                enabled: deviceConfigTestViewModel.isModified
                onClicked: {
                    var validation = deviceConfigTestViewModel.validateConfig()
                    if (validation.startsWith("✓")) {
                        deviceConfigTestViewModel.saveConfig()
                        // 保存成功后重置滚动位置到顶部，恢复所有展开状态
                        motorConfigContainer.scrollView.contentY = 0
                        motorConfigContainer.motorExpandedStates = [true, true, true, true, true, true]
                    } else {
                        validationDialog.text = validation
                        validationDialog.open()
                    }
                }
            }
            
            Button {
                text: "重新加载"
                onClicked: {
                    deviceConfigTestViewModel.reloadConfig()
                    // 重置滚动位置到顶部，恢复所有展开状态
                    motorConfigContainer.scrollView.contentY = 0
                    motorConfigContainer.motorExpandedStates = [true, true, true, true, true, true]
                }
            }
            
            Button {
                text: "验证配置"
                onClicked: {
                    var validation = deviceConfigTestViewModel.validateConfig()
                    validationDialog.text = validation
                    validationDialog.open()
                }
            }
            
            Button {
                text: "重置全部"
                onClicked: {
                    resetDialog.open()
                    // 重置对话框确认后会重置配置，这里也重置滚动位置和展开状态
                    motorConfigContainer.scrollView.contentY = 0
                    motorConfigContainer.motorExpandedStates = [true, true, true, true, true, true]
                }
            }
            
            Item { Layout.fillWidth: true }
            
            Text {
                text: "配置文件: " + deviceConfigTestViewModel.configPath
                font.pixelSize: 12
                color: "#666"
            }
        }
        
        // ========== 状态栏 ==========
        Rectangle {
            Layout.fillWidth: true
            height: 40
            color: "#fff"
            border.color: "#ddd"
            radius: 4
            
            Text {
                anchors.left: parent.left
                anchors.leftMargin: 15
                anchors.verticalCenter: parent.verticalCenter
                text: deviceConfigTestViewModel.statusMessage || "就绪"
                font.pixelSize: 14
                color: "#333"
            }
        }
        
        // ========== 主内容区（TabView） ==========
        TabBar {
            id: tabBar
            Layout.fillWidth: true
            
            TabButton { text: "电机配置 (6)" }
            TabButton { text: "油缸配置 (6)" }
            TabButton { text: "相机配置 (2)" }
            TabButton { text: "串口配置" }
            TabButton { text: "手柄配置 (2)" }
        }
        
        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: tabBar.currentIndex
            
            // ========== Tab 1: 电机配置 ==========
            Rectangle {
                id: motorConfigContainer
                color: "#fff"
                border.color: "#ddd"
                
                // 用于记录每个电机的展开状态 - 默认全部展开
                property var motorExpandedStates: [true, true, true, true, true, true]
                
                // 引用 Flickable，方便 delegate 内部访问
                property alias scrollView: motorScrollView
                
                Flickable {
                    id: motorScrollView
                    anchors.fill: parent
                    anchors.margins: 10
                    clip: true
                    
                    // 支持触摸式拖动滚动
                    interactive: true
                    boundsBehavior: Flickable.StopAtBounds
                    contentWidth: motorContentColumn.width
                    contentHeight: motorContentColumn.height
                    
                    // 滚动条
                    ScrollBar.vertical: ScrollBar {
                        policy: ScrollBar.AsNeeded
                    }
                    
                    // 保存和恢复滚动位置
                    property real savedContentY: 0
                    
                    function saveScrollPosition() {
                        savedContentY = contentY
                    }
                    
                    function restoreScrollPosition() {
                        contentY = savedContentY
                    }
                    
                    ColumnLayout {
                        id: motorContentColumn
                        width: motorScrollView.width - 30
                        spacing: 8
                        
                        Repeater {
                            model: deviceConfigTestViewModel.motorConfigs
                            
                            delegate: Rectangle {
                                id: motorDelegate
                                Layout.fillWidth: true
                                Layout.preferredHeight: expanded ? (titleBar.height + detailsContent.height + 30) : 70
                                color: "#f9f9f9"
                                border.color: expanded ? "#2196F3" : "#ddd"
                                border.width: expanded ? 2 : 1
                                radius: 6
                                
                                property bool expanded: {
                                    var container = parent.parent.parent.parent
                                    return container.motorExpandedStates ? container.motorExpandedStates[index] : false
                                }
                                property bool componentCompleted: false
                                
                                Behavior on Layout.preferredHeight {
                                    NumberAnimation { duration: 200; easing.type: Easing.OutQuad }
                                }
                                
                                Component.onCompleted: {
                                    Qt.callLater(function() {
                                        componentCompleted = true
                                    })
                                }
                                
                                ColumnLayout {
                                    id: contentColumn
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.top: parent.top
                                    anchors.margins: 10
                                    spacing: 10
                                    
                                    // ========== 标题栏 ==========
                                    Rectangle {
                                        id: titleBar
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: 50
                                        color: "transparent"
                                        
                                        RowLayout {
                                            anchors.fill: parent
                                            anchors.leftMargin: 5
                                            anchors.rightMargin: 5
                                            spacing: 10
                                            
                                            // 圆形编号
                                            Rectangle {
                                                Layout.preferredWidth: 40
                                                Layout.preferredHeight: 40
                                                Layout.alignment: Qt.AlignVCenter
                                                radius: 20
                                                color: motorDelegate.expanded ? "#2196F3" : "#999"
                                                
                                                Text {
                                                    anchors.centerIn: parent
                                                    text: index + 1
                                                    font.pixelSize: 16
                                                    font.bold: true
                                                    color: "white"
                                                }
                                                
                                                MouseArea {
                                                    anchors.fill: parent
                                                    onClicked: {
                                                        var container = motorDelegate.parent.parent.parent.parent
                                                        var newStates = container.motorExpandedStates.slice()
                                                        newStates[index] = !newStates[index]
                                                        container.motorExpandedStates = newStates
                                                    }
                                                    cursorShape: Qt.PointingHandCursor
                                                }
                                            }
                                            
                                            // 电机标题
                                            Text {
                                                text: "电机 " + (index + 1)
                                                font.pixelSize: 15
                                                font.bold: true
                                                color: "#333"
                                                Layout.alignment: Qt.AlignVCenter
                                                
                                                MouseArea {
                                                    anchors.fill: parent
                                                    onClicked: {
                                                        var container = motorDelegate.parent.parent.parent.parent
                                                        var newStates = container.motorExpandedStates.slice()
                                                        newStates[index] = !newStates[index]
                                                        container.motorExpandedStates = newStates
                                                    }
                                                    cursorShape: Qt.PointingHandCursor
                                                }
                                            }
                                            
                                            // 弹簧占位
                                            Item { Layout.fillWidth: true }
                                            
                                            // 重置按钮
                                            Button {
                                                text: "重置"
                                                Layout.preferredHeight: 32
                                                Layout.alignment: Qt.AlignVCenter
                                                onClicked: {
                                                    deviceConfigTestViewModel.resetMotorConfig(index + 1)
                                                }
                                                
                                                MouseArea {
                                                    anchors.fill: parent
                                                    onClicked: {
                                                        deviceConfigTestViewModel.resetMotorConfig(index + 1)
                                                        mouse.accepted = true
                                                    }
                                                }
                                            }
                                            
                                            // 展开/折叠图标
                                            Text {
                                                text: motorDelegate.expanded ? "▼" : "▶"
                                                font.pixelSize: 16
                                                color: "#666"
                                                Layout.alignment: Qt.AlignVCenter
                                                Layout.rightMargin: 5
                                                
                                                MouseArea {
                                                    anchors.fill: parent
                                                    onClicked: {
                                                        var container = motorDelegate.parent.parent.parent.parent
                                                        var newStates = container.motorExpandedStates.slice()
                                                        newStates[index] = !newStates[index]
                                                        container.motorExpandedStates = newStates
                                                    }
                                                    cursorShape: Qt.PointingHandCursor
                                                }
                                            }
                                        }
                                    }
                                    
                                    // ========== 参数详情（可折叠） ==========
                                    ColumnLayout {
                                        id: detailsContent
                                        Layout.fillWidth: true
                                        spacing: 12
                                        visible: motorDelegate.expanded
                                        
                                        Rectangle {
                                            Layout.fillWidth: true
                                            Layout.preferredHeight: 1
                                            color: "#e0e0e0"
                                        }
                                        
                                        // 4列参数布局
                                        GridLayout {
                                            Layout.fillWidth: true
                                            Layout.leftMargin: 10
                                            Layout.rightMargin: 10
                                            columns: 4
                                            rowSpacing: 15
                                            columnSpacing: 30
                                            
                                            // === 列1: 速度限位 ===
                                            ColumnLayout {
                                                Layout.fillWidth: true
                                                Layout.alignment: Qt.AlignTop
                                                spacing: 10
                                                
                                                Text {
                                                    text: "速度限位 (RPM)"
                                                    font.pixelSize: 13
                                                    font.bold: true
                                                    color: "#555"
                                                    Layout.alignment: Qt.AlignLeft
                                                }
                                                
                                                RowLayout {
                                                    Layout.fillWidth: true
                                                    spacing: 10
                                                    Text { 
                                                        text: "最大:"
                                                        font.pixelSize: 12
                                                        Layout.preferredWidth: 45
                                                        Layout.alignment: Qt.AlignVCenter
                                                    }
                                                    SpinBox {
                                                        from: -10000
                                                        to: 10000
                                                        value: modelData.max_speed || 3000
                                                        editable: true
                                                        Layout.preferredWidth: 140
                                                        Layout.preferredHeight: 35
                                                        
                                                        onValueModified: {
                                                            if (motorDelegate.componentCompleted) {
                                                                var container = motorDelegate.parent.parent.parent.parent
                                                                container.scrollView.saveScrollPosition()
                                                                var config = deviceConfigTestViewModel.getMotorConfig(index + 1)
                                                                config.max_speed = value
                                                                deviceConfigTestViewModel.updateMotorConfig(index + 1, config)
                                                                Qt.callLater(container.scrollView.restoreScrollPosition)
                                                            }
                                                        }
                                                    }
                                                }
                                                
                                                RowLayout {
                                                    Layout.fillWidth: true
                                                    spacing: 10
                                                    Text { 
                                                        text: "最小:"
                                                        font.pixelSize: 12
                                                        Layout.preferredWidth: 45
                                                        Layout.alignment: Qt.AlignVCenter
                                                    }
                                                    SpinBox {
                                                        from: -10000
                                                        to: 10000
                                                        value: modelData.min_speed || -3000
                                                        editable: true
                                                        Layout.preferredWidth: 140
                                                        Layout.preferredHeight: 35
                                                        
                                                        onValueModified: {
                                                            if (motorDelegate.componentCompleted) {
                                                                var container = motorDelegate.parent.parent.parent.parent
                                                                container.scrollView.saveScrollPosition()
                                                                var config = deviceConfigTestViewModel.getMotorConfig(index + 1)
                                                                config.min_speed = value
                                                                deviceConfigTestViewModel.updateMotorConfig(index + 1, config)
                                                                Qt.callLater(container.scrollView.restoreScrollPosition)
                                                            }
                                                        }
                                                    }
                                                }
                                            }
                                            
                                            // === 列2: 位置限位 ===
                                            ColumnLayout {
                                                Layout.fillWidth: true
                                                Layout.alignment: Qt.AlignTop
                                                spacing: 10
                                                
                                                Text {
                                                    text: "位置限位"
                                                    font.pixelSize: 13
                                                    font.bold: true
                                                    color: "#555"
                                                    Layout.alignment: Qt.AlignLeft
                                                }
                                                
                                                RowLayout {
                                                    Layout.fillWidth: true
                                                    spacing: 10
                                                    Text { 
                                                        text: "最大:"
                                                        font.pixelSize: 12
                                                        Layout.preferredWidth: 45
                                                        Layout.alignment: Qt.AlignVCenter
                                                    }
                                                    SpinBox {
                                                        from: -100000
                                                        to: 100000
                                                        value: modelData.max_position || 1000
                                                        editable: true
                                                        Layout.preferredWidth: 140
                                                        Layout.preferredHeight: 35
                                                        
                                                        onValueModified: {
                                                            if (motorDelegate.componentCompleted) {
                                                                var container = motorDelegate.parent.parent.parent.parent
                                                                container.scrollView.saveScrollPosition()
                                                                var config = deviceConfigTestViewModel.getMotorConfig(index + 1)
                                                                config.max_position = value
                                                                deviceConfigTestViewModel.updateMotorConfig(index + 1, config)
                                                                Qt.callLater(container.scrollView.restoreScrollPosition)
                                                            }
                                                        }
                                                    }
                                                }
                                                
                                                RowLayout {
                                                    Layout.fillWidth: true
                                                    spacing: 10
                                                    Text { 
                                                        text: "最小:"
                                                        font.pixelSize: 12
                                                        Layout.preferredWidth: 45
                                                        Layout.alignment: Qt.AlignVCenter
                                                    }
                                                    SpinBox {
                                                        from: -100000
                                                        to: 100000
                                                        value: modelData.min_position || -1000
                                                        editable: true
                                                        Layout.preferredWidth: 140
                                                        Layout.preferredHeight: 35
                                                        
                                                        onValueModified: {
                                                            if (motorDelegate.componentCompleted) {
                                                                var container = motorDelegate.parent.parent.parent.parent
                                                                container.scrollView.saveScrollPosition()
                                                                var config = deviceConfigTestViewModel.getMotorConfig(index + 1)
                                                                config.min_position = value
                                                                deviceConfigTestViewModel.updateMotorConfig(index + 1, config)
                                                                Qt.callLater(container.scrollView.restoreScrollPosition)
                                                            }
                                                        }
                                                    }
                                                }
                                            }
                                            
                                            // === 列3: 保护参数 ===
                                            ColumnLayout {
                                                Layout.fillWidth: true
                                                Layout.alignment: Qt.AlignTop
                                                spacing: 10
                                                
                                                Text {
                                                    text: "保护参数"
                                                    font.pixelSize: 13
                                                    font.bold: true
                                                    color: "#555"
                                                    Layout.alignment: Qt.AlignLeft
                                                }
                                                
                                                RowLayout {
                                                    Layout.fillWidth: true
                                                    spacing: 10
                                                    Text { 
                                                        text: "力矩:"
                                                        font.pixelSize: 12
                                                        Layout.preferredWidth: 45
                                                        Layout.alignment: Qt.AlignVCenter
                                                    }
                                                    SpinBox {
                                                        from: 0
                                                        to: 100
                                                        value: modelData.max_torque || 100
                                                        editable: true
                                                        Layout.preferredWidth: 130
                                                        Layout.preferredHeight: 35
                                                        
                                                        onValueModified: {
                                                            if (motorDelegate.componentCompleted) {
                                                                var container = motorDelegate.parent.parent.parent.parent
                                                                container.scrollView.saveScrollPosition()
                                                                var config = deviceConfigTestViewModel.getMotorConfig(index + 1)
                                                                config.max_torque = value
                                                                deviceConfigTestViewModel.updateMotorConfig(index + 1, config)
                                                                Qt.callLater(container.scrollView.restoreScrollPosition)
                                                            }
                                                        }
                                                    }
                                                    Text { 
                                                        text: "%"
                                                        font.pixelSize: 12
                                                        Layout.preferredWidth: 25
                                                        Layout.alignment: Qt.AlignVCenter
                                                    }
                                                }
                                                
                                                RowLayout {
                                                    Layout.fillWidth: true
                                                    spacing: 10
                                                    Text { 
                                                        text: "温度:"
                                                        font.pixelSize: 12
                                                        Layout.preferredWidth: 45
                                                        Layout.alignment: Qt.AlignVCenter
                                                    }
                                                    SpinBox {
                                                        from: 30
                                                        to: 100
                                                        value: modelData.max_temperature || 60
                                                        editable: true
                                                        Layout.preferredWidth: 130
                                                        Layout.preferredHeight: 35
                                                        
                                                        onValueModified: {
                                                            if (motorDelegate.componentCompleted) {
                                                                var container = motorDelegate.parent.parent.parent.parent
                                                                container.scrollView.saveScrollPosition()
                                                                var config = deviceConfigTestViewModel.getMotorConfig(index + 1)
                                                                config.max_temperature = value
                                                                deviceConfigTestViewModel.updateMotorConfig(index + 1, config)
                                                                Qt.callLater(container.scrollView.restoreScrollPosition)
                                                            }
                                                        }
                                                    }
                                                    Text { 
                                                        text: "°C"
                                                        font.pixelSize: 12
                                                        Layout.preferredWidth: 20
                                                        Layout.alignment: Qt.AlignVCenter
                                                    }
                                                }
                                            }
                                            
                                            // === 列4: 控制参数 ===
                                            ColumnLayout {
                                                Layout.fillWidth: true
                                                Layout.alignment: Qt.AlignTop
                                                spacing: 10
                                                
                                                Text {
                                                    text: "控制参数"
                                                    font.pixelSize: 13
                                                    font.bold: true
                                                    color: "#555"
                                                    Layout.alignment: Qt.AlignLeft
                                                }
                                                
                                                RowLayout {
                                                    Layout.fillWidth: true
                                                    spacing: 10
                                                    Text { 
                                                        text: "模式:"
                                                        font.pixelSize: 12
                                                        Layout.preferredWidth: 45
                                                        Layout.alignment: Qt.AlignVCenter
                                                    }
                                                    ComboBox {
                                                        id: controlModeCombo
                                                        model: ["速度控制", "位置控制", "力矩控制"]
                                                        currentIndex: modelData.control_mode || 0
                                                        Layout.preferredWidth: 130
                                                        Layout.preferredHeight: 35
                                                        font.pixelSize: 12
                                                        
                                                    onActivated: {
                                                        if (motorDelegate.componentCompleted) {
                                                            var container = motorDelegate.parent.parent.parent.parent
                                                            container.scrollView.saveScrollPosition()
                                                            var config = deviceConfigTestViewModel.getMotorConfig(index + 1)
                                                            config.control_mode = currentIndex
                                                            deviceConfigTestViewModel.updateMotorConfig(index + 1, config)
                                                            Qt.callLater(container.scrollView.restoreScrollPosition)
                                                        }
                                                    }
                                                    }
                                                }
                                                
                                                RowLayout {
                                                    Layout.fillWidth: true
                                                    spacing: 10
                                                    Text { 
                                                        text: "控制值:"
                                                        font.pixelSize: 12
                                                        Layout.preferredWidth: 45
                                                        Layout.alignment: Qt.AlignVCenter
                                                    }
                                                    SpinBox {
                                                        from: -10000
                                                        to: 10000
                                                        value: modelData.control_value || 0
                                                        editable: true
                                                        Layout.preferredWidth: 130
                                                        Layout.preferredHeight: 35
                                                        
                                                    onValueModified: {
                                                        if (motorDelegate.componentCompleted) {
                                                            var container = motorDelegate.parent.parent.parent.parent
                                                            container.scrollView.saveScrollPosition()
                                                            var config = deviceConfigTestViewModel.getMotorConfig(index + 1)
                                                            config.control_value = value
                                                            deviceConfigTestViewModel.updateMotorConfig(index + 1, config)
                                                            Qt.callLater(container.scrollView.restoreScrollPosition)
                                                        }
                                                    }
                                                    }
                                                }
                                            }
                                        }
                                        
                                        Item { Layout.preferredHeight: 5 }
                                    }
                                }
                            }
                        }
                    }
                }
            }
            
            // ========== Tab 2: 油缸配置 ==========
            Rectangle {
                color: "#fff"
                border.color: "#ddd"
                
                ListView {
                    id: cylinderListView
                    anchors.fill: parent
                    anchors.margins: 10
                    spacing: 10
                    clip: true
                    
                    model: deviceConfigTestViewModel.cylinderConfigs
                    
                    delegate: Rectangle {
                        width: cylinderListView.width
                        height: cylinderContent.height + 20
                        color: "#f9f9f9"
                        border.color: "#ccc"
                        radius: 4
                        
                        ColumnLayout {
                            id: cylinderContent
                            anchors.fill: parent
                            anchors.margins: 10
                            spacing: 8
                            
                            RowLayout {
                                Layout.fillWidth: true
                                
                                Text {
                                    text: "油缸 " + (index + 1)
                                    font.pixelSize: 16
                                    font.bold: true
                                    Layout.fillWidth: true
                                }
                                
                                Button {
                                    text: "重置"
                                    onClicked: deviceConfigTestViewModel.resetCylinderConfig(index + 1)
                                }
                            }
                            
                            Grid {
                                Layout.fillWidth: true
                                columns: 4
                                rowSpacing: 8
                                columnSpacing: 15
                                
                                Text { text: "设备ID:"; font.pixelSize: 14; font.bold: true }
                                Text { 
                                    text: modelData.device_id || (index + 1)
                                    font.pixelSize: 14
                                    color: "#2196F3"
                                }
                                Item { width: 1; height: 1 }
                                Item { width: 1; height: 1 }
                                
                                Text { text: "最大位置:"; font.pixelSize: 14 }
                                Text { 
                                    text: modelData.maxPosition || 100
                                    font.pixelSize: 14
                                    color: "#333"
                                }
                                
                                Text { text: "最小位置:"; font.pixelSize: 14 }
                                Text { 
                                    text: modelData.minPosition || 0
                                    font.pixelSize: 14
                                    color: "#333"
                                }
                                
                                Text { text: "安全边界:"; font.pixelSize: 14 }
                                Text { 
                                    text: modelData.safetyMargin || 5
                                    font.pixelSize: 14
                                    color: "#333"
                                }
                                
                                Text { text: "位置传感器:"; font.pixelSize: 14 }
                                Text { 
                                    text: modelData.hasPositionSensor ? "✓ 已启用" : "✗ 未启用"
                                    font.pixelSize: 14
                                    color: modelData.hasPositionSensor ? "#4CAF50" : "#F44336"
                                }
                            }
                        }
                    }
                }
            }
            
            // ========== Tab 3: 相机配置 ==========
            Rectangle {
                color: "#fff"
                border.color: "#ddd"
                
                ListView {
                    anchors.fill: parent
                    anchors.margins: 10
                    spacing: 10
                    clip: true
                    
                    model: deviceConfigTestViewModel.cameraConfigs
                    
                    delegate: Rectangle {
                        width: parent.width
                        height: cameraContent.height + 20
                        color: "#f9f9f9"
                        border.color: "#ccc"
                        radius: 4
                        
                        ColumnLayout {
                            id: cameraContent
                            anchors.fill: parent
                            anchors.margins: 10
                            spacing: 8
                            
                            Text {
                                text: "相机: " + (modelData.id || "")
                                font.pixelSize: 16
                                font.bold: true
                            }
                            
                            Grid {
                                Layout.fillWidth: true
                                columns: 2
                                rowSpacing: 8
                                columnSpacing: 15
                                
                                Text { text: "IP地址:"; font.pixelSize: 14 }
                                Text {
                                    text: modelData.ip || "未设置"
                                    font.pixelSize: 14
                                    color: "#333"
                                }
                                
                                Text { text: "端口:"; font.pixelSize: 14 }
                                Text {
                                    text: modelData.port || 37260
                                    font.pixelSize: 14
                                    color: "#333"
                                }
                                
                                Text { text: "RTSP URL:"; font.pixelSize: 14 }
                                Text {
                                    text: modelData.rtsp_url || "未设置"
                                    font.pixelSize: 12
                                    color: "#666"
                                    wrapMode: Text.WrapAnywhere
                                    Layout.preferredWidth: 400
                                }
                                
                                Text { text: "录像路径:"; font.pixelSize: 14 }
                                Text {
                                    text: modelData.recording_path || "未设置"
                                    font.pixelSize: 12
                                    color: "#666"
                                    wrapMode: Text.WrapAnywhere
                                    Layout.preferredWidth: 400
                                }
                                
                                Text { text: "云台速度 (Pan):"; font.pixelSize: 14 }
                                Text {
                                    text: modelData.panSpeed || 50
                                    font.pixelSize: 14
                                    color: "#333"
                                }
                                
                                Text { text: "云台速度 (Tilt):"; font.pixelSize: 14 }
                                Text {
                                    text: modelData.tiltSpeed || 50
                                    font.pixelSize: 14
                                    color: "#333"
                                }
                            }
                        }
                    }
                }
            }
            
            // ========== Tab 4: 串口配置 ==========
            Rectangle {
                color: "#fff"
                border.color: "#ddd"
                
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 20
                    spacing: 15
                    
                    Text {
                        text: "串口配置"
                        font.pixelSize: 18
                        font.bold: true
                    }
                    
                    GridLayout {
                        columns: 2
                        rowSpacing: 15
                        columnSpacing: 20
                        Layout.fillWidth: true
                        
                        Text { 
                            text: "端口名:"
                            font.pixelSize: 14
                            font.bold: true
                            Layout.preferredWidth: 80
                        }
                        TextField {
                            id: portNameField
                            text: deviceConfigTestViewModel.serialPortConfig.portname || "/dev/ttyUSB0"
                            font.pixelSize: 14
                            Layout.preferredWidth: 200
                            placeholderText: "例如: /dev/ttyUSB0"
                            
                            property bool initialized: false
                            Component.onCompleted: {
                                Qt.callLater(function() { initialized = true })
                            }
                            
                            onEditingFinished: {
                                if (initialized) {
                                    var config = deviceConfigTestViewModel.serialPortConfig
                                    config.portname = text
                                    deviceConfigTestViewModel.updateSerialPortConfig(config)
                                }
                            }
                        }
                        
                        Text { 
                            text: "波特率:"
                            font.pixelSize: 14
                            Layout.preferredWidth: 80
                        }
                        ComboBox {
                            model: [9600, 19200, 38400, 57600, 115200, 230400, 460800]
                            currentIndex: {
                                var baudrate = deviceConfigTestViewModel.serialPortConfig.baudrate || 115200
                                return model.indexOf(baudrate)
                            }
                            Layout.preferredWidth: 200
                            onActivated: {
                                var config = deviceConfigTestViewModel.serialPortConfig
                                config.baudrate = model[currentIndex]
                                deviceConfigTestViewModel.updateSerialPortConfig(config)
                            }
                        }
                        
                        Text { 
                            text: "数据位:"
                            font.pixelSize: 14
                            Layout.preferredWidth: 80
                        }
                        ComboBox {
                            model: [5, 6, 7, 8]
                            currentIndex: {
                                var databit = deviceConfigTestViewModel.serialPortConfig.databit || 8
                                return model.indexOf(databit)
                            }
                            Layout.preferredWidth: 200
                            onActivated: {
                                var config = deviceConfigTestViewModel.serialPortConfig
                                config.databit = model[currentIndex]
                                deviceConfigTestViewModel.updateSerialPortConfig(config)
                            }
                        }
                        
                        Text { 
                            text: "停止位:"
                            font.pixelSize: 14
                            Layout.preferredWidth: 80
                        }
                        ComboBox {
                            model: [1, 1.5, 2]
                            currentIndex: {
                                var stopbit = deviceConfigTestViewModel.serialPortConfig.stopbit || 1
                                return model.indexOf(stopbit)
                            }
                            Layout.preferredWidth: 200
                            onActivated: {
                                var config = deviceConfigTestViewModel.serialPortConfig
                                config.stopbit = model[currentIndex]
                                deviceConfigTestViewModel.updateSerialPortConfig(config)
                            }
                        }
                        
                        Text { 
                            text: "校验位:"
                            font.pixelSize: 14
                            Layout.preferredWidth: 80
                        }
                        ComboBox {
                            model: ["无", "奇校验", "偶校验"]
                            currentIndex: {
                                var checkbit = deviceConfigTestViewModel.serialPortConfig.checkbit || "无"
                                return model.indexOf(checkbit)
                            }
                            Layout.preferredWidth: 200
                            onActivated: {
                                var config = deviceConfigTestViewModel.serialPortConfig
                                config.checkbit = model[currentIndex]
                                deviceConfigTestViewModel.updateSerialPortConfig(config)
                            }
                        }
                    }
                    
                    Item { Layout.fillHeight: true }
                }
            }
            
            // ========== Tab 5: 手柄配置 ==========
            Rectangle {
                color: "#fff"
                border.color: "#ddd"
                
                Flickable {
                    anchors.fill: parent
                    anchors.margins: 10
                    clip: true
                    contentWidth: joystickContentColumn.width
                    contentHeight: joystickContentColumn.height
                    
                    ScrollBar.vertical: ScrollBar {
                        policy: ScrollBar.AsNeeded
                    }
                    
                    ColumnLayout {
                        id: joystickContentColumn
                        width: parent.width - 30
                        spacing: 15
                        
                        // 左手柄配置
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: leftJoystickContent.height + 20
                            color: "#f9f9f9"
                            border.color: "#2196F3"
                            border.width: 2
                            radius: 8
                            
                            ColumnLayout {
                                id: leftJoystickContent
                                anchors.fill: parent
                                anchors.margins: 15
                                spacing: 12
                                
                                // 标题栏
                                RowLayout {
                                    Layout.fillWidth: true
                                    
                                    Rectangle {
                                        Layout.preferredWidth: 40
                                        Layout.preferredHeight: 40
                                        radius: 20
                                        color: "#2196F3"
                                        
                                        Text {
                                            anchors.centerIn: parent
                                            text: "L"
                                            font.pixelSize: 18
                                            font.bold: true
                                            color: "white"
                                        }
                                    }
                                    
                                    Text {
                                        text: "左手柄配置"
                                        font.pixelSize: 16
                                        font.bold: true
                                        color: "#333"
                                        Layout.fillWidth: true
                                    }
                                    
                                    Button {
                                        text: "重置"
                                        Layout.preferredHeight: 32
                                        onClicked: {
                                            // TODO: 实现左手柄重置功能
                                            console.log("重置左手柄配置")
                                        }
                                    }
                                }
                                
                                // 基本信息
                                GridLayout {
                                    Layout.fillWidth: true
                                    columns: 2
                                    rowSpacing: 10
                                    columnSpacing: 20
                                    
                                    Text { text: "设备ID:"; font.pixelSize: 14; font.bold: true }
                                    Text { 
                                        text: "0"
                                        font.pixelSize: 14
                                        color: "#2196F3"
                                    }
                                    
                                    Text { text: "USB端口:"; font.pixelSize: 14; font.bold: true }
                                    Text { 
                                        text: "3-2"
                                        font.pixelSize: 14
                                        color: "#333"
                                    }
                                    
                                    Text { text: "设备名称:"; font.pixelSize: 14; font.bold: true }
                                    TextField {
                                        text: "左手柄"
                                        font.pixelSize: 14
                                        Layout.preferredWidth: 200
                                        placeholderText: "输入手柄名称"
                                        
                                        onEditingFinished: {
                                            // TODO: 更新手柄名称
                                            console.log("更新左手柄名称:", text)
                                        }
                                    }
                                }
                                
                                // 按钮映射
                                GroupBox {
                                    title: "按钮映射"
                                    Layout.fillWidth: true
                                    font.pixelSize: 14
                                    font.bold: true
                                    
                                    GridLayout {
                                        anchors.fill: parent
                                        columns: 4
                                        rowSpacing: 8
                                        columnSpacing: 15
                                        
                                        Text { text: "按钮"; font.pixelSize: 12; font.bold: true }
                                        Text { text: "目标设备"; font.pixelSize: 12; font.bold: true }
                                        Text { text: "缩放"; font.pixelSize: 12; font.bold: true }
                                        Text { text: "反转"; font.pixelSize: 12; font.bold: true }
                                        
                                        Text { text: "按钮0"; font.pixelSize: 12 }
                                        ComboBox {
                                            model: ["电机1", "电机2", "电机3", "电机4", "电机5", "电机6"]
                                            currentIndex: 0
                                            Layout.preferredWidth: 100
                                            font.pixelSize: 11
                                            
                                            onActivated: {
                                                // TODO: 更新按钮0映射
                                                console.log("按钮0映射到:", model[currentIndex])
                                            }
                                        }
                                        SpinBox {
                                            from: 0
                                            to: 200
                                            value: 100
                                            Layout.preferredWidth: 80
                                            font.pixelSize: 11
                                            
                                            onValueModified: {
                                                // TODO: 更新按钮0缩放
                                                console.log("按钮0缩放:", value)
                                            }
                                        }
                                        Text { 
                                            text: "%"
                                            font.pixelSize: 11
                                            Layout.preferredWidth: 15
                                            Layout.alignment: Qt.AlignVCenter
                                        }
                                        CheckBox {
                                            checked: false
                                            
                                            onToggled: {
                                                // TODO: 更新按钮0反转
                                                console.log("按钮0反转:", checked)
                                            }
                                        }
                                        
                                        Text { text: "按钮1"; font.pixelSize: 12 }
                                        ComboBox {
                                            model: ["电机1", "电机2", "电机3", "电机4", "电机5", "电机6"]
                                            currentIndex: 0
                                            Layout.preferredWidth: 100
                                            font.pixelSize: 11
                                            
                                            onActivated: {
                                                // TODO: 更新按钮1映射
                                                console.log("按钮1映射到:", model[currentIndex])
                                            }
                                        }
                                        SpinBox {
                                            from: 0
                                            to: 200
                                            value: 100
                                            Layout.preferredWidth: 80
                                            font.pixelSize: 11
                                            
                                            onValueModified: {
                                                // TODO: 更新按钮1缩放
                                                console.log("按钮1缩放:", value)
                                            }
                                        }
                                        Text { 
                                            text: "%"
                                            font.pixelSize: 11
                                            Layout.preferredWidth: 15
                                            Layout.alignment: Qt.AlignVCenter
                                        }
                                        CheckBox {
                                            checked: true
                                            
                                            onToggled: {
                                                // TODO: 更新按钮1反转
                                                console.log("按钮1反转:", checked)
                                            }
                                        }
                                        
                                        Text { text: "按钮2"; font.pixelSize: 12 }
                                        ComboBox {
                                            model: ["电机1", "电机2", "电机3", "电机4", "电机5", "电机6"]
                                            currentIndex: 1
                                            Layout.preferredWidth: 100
                                            font.pixelSize: 11
                                            
                                            onActivated: {
                                                // TODO: 更新按钮2映射
                                                console.log("按钮2映射到:", model[currentIndex])
                                            }
                                        }
                                        SpinBox {
                                            from: 0
                                            to: 200
                                            value: 100
                                            Layout.preferredWidth: 80
                                            font.pixelSize: 11
                                            
                                            onValueModified: {
                                                // TODO: 更新按钮2缩放
                                                console.log("按钮2缩放:", value)
                                            }
                                        }
                                        Text { 
                                            text: "%"
                                            font.pixelSize: 11
                                            Layout.preferredWidth: 15
                                            Layout.alignment: Qt.AlignVCenter
                                        }
                                        CheckBox {
                                            checked: false
                                            
                                            onToggled: {
                                                // TODO: 更新按钮2反转
                                                console.log("按钮2反转:", checked)
                                            }
                                        }
                                        
                                        Text { text: "按钮3"; font.pixelSize: 12 }
                                        ComboBox {
                                            model: ["电机1", "电机2", "电机3", "电机4", "电机5", "电机6"]
                                            currentIndex: 1
                                            Layout.preferredWidth: 100
                                            font.pixelSize: 11
                                            
                                            onActivated: {
                                                // TODO: 更新按钮3映射
                                                console.log("按钮3映射到:", model[currentIndex])
                                            }
                                        }
                                        SpinBox {
                                            from: 0
                                            to: 200
                                            value: 100
                                            Layout.preferredWidth: 80
                                            font.pixelSize: 11
                                            
                                            onValueModified: {
                                                // TODO: 更新按钮3缩放
                                                console.log("按钮3缩放:", value)
                                            }
                                        }
                                        Text { 
                                            text: "%"
                                            font.pixelSize: 11
                                            Layout.preferredWidth: 15
                                            Layout.alignment: Qt.AlignVCenter
                                        }
                                        CheckBox {
                                            checked: true
                                            
                                            onToggled: {
                                                // TODO: 更新按钮3反转
                                                console.log("按钮3反转:", checked)
                                            }
                                        }
                                    }
                                }
                                
                                // 轴映射
                                GroupBox {
                                    title: "轴映射"
                                    Layout.fillWidth: true
                                    font.pixelSize: 14
                                    font.bold: true
                                    
                                    GridLayout {
                                        anchors.fill: parent
                                        columns: 4
                                        rowSpacing: 8
                                        columnSpacing: 15
                                        
                                        Text { text: "轴"; font.pixelSize: 12; font.bold: true }
                                        Text { text: "目标设备"; font.pixelSize: 12; font.bold: true }
                                        Text { text: "缩放"; font.pixelSize: 12; font.bold: true }
                                        Text { text: "反转"; font.pixelSize: 12; font.bold: true }
                                        
                                        Text { text: "X轴(0)"; font.pixelSize: 12 }
                                        ComboBox {
                                            model: ["电机1", "电机2", "电机3", "电机4", "电机5", "电机6"]
                                            currentIndex: 0
                                            Layout.preferredWidth: 100
                                            font.pixelSize: 11
                                            
                                            onActivated: {
                                                // TODO: 更新X轴映射
                                                console.log("X轴映射到:", model[currentIndex])
                                            }
                                        }
                                        SpinBox {
                                            from: 0
                                            to: 200
                                            value: 100
                                            Layout.preferredWidth: 80
                                            font.pixelSize: 11
                                            
                                            onValueModified: {
                                                // TODO: 更新X轴缩放
                                                console.log("X轴缩放:", value)
                                            }
                                        }
                                        Text { 
                                            text: "%"
                                            font.pixelSize: 11
                                            Layout.preferredWidth: 15
                                            Layout.alignment: Qt.AlignVCenter
                                        }
                                        CheckBox {
                                            checked: false
                                            
                                            onToggled: {
                                                // TODO: 更新X轴反转
                                                console.log("X轴反转:", checked)
                                            }
                                        }
                                        
                                        Text { text: "Y轴(1)"; font.pixelSize: 12 }
                                        ComboBox {
                                            model: ["电机1", "电机2", "电机3", "电机4", "电机5", "电机6"]
                                            currentIndex: 1
                                            Layout.preferredWidth: 100
                                            font.pixelSize: 11
                                            
                                            onActivated: {
                                                // TODO: 更新Y轴映射
                                                console.log("Y轴映射到:", model[currentIndex])
                                            }
                                        }
                                        SpinBox {
                                            from: 0
                                            to: 200
                                            value: 100
                                            Layout.preferredWidth: 80
                                            font.pixelSize: 11
                                            
                                            onValueModified: {
                                                // TODO: 更新Y轴缩放
                                                console.log("Y轴缩放:", value)
                                            }
                                        }
                                        Text { 
                                            text: "%"
                                            font.pixelSize: 11
                                            Layout.preferredWidth: 15
                                            Layout.alignment: Qt.AlignVCenter
                                        }
                                        CheckBox {
                                            checked: false
                                            
                                            onToggled: {
                                                // TODO: 更新Y轴反转
                                                console.log("Y轴反转:", checked)
                                            }
                                        }
                                    }
                                }
                            }
                        }
                        
                        // 右手柄配置
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: rightJoystickContent.height + 20
                            color: "#f9f9f9"
                            border.color: "#FF9800"
                            border.width: 2
                            radius: 8
                            
                            ColumnLayout {
                                id: rightJoystickContent
                                anchors.fill: parent
                                anchors.margins: 15
                                spacing: 12
                                
                                // 标题栏
                                RowLayout {
                                    Layout.fillWidth: true
                                    
                                    Rectangle {
                                        Layout.preferredWidth: 40
                                        Layout.preferredHeight: 40
                                        radius: 20
                                        color: "#FF9800"
                                        
                                        Text {
                                            anchors.centerIn: parent
                                            text: "R"
                                            font.pixelSize: 18
                                            font.bold: true
                                            color: "white"
                                        }
                                    }
                                    
                                    Text {
                                        text: "右手柄配置"
                                        font.pixelSize: 16
                                        font.bold: true
                                        color: "#333"
                                        Layout.fillWidth: true
                                    }
                                    
                                    Button {
                                        text: "重置"
                                        Layout.preferredHeight: 32
                                        onClicked: {
                                            // TODO: 实现右手柄重置功能
                                            console.log("重置右手柄配置")
                                        }
                                    }
                                }
                                
                                // 基本信息
                                GridLayout {
                                    Layout.fillWidth: true
                                    columns: 2
                                    rowSpacing: 10
                                    columnSpacing: 20
                                    
                                    Text { text: "设备ID:"; font.pixelSize: 14; font.bold: true }
                                    Text { 
                                        text: "1"
                                        font.pixelSize: 14
                                        color: "#FF9800"
                                    }
                                    
                                    Text { text: "USB端口:"; font.pixelSize: 14; font.bold: true }
                                    Text { 
                                        text: "3-3"
                                        font.pixelSize: 14
                                        color: "#333"
                                    }
                                    
                                    Text { text: "设备名称:"; font.pixelSize: 14; font.bold: true }
                                    TextField {
                                        text: "右手柄"
                                        font.pixelSize: 14
                                        Layout.preferredWidth: 200
                                        placeholderText: "输入手柄名称"
                                        
                                        onEditingFinished: {
                                            // TODO: 更新手柄名称
                                            console.log("更新右手柄名称:", text)
                                        }
                                    }
                                }
                                
                                // 按钮映射
                                GroupBox {
                                    title: "按钮映射"
                                    Layout.fillWidth: true
                                    font.pixelSize: 14
                                    font.bold: true
                                    
                                    GridLayout {
                                        anchors.fill: parent
                                        columns: 4
                                        rowSpacing: 8
                                        columnSpacing: 15
                                        
                                        Text { text: "按钮"; font.pixelSize: 12; font.bold: true }
                                        Text { text: "目标设备"; font.pixelSize: 12; font.bold: true }
                                        Text { text: "缩放"; font.pixelSize: 12; font.bold: true }
                                        Text { text: "反转"; font.pixelSize: 12; font.bold: true }
                                        
                                        Text { text: "按钮0"; font.pixelSize: 12 }
                                        ComboBox {
                                            model: ["电机1", "电机2", "电机3", "电机4", "电机5", "电机6"]
                                            currentIndex: 3
                                            Layout.preferredWidth: 100
                                            font.pixelSize: 11
                                            
                                            onActivated: {
                                                // TODO: 更新按钮0映射
                                                console.log("右手柄按钮0映射到:", model[currentIndex])
                                            }
                                        }
                                        SpinBox {
                                            from: 0
                                            to: 200
                                            value: 100
                                            Layout.preferredWidth: 80
                                            font.pixelSize: 11
                                            
                                            onValueModified: {
                                                // TODO: 更新按钮0缩放
                                                console.log("右手柄按钮0缩放:", value)
                                            }
                                        }
                                        Text { 
                                            text: "%"
                                            font.pixelSize: 11
                                            Layout.preferredWidth: 15
                                            Layout.alignment: Qt.AlignVCenter
                                        }
                                        CheckBox {
                                            checked: false
                                            
                                            onToggled: {
                                                // TODO: 更新按钮0反转
                                                console.log("右手柄按钮0反转:", checked)
                                            }
                                        }
                                        
                                        Text { text: "按钮1"; font.pixelSize: 12 }
                                        ComboBox {
                                            model: ["电机1", "电机2", "电机3", "电机4", "电机5", "电机6"]
                                            currentIndex: 3
                                            Layout.preferredWidth: 100
                                            font.pixelSize: 11
                                            
                                            onActivated: {
                                                // TODO: 更新按钮1映射
                                                console.log("右手柄按钮1映射到:", model[currentIndex])
                                            }
                                        }
                                        SpinBox {
                                            from: 0
                                            to: 200
                                            value: 100
                                            Layout.preferredWidth: 80
                                            font.pixelSize: 11
                                            
                                            onValueModified: {
                                                // TODO: 更新按钮1缩放
                                                console.log("右手柄按钮1缩放:", value)
                                            }
                                        }
                                        Text { 
                                            text: "%"
                                            font.pixelSize: 11
                                            Layout.preferredWidth: 15
                                            Layout.alignment: Qt.AlignVCenter
                                        }
                                        CheckBox {
                                            checked: true
                                            
                                            onToggled: {
                                                // TODO: 更新按钮1反转
                                                console.log("右手柄按钮1反转:", checked)
                                            }
                                        }
                                        
                                        Text { text: "按钮2"; font.pixelSize: 12 }
                                        ComboBox {
                                            model: ["电机1", "电机2", "电机3", "电机4", "电机5", "电机6"]
                                            currentIndex: 4
                                            Layout.preferredWidth: 100
                                            font.pixelSize: 11
                                            
                                            onActivated: {
                                                // TODO: 更新按钮2映射
                                                console.log("右手柄按钮2映射到:", model[currentIndex])
                                            }
                                        }
                                        SpinBox {
                                            from: 0
                                            to: 200
                                            value: 100
                                            Layout.preferredWidth: 80
                                            font.pixelSize: 11
                                            
                                            onValueModified: {
                                                // TODO: 更新按钮2缩放
                                                console.log("右手柄按钮2缩放:", value)
                                            }
                                        }
                                        Text { 
                                            text: "%"
                                            font.pixelSize: 11
                                            Layout.preferredWidth: 15
                                            Layout.alignment: Qt.AlignVCenter
                                        }
                                        CheckBox {
                                            checked: false
                                            
                                            onToggled: {
                                                // TODO: 更新按钮2反转
                                                console.log("右手柄按钮2反转:", checked)
                                            }
                                        }
                                        
                                        Text { text: "按钮3"; font.pixelSize: 12 }
                                        ComboBox {
                                            model: ["电机1", "电机2", "电机3", "电机4", "电机5", "电机6"]
                                            currentIndex: 4
                                            Layout.preferredWidth: 100
                                            font.pixelSize: 11
                                            
                                            onActivated: {
                                                // TODO: 更新按钮3映射
                                                console.log("右手柄按钮3映射到:", model[currentIndex])
                                            }
                                        }
                                        SpinBox {
                                            from: 0
                                            to: 200
                                            value: 100
                                            Layout.preferredWidth: 80
                                            font.pixelSize: 11
                                            
                                            onValueModified: {
                                                // TODO: 更新按钮3缩放
                                                console.log("右手柄按钮3缩放:", value)
                                            }
                                        }
                                        Text { 
                                            text: "%"
                                            font.pixelSize: 11
                                            Layout.preferredWidth: 15
                                            Layout.alignment: Qt.AlignVCenter
                                        }
                                        CheckBox {
                                            checked: true
                                            
                                            onToggled: {
                                                // TODO: 更新按钮3反转
                                                console.log("右手柄按钮3反转:", checked)
                                            }
                                        }
                                    }
                                }
                                
                                // 轴映射
                                GroupBox {
                                    title: "轴映射"
                                    Layout.fillWidth: true
                                    font.pixelSize: 14
                                    font.bold: true
                                    
                                    GridLayout {
                                        anchors.fill: parent
                                        columns: 4
                                        rowSpacing: 8
                                        columnSpacing: 15
                                        
                                        Text { text: "轴"; font.pixelSize: 12; font.bold: true }
                                        Text { text: "目标设备"; font.pixelSize: 12; font.bold: true }
                                        Text { text: "缩放"; font.pixelSize: 12; font.bold: true }
                                        Text { text: "反转"; font.pixelSize: 12; font.bold: true }
                                        
                                        Text { text: "X轴(0)"; font.pixelSize: 12 }
                                        ComboBox {
                                            model: ["电机1", "电机2", "电机3", "电机4", "电机5", "电机6"]
                                            currentIndex: 3
                                            Layout.preferredWidth: 100
                                            font.pixelSize: 11
                                            
                                            onActivated: {
                                                // TODO: 更新X轴映射
                                                console.log("右手柄X轴映射到:", model[currentIndex])
                                            }
                                        }
                                        SpinBox {
                                            from: 0
                                            to: 200
                                            value: 100
                                            Layout.preferredWidth: 80
                                            font.pixelSize: 11
                                            
                                            onValueModified: {
                                                // TODO: 更新X轴缩放
                                                console.log("右手柄X轴缩放:", value)
                                            }
                                        }
                                        Text { 
                                            text: "%"
                                            font.pixelSize: 11
                                            Layout.preferredWidth: 15
                                            Layout.alignment: Qt.AlignVCenter
                                        }
                                        CheckBox {
                                            checked: false
                                            
                                            onToggled: {
                                                // TODO: 更新X轴反转
                                                console.log("右手柄X轴反转:", checked)
                                            }
                                        }
                                        
                                        Text { text: "Y轴(1)"; font.pixelSize: 12 }
                                        ComboBox {
                                            model: ["电机1", "电机2", "电机3", "电机4", "电机5", "电机6"]
                                            currentIndex: 4
                                            Layout.preferredWidth: 100
                                            font.pixelSize: 11
                                            
                                            onActivated: {
                                                // TODO: 更新Y轴映射
                                                console.log("右手柄Y轴映射到:", model[currentIndex])
                                            }
                                        }
                                        SpinBox {
                                            from: 0
                                            to: 200
                                            value: 100
                                            Layout.preferredWidth: 80
                                            font.pixelSize: 11
                                            
                                            onValueModified: {
                                                // TODO: 更新Y轴缩放
                                                console.log("右手柄Y轴缩放:", value)
                                            }
                                        }
                                        Text { 
                                            text: "%"
                                            font.pixelSize: 11
                                            Layout.preferredWidth: 15
                                            Layout.alignment: Qt.AlignVCenter
                                        }
                                        CheckBox {
                                            checked: false
                                            
                                            onToggled: {
                                                // TODO: 更新Y轴反转
                                                console.log("右手柄Y轴反转:", checked)
                                            }
                                        }
                                    }
                                }
                            }
                        }
                        
                        // 操作按钮
                        RowLayout {
                            Layout.fillWidth: true
                            Layout.topMargin: 10
                            spacing: 15
                            
                            Button {
                                text: "应用配置"
                                highlighted: true
                                Layout.preferredHeight: 40
                                Layout.preferredWidth: 120
                                
                                onClicked: {
                                    // TODO: 应用手柄配置
                                    console.log("应用手柄配置")
                                }
                            }
                            
                            Button {
                                text: "测试映射"
                                Layout.preferredHeight: 40
                                Layout.preferredWidth: 120
                                
                                onClicked: {
                                    // TODO: 测试手柄映射
                                    console.log("测试手柄映射")
                                }
                            }
                            
                            Button {
                                text: "恢复默认"
                                Layout.preferredHeight: 40
                                Layout.preferredWidth: 120
                                
                                onClicked: {
                                    // TODO: 恢复默认配置
                                    console.log("恢复默认手柄配置")
                                }
                            }
                            
                            Item { Layout.fillWidth: true }
                        }
                    }
                }
            }
        }
    }
    
    // ========== 验证对话框 ==========
    Dialog {
        id: validationDialog
        title: "配置验证"
        x: (parent.width - width) / 2
        y: (parent.height - height) / 2
        width: 500
        height: 300
        modal: true
        
        property string text: ""
        
        ScrollView {
            anchors.fill: parent
            
            TextArea {
                text: validationDialog.text
                font.pixelSize: 14
                readOnly: true
                wrapMode: TextArea.Wrap
                selectByMouse: true
            }
        }
        
        standardButtons: Dialog.Ok
    }
    
    // ========== 重置确认对话框 ==========
    Dialog {
        id: resetDialog
        title: "确认重置"
        x: (parent.width - width) / 2
        y: (parent.height - height) / 2
        modal: true
        
        Text {
            text: "确定要将所有配置重置为默认值吗？\n此操作不可撤销。"
            font.pixelSize: 14
        }
        
        standardButtons: Dialog.Yes | Dialog.No
        
        onAccepted: deviceConfigTestViewModel.resetAllToDefaults()
    }
}

