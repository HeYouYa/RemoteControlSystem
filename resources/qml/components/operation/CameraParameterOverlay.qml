import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

/**
 * 相机参数覆盖显示组件（简化版）
 */
Rectangle {
    property var cameraViewModel: null
    property string cameraTitle: "相机"
    property string position: "topLeft"  // topLeft, topRight
    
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
            text: cameraViewModel ? "连接: " + ((cameraViewModel.isVideoConnected || cameraViewModel.isControlConnected) ? "已连接" : "未连接") : ""
            color: "#FFFFFF"
            font.pixelSize: 10
            visible: cameraViewModel !== null
        }
        
        Text {
            text: cameraViewModel ? "视频: " + (cameraViewModel.isStreaming ? "播放中" : "已停止") : ""
            color: "#FFFFFF"
            font.pixelSize: 10
            visible: cameraViewModel !== null
        }
        
        Text {
            text: cameraViewModel ? ("偏航(Yaw): " + cameraViewModel.currentPan.toFixed(1) + "°") : ""
            color: "#FFFFFF"
            font.pixelSize: 10
            visible: cameraViewModel !== null
        }

        Text {
            text: cameraViewModel ? ("俯仰(Pitch): " + cameraViewModel.currentTilt.toFixed(1) + "°") : ""
            color: "#FFFFFF"
            font.pixelSize: 10
            visible: cameraViewModel !== null
        }

        Text {
            text: cameraViewModel && cameraViewModel.isRecording ? "🔴 录制中" : ""
            color: "#FF4444"
            font.pixelSize: 10
            font.bold: true
            visible: cameraViewModel !== null && cameraViewModel.isRecording
        }
    }
}
