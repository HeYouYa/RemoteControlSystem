import QtQuick 2.12
import QtQuick.Controls 2.12

Button {
    id: root
    
    property color buttonColor: "#3498db"
    property color hoverColor: "#2980b9"
    property color pressColor: "#21618c"
    
    background: Rectangle {
        color: root.pressed ? pressColor : (root.hovered ? hoverColor : buttonColor)
        radius: 5
        
        Behavior on color {
            ColorAnimation { duration: 150 }
        }
    }
    
    contentItem: Text {
        text: root.text
        font: root.font
        color: "white"
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
    }
}
