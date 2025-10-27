import QtQuick 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12
import RCS 1.0

// 日志查看器
Rectangle {
    id: logViewer
    color: "#f5f5f5"
    
    // 信号定义
    signal backRequested()
    
    // 使用全局的logViewModel（在ApplicationBootstrap中创建）
    property var viewModel: typeof logViewModel !== 'undefined' ? logViewModel : null
    
    Component.onCompleted: {
        console.log("LogViewer加载完成, viewModel:", viewModel)
        
        // 刷新日志
        if (viewModel) {
            viewModel.refreshLogs()
        }
    }
    
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 20
        
        // 标题栏和返回按钮
        RowLayout {
            Layout.fillWidth: true
            spacing: 15
            
            Button {
                text: "← 返回"
                font.pixelSize: 15
                implicitHeight: 50
                implicitWidth: 120
                
                background: Rectangle {
                    color: parent.pressed ? "#95a5a6" : "#bdc3c7"
                    radius: 6
                    border.color: "#7f8c8d"
                    border.width: 2
                }
                
                contentItem: Text {
                    text: parent.text
                    font.pixelSize: 15
                    font.bold: true
                    color: "#2c3e50"
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
                
                onClicked: {
                    logViewer.backRequested()
                }
            }
            
            Text {
                Layout.fillWidth: true
                text: "系统日志查看器"
                font.pixelSize: 26
                font.bold: true
                color: "#2c3e50"
            }
        }
        
        // 控制栏
        RowLayout {
            Layout.fillWidth: true
            spacing: 15
            
            // 日志类型选择
            Label {
                text: "日志类型:"
                font.pixelSize: 16
                color: "#333"
            }
            
            ComboBox {
                id: logTypeComboBox
                Layout.preferredWidth: 160
                implicitHeight: 45
                model: ["系统日志", "操作日志", "安全日志", "设备日志", "网络日志", "性能日志"]
                currentIndex: 0
                font.pixelSize: 15
                
                background: Rectangle {
                    color: "white"
                    radius: 6
                    border.color: "#2196f3"
                    border.width: 2
                }
                
                onCurrentTextChanged: {
                    if (!viewModel) return
                    
                    var typeMap = {
                        "系统日志": "system",
                        "操作日志": "operation",
                        "安全日志": "security",
                        "设备日志": "device",
                        "网络日志": "network",
                        "性能日志": "performance"
                    }
                    viewModel.currentLogType = typeMap[currentText]
                }
            }
            
            // 用户筛选
            Label {
                text: "用户筛选:"
                font.pixelSize: 16
                color: "#333"
                visible: logTypeComboBox.currentText === "操作日志" || logTypeComboBox.currentText === "安全日志"
            }
            
            ComboBox {
                id: userFilterComboBox
                Layout.preferredWidth: 140
                implicitHeight: 45
                model: viewModel ? viewModel.userList : ["全部用户"]
                currentIndex: 0
                font.pixelSize: 15
                visible: logTypeComboBox.currentText === "操作日志" || logTypeComboBox.currentText === "安全日志"
                
                background: Rectangle {
                    color: "white"
                    radius: 6
                    border.color: "#ff9800"
                    border.width: 2
                }
                
                onCurrentTextChanged: {
                    if (!viewModel) return
                    
                    // 设置筛选用户名，会自动触发refreshLogs
                    viewModel.filterUsername = currentText
                }
            }
            
            // 统计信息
            Text {
                text: "共 " + (viewModel ? viewModel.totalCount : 0) + " 条日志"
                font.pixelSize: 16
                color: "#666"
                font.bold: true
            }
            
            Item { Layout.fillWidth: true }
            
            // 刷新按钮
            Button {
                text: "刷新"
                font.pixelSize: 15
                implicitHeight: 50
                implicitWidth: 110
                
                background: Rectangle {
                    color: parent.pressed ? "#1976d2" : "#2196f3"
                    radius: 6
                    border.color: "#1565c0"
                    border.width: 2
                }
                
                contentItem: Text {
                    text: parent.text
                    font.pixelSize: 15
                    font.bold: true
                    color: "white"
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
                
                onClicked: {
                    if (viewModel) viewModel.refreshLogs()
                }
            }
            
            // 导出按钮
            Button {
                text: "导出"
                font.pixelSize: 15
                implicitHeight: 50
                implicitWidth: 110
                enabled: viewModel && viewModel.totalCount > 0
                
                background: Rectangle {
                    color: parent.enabled ? (parent.pressed ? "#388e3c" : "#4caf50") : "#bdbdbd"
                    radius: 6
                    border.color: parent.enabled ? "#2e7d32" : "#9e9e9e"
                    border.width: 2
                }
                
                contentItem: Text {
                    text: parent.text
                    font.pixelSize: 15
                    font.bold: true
                    color: "white"
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
                
                onClicked: {
                    // TODO: 打开文件对话框
                    console.log("导出日志")
                }
            }
        }
        
        // 日志列表（预留底部空间给翻页按钮）
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            color: "white"
            border.color: "#e0e0e0"
            border.width: 1
            radius: 5
            
            ListView {
                id: logListView
                anchors.fill: parent
                anchors.margins: 1
                anchors.bottomMargin: 70  // 预留翻页按钮空间
                clip: true
                interactive: false  // 禁用滑动
                
                model: viewModel ? viewModel.logEntries : []
                
                delegate: Rectangle {
                    width: logListView.width
                    height: 90
                    color: index % 2 === 0 ? "white" : "#fafafa"
                    border.color: "#e0e0e0"
                    border.width: 1
                    
                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 30
                        anchors.rightMargin: 30
                        anchors.topMargin: 18
                        anchors.bottomMargin: 18
                        spacing: 30
                        
                        // 时间戳
                        Text {
                            Layout.preferredWidth: 180
                            Layout.alignment: Qt.AlignVCenter
                            text: modelData.timestamp || ""
                            font.pixelSize: 16
                            color: "#555"
                            font.family: "Monospace"
                        }
                        
                        // 级别标签
                        Rectangle {
                            Layout.preferredWidth: 70
                            Layout.preferredHeight: 30
                            Layout.alignment: Qt.AlignVCenter
                            color: modelData.levelColor || "#9e9e9e"
                            radius: 4
                            
                            Text {
                                anchors.centerIn: parent
                                text: modelData.levelText || "信息"
                                font.pixelSize: 14
                                font.bold: true
                                color: "white"
                            }
                        }
                        
                        // 消息和事件（所有信息在一行，统一格式）
                        Text {
                            Layout.fillWidth: true
                            Layout.alignment: Qt.AlignVCenter
                            text: {
                                var parts = []
                                
                                // 主消息
                                var msg = modelData.message || modelData.resultMessage || ""
                                if (msg) parts.push(msg)
                                
                                // 事件类型
                                if (modelData.operationType) {
                                    parts.push("操作:" + modelData.operationType)
                                } else if (modelData.deviceId) {
                                    parts.push("设备:" + modelData.deviceId)
                                } else if (modelData.eventType) {
                                    parts.push("事件:" + modelData.eventType)
                                }
                                
                                // 用户名（显示username而不是userId）
                                if (modelData.username) {
                                    parts.push("用户:" + modelData.username)
                                }
                                
                                return parts.join("  |  ")
                            }
                            font.pixelSize: 17
                            color: "#222"
                            wrapMode: Text.WordWrap
                            elide: Text.ElideRight
                            maximumLineCount: 1
                        }
                    }
                }
                
                // 空状态提示
                Text {
                    anchors.centerIn: parent
                    text: viewModel && viewModel.isLoading ? "加载中..." : "暂无日志"
                    font.pixelSize: 16
                    color: "#999"
                    visible: logListView.count === 0
                }
                
            }
            
            // 翻页按钮
            RowLayout {
                anchors.bottom: parent.bottom
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottomMargin: 15
                spacing: 20
                
                Button {
                    text: "◀ 上一页"
                    font.pixelSize: 14
                    implicitHeight: 40
                    implicitWidth: 120
                    enabled: logListView.currentIndex > 0
                    
                    background: Rectangle {
                        color: parent.enabled ? (parent.pressed ? "#5dade2" : "#3498db") : "#ecf0f1"
                        radius: 5
                        border.color: parent.enabled ? "#2980b9" : "#bdc3c7"
                        border.width: 1
                    }
                    
                    contentItem: Text {
                        text: parent.text
                        font.pixelSize: 14
                        color: parent.enabled ? "white" : "#95a5a6"
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    
                    onClicked: {
                        if (logListView.currentIndex > 0) {
                            logListView.currentIndex--
                            logListView.positionViewAtIndex(logListView.currentIndex, ListView.Beginning)
                        }
                    }
                }
                
                Text {
                    text: (logListView.currentIndex + 1) + " / " + logListView.count
                    font.pixelSize: 14
                    color: "#666"
                }
                
                Button {
                    text: "下一页 ▶"
                    font.pixelSize: 14
                    implicitHeight: 40
                    implicitWidth: 120
                    enabled: logListView.currentIndex < (logListView.count - 1)
                    
                    background: Rectangle {
                        color: parent.enabled ? (parent.pressed ? "#5dade2" : "#3498db") : "#ecf0f1"
                        radius: 5
                        border.color: parent.enabled ? "#2980b9" : "#bdc3c7"
                        border.width: 1
                    }
                    
                    contentItem: Text {
                        text: parent.text
                        font.pixelSize: 14
                        color: parent.enabled ? "white" : "#95a5a6"
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    
                    onClicked: {
                        if (logListView.currentIndex < (logListView.count - 1)) {
                            logListView.currentIndex++
                            logListView.positionViewAtIndex(logListView.currentIndex, ListView.Beginning)
                        }
                    }
                }
            }
        }
    }
}

