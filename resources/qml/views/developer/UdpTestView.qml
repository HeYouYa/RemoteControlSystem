import QtQuick 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12

Item {
    id: root
    anchors.fill: parent
    signal backRequested()

    ColumnLayout {
        anchors.margins: 16
        anchors.fill: parent
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Button { text: "← 返回"; onClicked: root.backRequested() }
            Label { text: "UDP 通信测试"; font.pixelSize: 20; Layout.fillWidth: true }
        }

        GroupBox {
            title: "创建UDP连接"
            Layout.fillWidth: true
            ColumnLayout {
                anchors.margins: 8; anchors.fill: parent
                RowLayout {
                    TextField { id: idEdit; placeholderText: "connectionId"; Layout.fillWidth: true }
                    TextField { id: la; placeholderText: "localAddress"; text: "0.0.0.0" }
                    TextField { id: lp; placeholderText: "localPort"; text: "60000" }
                    TextField { id: ra; placeholderText: "remoteAddress" }
                    TextField { id: rp; placeholderText: "remotePort" }
                    Button { text: "创建"; onClicked: udpTestViewModel.createConnection(idEdit.text, la.text, parseInt(lp.text), ra.text, parseInt(rp.text)) }
                }
            }
        }

        GroupBox {
            title: "连接列表"
            Layout.fillWidth: true
            ListView {
                id: list
                height: 160
                model: udpTestViewModel.connections
                delegate: RowLayout {
                    width: parent.width
                    spacing: 8
                    Label { text: modelData; Layout.fillWidth: true }
                    Button { text: "统计"; onClicked: console.log(JSON.stringify(udpTestViewModel.getStats(modelData))) }
                    Button { text: "关闭"; onClicked: udpTestViewModel.closeConnection(modelData) }
                }
            }
        }

        GroupBox {
            title: "发送数据"
            Layout.fillWidth: true
            RowLayout {
                anchors.margins: 8; anchors.left: parent.left; anchors.right: parent.right
                ComboBox { id: connSel; model: udpTestViewModel.connections; Layout.preferredWidth: 220 }
                TextField { id: sendTxt; Layout.fillWidth: true; placeholderText: "文本内容" }
                Button { text: "发送"; onClicked: if (connSel.currentText) udpTestViewModel.sendText(connSel.currentText, sendTxt.text) }
            }
        }
    }
}


