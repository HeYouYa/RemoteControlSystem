import QtQuick 2.15
import QtQuick.Controls 2.15

/**
 * PTZ控制按钮（V1界面风格）
 * 按下开始控制，释放停止
 */
Button {
    id: root
    
    // 属性
    property string commandType: ""  // tiltUp, tiltDown, panLeft, panRight, zoomIn, zoomOut
    property int cameraId: 1
    property var cameraViewModel: null
    
    // 按下时执行PTZ命令
    onPressed: {
        if (cameraViewModel) {
            cameraViewModel.setSelectedCameraId(cameraId)
            switch(commandType) {
            case "tiltUp":
                cameraViewModel.movePanTilt(0, 5)
                break
            case "tiltDown":
                cameraViewModel.movePanTilt(0, -5)
                break
            case "panLeft":
                cameraViewModel.movePanTilt(-5, 0)
                break
            case "panRight":
                cameraViewModel.movePanTilt(5, 0)
                break
            case "zoomIn":
                cameraViewModel.controlZoom(5)
                break
            case "zoomOut":
                cameraViewModel.controlZoom(-5)
                break
            }
            background.color = "#e74c3c"
        }
    }
    
    // 释放时停止
    onReleased: {
        if (cameraViewModel) {
            switch(commandType) {
            case "tiltUp":
            case "tiltDown":
            case "panLeft":
            case "panRight":
                cameraViewModel.stopGimbal()
                break
            case "zoomIn":
            case "zoomOut":
                cameraViewModel.controlZoom(0)
                break
            }
            background.color = "#3498db"
        }
    }
    
    background: Rectangle {
        color: "#3498db"
        radius: 4
    }
    
    contentItem: Text {
        text: root.text
        color: "white"
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        font.pixelSize: 11
        font.bold: true
    }
}
