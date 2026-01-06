import QtQuick 2.15
import QtQuick.Controls 2.15

/**
 * PTZ控制按钮（使用新 ViewModel 架构）
 * 按下开始控制，释放停止
 * 
 * 数据源：
 * - camerasVM: CamerasViewModel - 相机 PTZ 控制
 * 
 * 设计：按钮始终可用，未连接时点击会触发统一错误提示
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
        if (!camerasVM) return
        
        if (commandType === "tiltUp") {
            camerasVM.controlPTZ(cameraId, 0, tiltSpeed, 0)
        } else if (commandType === "tiltDown") {
            camerasVM.controlPTZ(cameraId, 0, -tiltSpeed, 0)
        } else if (commandType === "panLeft") {
            camerasVM.controlPTZ(cameraId, -panSpeed, 0, 0)
        } else if (commandType === "panRight") {
            camerasVM.controlPTZ(cameraId, panSpeed, 0, 0)
        } else if (commandType === "zoomIn") {
            camerasVM.zoomIn(cameraId)
        } else if (commandType === "zoomOut") {
            camerasVM.zoomOut(cameraId)
        }
    }
    
    // 释放时停止
    onReleased: {
        if (!camerasVM) return
        
        if (commandType === "zoomIn" || commandType === "zoomOut") {
            camerasVM.zoomStop(cameraId)
        } else {
            camerasVM.stopPTZ(cameraId)
        }
    }
    
    background: Rectangle {
        color: root.pressed ? "#c0392b" : "#3498db"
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
