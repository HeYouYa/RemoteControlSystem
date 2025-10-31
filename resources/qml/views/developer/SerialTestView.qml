import QtQuick 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12
import RCS 1.0

Rectangle {
    id: root
    color: "#f5f5f5"
    
    // 使用全局注入的 serialTestViewModel（来自 ApplicationBootstrap）
    // 不再在 QML 中创建本地实例
    
    // 添加返回信号
    signal backRequested()
    
    // 连接全局 ViewModel 的信号
    Connections {
        target: serialTestViewModel
        onOperationResult: {
            console.log(operation + ": " + message + " (" + (success ? "成功" : "失败") + ")")
        }
    }
    
    // 主布局
    ColumnLayout {
        anchors.top: topBar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 10
        spacing: 10
        
        // 主要内容区域
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 10
            
            // 左侧控制面板
            Rectangle {
                Layout.preferredWidth: 350
                Layout.fillHeight: true
                color: "#ecf0f1"
                radius: 5
                border.color: "#bdc3c7"
                border.width: 1
                
                ScrollView {
                    anchors.fill: parent
                    anchors.margins: 10
                    clip: true
                    
                    ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
                    ScrollBar.vertical.policy: ScrollBar.AsNeeded
                    
                    ColumnLayout {
                        width: parent.width - 20
                        spacing: 15
                        
                        // 串口参数设置
                        GroupBox {
                            title: "串口参数"
                            Layout.fillWidth: true
                            
                            GridLayout {
                                anchors.fill: parent
                                columns: 2
                                columnSpacing: 10
                                rowSpacing: 8
                                
                                Label { text: "端口:" }
                                ComboBox {
                                    id: portComboBox
                                    Layout.fillWidth: true
                                    model: serialTestViewModel.availablePorts
                                    currentIndex: {
                                        var index = model.indexOf(serialTestViewModel.selectedPort)
                                        return index >= 0 ? index : -1
                                    }
                                    onCurrentTextChanged: {
                                        if (currentIndex >= 0) {
                                            serialTestViewModel.selectedPort = currentText
                                        }
                                    }
                                }
                                
                                Label { text: "波特率:" }
                                ComboBox {
                                    Layout.fillWidth: true
                                    model: serialTestViewModel.baudRates
                                    currentIndex: {
                                        var rates = serialTestViewModel.baudRates
                                        var rate = serialTestViewModel.selectedBaudRate.toString()
                                        return rates.indexOf(rate)
                                    }
                                    onCurrentTextChanged: {
                                        if (currentText) {
                                            serialTestViewModel.selectedBaudRate = parseInt(currentText)
                                        }
                                    }
                                }
                                
                                Label { text: "数据位:" }
                                ComboBox {
                                    Layout.fillWidth: true
                                    model: serialTestViewModel.dataBits
                                    currentIndex: {
                                        var bits = serialTestViewModel.dataBits
                                        var bit = serialTestViewModel.selectedDataBits.toString()
                                        return bits.indexOf(bit)
                                    }
                                    onCurrentTextChanged: {
                                        if (currentText) {
                                            serialTestViewModel.selectedDataBits = parseInt(currentText)
                                        }
                                    }
                                }
                                
                                Label { text: "校验位:" }
                                ComboBox {
                                    Layout.fillWidth: true
                                    model: serialTestViewModel.parityOptions
                                    currentIndex: serialTestViewModel.selectedParity
                                    onCurrentIndexChanged: {
                                        serialTestViewModel.selectedParity = currentIndex
                                    }
                                }
                                
                                Label { text: "停止位:" }
                                ComboBox {
                                    Layout.fillWidth: true
                                    model: serialTestViewModel.stopBits
                                    currentIndex: {
                                        var bits = serialTestViewModel.stopBits
                                        var bit = serialTestViewModel.selectedStopBits.toString()
                                        return bits.indexOf(bit)
                                    }
                                    onCurrentTextChanged: {
                                        if (currentText) {
                                            serialTestViewModel.selectedStopBits = parseInt(currentText)
                                        }
                                    }
                                }
                                
                                Label { text: "流控制:" }
                                ComboBox {
                                    Layout.fillWidth: true
                                    model: serialTestViewModel.flowControlOptions
                                    currentIndex: serialTestViewModel.selectedFlowControl
                                    onCurrentIndexChanged: {
                                        serialTestViewModel.selectedFlowControl = currentIndex
                                    }
                                }
                            }
                        }
                        
                        // 连接控制
                        GroupBox {
                            title: "连接控制"
                            Layout.fillWidth: true
                            
                            ColumnLayout {
                                anchors.fill: parent
                                spacing: 10
                                
                                RowLayout {
                                    Layout.fillWidth: true
                                    
                                    Button {
                                        text: serialTestViewModel.isConnected ? "断开" : "连接"
                                        Layout.fillWidth: true
                                        enabled: serialTestViewModel.selectedPort !== ""
                                        
                                        background: Rectangle {
                                            color: serialTestViewModel.isConnected ? "#e74c3c" : "#27ae60"
                                            radius: 4
                                        }
                                        
                                        onClicked: {
                                            if (serialTestViewModel.isConnected) {
                                                serialTestViewModel.disconnectFromPort()
                                            } else {
                                                serialTestViewModel.connectToPort()
                                            }
                                        }
                                    }
                                    
                                    Button {
                                        text: "刷新"
                                        onClicked: serialTestViewModel.refreshPorts()
                                    }
                                }
                                
                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 30
                                    color: serialTestViewModel.isConnected ? "#d5f4e6" : "#fadbd8"
                                    radius: 4
                                    border.color: serialTestViewModel.isConnected ? "#27ae60" : "#e74c3c"
                                    border.width: 1
                                    
                                    Text {
                                        anchors.centerIn: parent
                                        text: "状态: " + serialTestViewModel.connectionStatus
                                        color: serialTestViewModel.isConnected ? "#27ae60" : "#e74c3c"
                                        font.bold: true
                                    }
                                }
                            }
                        }
                        
                        // 数据发送设置
                        GroupBox {
                            title: "数据发送"
                            Layout.fillWidth: true
                            
                            ColumnLayout {
                                anchors.fill: parent
                                spacing: 10
                                
                                RowLayout {
                                    Layout.fillWidth: true
                                    
                                    CheckBox {
                                        text: "十六进制发送"
                                        checked: serialTestViewModel.sendAsHex
                                        onCheckedChanged: serialTestViewModel.sendAsHex = checked
                                    }
                                }
                                
                                ScrollView {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 80
                                    
                                    TextArea {
                                        id: sendTextArea
                                        placeholderText: serialTestViewModel.sendAsHex ? 
                                            "输入十六进制数据 (如: 48 65 6C 6C 6F)" : 
                                            "输入要发送的文本数据"
                                        text: serialTestViewModel.sendData
                                        onTextChanged: serialTestViewModel.sendData = text
                                        wrapMode: TextArea.Wrap
                                        selectByMouse: true
                                    }
                                }
                                
                                RowLayout {
                                    Layout.fillWidth: true
                                    
                                    Button {
                                        text: "发送"
                                        Layout.fillWidth: true
                                        enabled: serialTestViewModel.isConnected && serialTestViewModel.sendData !== ""
                                        onClicked: serialTestViewModel.sendMessage()
                                        
                                        background: Rectangle {
                                            color: parent.enabled ? "#3498db" : "#bdc3c7"
                                            radius: 4
                                        }
                                    }
                                    
                                    Button {
                                        text: "测试"
                                        enabled: serialTestViewModel.isConnected
                                        onClicked: serialTestViewModel.sendTestData()
                                    }
                                }
                            }
                        }
                        
                        // 周期性测试
                        GroupBox {
                            title: "周期性测试"
                            Layout.fillWidth: true
                            
                            ColumnLayout {
                                anchors.fill: parent
                                spacing: 10
                                
                                RowLayout {
                                    Layout.fillWidth: true
                                    
                                    Label { text: "间隔(ms):" }
                                    SpinBox {
                                        id: intervalSpinBox
                                        from: 100
                                        to: 10000
                                        value: 1000
                                        stepSize: 100
                                    }
                                }
                                
                                RowLayout {
                                    Layout.fillWidth: true
                                    
                                    Button {
                                        text: "开始"
                                        Layout.fillWidth: true
                                        enabled: serialTestViewModel.isConnected
                                        onClicked: serialTestViewModel.startPeriodicTest(intervalSpinBox.value)
                                    }
                                    
                                    Button {
                                        text: "停止"
                                        Layout.fillWidth: true
                                        onClicked: serialTestViewModel.stopPeriodicTest()
                                    }
                                }
                            }
                        }
                        
                        // 统计信息
                        GroupBox {
                            title: "统计信息"
                            Layout.fillWidth: true
                            
                            GridLayout {
                                anchors.fill: parent
                                columns: 2
                                columnSpacing: 10
                                rowSpacing: 5
                                
                                Label { text: "发送字节:" }
                                Label { 
                                    text: serialTestViewModel.bytesSent.toString()
                                    color: "#27ae60"
                                    font.bold: true
                                }
                                
                                Label { text: "接收字节:" }
                                Label { 
                                    text: serialTestViewModel.bytesReceived.toString()
                                    color: "#3498db"
                                    font.bold: true
                                }
                                
                                Label { text: "发送消息:" }
                                Label { 
                                    text: serialTestViewModel.messagesSent.toString()
                                    color: "#27ae60"
                                    font.bold: true
                                }
                                
                                Label { text: "接收消息:" }
                                Label { 
                                    text: serialTestViewModel.messagesReceived.toString()
                                    color: "#3498db"
                                    font.bold: true
                                }
                            }
                        }
                        
                        Button {
                            text: "清空统计"
                            Layout.fillWidth: true
                            onClicked: serialTestViewModel.clearStatistics()
                        }
                        
                        // 填充空间
                        Item {
                            Layout.fillHeight: true
                        }
                    }
                }
            }
            
            // 右侧数据显示区域
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: "#ecf0f1"
                radius: 5
                border.color: "#bdc3c7"
                border.width: 1
                
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 10
                    spacing: 10
                    
                    // 数据显示控制
                    RowLayout {
                        Layout.fillWidth: true
                        
                        Label {
                            text: "数据监视器"
                            font.pixelSize: 16
                            font.bold: true
                        }
                        
                        Item { Layout.fillWidth: true }
                        
                        CheckBox {
                            text: "十六进制显示"
                            checked: serialTestViewModel.displayAsHex
                            onCheckedChanged: serialTestViewModel.displayAsHex = checked
                        }
                        
                        CheckBox {
                            text: "显示解析数据"
                            checked: serialTestViewModel.showParsedData
                            onCheckedChanged: serialTestViewModel.showParsedData = checked
                            ToolTip.visible: hovered
                            ToolTip.text: "显示协议解析后的数据单元（设备ID、类型、载荷）"
                        }
                        
                        ComboBox {
                            model: ["全部显示", "只显示接收", "只显示发送"]
                            currentIndex: serialTestViewModel.dataFilter
                            onCurrentIndexChanged: serialTestViewModel.dataFilter = currentIndex
                            Layout.preferredWidth: 120
                            font.pixelSize: 12
                        }
                        
                        CheckBox {
                            text: "自动滚动"
                            checked: serialTestViewModel.autoScroll
                            onCheckedChanged: serialTestViewModel.autoScroll = checked
                        }
                        
                        Button {
                            text: "清空"
                            onClicked: serialTestViewModel.clearReceived()
                        }
                    }
                    
                    // 数据显示区域
                    ScrollView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        
                        TextArea {
                            id: receivedTextArea
                            text: serialTestViewModel.receivedData
                            readOnly: true
                            selectByMouse: true
                            wrapMode: TextArea.Wrap
                            font.family: "Consolas, Monaco, monospace"
                            font.pixelSize: 12
                            
//                            background: Rectangle {
//                                color: "#2c3e50"
//                                radius: 4
//                            }
                            
                            color: "black"
                            
                            // 自动滚动到底部
                            onTextChanged: {
                                if (serialTestViewModel.autoScroll) {
                                    receivedTextArea.cursorPosition = receivedTextArea.length
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    
    // 顶部工具栏
    Rectangle {
        id: topBar
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: 50
        color: "#2c3e50"
        z: 10
        
        RowLayout {
            anchors.fill: parent
            anchors.margins: 10
            
            Button {
                text: "← 返回"
                onClicked: root.backRequested()
                
                background: Rectangle {
                    color: "#34495e"
                    radius: 4
                }
                
                contentItem: Text {
                    text: parent.text
                    color: "white"
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }
            
            Text {
                Layout.fillWidth: true
                text: "串口测试工具"
                color: "white"
                font.pixelSize: 18
                font.bold: true
                horizontalAlignment: Text.AlignHCenter
            }
            
            Rectangle {
                width: 12
                height: 12
                radius: 6
                color: {
                    if (serialTestViewModel.isConnected) return "#27ae60"
                    else return "#e74c3c"
                }
            }
            
            Text {
                text: serialTestViewModel.isConnected ? 
                      "已连接到 " + serialTestViewModel.selectedPort : 
                      "未连接"
                color: "white"
                font.pixelSize: 12
            }
        }
    }
}
