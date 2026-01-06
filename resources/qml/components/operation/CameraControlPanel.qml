import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

/**
 * 相机控制面板（使用新 ViewModel 架构）
 * 
 * 数据源：
 * - camerasVM: CamerasViewModel - 相机状态和控制
 * 
 * 设计：按钮始终可用，未连接时点击会触发统一错误提示（由 CameraService 处理）
 * 连接状态显示在视频窗口上，不在控制面板
 */
Rectangle {
    id: root
    
    // 输入属性
    property int cameraId: 1
    property var camerasVM: null  // CamerasViewModel
    
    // 从 ViewModel 获取的状态
    property var cameraState: camerasVM ? camerasVM.getCameraState(cameraId) : ({})
    
    // 状态属性
    property bool isPlaying: cameraState.isStreaming || false
    property bool isRecording: cameraState.isRecording || false
    
    color: "#f8f9fa"
    border.color: "#ddd"
    border.width: 1
    radius: 6
    
    // 控制按钮行
    RowLayout {
        anchors.fill: parent
        anchors.margins: 4
        spacing: 4
        
        // 播放/暂停按钮
        Button {
            text: root.isPlaying ? "暂停" : "播放"
            Layout.fillWidth: true
            Layout.fillHeight: true
            enabled: root.camerasVM !== null
            
            onClicked: {
                if (root.camerasVM) {
                    if (!root.isPlaying) {
                        root.camerasVM.startVideoStream(root.cameraId)
                    } else {
                        root.camerasVM.stopVideoStream(root.cameraId)
                    }
                }
            }
            
            background: Rectangle {
                color: root.isPlaying ? "#e67e22" : "#27ae60"
                radius: 4
            }
            contentItem: Text {
                text: parent.text
                color: "white"
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                font.pixelSize: 11
                font.bold: true
            }
        }
        
        // 录制按钮
        Button {
            text: root.isRecording ? "停止" : "录制"
            Layout.fillWidth: true
            Layout.fillHeight: true
            enabled: root.camerasVM !== null
            
            onClicked: {
                if (root.camerasVM) {
                    if (!root.isRecording) {
                        root.camerasVM.startRecording(root.cameraId)
                    } else {
                        root.camerasVM.stopRecording(root.cameraId)
                    }
                }
            }
            
            background: Rectangle {
                color: root.isRecording ? "#e74c3c" : "#3498db"
                radius: 4
            }
            contentItem: Text {
                text: parent.text
                color: "white"
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                font.pixelSize: 11
                font.bold: true
            }
        }
        
        // PTZ 控制按钮
        PtzButton { text: "放大"; Layout.fillWidth: true; Layout.fillHeight: true; enabled: root.camerasVM !== null; camerasVM: root.camerasVM; cameraId: root.cameraId; commandType: "zoomIn" }
        PtzButton { text: "缩小"; Layout.fillWidth: true; Layout.fillHeight: true; enabled: root.camerasVM !== null; camerasVM: root.camerasVM; cameraId: root.cameraId; commandType: "zoomOut" }
        PtzButton { text: "上移"; Layout.fillWidth: true; Layout.fillHeight: true; enabled: root.camerasVM !== null; camerasVM: root.camerasVM; cameraId: root.cameraId; commandType: "tiltUp" }
        PtzButton { text: "下移"; Layout.fillWidth: true; Layout.fillHeight: true; enabled: root.camerasVM !== null; camerasVM: root.camerasVM; cameraId: root.cameraId; commandType: "tiltDown" }
        PtzButton { text: "左移"; Layout.fillWidth: true; Layout.fillHeight: true; enabled: root.camerasVM !== null; camerasVM: root.camerasVM; cameraId: root.cameraId; commandType: "panLeft" }
        PtzButton { text: "右移"; Layout.fillWidth: true; Layout.fillHeight: true; enabled: root.camerasVM !== null; camerasVM: root.camerasVM; cameraId: root.cameraId; commandType: "panRight" }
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
}
