import QtQuick 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12
import RCS 1.0

Rectangle {
    id: root
    color: "#f5f5f5"
    
    // 使用全局注入的 serialPortsViewModel（来自 ViewModelFactory）
    // 当前索引（用于多连接管理）
    property int currentIndex: 0
    
    // 获取当前连接状态
    property var currentState: serialPortsViewModel ? serialPortsViewModel.getDeviceState(currentIndex) : ({})
    property bool isConnected: currentState.isConnected || false
    
    // 本地状态（用于UI控制）
    property string selectedPort: ""
    property int selectedBaudRate: 115200
    property int selectedDataBits: 8
    property int selectedParity: 0
    property int selectedStopBits: 1
    property int selectedFlowControl: 0
    property bool sendAsHex: true
    property bool displayAsHex: true
    property string sendData: ""
    property string receivedData: ""
    property bool autoScroll: true
    
    // 添加返回信号
    signal backRequested()
    
    // 连接全局 ViewModel 的信号
    Connections {
        target: serialPortsViewModel
        enabled: serialPortsViewModel !== null
        
        function onDeviceStatesChanged() {
            currentState = serialPortsViewModel.getDeviceState(currentIndex)
        }
        
        function onDeviceStateChanged(index) {
            if (index === currentIndex) {
                currentState = serialPortsViewModel.getDeviceState(currentIndex)
            }
        }
        
        function onDataReceived(index, data) {
            if (index === currentIndex) {
                appendReceivedData("[RX] " + formatData(data))
            }
        }
        
        function onDataSent(index, data, success) {
            if (index === currentIndex && success) {
                appendReceivedData("[TX] " + formatData(data))
            }
        }
    }
    
    // 辅助函数
    function formatData(data) {
        if (displayAsHex) {
            // 转换为十六进制显示
            var hex = ""
            for (var i = 0; i < data.length; i++) {
                hex += data.charCodeAt(i).toString(16).toUpperCase().padStart(2, '0') + " "
            }
            return hex.trim()
        }
        return data
    }
    
    function appendReceivedData(text) {
        var timestamp = Qt.formatDateTime(new Date(), "hh:mm:ss.zzz")
        receivedData += "[" + timestamp + "] " + text + "\n"
    }
    
    function clearReceivedData() {
        receivedData = ""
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
                        
                        // 连接选择
                        GroupBox {
                            title: "连接选择"
                            Layout.fillWidth: true
                            
                            ColumnLayout {
                                anchors.fill: parent
                                spacing: 8
                                
                                RowLayout {
                                    Layout.fillWidth: true
                                    
                                    Label { text: "连接索引:" }
                                    SpinBox {
                                        id: indexSpinBox
                                        from: 0
                                        to: serialPortsViewModel ? serialPortsViewModel.deviceCount - 1 : 0
                                        value: currentIndex
                                        onValueChanged: currentIndex = value
                                        Layout.fillWidth: true
                                    }
                                }
                                
                                Label {
                                    text: "已连接: " + (serialPortsViewModel ? serialPortsViewModel.connectedCount : 0) + 
                                          " / " + (serialPortsViewModel ? serialPortsViewModel.deviceCount : 0)
                                    color: "#7f8c8d"
                                }
                            }
                        }
                        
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
                                    model: serialPortsViewModel ? serialPortsViewModel.availablePorts : []
                                    currentIndex: {
                                        var index = model ? model.indexOf(selectedPort) : -1
                                        return index >= 0 ? index : -1
                                    }
                                    onCurrentTextChanged: {
                                        if (currentIndex >= 0) {
                                            selectedPort = currentText
                                        }
                                    }
                                }
                                
                                Label { text: "波特率:" }
                                ComboBox {
                                    Layout.fillWidth: true
                                    model: ["9600", "19200", "38400", "57600", "115200", "230400", "460800", "921600"]
                                    currentIndex: {
                                        var rates = model
                                        var rate = selectedBaudRate.toString()
                                        return rates.indexOf(rate)
                                    }
                                    onCurrentTextChanged: {
                                        if (currentText) {
                                            selectedBaudRate = parseInt(currentText)
                                        }
                                    }
                                }
                                
                                Label { text: "数据位:" }
                                ComboBox {
                                    Layout.fillWidth: true
                                    model: ["5", "6", "7", "8"]
                                    currentIndex: {
                                        var bits = model
                                        var bit = selectedDataBits.toString()
                                        return bits.indexOf(bit)
                                    }
                                    onCurrentTextChanged: {
                                        if (currentText) {
                                            selectedDataBits = parseInt(currentText)
                                        }
                                    }
                                }
                                
                                Label { text: "校验位:" }
                                ComboBox {
                                    Layout.fillWidth: true
                                    model: ["None", "Even", "Odd", "Space", "Mark"]
                                    currentIndex: selectedParity
                                    onCurrentIndexChanged: {
                                        selectedParity = currentIndex
                                    }
                                }
                                
                                Label { text: "停止位:" }
                                ComboBox {
                                    Layout.fillWidth: true
                                    model: ["1", "1.5", "2"]
                                    currentIndex: {
                                        var bits = model
                                        var bit = selectedStopBits.toString()
                                        return bits.indexOf(bit)
                                    }
                                    onCurrentTextChanged: {
                                        if (currentText) {
                                            selectedStopBits = parseInt(currentText)
                                        }
                                    }
                                }
                                
                                Label { text: "流控制:" }
                                ComboBox {
                                    Layout.fillWidth: true
                                    model: ["None", "Hardware", "Software"]
                                    currentIndex: selectedFlowControl
                                    onCurrentIndexChanged: {
                                        selectedFlowControl = currentIndex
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
                                        text: isConnected ? "断开" : "连接"
                                        Layout.fillWidth: true
                                        enabled: selectedPort !== ""
                                        
                                        background: Rectangle {
                                            color: isConnected ? "#e74c3c" : "#27ae60"
                                            radius: 4
                                        }
                                        
                                        contentItem: Text {
                                            text: parent.text
                                            color: "white"
                                            horizontalAlignment: Text.AlignHCenter
                                            verticalAlignment: Text.AlignVCenter
                                        }
                                        
                                        onClicked: {
                                            if (isConnected) {
                                                serialPortsViewModel.disconnectDevice(currentIndex)
                                            } else {
                                                // 先设置配置，再连接
                                                var config = {
                                                    "portName": selectedPort,
                                                    "baudRate": selectedBaudRate,
                                                    "dataBits": selectedDataBits,
                                                    "stopBits": selectedStopBits,
                                                    "parity": ["None", "Even", "Odd", "Space", "Mark"][selectedParity]
                                                }
                                                serialPortsViewModel.setConnectionConfig(currentIndex, config)
                                                serialPortsViewModel.connectDevice(currentIndex)
                                            }
                                        }
                                    }
                                    
                                    Button {
                                        text: "刷新"
                                        onClicked: {
                                            if (serialPortsViewModel) {
                                                serialPortsViewModel.refreshAvailablePorts()
                                            }
                                        }
                                    }
                                }
                                
                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 30
                                    color: isConnected ? "#d5f4e6" : "#fadbd8"
                                    radius: 4
                                    border.color: isConnected ? "#27ae60" : "#e74c3c"
                                    border.width: 1
                                    
                                    Text {
                                        anchors.centerIn: parent
                                        text: "状态: " + (isConnected ? "已连接" : "未连接")
                                        color: isConnected ? "#27ae60" : "#e74c3c"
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
                                        checked: sendAsHex
                                        onCheckedChanged: sendAsHex = checked
                                    }
                                }
                                
                                ScrollView {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 80
                                    
                                    TextArea {
                                        id: sendTextArea
                                        placeholderText: sendAsHex ? 
                                            "输入十六进制数据 (如: 48 65 6C 6C 6F)" : 
                                            "输入要发送的文本数据"
                                        text: sendData
                                        onTextChanged: sendData = text
                                        wrapMode: TextArea.Wrap
                                        selectByMouse: true
                                    }
                                }
                                
                                RowLayout {
                                    Layout.fillWidth: true
                                    
                                    Button {
                                        text: "发送"
                                        Layout.fillWidth: true
                                        enabled: isConnected && sendData !== ""
                                        
                                        background: Rectangle {
                                            color: parent.enabled ? "#3498db" : "#bdc3c7"
                                            radius: 4
                                        }
                                        
                                        contentItem: Text {
                                            text: parent.text
                                            color: "white"
                                            horizontalAlignment: Text.AlignHCenter
                                            verticalAlignment: Text.AlignVCenter
                                        }
                                        
                                        onClicked: {
                                            if (serialPortsViewModel) {
                                                if (sendAsHex) {
                                                    serialPortsViewModel.sendHexString(currentIndex, sendData)
                                                } else {
                                                    // 将字符串转换为 QByteArray
                                                    var bytes = []
                                                    for (var i = 0; i < sendData.length; i++) {
                                                        bytes.push(sendData.charCodeAt(i))
                                                    }
                                                    serialPortsViewModel.sendData(currentIndex, sendData)
                                                }
                                            }
                                        }
                                    }
                                    
                                    Button {
                                        text: "测试"
                                        enabled: isConnected
                                        onClicked: {
                                            if (serialPortsViewModel) {
                                                // 发送测试数据
                                                serialPortsViewModel.sendHexString(currentIndex, "48 65 6C 6C 6F")
                                            }
                                        }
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
                                    text: (currentState.bytesSent || 0).toString()
                                    color: "#27ae60"
                                    font.bold: true
                                }
                                
                                Label { text: "接收字节:" }
                                Label { 
                                    text: (currentState.bytesReceived || 0).toString()
                                    color: "#3498db"
                                    font.bold: true
                                }
                                
                                Label { text: "发送包数:" }
                                Label { 
                                    text: (currentState.packetsSent || 0).toString()
                                    color: "#27ae60"
                                    font.bold: true
                                }
                                
                                Label { text: "接收包数:" }
                                Label { 
                                    text: (currentState.packetsReceived || 0).toString()
                                    color: "#3498db"
                                    font.bold: true
                                }
                                
                                Label { text: "错误数:" }
                                Label { 
                                    text: (currentState.errorCount || 0).toString()
                                    color: "#e74c3c"
                                    font.bold: true
                                }
                            }
                        }
                        
                        Button {
                            text: "清空统计"
                            Layout.fillWidth: true
                            onClicked: {
                                if (serialPortsViewModel) {
                                    serialPortsViewModel.resetStatistics(currentIndex)
                                }
                            }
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
                            checked: displayAsHex
                            onCheckedChanged: displayAsHex = checked
                        }
                        
                        CheckBox {
                            text: "自动滚动"
                            checked: autoScroll
                            onCheckedChanged: autoScroll = checked
                        }
                        
                        Button {
                            text: "清空"
                            onClicked: clearReceivedData()
                        }
                    }
                    
                    // 数据显示区域
                    ScrollView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        
                        TextArea {
                            id: receivedTextArea
                            text: receivedData
                            readOnly: true
                            selectByMouse: true
                            wrapMode: TextArea.Wrap
                            font.family: "Consolas, Monaco, monospace"
                            font.pixelSize: 12
                            color: "black"
                            
                            // 自动滚动到底部
                            onTextChanged: {
                                if (autoScroll) {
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
                color: isConnected ? "#27ae60" : "#e74c3c"
            }
            
            Text {
                text: isConnected ? 
                      "已连接到 " + (currentState.portName || selectedPort) : 
                      "未连接"
                color: "white"
                font.pixelSize: 12
            }
        }
    }
    
    // 初始化
    Component.onCompleted: {
        if (serialPortsViewModel) {
            serialPortsViewModel.refreshAvailablePorts()
            currentState = serialPortsViewModel.getDeviceState(currentIndex)
        }
    }
}
