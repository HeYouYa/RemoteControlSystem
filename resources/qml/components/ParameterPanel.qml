import QtQuick 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12

Rectangle {
    id: root
    color: "#ecf0f1"
    border.color: "#bdc3c7"
    border.width: 1
    radius: 8
    
    property alias title: titleLabel.text
    
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        
        Label {
            id: titleLabel
            text: qsTr("参数面板")
            font.pixelSize: 16
            font.bold: true
            color: "#2c3e50"
        }
        
        Rectangle {
            Layout.fillWidth: true
            height: 1
            color: "#bdc3c7"
        }
        
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true
        }
    }
}

