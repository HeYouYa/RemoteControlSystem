import QtQuick 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12

Rectangle {
    id: root
    color: "#f5f5f5"

    property int currentIndex: 0
    property var currentState: udpConnectionsViewModel ? udpConnectionsViewModel.getDeviceState(currentIndex) : ({})
    property bool isConnected: currentState ? (currentState.isConnected || false) : false

    property string localAddress: "0.0.0.0"
    property int localPort: 37260
    property string remoteAddress: "192.168.144.60"
    property int remotePort: 37260
    property string sendData: ""
    property string receivedData: ""
    property bool autoScroll: true
    property bool hexMode: true
    property bool testModeActive: false

    signal backRequested()

    function refreshCurrentState() {
        if (udpConnectionsViewModel) {
            currentState = udpConnectionsViewModel.getDeviceState(currentIndex)
        }
    }

    function bytesToHex(data) {
        if (!data) return "(null)"
        
        // QByteArray 在 QML 中是 ArrayBuffer 类型
        var bytes
        if (data instanceof ArrayBuffer) {
            bytes = new Uint8Array(data)
        } else if (typeof data === "string") {
            // 如果是字符串，直接处理
            var hex = ""
            for (var i = 0; i < data.length; i++) {
                var b = data.charCodeAt(i) & 0xFF
                hex += b.toString(16).toUpperCase().padStart(2, '0') + " "
            }
            return hex.trim() || "(empty)"
        } else {
            // 尝试作为类数组处理
            try {
                bytes = new Uint8Array(data)
            } catch (e) {
                return "(type: " + typeof data + ")"
            }
        }
        
        if (bytes.length === 0) return "(empty)"
        
        var hex = ""
        for (var i = 0; i < bytes.length; i++) {
            hex += bytes[i].toString(16).toUpperCase().padStart(2, '0') + " "
        }
        return hex.trim()
    }

    function hexToBytes(hexStr) {
        var cleanHex = hexStr.replace(/[^0-9A-Fa-f]/g, '')
        if (cleanHex.length % 2 !== 0) {
            return null
        }
        var result = ""
        for (var i = 0; i < cleanHex.length; i += 2) {
            result += String.fromCharCode(parseInt(cleanHex.substr(i, 2), 16))
        }
        return result
    }

    function isValidHex(hexStr) {
        var cleanHex = hexStr.replace(/[\s]/g, '')
        return /^[0-9A-Fa-f]*$/.test(cleanHex) && cleanHex.length % 2 === 0
    }

    function appendReceivedData(text) {
        var timestamp = Qt.formatDateTime(new Date(), "hh:mm:ss.zzz")
        receivedData += "[" + timestamp + "] " + text + "\n"
    }

    function clearReceivedData() {
        receivedData = ""
    }

    Connections {
        target: udpConnectionsViewModel
        enabled: udpConnectionsViewModel !== null

        function onDeviceStatesChanged() {
            refreshCurrentState()
        }

        function onDeviceStateChanged(index) {
            if (index === currentIndex) {
                refreshCurrentState()
            }
        }

        function onDatagramReceived(index, data, senderAddress, senderPort) {
            console.log("QML onDatagramReceived: index=" + index + " currentIndex=" + currentIndex)
            var displayData = bytesToHex(data)
            if (index === currentIndex) {
                appendReceivedData("[RX] " + displayData)
            } else {
                // 显示其他索引的数据（带索引标记）
                appendReceivedData("[RX idx=" + index + "] " + displayData)
            }
        }

        function onDatagramSent(index, data, success) {
            console.log("QML onDatagramSent: index=" + index + " currentIndex=" + currentIndex + " success=" + success)
            var displayData = bytesToHex(data)
            var status = success ? "OK" : "FAIL"
            if (index === currentIndex) {
                appendReceivedData("[TX " + status + "] " + displayData)
            } else {
                appendReceivedData("[TX idx=" + index + " " + status + "] " + displayData)
            }
        }
    }

    Timer {
        id: refreshTimer
        interval: 500
        repeat: true
        running: root.visible
        onTriggered: refreshCurrentState()
    }

    ColumnLayout {
        anchors.top: topBar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 16
        spacing: 12

        GroupBox {
            title: "连接管理"
            Layout.fillWidth: true

            RowLayout {
                anchors.fill: parent
                spacing: 10

                Label { text: "连接索引:" }
                SpinBox {
                    from: 0
                    to: 3
                    value: currentIndex
                    onValueChanged: {
                        currentIndex = value
                        refreshCurrentState()
                    }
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
                    text: localAddress
                    onTextChanged: localAddress = text
                    Layout.fillWidth: true
                }

                Label { text: "本地端口:" }
                SpinBox {
                    from: 0
                    to: 65535
                    value: localPort
                    onValueChanged: localPort = value
                    editable: true
                }

                Label { text: "远程地址:" }
                TextField {
                    text: remoteAddress
                    onTextChanged: remoteAddress = text
                    Layout.fillWidth: true
                }

                Label { text: "远程端口:" }
                SpinBox {
                    from: 0
                    to: 65535
                    value: remotePort
                    onValueChanged: remotePort = value
                    editable: true
                }
            }
        }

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
                        if (!udpConnectionsViewModel) {
                            appendReceivedData("[ERROR] ViewModel 未注入")
                            return
                        }
                        if (isConnected) {
                            udpConnectionsViewModel.disconnectDevice(currentIndex)
                        } else {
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

                Button {
                    text: "刷新状态"
                    onClicked: {
                        refreshCurrentState()
                        appendReceivedData("[INFO] isConnected=" + isConnected)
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

        GroupBox {
            title: "数据发送"
            Layout.fillWidth: true

            ColumnLayout {
                anchors.fill: parent
                spacing: 10

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 20

                    RadioButton {
                        text: "十六进制"
                        checked: hexMode
                        onCheckedChanged: hexMode = checked
                    }

                    RadioButton {
                        text: "文本"
                        checked: !hexMode
                    }

                    Item { Layout.fillWidth: true }

                    Label {
                        text: hexMode ? "格式: 55 66 01 00 ..." : "直接输入文本"
                        color: "#7f8c8d"
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    TextField {
                        id: sendTextField
                        Layout.fillWidth: true
                        placeholderText: hexMode ? "55 66 01 00 00 00 00 03" : "输入文本"
                        text: sendData
                        onTextChanged: sendData = text
                        font.family: hexMode ? "Consolas" : undefined
                        color: hexMode && sendData !== "" && !isValidHex(sendData) ? "#e74c3c" : "black"
                    }

                    Button {
                        text: "发送"
                        enabled: isConnected && sendData !== "" && (!hexMode || isValidHex(sendData))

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
                            if (!udpConnectionsViewModel) return
                            var dataToSend = hexMode ? hexToBytes(sendData) : sendData
                            if (dataToSend === null) {
                                appendReceivedData("[ERROR] 无效的十六进制格式")
                                return
                            }
                            udpConnectionsViewModel.sendDatagramString(currentIndex, dataToSend, remoteAddress, remotePort)
                        }
                    }

                    Button {
                        text: "清空"
                        onClicked: sendData = ""
                    }
                }

                Label {
                    visible: hexMode && sendData !== "" && !isValidHex(sendData)
                    text: "十六进制格式错误"
                    color: "#e74c3c"
                }
            }
        }

        GroupBox {
            title: "统计信息"
            Layout.fillWidth: true

            GridLayout {
                anchors.fill: parent
                columns: 6
                columnSpacing: 20

                Label { text: "发送:" }
                Label {
                    text: (currentState && currentState.bytesSent ? currentState.bytesSent : 0) + " B"
                    color: "#27ae60"
                    font.bold: true
                }

                Label { text: "接收:" }
                Label {
                    text: (currentState && currentState.bytesReceived ? currentState.bytesReceived : 0) + " B"
                    color: "#3498db"
                    font.bold: true
                }

                Label { text: "错误:" }
                Label {
                    text: (currentState && currentState.errorCount ? currentState.errorCount : 0).toString()
                    color: "#e74c3c"
                    font.bold: true
                }
            }
        }

        GroupBox {
            title: "数据监视器"
            Layout.fillWidth: true
            Layout.fillHeight: true

            ColumnLayout {
                anchors.fill: parent
                spacing: 8

                RowLayout {
                    Layout.fillWidth: true

                    CheckBox {
                        text: "自动滚动"
                        checked: autoScroll
                        onCheckedChanged: autoScroll = checked
                    }

                    Item { Layout.fillWidth: true }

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
                        font.family: "Consolas"
                        font.pixelSize: 12

                        onTextChanged: {
                            if (autoScroll) {
                                cursorPosition = length
                            }
                        }
                    }
                }
            }
        }
    }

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
                text: "返回"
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
                text: isConnected ? "已绑定 " + localPort : "未绑定"
                color: "white"
            }
        }
    }

    Component.onCompleted: {
        if (udpConnectionsViewModel) {
            udpConnectionsViewModel.refreshDevices()
            refreshCurrentState()
        }
    }
}
