import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

/**
 * 相机参数覆盖显示组件（使用新 ViewModel 架构）
 * 
 * 数据源：
 * - camerasVM: CamerasViewModel - 相机状态
 */
Rectangle {
    id: root
    
    property var camerasVM: null  // CamerasViewModel
    property int cameraId: 1
    property string cameraTitle: "相机"
    property string position: "topLeft"  // topLeft, topRight
    
    // 从 ViewModel 获取的状态 - 使用函数调用确保每次都获取最新值
    property var cameraState: ({})
    
    // 组件完成时获取初始状态
    Component.onCompleted: {
        if (camerasVM) {
            cameraState = camerasVM.getCameraState(cameraId)
        }
    }
    
    width: contentColumn.width + 16
    height: contentColumn.height + 12
    color: "#A0000000"
    radius: 6
    
    Column {
        id: contentColumn
        anchors.centerIn: parent
        spacing: 4
        
        Text {
            text: cameraTitle
            color: "#FFD700"
            font.pixelSize: 12
            font.bold: true
        }
        
        Text {
            text: "连接: " + (cameraState.connectionState === "Online" ? "已连接" : "未连接")
            color: "#FFFFFF"
            font.pixelSize: 10
            visible: camerasVM !== null
        }
        
        Text {
            text: "视频: " + (cameraState.isStreaming ? "播放中" : "已停止")
            color: "#FFFFFF"
            font.pixelSize: 10
            visible: camerasVM !== null
        }
        
        Text {
            text: "偏航(Yaw): " + (cameraState.pan !== undefined ? cameraState.pan.toFixed(1) : "0.0") + "°"
            color: "#FFFFFF"
            font.pixelSize: 10
            visible: camerasVM !== null
        }

        Text {
            text: "俯仰(Pitch): " + (cameraState.tilt !== undefined ? cameraState.tilt.toFixed(1) : "0.0") + "°"
            color: "#FFFFFF"
            font.pixelSize: 10
            visible: camerasVM !== null
        }

        Text {
            text: "变焦: " + (cameraState.zoom !== undefined ? cameraState.zoom.toFixed(1) : "1.0") + "x" + 
                  (cameraState.zoomMax !== undefined && cameraState.zoomMax > 1 ? " / " + cameraState.zoomMax.toFixed(1) + "x" : "")
            color: "#FFFFFF"
            font.pixelSize: 10
            visible: camerasVM !== null
        }

        Text {
            text: "🔴 录制中"
            color: "#FF4444"
            font.pixelSize: 10
            font.bold: true
            visible: camerasVM !== null && cameraState.isRecording
        }
    }
    
    // 状态更新连接
    Connections {
        target: camerasVM
        enabled: camerasVM !== null
        
        function onCameraStateChanged(camId) {
            if (camId === root.cameraId) {
                root.cameraState = camerasVM.getCameraState(root.cameraId)
            }
        }
        function onCameraStatesChanged() {
            root.cameraState = camerasVM.getCameraState(root.cameraId)
        }
    }
    
    // 当 camerasVM 变化时重新获取状态
    onCamerasVMChanged: {
        if (camerasVM) {
            cameraState = camerasVM.getCameraState(cameraId)
        }
    }
}
