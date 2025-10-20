import QtQuick 2.12
import QtQuick.Controls 2.12

Rectangle {
    id: root
    width: 20
    height: 20
    radius: 10
    
    property bool connected: false
    
    color: connected ? "#27ae60" : "#e74c3c"
    
    SequentialAnimation on opacity {
        running: !connected
        loops: Animation.Infinite
        NumberAnimation { to: 0.3; duration: 500 }
        NumberAnimation { to: 1.0; duration: 500 }
    }
}

