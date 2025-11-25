import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

/**
 * 相机控制面板（V1界面风格）
 * 提供播放、录制、缩放、PTZ控制功能
 */
Rectangle {
    id: root
    
    // 输入属性
    property var cameraViewModel: null
    property int cameraId: 1
    
    // 状态属性（绑定到ViewModel）
    property bool isPlaying: cameraViewModel ? cameraViewModel.isStreaming : false
    property bool isRecording: false
    
    color: "#f8f9fa"
    border.color: "#dee2e6"
    border.width: 1
    radius: 6
    
    RowLayout {
        anchors.fill: parent
        anchors.margins: 8
        spacing: 4
        
        // 播放/暂停按钮
        Button {
            id: playBtn
            text: root.isPlaying ? "暂停" : "播放"
            Layout.fillWidth: true
            Layout.fillHeight: true
            enabled: root.cameraViewModel !== null
            
            onClicked: {
                if (root.cameraViewModel) {
                    if (!root.isPlaying) {
                        // 调用启动，状态由ViewModel的isStreaming属性自动更新
                        root.cameraViewModel.startVideoStream()
                    } else {
                        root.cameraViewModel.stopVideoStream()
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
            id: recordBtn
            text: root.isRecording ? "停止" : "录制"
            Layout.fillWidth: true
            Layout.fillHeight: true
            enabled: root.cameraViewModel !== null
            
            onClicked: {
                if (root.cameraViewModel) {
                    if (!root.isRecording) {
                        // 调用开始录制，状态由Connections自动同步
                        root.cameraViewModel.startRecording()
                    } else {
                        // 调用停止录制，状态由Connections自动同步
                        root.cameraViewModel.stopRecording()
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
        
        // 放大按钮
        PtzButton {
            text: "放大"
            Layout.fillWidth: true
            Layout.fillHeight: true
            enabled: root.cameraViewModel !== null
            cameraViewModel: root.cameraViewModel
            cameraId: root.cameraId
            commandType: "zoomIn"
        }
        
        // 缩小按钮
        PtzButton {
            text: "缩小"
            Layout.fillWidth: true
            Layout.fillHeight: true
            enabled: root.cameraViewModel !== null
            cameraViewModel: root.cameraViewModel
            cameraId: root.cameraId
            commandType: "zoomOut"
        }
        
        // 上移按钮
        PtzButton {
            text: "上移"
            Layout.fillWidth: true
            Layout.fillHeight: true
            enabled: root.cameraViewModel !== null
            cameraViewModel: root.cameraViewModel
            cameraId: root.cameraId
            commandType: "tiltUp"
        }
        
        // 下移按钮
        PtzButton {
            text: "下移"
            Layout.fillWidth: true
            Layout.fillHeight: true
            enabled: root.cameraViewModel !== null
            cameraViewModel: root.cameraViewModel
            cameraId: root.cameraId
            commandType: "tiltDown"
        }
        
        // 左移按钮
        PtzButton {
            text: "左移"
            Layout.fillWidth: true
            Layout.fillHeight: true
            enabled: root.cameraViewModel !== null
            cameraViewModel: root.cameraViewModel
            cameraId: root.cameraId
            commandType: "panLeft"
        }
        
        // 右移按钮
        PtzButton {
            text: "右移"
            Layout.fillWidth: true
            Layout.fillHeight: true
            enabled: root.cameraViewModel !== null
            cameraViewModel: root.cameraViewModel
            cameraId: root.cameraId
            commandType: "panRight"
        }
    }
    
    // 状态同步
    Connections {
        target: root.cameraViewModel
        enabled: root.cameraViewModel !== null
        
        function onIsStreamingChanged() {
            root.isPlaying = root.cameraViewModel.isStreaming
        }
        
        function onIsRecordingChanged() {
            root.isRecording = root.cameraViewModel.isRecording
        }
    }
    
    Component.onCompleted: {
        if (root.cameraViewModel) {
            // 设置相机ID（只设置一次）
            root.cameraViewModel.selectedCameraId = root.cameraId
            // 同步状态
            root.isPlaying = root.cameraViewModel.isStreaming
            root.isRecording = root.cameraViewModel.isRecording
        }
    }
}
