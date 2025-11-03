import QtQuick 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12

Rectangle {
    id: root
    color: "#34495e"
    
    // 信号定义
    signal logoutRequested()
    signal settingsRequested()
    signal threeDViewRequested()
    signal serialTestRequested()
    signal motorTestRequested()
    signal deviceConfigTestRequested()
    signal userManagementRequested()
    signal logViewerRequested()
    signal joystickTestRequested()
    signal udpTestRequested()
    signal cylinderTestRequested()
    signal cameraTestRequested()
    signal systemStateRequested()
    
    // 主布局
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 20
        
        // 标题
        Label {
            Layout.alignment: Qt.AlignHCenter
            text: qsTr("远程控制系统 - 开发人员界面")
            font.pixelSize: 28
            font.bold: true
            color: "white"
        }
        
        // 功能按钮网格（3x3布局）
        GridLayout {
            Layout.alignment: Qt.AlignCenter
            Layout.fillWidth: true
            Layout.fillHeight: true
            columns: 3
            rowSpacing: 20
            columnSpacing: 20
            
            // 串口测试工具
            Rectangle {
                Layout.preferredWidth: 250
                Layout.preferredHeight: 150
                color: "#3498db"
                radius: 10
                border.color: "#2980b9"
                border.width: 2
                
                MouseArea {
                    anchors.fill: parent
                    hoverEnabled: true
                    onEntered: parent.color = "#5dade2"
                    onExited: parent.color = "#3498db"
                    onClicked: root.serialTestRequested()
                }
                
                ColumnLayout {
                    anchors.centerIn: parent
                    spacing: 10
                    
                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: "🔌"
                        font.pixelSize: 48
                        color: "white"
                    }
                    
                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: "串口测试工具"
                        font.pixelSize: 16
                        font.bold: true
                        color: "white"
                    }
                    
                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: "测试串口通信功能"
                        font.pixelSize: 12
                        color: "#ecf0f1"
                    }
                }
            }
            
            // UDP测试
            Rectangle {
                Layout.preferredWidth: 250
                Layout.preferredHeight: 150
                color: "#1abc9c"
                radius: 10
                border.color: "#16a085"
                border.width: 2
                MouseArea {
                    anchors.fill: parent
                    hoverEnabled: true
                    onEntered: parent.color = "#48c9b0"
                    onExited: parent.color = "#1abc9c"
                    onClicked: root.udpTestRequested()
                }
                ColumnLayout {
                    anchors.centerIn: parent
                    spacing: 10
                    Text { Layout.alignment: Qt.AlignHCenter; text: "📡"; font.pixelSize: 48; color: "white" }
                    Text { Layout.alignment: Qt.AlignHCenter; text: "UDP测试"; font.pixelSize: 16; font.bold: true; color: "white" }
                    Text { Layout.alignment: Qt.AlignHCenter; text: "UDP收发调试"; font.pixelSize: 12; color: "#ecf0f1" }
                }
            }

            // 油缸测试（入口）
            Rectangle {
                Layout.preferredWidth: 250
                Layout.preferredHeight: 150
                color: "#2ecc71"
                radius: 10
                border.color: "#27ae60"
                border.width: 2
                MouseArea {
                    anchors.fill: parent
                    hoverEnabled: true
                    onEntered: parent.color = "#58d68d"
                    onExited: parent.color = "#2ecc71"
                    onClicked: root.cylinderTestRequested()
                }
                ColumnLayout {
                    anchors.centerIn: parent
                    spacing: 10
                    Text { Layout.alignment: Qt.AlignHCenter; text: "🔧"; font.pixelSize: 48; color: "white" }
                    Text { Layout.alignment: Qt.AlignHCenter; text: "油缸测试"; font.pixelSize: 16; font.bold: true; color: "white" }
                    Text { Layout.alignment: Qt.AlignHCenter; text: "油缸控制调试"; font.pixelSize: 12; color: "#ecf0f1" }
                }
            }
            
            // 相机测试
            Rectangle {
                Layout.preferredWidth: 250
                Layout.preferredHeight: 150
                color: "#e67e22"
                radius: 10
                border.color: "#d35400"
                border.width: 2
                MouseArea {
                    anchors.fill: parent
                    hoverEnabled: true
                    onEntered: parent.color = "#f39c12"
                    onExited: parent.color = "#e67e22"
                    onClicked: root.cameraTestRequested()
                }
                ColumnLayout {
                    anchors.centerIn: parent
                    spacing: 10
                    Text { Layout.alignment: Qt.AlignHCenter; text: "📹"; font.pixelSize: 48; color: "white" }
                    Text { Layout.alignment: Qt.AlignHCenter; text: "相机测试"; font.pixelSize: 16; font.bold: true; color: "white" }
                    Text { Layout.alignment: Qt.AlignHCenter; text: "视频流+PTZ调试"; font.pixelSize: 12; color: "#ecf0f1" }
                }
            }
            
            // 3D视图
            Rectangle {
                Layout.preferredWidth: 250
                Layout.preferredHeight: 150
                color: "#e74c3c"
                radius: 10
                border.color: "#c0392b"
                border.width: 2
                
                MouseArea {
                    anchors.fill: parent
                    hoverEnabled: true
                    onEntered: parent.color = "#ec7063"
                    onExited: parent.color = "#e74c3c"
                    onClicked: root.threeDViewRequested()
                }
                
                ColumnLayout {
                    anchors.centerIn: parent
                    spacing: 10
                    
                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: "🎮"
                        font.pixelSize: 48
                        color: "white"
                    }
                    
                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: "3D控制视图"
                        font.pixelSize: 16
                        font.bold: true
                        color: "white"
                    }
                    
                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: "三维设备控制界面"
                        font.pixelSize: 12
                        color: "#ecf0f1"
                    }
                }
            }
            
            // 电机测试
            Rectangle {
                Layout.preferredWidth: 250
                Layout.preferredHeight: 150
                color: "#27ae60"
                radius: 10
                border.color: "#229954"
                border.width: 2
                
                MouseArea {
                    anchors.fill: parent
                    hoverEnabled: true
                    onEntered: parent.color = "#52be80"
                    onExited: parent.color = "#27ae60"
                    onClicked: root.motorTestRequested()
                }
                
                ColumnLayout {
                    anchors.centerIn: parent
                    spacing: 10
                    
                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: "⚡"
                        font.pixelSize: 48
                        color: "white"
                    }
                    
                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: "电机测试"
                        font.pixelSize: 16
                        font.bold: true
                        color: "white"
                    }
                    
                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: "电机控制调试工具"
                        font.pixelSize: 12
                        color: "#ecf0f1"
                    }
                }
            }
            
            // 设备配置测试
            Rectangle {
                Layout.preferredWidth: 250
                Layout.preferredHeight: 150
                color: "#f39c12"
                radius: 10
                border.color: "#d68910"
                border.width: 2
                
                MouseArea {
                    anchors.fill: parent
                    hoverEnabled: true
                    onEntered: parent.color = "#f8c471"
                    onExited: parent.color = "#f39c12"
                    onClicked: root.deviceConfigTestRequested()
                }
                
                ColumnLayout {
                    anchors.centerIn: parent
                    spacing: 10
                    
                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: "📝"
                        font.pixelSize: 48
                        color: "white"
                    }
                    
                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: "设备配置测试"
                        font.pixelSize: 16
                        font.bold: true
                        color: "white"
                    }
                    
                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: "参数查看/编辑/保存"
                        font.pixelSize: 12
                        color: "#ecf0f1"
                    }
                }
            }
            
            // 用户管理
            Rectangle {
                Layout.preferredWidth: 250
                Layout.preferredHeight: 150
                color: "#9b59b6"
                radius: 10
                border.color: "#8e44ad"
                border.width: 2
                
                MouseArea {
                    anchors.fill: parent
                    hoverEnabled: true
                    onEntered: parent.color = "#bb8fce"
                    onExited: parent.color = "#9b59b6"
                    onClicked: root.userManagementRequested()
                }
                
                ColumnLayout {
                    anchors.centerIn: parent
                    spacing: 10
                    
                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: "👥"
                        font.pixelSize: 48
                        color: "white"
                    }
                    
                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: "用户管理"
                        font.pixelSize: 16
                        font.bold: true
                        color: "white"
                    }
                    
                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: "用户增删查改管理"
                        font.pixelSize: 12
                        color: "#ecf0f1"
                    }
                }
            }
            
            // 日志查看器
            Rectangle {
                Layout.preferredWidth: 250
                Layout.preferredHeight: 150
                color: "#16a085"
                radius: 10
                border.color: "#138d75"
                border.width: 2
                
                MouseArea {
                    anchors.fill: parent
                    hoverEnabled: true
                    onEntered: parent.color = "#48c9b0"
                    onExited: parent.color = "#16a085"
                    onClicked: root.logViewerRequested()
                }
                
                ColumnLayout {
                    anchors.centerIn: parent
                    spacing: 10
                    
                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: "📊"
                        font.pixelSize: 48
                        color: "white"
                    }
                    
                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: "日志查看器"
                        font.pixelSize: 16
                        font.bold: true
                        color: "white"
                    }
                    
                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: "系统日志查询分析"
                        font.pixelSize: 12
                        color: "#ecf0f1"
                    }
                }
            }

            // 系统状态
            Rectangle {
                Layout.preferredWidth: 250
                Layout.preferredHeight: 150
                color: "#2c3e50"
                radius: 10
                border.color: "#1f2d3a"
                border.width: 2
                MouseArea {
                    anchors.fill: parent
                    hoverEnabled: true
                    onEntered: parent.color = "#3b4a5a"
                    onExited: parent.color = "#2c3e50"
                    onClicked: root.systemStateRequested()
                }
                ColumnLayout {
                    anchors.centerIn: parent
                    spacing: 10
                    Text { Layout.alignment: Qt.AlignHCenter; text: "🧭"; font.pixelSize: 48; color: "white" }
                    Text { Layout.alignment: Qt.AlignHCenter; text: "系统状态"; font.pixelSize: 16; font.bold: true; color: "white" }
                    Text { Layout.alignment: Qt.AlignHCenter; text: "统一状态查看"; font.pixelSize: 12; color: "#ecf0f1" }
                }
            }
            
            // 手柄测试
            Rectangle {
                Layout.preferredWidth: 250
                Layout.preferredHeight: 150
                color: "#9b59b6"
                radius: 10
                border.color: "#8e44ad"
                border.width: 2
                
                MouseArea {
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    
                    onEntered: parent.color = "#8e44ad"
                    onExited: parent.color = "#9b59b6"
                    onClicked: root.joystickTestRequested()
                }
                
                ColumnLayout {
                    anchors.centerIn: parent
                    spacing: 10
                    
                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: "🎮"
                        font.pixelSize: 48
                        color: "white"
                    }
                    
                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: "手柄测试"
                        font.pixelSize: 16
                        font.bold: true
                        color: "white"
                    }
                    
                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: "手柄输入监控"
                        font.pixelSize: 12
                        color: "#ecf0f1"
                    }
                }
            }
            
            // 系统设置
            Rectangle {
                Layout.preferredWidth: 250
                Layout.preferredHeight: 150
                color: "#95a5a6"
                radius: 10
                border.color: "#7f8c8d"
                border.width: 2
                
                MouseArea {
                    anchors.fill: parent
                    hoverEnabled: true
                    onEntered: parent.color = "#bdc3c7"
                    onExited: parent.color = "#95a5a6"
                    onClicked: root.settingsRequested()
                }
                
                ColumnLayout {
                    anchors.centerIn: parent
                    spacing: 10
                    
                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: "⚙️"
                        font.pixelSize: 48
                        color: "white"
                    }
                    
                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: "系统设置"
                        font.pixelSize: 16
                        font.bold: true
                        color: "white"
                    }
                    
                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: "配置系统参数"
                        font.pixelSize: 12
                        color: "#ecf0f1"
                    }
                }
            }
        }
        
        // 底部按钮
        RowLayout {
            Layout.alignment: Qt.AlignHCenter
            spacing: 20
            
            Button {
                text: "注销"
                onClicked: root.logoutRequested()
                
                background: Rectangle {
                    color: "#e74c3c"
                    radius: 5
                }
                
                contentItem: Text {
                    text: parent.text
                    color: "white"
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    font.bold: true
                }
            }
        }
    }
}
