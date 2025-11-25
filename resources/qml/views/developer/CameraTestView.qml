import QtQuick 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12

Item {
    id: root
    
    signal backRequested()
    
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 15
        
        // 标题栏
        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            
            Button {
                text: "← 返回"
                onClicked: root.backRequested()
            }
            
            Label {
                text: "相机测试调试界面"
                font.pixelSize: 24
                font.bold: true
                Layout.fillWidth: true
            }
        }
        
        // 状态栏
        Rectangle {
            Layout.fillWidth: true
            height: 40
            color: cameraTestViewModel.errorMessage !== "" ? "#ffebee" : 
                   cameraTestViewModel.isStreaming ? "#e8f5e9" : "#f5f5f5"
            border.color: cameraTestViewModel.errorMessage !== "" ? "#f44336" : 
                         cameraTestViewModel.isStreaming ? "#4caf50" : "#bdbdbd"
            border.width: 1
            radius: 4
            
            RowLayout {
                anchors.fill: parent
                anchors.margins: 10
                spacing: 20
                
                Label {
                    text: "状态:"
                    font.bold: true
                }
                
                Label {
                    text: cameraTestViewModel.statusMessage
                    Layout.fillWidth: true
                }
                
                Label {
                    text: cameraTestViewModel.cameraConnectionState
                    font.bold: true
                    color: cameraTestViewModel.cameraConnectionState === "Online" ? "#4caf50" :
                           cameraTestViewModel.cameraConnectionState === "Probing" ? "#ff9800" : "#f44336"
                }
                
                Label {
                    text: cameraTestViewModel.isRecording ? "●REC" : ""
                    font.bold: true
                    font.pixelSize: 14
                    color: "#f44336"
                }
            }
        }
        
        // 主内容区域
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 15
            
            // 左侧控制面板
            Rectangle {
                Layout.preferredWidth: 320
                Layout.fillHeight: true
                color: "#fafafa"
                border.color: "#e0e0e0"
                border.width: 1
                radius: 8
                
                ScrollView {
                    anchors.fill: parent
                    anchors.margins: 15
                    clip: true
                    
                    ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
                    ScrollBar.vertical.policy: ScrollBar.AsNeeded
                    
                    ColumnLayout {
                        width: parent.width - 20
                        spacing: 15
                        
                        // 相机选择
                        GroupBox {
                            title: "相机选择"
                            Layout.fillWidth: true
                            
                            ColumnLayout {
                                width: parent.width
                                
                                ComboBox {
                                    id: cameraSelector
                                    Layout.fillWidth: true
                                    model: cameraTestViewModel.cameraList
                                    currentIndex: cameraTestViewModel.selectedCameraId - 1
                                    onCurrentIndexChanged: {
                                        if (currentIndex >= 0) {
                                            cameraTestViewModel.selectedCameraId = currentIndex + 1
                                        }
                                    }
                                }
                                
                                Label {
                                    text: "连接状态: " + cameraTestViewModel.cameraConnectionState
                                    color: cameraTestViewModel.cameraConnectionState === "Online" ? "#4caf50" :
                                           cameraTestViewModel.cameraConnectionState === "Probing" ? "#ff9800" : "#f44336"
                                }
                                
                                Label {
                                    text: "视频状态: " + cameraTestViewModel.videoState
                                    color: cameraTestViewModel.videoState === "Playing" || cameraTestViewModel.videoState === "Recording" ? "#4caf50" : "#757575"
                                }
                            }
                        }
                        
                        // 视频流控制
                        GroupBox {
                            title: "视频流控制"
                            Layout.fillWidth: true
                            
                            ColumnLayout {
                                width: parent.width
                                spacing: 8
                                
                                RowLayout {
                                    Layout.fillWidth: true
                                    
                                    Button {
                                        text: "播放"
                                        Layout.fillWidth: true
                                        enabled: !cameraTestViewModel.isStreaming
                                        onClicked: cameraTestViewModel.startVideoStream()
                                    }
                                    
                                    Button {
                                        text: cameraTestViewModel.isPaused ? "恢复" : "暂停"
                                        Layout.fillWidth: true
                                        enabled: cameraTestViewModel.isStreaming
                                        onClicked: {
                                            if (cameraTestViewModel.isPaused) {
                                                cameraTestViewModel.resumeVideoStream()
                                            } else {
                                                cameraTestViewModel.pauseVideoStream()
                                            }
                                        }
                                    }
                                }
                                
                                Button {
                                    text: "停止"
                                    Layout.fillWidth: true
                                    enabled: cameraTestViewModel.isStreaming || cameraTestViewModel.isPaused
                                    onClicked: cameraTestViewModel.stopVideoStream()
                                }
                                
                                Rectangle {
                                    Layout.fillWidth: true
                                    height: 1
                                    color: "#e0e0e0"
                                }
                                
                                Label {
                                    text: "流状态: " + cameraTestViewModel.streamState
                                    font.pixelSize: 12
                                }
                                
                                Label {
                                    text: "帧率: " + cameraTestViewModel.currentFps + " FPS"
                                    font.pixelSize: 12
                                }
                                
                                Label {
                                    text: "丢帧: " + cameraTestViewModel.droppedFrames
                                    font.pixelSize: 12
                                    color: cameraTestViewModel.droppedFrames > 10 ? "#ff9800" : "#757575"
                                }
                            }
                        }
                        
                        // 录制控制
                        GroupBox {
                            title: "录制控制"
                            Layout.fillWidth: true
                            
                            ColumnLayout {
                                width: parent.width
                                spacing: 8
                                
                                Button {
                                    text: "开始录制"
                                    Layout.fillWidth: true
                                    enabled: !cameraTestViewModel.isRecording
                                    onClicked: cameraTestViewModel.startRecording()
                                }
                                
                                Button {
                                    text: "停止录制"
                                    Layout.fillWidth: true
                                    enabled: cameraTestViewModel.isRecording
                                    onClicked: cameraTestViewModel.stopRecording()
                                }
                                
                                Rectangle {
                                    Layout.fillWidth: true
                                    height: 1
                                    color: "#e0e0e0"
                                }
                                
                                Label {
                                    text: "录制状态: " + cameraTestViewModel.recordingState
                                    font.pixelSize: 12
                                }
                                
                                Label {
                                    text: "录制时长: " + Math.floor(cameraTestViewModel.recordingDuration / 60) + ":" + 
                                          (cameraTestViewModel.recordingDuration % 60 < 10 ? "0" : "") + 
                                          (cameraTestViewModel.recordingDuration % 60)
                                    font.pixelSize: 12
                                }
                                
                                Label {
                                    text: "文件: " + (cameraTestViewModel.recordingFilePath !== "" ? 
                                          cameraTestViewModel.recordingFilePath.split('/').pop() : "无")
                                    font.pixelSize: 11
                                    wrapMode: Text.WrapAnywhere
                                    Layout.fillWidth: true
                                }
                            }
                        }
                        
                        // PTZ云台控制
                        GroupBox {
                            title: "PTZ云台控制"
                            Layout.fillWidth: true
                            
                            ColumnLayout {
                                width: parent.width
                                spacing: 10
                                
                                // 方向控制网格
                                GridLayout {
                                    Layout.alignment: Qt.AlignHCenter
                                    columns: 3
                                    rows: 3
                                    columnSpacing: 5
                                    rowSpacing: 5
                                    
                                    // 第一行：上
                                    Item { width: 50; height: 50 }
                                    Button {
                                        text: "↑"
                                        width: 50
                                        height: 50
                                        font.pixelSize: 20
                                        onPressed: cameraTestViewModel.movePanTilt(0, -cameraTestViewModel.tiltSpeed)
                                        onReleased: cameraTestViewModel.stopGimbal()
                                    }
                                    Item { width: 50; height: 50 }
                                    
                                    // 第二行：左、停止、右
                                    Button {
                                        text: "←"
                                        width: 50
                                        height: 50
                                        font.pixelSize: 20
                                        onPressed: cameraTestViewModel.movePanTilt(-cameraTestViewModel.panSpeed, 0)
                                        onReleased: cameraTestViewModel.stopGimbal()
                                    }
                                    Button {
                                        text: "◉"
                                        width: 50
                                        height: 50
                                        font.pixelSize: 16
                                        onClicked: cameraTestViewModel.resetGimbalPosition()
                                    }
                                    Button {
                                        text: "→"
                                        width: 50
                                        height: 50
                                        font.pixelSize: 20
                                        onPressed: cameraTestViewModel.movePanTilt(cameraTestViewModel.panSpeed, 0)
                                        onReleased: cameraTestViewModel.stopGimbal()
                                    }
                                    
                                    // 第三行：下
                                    Item { width: 50; height: 50 }
                                    Button {
                                        text: "↓"
                                        width: 50
                                        height: 50
                                        font.pixelSize: 20
                                        onPressed: cameraTestViewModel.movePanTilt(0, cameraTestViewModel.tiltSpeed)
                                        onReleased: cameraTestViewModel.stopGimbal()
                                    }
                                    Item { width: 50; height: 50 }
                                }
                                
                                // 变焦控制
                                RowLayout {
                                    Layout.fillWidth: true
                                    
                                    Button {
                                        text: "Z-"
                                        Layout.fillWidth: true
                                        onPressed: cameraTestViewModel.controlZoom(-cameraTestViewModel.zoomSpeed)
                                        onReleased: cameraTestViewModel.stopGimbal()
                                    }
                                    
                                    Button {
                                        text: "Z+"
                                        Layout.fillWidth: true
                                        onPressed: cameraTestViewModel.controlZoom(cameraTestViewModel.zoomSpeed)
                                        onReleased: cameraTestViewModel.stopGimbal()
                                    }
                                }
                                
                                Rectangle {
                                    Layout.fillWidth: true
                                    height: 1
                                    color: "#e0e0e0"
                                }
                                
                                // 速度控制
                                Label {
                                    text: "水平速度: " + cameraTestViewModel.panSpeed
                                    font.pixelSize: 12
                                }
                                Slider {
                                    id: panSpeedSlider
                                    Layout.fillWidth: true
                                    from: 0
                                    to: 100
                                    value: cameraTestViewModel.panSpeed
                                    onValueChanged: cameraTestViewModel.panSpeed = Math.round(value)
                                }
                                
                                Label {
                                    text: "垂直速度: " + cameraTestViewModel.tiltSpeed
                                    font.pixelSize: 12
                                }
                                Slider {
                                    id: tiltSpeedSlider
                                    Layout.fillWidth: true
                                    from: 0
                                    to: 100
                                    value: cameraTestViewModel.tiltSpeed
                                    onValueChanged: cameraTestViewModel.tiltSpeed = Math.round(value)
                                }
                                
                                Label {
                                    text: "变焦速度: " + cameraTestViewModel.zoomSpeed
                                    font.pixelSize: 12
                                }
                                Slider {
                                    id: zoomSpeedSlider
                                    Layout.fillWidth: true
                                    from: 0
                                    to: 100
                                    value: cameraTestViewModel.zoomSpeed
                                    onValueChanged: cameraTestViewModel.zoomSpeed = Math.round(value)
                                }
                                
                                Rectangle {
                                    Layout.fillWidth: true
                                    height: 1
                                    color: "#e0e0e0"
                                }
                                
                                // PTZ状态
                                Label {
                                    text: "Pan: " + cameraTestViewModel.currentPan.toFixed(1) + "°"
                                    font.pixelSize: 12
                                }
                                Label {
                                    text: "Tilt: " + cameraTestViewModel.currentTilt.toFixed(1) + "°"
                                    font.pixelSize: 12
                                }
                                Label {
                                    text: "Zoom: " + cameraTestViewModel.currentZoom.toFixed(1) + "x"
                                    font.pixelSize: 12
                                }
                            }
                        }
                    }
                }
            }
            
            // 中间视频显示区域
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: "#000000"
                border.color: "#424242"
                border.width: 2
                radius: 8
                
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 10
                    spacing: 10
                    
                    Label {
                        text: "视频预览"
                        font.pixelSize: 16
                        font.bold: true
                        color: "#ffffff"
                        Layout.alignment: Qt.AlignHCenter
                    }
                    
                    // 视频显示区域
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        color: "#1a1a1a"
                        border.color: "#424242"
                        border.width: 1
                        
                        Image {
                            id: videoImage
                            anchors.fill: parent
                            anchors.margins: 2
                            fillMode: Image.PreserveAspectFit
                            cache: false
                            asynchronous: false
                            
                            // 使用ImageProvider显示视频帧
                            source: cameraTestViewModel.isStreaming ? "image://videoframe/frame_" + Date.now() : ""
                            
                            // 连接ViewModel的视频帧更新信号
                            Connections {
                                target: cameraTestViewModel
                                function onVideoFrameUpdated() {
                                    // 更新图像源以触发重新加载
                                    videoImage.source = "image://videoframe/frame_" + Date.now()
                                }
                            }
                            
                            Label {
                                anchors.centerIn: parent
                                text: cameraTestViewModel.isStreaming ? "视频流播放中..." : "无视频信号\n点击'播放'开始视频流"
                                font.pixelSize: 16
                                color: "#757575"
                                horizontalAlignment: Text.AlignHCenter
                                visible: !cameraTestViewModel.isStreaming
                            }
                        }
                    }
                    
                    // 视频信息
                    Rectangle {
                        Layout.fillWidth: true
                        height: 30
                        color: "#1a1a1a"
                        border.color: "#424242"
                        border.width: 1
                        radius: 4
                        
                        RowLayout {
                            anchors.fill: parent
                            anchors.margins: 5
                            spacing: 15
                            
                            Label {
                                text: cameraTestViewModel.streamState
                                color: "#4caf50"
                                font.pixelSize: 12
                            }
                            
                            Label {
                                text: cameraTestViewModel.currentFps + " FPS"
                                color: "#ffffff"
                                font.pixelSize: 12
                            }
                            
                            Label {
                                text: "控制模式: " + cameraTestViewModel.controlMode
                                color: "#ffffff"
                                font.pixelSize: 12
                            }
                            
                            Item { Layout.fillWidth: true }
                            
                            Label {
                                text: cameraTestViewModel.isRecording ? "● 录制中" : ""
                                color: "#f44336"
                                font.pixelSize: 12
                                font.bold: true
                            }
                        }
                    }
                }
            }
            
            // 右侧日志区域
            Rectangle {
                Layout.preferredWidth: 320
                Layout.fillHeight: true
                color: "#fafafa"
                border.color: "#e0e0e0"
                border.width: 1
                radius: 8
                
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 10
                    spacing: 10
                    
                    RowLayout {
                        Layout.fillWidth: true
                        
                        Label {
                            text: "日志输出"
                            font.pixelSize: 14
                            font.bold: true
                            Layout.fillWidth: true
                        }
                        
                        Switch {
                            id: autoScrollSwitch
                            text: "自动滚动"
                            checked: cameraTestViewModel.autoScroll
                            onCheckedChanged: cameraTestViewModel.autoScroll = checked
                        }
                        
                        Button {
                            text: "清除"
                            onClicked: cameraTestViewModel.clearLog()
                        }
                    }
                    
                    ScrollView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        
                        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
                        
                        TextArea {
                            id: logTextArea
                            readOnly: true
                            text: cameraTestViewModel.cameraDataLog
                            font.family: "Monospace"
                            font.pixelSize: 11
                            wrapMode: TextEdit.NoWrap
                            selectByMouse: true
                            
                            background: Rectangle {
                                color: "#ffffff"
                                border.color: "#e0e0e0"
                                border.width: 1
                                radius: 4
                            }
                            
                            onTextChanged: {
                                if (autoScrollSwitch.checked) {
                                    logTextArea.cursorPosition = logTextArea.length
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

