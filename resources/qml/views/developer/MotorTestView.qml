import QtQuick 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12

Item {
    id: root
    
    signal backRequested()
    
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 15
        
        // 标题栏
        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            
            Button {
                text: "← 返回"
                onClicked: root.backRequested()
            }
            
            Label {
                text: "电机测试调试界面"
                font.pixelSize: 24
                font.bold: true
                Layout.fillWidth: true
            }
        }
        
        // 状态栏
        Rectangle {
            Layout.fillWidth: true
            height: 40
            color: motorTestViewModel.hasError ? "#ffebee" : 
                   motorTestViewModel.isRunning ? "#e8f5e9" : "#f5f5f5"
            border.color: motorTestViewModel.hasError ? "#f44336" : 
                         motorTestViewModel.isRunning ? "#4caf50" : "#bdbdbd"
            border.width: 1
            radius: 4
            
            RowLayout {
                anchors.fill: parent
                anchors.margins: 10
                spacing: 20
                
                Label {
                    text: "状态:"
                    font.bold: true
                }
                
                Label {
                    text: motorTestViewModel.statusMessage
                    Layout.fillWidth: true
                }
                
                Label {
                    text: motorTestViewModel.motorStatus
                    font.bold: true
                    color: motorTestViewModel.hasError ? "#f44336" : 
                           motorTestViewModel.isRunning ? "#4caf50" : "#757575"
                }
            }
        }
        
        // 主内容区域
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 15
            
            // 左侧控制面板 - 可滚动
            Rectangle {
                Layout.preferredWidth: 350
                Layout.fillHeight: true
                color: "#fafafa"
                border.color: "#e0e0e0"
                border.width: 1
                radius: 8
                
                ScrollView {
                    anchors.fill: parent
                    anchors.margins: 15
                    clip: true
                    
                    ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
                    ScrollBar.vertical.policy: ScrollBar.AsNeeded
                    
                    ColumnLayout {
                        width: parent.width - 20
                        spacing: 15
                    
                    // 电机选择
                    GroupBox {
                        title: "电机选择"
                        Layout.fillWidth: true
                        
                        ColumnLayout {
                            anchors.fill: parent
                            spacing: 10
                            
                            ComboBox {
                                id: motorSelector
                                Layout.fillWidth: true
                                model: motorTestViewModel.motorList
                                currentIndex: motorTestViewModel.selectedMotorId - 1
                                onCurrentIndexChanged: {
                                    if (currentIndex >= 0) {
                                        motorTestViewModel.selectedMotorId = currentIndex + 1
                                    }
                                }
                            }
                            
                            Button {
                                text: "注册电机"
                                Layout.fillWidth: true
                                onClicked: motorTestViewModel.registerMotor()
                            }
                        }
                    }
                    
                    // 控制模式选择
                    GroupBox {
                        title: "控制模式"
                        Layout.fillWidth: true
                        
                        ColumnLayout {
                            anchors.fill: parent
                            spacing: 10
                            
                            RadioButton {
                                text: "速度控制 (rpm)"
                                checked: motorTestViewModel.controlMode === "speed"
                                onClicked: motorTestViewModel.controlMode = "speed"
                            }
                            
                            RadioButton {
                                text: "位置控制"
                                checked: motorTestViewModel.controlMode === "position"
                                onClicked: motorTestViewModel.controlMode = "position"
                            }
                            
                            RadioButton {
                                text: "力矩控制 (N)"
                                checked: motorTestViewModel.controlMode === "torque"
                                onClicked: motorTestViewModel.controlMode = "torque"
                            }
                        }
                    }
                    
                    // 控制参数
                    GroupBox {
                        title: "控制参数"
                        Layout.fillWidth: true
                        
                        GridLayout {
                            anchors.fill: parent
                            columns: 2
                            rowSpacing: 10
                            columnSpacing: 10
                            
                            // 速度控制
                            Label {
                                text: "目标速度:"
                                visible: motorTestViewModel.controlMode === "speed"
                            }
                            SpinBox {
                                visible: motorTestViewModel.controlMode === "speed"
                                Layout.fillWidth: true
                                from: -20
                                to: 20
                                stepSize: 1
                                value: motorTestViewModel.targetSpeed
                                onValueChanged: motorTestViewModel.targetSpeed = value
                                editable: true
                            }
                            
                            // 位置控制
                            Label {
                                text: "目标位置:"
                                visible: motorTestViewModel.controlMode === "position"
                            }
                            SpinBox {
                                visible: motorTestViewModel.controlMode === "position"
                                Layout.fillWidth: true
                                from: 0
                                to: 10000
                                stepSize: 10
                                value: motorTestViewModel.targetPosition
                                onValueChanged: motorTestViewModel.targetPosition = value
                                editable: true
                            }
                            
                            // 力矩控制
                            Label {
                                text: "目标力矩:"
                                visible: motorTestViewModel.controlMode === "torque"
                            }
                            SpinBox {
                                visible: motorTestViewModel.controlMode === "torque"
                                Layout.fillWidth: true
                                from: 0
                                to: 100
                                stepSize: 5
                                value: motorTestViewModel.targetTorque
                                onValueChanged: motorTestViewModel.targetTorque = value
                                editable: true
                            }
                        }
                    }
                    
                    // 控制按钮
                    GroupBox {
                        title: "电机控制"
                        Layout.fillWidth: true
                        
                        ColumnLayout {
                            anchors.fill: parent
                            spacing: 10
                            
                            Button {
                                text: "启动电机"
                                Layout.fillWidth: true
                                highlighted: true
                                enabled: !motorTestViewModel.isRunning
                                onClicked: motorTestViewModel.startMotor()
                            }
                            
                            Button {
                                text: "停止电机"
                                Layout.fillWidth: true
                                enabled: motorTestViewModel.isRunning
                                onClicked: motorTestViewModel.stopMotor()
                            }
                            
                            Button {
                                text: "校准电机"
                                Layout.fillWidth: true
                                onClicked: motorTestViewModel.calibrateMotor()
                            }
                        }
                    }
                    
                    Item {
                        Layout.fillHeight: true
                    }
                    }
                }
            }
            
            // 右侧状态和日志面板
            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 15
                
                // 实时状态显示 - 一行显示5个参数
                GroupBox {
                    title: "实时状态"
                    Layout.fillWidth: true
                    font.pixelSize: 16
                    font.bold: true
                    
                    RowLayout {
                        anchors.fill: parent
                        spacing: 15
                        
                        // 速度
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 80
                            color: "#e3f2fd"
                            radius: 6
                            border.color: "#2196f3"
                            border.width: 2
                            
                            ColumnLayout {
                                anchors.centerIn: parent
                                spacing: 8
                                
                                Label {
                                    text: "速度"
                                    font.pixelSize: 15
                                    font.bold: true
                                    color: "#666"
                                    Layout.alignment: Qt.AlignHCenter
                                }
                                Label {
                                    text: motorTestViewModel.currentSpeed.toFixed(1) + " RPM"
                                    font.pixelSize: 22
                                    font.bold: true
                                    color: "#2196f3"
                                    Layout.alignment: Qt.AlignHCenter
                                }
                            }
                        }
                        
                        // 位置
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 80
                            color: "#f3e5f5"
                            radius: 6
                            border.color: "#9c27b0"
                            border.width: 2
                            
                            ColumnLayout {
                                anchors.centerIn: parent
                                spacing: 8
                                
                                Label {
                                    text: "位置"
                                    font.pixelSize: 15
                                    font.bold: true
                                    color: "#666"
                                    Layout.alignment: Qt.AlignHCenter
                                }
                                Label {
                                    text: motorTestViewModel.currentPosition.toFixed(1) + "°"
                                    font.pixelSize: 22
                                    font.bold: true
                                    color: "#9c27b0"
                                    Layout.alignment: Qt.AlignHCenter
                                }
                            }
                        }
                        
                        // 力矩
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 80
                            color: "#fff3e0"
                            radius: 6
                            border.color: "#ff9800"
                            border.width: 2
                            
                            ColumnLayout {
                                anchors.centerIn: parent
                                spacing: 8
                                
                                Label {
                                    text: "力矩"
                                    font.pixelSize: 15
                                    font.bold: true
                                    color: "#666"
                                    Layout.alignment: Qt.AlignHCenter
                                }
                                Label {
                                    text: motorTestViewModel.currentTorque.toFixed(2) + " N·m"
                                    font.pixelSize: 22
                                    font.bold: true
                                    color: "#ff9800"
                                    Layout.alignment: Qt.AlignHCenter
                                }
                            }
                        }
                        
                        // 温度
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 80
                            color: "#ffebee"
                            radius: 6
                            border.color: "#f44336"
                            border.width: 2
                            
                            ColumnLayout {
                                anchors.centerIn: parent
                                spacing: 8
                                
                                Label {
                                    text: "温度"
                                    font.pixelSize: 15
                                    font.bold: true
                                    color: "#666"
                                    Layout.alignment: Qt.AlignHCenter
                                }
                                Label {
                                    text: motorTestViewModel.currentTemperature + " °C"
                                    font.pixelSize: 22
                                    font.bold: true
                                    color: motorTestViewModel.currentTemperature > 60 ? "#f44336" : "#4caf50"
                                    Layout.alignment: Qt.AlignHCenter
                                }
                            }
                        }
                        
                        // 电压
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 80
                            color: "#e8f5e9"
                            radius: 6
                            border.color: "#4caf50"
                            border.width: 2
                            
                            ColumnLayout {
                                anchors.centerIn: parent
                                spacing: 8
                                
                                Label {
                                    text: "电压"
                                    font.pixelSize: 15
                                    font.bold: true
                                    color: "#666"
                                    Layout.alignment: Qt.AlignHCenter
                                }
                                Label {
                                    text: motorTestViewModel.currentVoltage.toFixed(2) + " V"
                                    font.pixelSize: 22
                                    font.bold: true
                                    color: "#4caf50"
                                    Layout.alignment: Qt.AlignHCenter
                                }
                            }
                        }
                    }
                }
                
                // 数据监视器
                GroupBox {
                    title: "数据监视器"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.minimumHeight: 200
                    
                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 10
                        
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 10
                            
                            CheckBox {
                                text: "自动滚动"
                                checked: motorTestViewModel.autoScroll
                                onCheckedChanged: motorTestViewModel.autoScroll = checked
                            }
                            
                            Item {
                                Layout.fillWidth: true
                            }
                            
                            Button {
                                text: "清空日志"
                                onClicked: motorTestViewModel.clearLog()
                            }
                        }
                        
                        ScrollView {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            
                            TextArea {
                                id: logArea
                                text: motorTestViewModel.motorDataLog
                                readOnly: true
                                wrapMode: Text.Wrap
                                font.family: "Courier New"
                                font.pixelSize: 12
                                selectByMouse: true
                                
                                onTextChanged: {
                                    if (motorTestViewModel.autoScroll) {
                                        logArea.cursorPosition = logArea.length
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

