import QtQuick 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12

Rectangle {
    id: root
    color: "#ecf0f1"
    
    signal backRequested()
    
    property var viewModel: joystickViewModel
    
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 15
        
        // ========== 标题栏 ==========
        RowLayout {
            Layout.fillWidth: true
            spacing: 15
            
            Button {
                text: "← 返回"
                font.pixelSize: 14
                onClicked: root.backRequested()
                
                background: Rectangle {
                    color: parent.down ? "#95a5a6" : (parent.hovered ? "#bdc3c7" : "#ecf0f1")
                    border.color: "#7f8c8d"
                    border.width: 1
                    radius: 4
                }
            }
            
            Text {
                text: "手柄测试"
                font.pixelSize: 24
                font.bold: true
                color: "#2c3e50"
                Layout.fillWidth: true
            }
            
            Text {
                text: "已连接: " + (viewModel ? viewModel.connectedCount : 0) + " 个手柄"
                font.pixelSize: 14
                color: "#27ae60"
            }
        }
        
        // ========== 状态消息 ==========
        Rectangle {
            Layout.fillWidth: true
            height: 35
            color: "#3498db"
            radius: 5
            visible: viewModel && viewModel.statusMessage !== ""
            
            Text {
                anchors.centerIn: parent
                text: viewModel ? viewModel.statusMessage : ""
                font.pixelSize: 13
                color: "white"
            }
        }
        
        // ========== 手柄列表 ==========
        GroupBox {
            title: "手柄列表"
            Layout.fillWidth: true
            Layout.preferredHeight: 200
            font.pixelSize: 13
            
            ListView {
                anchors.fill: parent
                model: viewModel ? viewModel.joysticks : []
                spacing: 10
                
                delegate: Rectangle {
                    width: parent.width
                    height: 70
                    color: "#ffffff"
                    border.color: modelData.connected ? "#27ae60" : "#95a5a6"
                    border.width: 2
                    radius: 5
                    
                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 10
                        spacing: 5
                        
                        RowLayout {
                            Layout.fillWidth: true
                            
                            Text {
                                text: modelData.name
                                font.pixelSize: 16
                                font.bold: true
                                color: "#2c3e50"
                            }
                            
                            Rectangle {
                                width: 60
                                height: 20
                                color: modelData.connected ? "#27ae60" : "#95a5a6"
                                radius: 3
                                
                                Text {
                                    anchors.centerIn: parent
                                    text: modelData.connected ? "已连接" : "未连接"
                                    font.pixelSize: 11
                                    color: "white"
                                }
                            }
                        }
                        
                        Text {
                            text: "序列号: " + modelData.serial
                            font.pixelSize: 12
                            color: "#7f8c8d"
                        }
                        
                        Text {
                            text: "按钮: " + modelData.buttonCount + " | 轴: " + modelData.axisCount
                            font.pixelSize: 12
                            color: "#7f8c8d"
                        }
                    }
                }
            }
        }
        
        // ========== 实时输入显示 ==========
        GroupBox {
            title: "实时输入"
            Layout.fillWidth: true
            Layout.fillHeight: true
            font.pixelSize: 13
            
            ColumnLayout {
                anchors.fill: parent
                spacing: 10
                
                Text {
                    text: "按下手柄按钮或移动摇杆查看实时数据"
                    font.pixelSize: 13
                    color: "#7f8c8d"
                }
                
                ScrollView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    
                    TextArea {
                        id: eventLog
                        readOnly: true
                        font.pixelSize: 12
                        font.family: "Monospace"
                        wrapMode: TextArea.Wrap
                        
                        text: "等待手柄输入..."
                        
                        Connections {
                            target: viewModel
                            
                            onButtonPressed: {
                                var timestamp = Qt.formatDateTime(new Date(), "hh:mm:ss");
                                eventLog.append(timestamp + " | 手柄" + joystickId + " 按钮" + button + " 按下");
                            }
                            
                            onAxisChanged: {
                                var timestamp = Qt.formatDateTime(new Date(), "hh:mm:ss");
                                eventLog.append(timestamp + " | 手柄" + joystickId + " 轴" + axis + " = " + value.toFixed(2));
                            }
                        }
                    }
                }
            }
        }
        
        // ========== 操作按钮 ==========
        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            
            Button {
                text: "刷新"
                font.pixelSize: 14
                onClicked: {
                    if (viewModel) {
                        viewModel.refreshJoysticks();
                    }
                }
                
                background: Rectangle {
                    color: parent.down ? "#2980b9" : (parent.hovered ? "#3498db" : "#5dade2")
                    radius: 4
                }
                
                contentItem: Text {
                    text: parent.text
                    font: parent.font
                    color: "white"
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }
            
            Button {
                text: "清除日志"
                font.pixelSize: 14
                onClicked: {
                    eventLog.text = "";
                }
                
                background: Rectangle {
                    color: parent.down ? "#c0392b" : (parent.hovered ? "#e74c3c" : "#ec7063")
                    radius: 4
                }
                
                contentItem: Text {
                    text: parent.text
                    font: parent.font
                    color: "white"
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }
            
            Item { Layout.fillWidth: true }
        }
    }
}



