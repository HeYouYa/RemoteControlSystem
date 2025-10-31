import QtQuick 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12
import "../../components"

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
                                
                                property int motorIndex: index
                                property bool expanded: {
                                    var container = parent.parent.parent.parent
                                    return container.motorExpandedStates ? container.motorExpandedStates[motorIndex] : false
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
                                                    text: motorDelegate.motorIndex + 1
                                                    font.pixelSize: 16
                                                    font.bold: true
                                                    color: "white"
                                                }
                                                
                                                MouseArea {
                                                    anchors.fill: parent
                                                    onClicked: {
                                                        var container = motorDelegate.parent.parent.parent.parent
                                                        var newStates = container.motorExpandedStates.slice()
                                                        newStates[motorDelegate.motorIndex] = !newStates[motorDelegate.motorIndex]
                                                        container.motorExpandedStates = newStates
                                                    }
                                                    cursorShape: Qt.PointingHandCursor
                                                }
                                            }
                                            
                                            // 电机标题
                                            Text {
                                                text: "电机 " + (motorDelegate.motorIndex + 1)
                                                font.pixelSize: 15
                                                font.bold: true
                                                color: "#333"
                                                Layout.alignment: Qt.AlignVCenter
                                                
                                                MouseArea {
                                                    anchors.fill: parent
                                                    onClicked: {
                                                        var container = motorDelegate.parent.parent.parent.parent
                                                        var newStates = container.motorExpandedStates.slice()
                                                        newStates[motorDelegate.motorIndex] = !newStates[motorDelegate.motorIndex]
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
                                                    deviceConfigTestViewModel.resetMotorConfig(motorDelegate.motorIndex + 1)
                                                }
                                                
                                                MouseArea {
                                                    anchors.fill: parent
                                                    onClicked: {
                                                        deviceConfigTestViewModel.resetMotorConfig(motorDelegate.motorIndex + 1)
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
                                                        newStates[motorDelegate.motorIndex] = !newStates[motorDelegate.motorIndex]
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
                                                                console.log("修改电机" + (motorDelegate.motorIndex + 1) + "的控制模式为:", currentIndex)
                                                                var container = motorDelegate.parent.parent.parent.parent
                                                                container.scrollView.saveScrollPosition()
                                                                var config = deviceConfigTestViewModel.getMotorConfig(motorDelegate.motorIndex + 1)
                                                                config.control_mode = currentIndex
                                                                deviceConfigTestViewModel.updateMotorConfig(motorDelegate.motorIndex + 1, config)
                                                                Qt.callLater(container.scrollView.restoreScrollPosition)
                                                            }
                                                        }
                                                    }
                                                }
                                                
                                                // 速度控制值
                                                RowLayout {
                                                    Layout.fillWidth: true
                                                    spacing: 10
                                                    visible: controlModeCombo.currentIndex === 0
                                                    Text {
                                                        text: "速度值:"
                                                        font.pixelSize: 12
                                                        Layout.preferredWidth: 45
                                                        Layout.alignment: Qt.AlignVCenter
                                                    }
                                                    SpinBox {
                                                        from: -10000
                                                        to: 10000
                                                        value: modelData.speed_value || 0
                                                        editable: true
                                                        Layout.preferredWidth: 110
                                                        Layout.preferredHeight: 35
                                                        
                                                        onValueModified: {
                                                            if (motorDelegate.componentCompleted) {
                                                                var container = motorDelegate.parent.parent.parent.parent
                                                                container.scrollView.saveScrollPosition()
                                                                var config = deviceConfigTestViewModel.getMotorConfig(index + 1)
                                                                config.speed_value = value
                                                                deviceConfigTestViewModel.updateMotorConfig(index + 1, config)
                                                                Qt.callLater(container.scrollView.restoreScrollPosition)
                                                            }
                                                        }
                                                    }
                                                    Text {
                                                        text: "RPM"
                                                        font.pixelSize: 12
                                                        Layout.preferredWidth: 20
                                                        Layout.alignment: Qt.AlignVCenter
                                                    }
                                                }
                                                
                                                // 位置控制值
                                                RowLayout {
                                                    Layout.fillWidth: true
                                                    spacing: 10
                                                    visible: controlModeCombo.currentIndex === 1
                                                    Text {
                                                        text: "位置值:"
                                                        font.pixelSize: 12
                                                        Layout.preferredWidth: 45
                                                        Layout.alignment: Qt.AlignVCenter
                                                    }
                                                    SpinBox {
                                                        from: -10000
                                                        to: 10000
                                                        value: modelData.position_value || 0
                                                        editable: true
                                                        Layout.preferredWidth: 110
                                                        Layout.preferredHeight: 35
                                                        
                                                        onValueModified: {
                                                            if (motorDelegate.componentCompleted) {
                                                                var container = motorDelegate.parent.parent.parent.parent
                                                                container.scrollView.saveScrollPosition()
                                                                var config = deviceConfigTestViewModel.getMotorConfig(index + 1)
                                                                config.position_value = value
                                                                deviceConfigTestViewModel.updateMotorConfig(index + 1, config)
                                                                Qt.callLater(container.scrollView.restoreScrollPosition)
                                                            }
                                                        }
                                                    }
                                                    Text {
                                                        text: "mm"
                                                        font.pixelSize: 12
                                                        Layout.preferredWidth: 20
                                                        Layout.alignment: Qt.AlignVCenter
                                                    }
                                                }
                                                
                                                // 力矩控制值
                                                RowLayout {
                                                    Layout.fillWidth: true
                                                    spacing: 10
                                                    visible: controlModeCombo.currentIndex === 2
                                                    Text {
                                                        text: "力矩值:"
                                                        font.pixelSize: 12
                                                        Layout.preferredWidth: 45
                                                        Layout.alignment: Qt.AlignVCenter
                                                    }
                                                    SpinBox {
                                                        from: 0
                                                        to: 100
                                                        value: modelData.torque_value || 0
                                                        editable: true
                                                        Layout.preferredWidth: 110
                                                        Layout.preferredHeight: 35
                                                        
                                                        onValueModified: {
                                                            if (motorDelegate.componentCompleted) {
                                                                var container = motorDelegate.parent.parent.parent.parent
                                                                container.scrollView.saveScrollPosition()
                                                                var config = deviceConfigTestViewModel.getMotorConfig(index + 1)
                                                                config.torque_value = value
                                                                deviceConfigTestViewModel.updateMotorConfig(index + 1, config)
                                                                Qt.callLater(container.scrollView.restoreScrollPosition)
                                                            }
                                                        }
                                                    }
                                                    Text {
                                                        text: "%"
                                                        font.pixelSize: 12
                                                        Layout.preferredWidth: 20
                                                        Layout.alignment: Qt.AlignVCenter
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
                
                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 20
                    spacing: 20
                    
                    // 左手柄配置
                    JoystickConfigPanel {
                        joystickName: "左手柄"
                        joystickId: 0
                        usbPort: "3-2"
                        isLeft: true
                        themeColor: "#2196F3"
                        backgroundColor: "#f0f8ff"
                        joystickConfig: deviceConfigTestViewModel.leftJoystickConfig
                    }
                    
                    // 右手柄配置
                    JoystickConfigPanel {
                        joystickName: "右手柄"
                        joystickId: 1
                        usbPort: "3-3"
                        isLeft: false
                        themeColor: "#FF9800"
                        backgroundColor: "#fff8f0"
                        joystickConfig: deviceConfigTestViewModel.rightJoystickConfig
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
    
    // ========== 配置保存结果对话框 ==========
    Dialog {
        id: saveResultDialog
        title: "保存结果"
        x: (parent.width - width) / 2
        y: (parent.height - height) / 2
        width: 400
        modal: true
        
        property string message: ""
        property bool isSuccess: true
        
        ColumnLayout {
            anchors.fill: parent
            spacing: 15
            
            // 图标 + 消息
            RowLayout {
                Layout.fillWidth: true
                spacing: 15
                
                Text {
                    text: saveResultDialog.isSuccess ? "✓" : "✗"
                    font.pixelSize: 36
                    color: saveResultDialog.isSuccess ? "#4caf50" : "#f44336"
                }
                
                Text {
                    text: saveResultDialog.message
                    font.pixelSize: 14
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }
            }
        }
        
        standardButtons: Dialog.Ok
    }
    
    // ========== 监听配置保存信号 ==========
    Connections {
        target: deviceConfigTestViewModel
        
        function onConfigSaved(success, message) {
            saveResultDialog.isSuccess = success
            saveResultDialog.message = message
            saveResultDialog.open()
        }
    }
}
