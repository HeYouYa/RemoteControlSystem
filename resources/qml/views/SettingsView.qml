import QtQuick 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12

Rectangle {
    id: root
    anchors.fill: parent
    color: "#2c3e50"

    Label {
        anchors.centerIn: parent
        text: qsTr("设置界面")
        font.pixelSize: 24
        color: "white"
    }
}

