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
            // 设置选中的相机ID（使用属性赋值而不是函数调用）
            cameraViewModel.selectedCameraId = cameraId
            
            // 使用ViewModel中配置的速度值
            var panSpd = cameraViewModel.panSpeed || 50
            var tiltSpd = cameraViewModel.tiltSpeed || 50
            var zoomSpd = cameraViewModel.zoomSpeed || 50
            
            // 使用if-else代替switch
            if (commandType === "tiltUp") {
                cameraViewModel.movePanTilt(0, tiltSpd)
            } else if (commandType === "tiltDown") {
                cameraViewModel.movePanTilt(0, -tiltSpd)
            } else if (commandType === "panLeft") {
                cameraViewModel.movePanTilt(-panSpd, 0)
            } else if (commandType === "panRight") {
                cameraViewModel.movePanTilt(panSpd, 0)
            } else if (commandType === "zoomIn") {
                cameraViewModel.controlZoom(zoomSpd)
            } else if (commandType === "zoomOut") {
                cameraViewModel.controlZoom(-zoomSpd)
            }
        }
    }
    
    // 释放时停止
    onReleased: {
        // 只在相机在线且控制模式为Manual时才发送停止命令
        if (cameraViewModel &&
            cameraViewModel.cameraConnectionState === "Online" &&
            cameraViewModel.controlMode === "Manual") {
            
            if (commandType === "tiltUp" || commandType === "tiltDown" ||
                commandType === "panLeft" || commandType === "panRight") {
                cameraViewModel.stopGimbal()
            } else if (commandType === "zoomIn" || commandType === "zoomOut") {
                cameraViewModel.controlZoom(0)
            }
        }
    }
    
    background: Rectangle {
        id: btnBackground
        color: root.pressed ? "#e74c3c" : "#3498db"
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
