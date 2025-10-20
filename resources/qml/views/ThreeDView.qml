import QtQuick 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12

Rectangle {
    id: root
    anchors.fill: parent
    color: "#1abc9c"

    Label {
        anchors.centerIn: parent
        text: qsTr("3D显示界面")
        font.pixelSize: 24
        color: "white"
    }
}

