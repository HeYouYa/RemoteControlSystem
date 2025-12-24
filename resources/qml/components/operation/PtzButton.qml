import QtQuick 2.15
import QtQuick.Controls 2.15

/**
 * PTZ控制按钮（使用新 ViewModel 架构）
 * 按下开始控制，释放停止
 * 
 * 数据源：
 * - camerasVM: CamerasViewModel - 相机 PTZ 控制
 */
Button {
    id: root
    
    // 属性
    property string commandType: ""  // tiltUp, tiltDown, panLeft, panRight, zoomIn, zoomOut
    property int cameraId: 1
    property var camerasVM: null  // CamerasViewModel
    
    // PTZ 速度配置
    property int panSpeed: 50
    property int tiltSpeed: 50
    property int zoomSpeed: 50
    
    // 按下时执行PTZ命令
    onPressed: {
        if (camerasVM) {
            if (commandType === "tiltUp") {
                camerasVM.controlPTZ(cameraId, 0, tiltSpeed, 0)
            } else if (commandType === "tiltDown") {
                camerasVM.controlPTZ(cameraId, 0, -tiltSpeed, 0)
            } else if (commandType === "panLeft") {
                camerasVM.controlPTZ(cameraId, -panSpeed, 0, 0)
            } else if (commandType === "panRight") {
                camerasVM.controlPTZ(cameraId, panSpeed, 0, 0)
            } else if (commandType === "zoomIn") {
                // 使用专门的变焦方法
                camerasVM.zoomIn(cameraId)
            } else if (commandType === "zoomOut") {
                // 使用专门的变焦方法
                camerasVM.zoomOut(cameraId)
            }
        }
    }
    
    // 释放时停止
    onReleased: {
        if (camerasVM) {
            if (commandType === "zoomIn" || commandType === "zoomOut") {
                // 变焦停止
                camerasVM.zoomStop(cameraId)
            } else {
                // 云台停止
                camerasVM.stopPTZ(cameraId)
            }
        }
    }
    
    background: Rectangle {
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
