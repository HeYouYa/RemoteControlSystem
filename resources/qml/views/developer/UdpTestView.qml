import QtQuick 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12

Rectangle {
    id: root
    color: "#f5f5f5"
    
    // 使用全局注入的 udpConnectionsViewModel（来自 ViewModelFactory）
    // 当前选中的连接索引
    property int currentIndex: 0
    
    // 获取当前连接状态
    property var currentState: udpConnectionsViewModel ? udpConnectionsViewModel.getDeviceState(currentIndex) : ({})
    property bool isConnected: currentState.isConnected || false
    
    // 本地状态
    property string localAddress: "0.0.0.0"
    property int localPort: 60000
    property string remoteAddress: ""
    property int remotePort: 0
    property string sendData: ""
    property string receivedData: ""
    property bool autoScroll: true
    
    // 测试模式标记
    property bool testModeActive: false
    
    signal backRequested()
    
    // 连接 ViewModel 信号
    Connections {
        target: udpConnectionsViewModel
        enabled: udpConnectionsViewModel !== null
        
        function onDeviceStatesChanged() {
            currentState = udpConnectionsViewModel.getDeviceState(currentIndex)
        }
        
        function onDeviceStateChanged(index) {
            if (index === currentIndex) {
                currentState = udpConnectionsViewModel.getDeviceState(currentIndex)
            }
        }
        
        function onDatagramReceived(index, data, senderAddress, senderPort) {
            if (index === currentIndex) {
                appendReceivedData("[RX from " + senderAddress + ":" + senderPort + "] " + data)
            }
        }
        
        function onDatagramSent(index, data, success) {
            if (index === currentIndex && success) {
                appendReceivedData("[TX] " + data)
            }
        }
    }
    
    // 辅助函数
    function appendReceivedData(text) {
        var timestamp = Qt.formatDateTime(new Date(), "hh:mm:ss.zzz")
        receivedData += "[" + timestamp + "] " + text + "\n"
    }
    
    function clearReceivedData() {
        receivedData = ""
    }
    
    // 进入测试模式
    function enterTestMode() {
        if (testModeActive) return
        testModeActive = true
        console.log("UDP 测试模式已激活")
        
        // 刷新设备状态
        if (udpConnectionsViewModel) {
            udpConnectionsViewModel.refreshDevices()
            currentState = udpConnectionsViewModel.getDeviceState(currentIndex)
        }
    }
    
    // 退出测试模式
    function exitTestMode() {
        if (!testModeActive) return
        testModeActive = false
        console.log("UDP 测试模式已退出")
        
        // 关闭所有测试连接
        if (udpConnectionsViewModel) {
            udpConnectionsViewModel.disconnectAll()
        }
    }
    
    ColumnLayout {
        anchors.top: topBar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 16
        spacing: 12
        
        // 连接选择和状态
        GroupBox {
            title: "连接管理"
            Layout.fillWidth: true
            
            ColumnLayout {
                anchors.fill: parent
                spacing: 10
                
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10
                    
                    Label { text: "连接索引:" }
                    SpinBox {
                        id: indexSpinBox
                        from: 0
                        to: udpConnectionsViewModel ? Math.max(0, udpConnectionsViewModel.deviceCount - 1) : 0
                        value: currentIndex
                        onValueChanged: currentIndex = value
                        Layout.preferredWidth: 100
                    }
                    
                    Label {
                        text: "已连接: " + (udpConnectionsViewModel ? udpConnectionsViewModel.connectedCount : 0) + 
                              " / " + (udpConnectionsViewModel ? udpConnectionsViewModel.deviceCount : 0)
                        color: "#7f8c8d"
                    }
                    
                    Item { Layout.fillWidth: true }
                    
                    Rectangle {
                        width: 12
                        height: 12
                        radius: 6
                        color: isConnected ? "#27ae60" : "#e74c3c"
                    }
                    
                    Label {
                        text: isConnected ? "已绑定" : "未绑定"
                        color: isConnected ? "#27ae60" : "#e74c3c"
                        font.bold: true
                    }
                }
            }
        }
        
        // UDP 配置
        GroupBox {
            title: "UDP 配置"
            Layout.fillWidth: true
            
            GridLayout {
                anchors.fill: parent
                columns: 4
                columnSpacing: 10
                rowSpacing: 8
                
                Label { text: "本地地址:" }
                TextField {
                    id: localAddressField
                    text: localAddress
                    onTextChanged: localAddress = text
                    placeholderText: "0.0.0.0"
                    Layout.fillWidth: true
                }
                
                Label { text: "本地端口:" }
                SpinBox {
                    id: localPortSpinBox
                    from: 0
                    to: 65535
                    value: localPort
                    onValueChanged: localPort = value
                    editable: true
                    Layout.preferredWidth: 120
                }
                
                Label { text: "远程地址:" }
                TextField {
                    id: remoteAddressField
                    text: remoteAddress
                    onTextChanged: remoteAddress = text
                    placeholderText: "192.168.1.100"
                    Layout.fillWidth: true
                }
                
                Label { text: "远程端口:" }
                SpinBox {
                    id: remotePortSpinBox
                    from: 0
                    to: 65535
                    value: remotePort
                    onValueChanged: remotePort = value
                    editable: true
                    Layout.preferredWidth: 120
                }
            }
        }

        // 连接控制
        GroupBox {
            title: "连接控制"
            Layout.fillWidth: true
            
            RowLayout {
                anchors.fill: parent
                spacing: 10
                
                Button {
                    text: isConnected ? "关闭" : "绑定"
                    Layout.preferredWidth: 100
                    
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
                        if (udpConnectionsViewModel) {
                            if (isConnected) {
                                udpConnectionsViewModel.disconnectDevice(currentIndex)
                            } else {
                                // 先设置配置，再连接
                                var config = {
                                    "localAddress": localAddress,
                                    "localPort": localPort,
                                    "remoteAddress": remoteAddress,
                                    "remotePort": remotePort
                                }
                                udpConnectionsViewModel.setConnectionConfig(currentIndex, config)
                                udpConnectionsViewModel.connectDevice(currentIndex)
                            }
                        }
                    }
                }
                
                Button {
                    text: "绑定全部"
                    onClicked: {
                        if (udpConnectionsViewModel) {
                            udpConnectionsViewModel.connectAll()
                        }
                    }
                }
                
                Button {
                    text: "关闭全部"
                    onClicked: {
                        if (udpConnectionsViewModel) {
                            udpConnectionsViewModel.disconnectAll()
                        }
                    }
                }
                
                Item { Layout.fillWidth: true }
                
                Button {
                    text: "重置统计"
                    onClicked: {
                        if (udpConnectionsViewModel) {
                            udpConnectionsViewModel.resetStatistics(currentIndex)
                        }
                    }
                }
            }
        }
        
        // 数据发送
        GroupBox {
            title: "数据发送"
            Layout.fillWidth: true
            
            ColumnLayout {
                anchors.fill: parent
                spacing: 10
                
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10
                    
                    TextField {
                        id: sendTextField
                        Layout.fillWidth: true
                        placeholderText: "输入要发送的文本数据"
                        text: sendData
                        onTextChanged: sendData = text
                    }
                    
                    Button {
                        text: "发送"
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
                            if (udpConnectionsViewModel) {
                                // 发送到默认远程地址
                                udpConnectionsViewModel.sendDatagram(currentIndex, sendData)
                            }
                        }
                    }
                    
                    Button {
                        text: "发送到指定地址"
                        enabled: isConnected && sendData !== "" && remoteAddress !== "" && remotePort > 0
                        
                        onClicked: {
                            if (udpConnectionsViewModel) {
                                udpConnectionsViewModel.sendDatagram(currentIndex, sendData, remoteAddress, remotePort)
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
                columns: 6
                columnSpacing: 20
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
                
                Label { text: "错误数:" }
                Label { 
                    text: (currentState.errorCount || 0).toString()
                    color: "#e74c3c"
                    font.bold: true
                }
                
                Label { text: "发送数据报:" }
                Label { 
                    text: (currentState.datagramsSent || 0).toString()
                    color: "#27ae60"
                    font.bold: true
                }
                
                Label { text: "接收数据报:" }
                Label { 
                    text: (currentState.datagramsReceived || 0).toString()
                    color: "#3498db"
                    font.bold: true
                }
                
                Label { text: "最后错误:" }
                Label { 
                    text: currentState.lastError || "无"
                    color: "#e74c3c"
                    Layout.columnSpan: 1
                }
            }
        }
        
        // 数据监视器
        GroupBox {
            title: "数据监视器"
            Layout.fillWidth: true
            Layout.fillHeight: true
            
            ColumnLayout {
                anchors.fill: parent
                spacing: 8
                
                RowLayout {
                    Layout.fillWidth: true
                    
                    Item { Layout.fillWidth: true }
                    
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
                text: "UDP 通信测试"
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
                      "已绑定 " + (currentState.localAddress || localAddress) + ":" + (currentState.localPort || localPort) : 
                      "未绑定"
                color: "white"
                font.pixelSize: 12
            }
        }
    }
    
    // 初始化 - 进入测试模式
    Component.onCompleted: {
        enterTestMode()
    }
    
    // 销毁 - 退出测试模式
    Component.onDestruction: {
        exitTestMode()
    }
    
    // 可见性变化时的处理
    onVisibleChanged: {
        if (visible) {
            enterTestMode()
        }
    }
}
