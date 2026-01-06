import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

/**
 * 相机视频覆盖组件
 * 
 * 提供：
 * - 框选交互（MouseArea）
 * - 跟踪框显示
 * - AITrackingOverlay集成
 * - 确认对话框
 * 
 * Requirements: 1.1, 1.2, 1.3, 1.4, 1.5, 1.6, 2.1, 2.2, 2.3, 2.4, 3.1, 3.2, 3.3, 3.4
 */
Item {
    id: root
    
    // ========== 必需属性 ==========
    property var camerasVM: null  // CamerasViewModel
    property int cameraId: 1
    
    // ========== 视频尺寸属性（用于坐标转换） ==========
    // 实际视频帧的尺寸（从配置获取，默认1920x1080）
    property int videoWidth: 1920
    property int videoHeight: 1080
    
    // ========== 框选状态属性 ==========
    property bool isSelecting: false
    property point selectionStart: Qt.point(0, 0)
    property rect selectionRect: Qt.rect(0, 0, 0, 0)
    
    // ========== 跟踪状态属性 ==========
    property string trackingState: "idle"  // idle, selecting, tracking, lost
    property var trackingBox: ({})
    
    // ========== 内部状态 ==========
    property bool _isDragging: false
    
    // ========== 坐标转换函数 ==========
    // 将UI坐标转换为视频坐标
    function uiToVideoCoord(uiX, uiY) {
        var scaleX = videoWidth / root.width
        var scaleY = videoHeight / root.height
        return {
            x: uiX * scaleX,
            y: uiY * scaleY
        }
    }
    
    // 将视频坐标转换为UI坐标
    function videoToUiCoord(videoX, videoY) {
        var scaleX = root.width / videoWidth
        var scaleY = root.height / videoHeight
        return {
            x: videoX * scaleX,
            y: videoY * scaleY
        }
    }
    
    // 将UI矩形转换为视频矩形
    function uiToVideoRect(uiRect) {
        var scaleX = videoWidth / root.width
        var scaleY = videoHeight / root.height
        return {
            x: uiRect.x * scaleX,
            y: uiRect.y * scaleY,
            width: uiRect.width * scaleX,
            height: uiRect.height * scaleY
        }
    }
    
    // 将视频矩形转换为UI矩形
    function videoToUiRect(videoRect) {
        var scaleX = root.width / videoWidth
        var scaleY = root.height / videoHeight
        return {
            x: (videoRect.x || 0) * scaleX,
            y: (videoRect.y || 0) * scaleY,
            width: (videoRect.width || 0) * scaleX,
            height: (videoRect.height || 0) * scaleY
        }
    }
    
    // ========== 框选交互MouseArea ==========
    // Requirements: 1.2, 1.3
    MouseArea {
        id: selectionArea
        anchors.fill: parent
        enabled: root.isSelecting
        hoverEnabled: true
        cursorShape: root.isSelecting ? Qt.CrossCursor : Qt.ArrowCursor
        
        property point startPoint: Qt.point(0, 0)
        
        onPressed: {
            if (!root.isSelecting) return
            
            startPoint = Qt.point(mouse.x, mouse.y)
            root.selectionStart = startPoint
            root.selectionRect = Qt.rect(mouse.x, mouse.y, 0, 0)
            root._isDragging = true
        }
        
        onPositionChanged: {
            if (!root._isDragging || !root.isSelecting) return
            
            var x = Math.min(startPoint.x, mouse.x)
            var y = Math.min(startPoint.y, mouse.y)
            var w = Math.abs(mouse.x - startPoint.x)
            var h = Math.abs(mouse.y - startPoint.y)
            root.selectionRect = Qt.rect(x, y, w, h)
        }

        onReleased: {
            if (!root._isDragging) return
            root._isDragging = false
            
            // Requirements: 1.4, 1.6
            if (root.selectionRect.width >= 10 && root.selectionRect.height >= 10) {
                // 框选区域有效，显示确认对话框
                confirmDialog.open()
            } else {
                // 框选区域太小，显示错误提示
                errorTip.show("框选区域太小（需≥10像素），请重新框选")
                root.selectionRect = Qt.rect(0, 0, 0, 0)
            }
        }
    }
    
    // ========== 框选预览矩形 ==========
    // Requirements: 1.3
    Rectangle {
        id: selectionPreview
        visible: root.isSelecting && root.selectionRect.width > 0
        x: root.selectionRect.x
        y: root.selectionRect.y
        width: root.selectionRect.width
        height: root.selectionRect.height
        color: "transparent"
        border.color: "#00BFFF"
        border.width: 2
        
        // 虚线效果
        Rectangle {
            anchors.fill: parent
            anchors.margins: 2
            color: "transparent"
            border.color: "#00BFFF"
            border.width: 1
            opacity: 0.5
        }
    }
    
    // ========== 跟踪框显示 ==========
    // Requirements: 7.1, 7.2, 7.3, 7.4
    Rectangle {
        id: trackingBoxDisplay
        // 检查 trackingBox 是否有效
        property bool hasValidBox: root.trackingBox && 
                                   (root.trackingBox.width !== undefined) && 
                                   (root.trackingBox.width > 0)
        
        // 将视频坐标转换为UI坐标
        property var uiBox: hasValidBox ? root.videoToUiRect(root.trackingBox) : {x: 0, y: 0, width: 0, height: 0}
        
        visible: (root.trackingState === "tracking" || root.trackingState === "lost") && hasValidBox
        x: uiBox.x
        y: uiBox.y
        width: uiBox.width
        height: uiBox.height
        color: "transparent"
        
        onVisibleChanged: {
            console.log("[CameraVideoOverlay] 跟踪框可见性变化:", visible, 
                       "state:", root.trackingState, 
                       "hasValidBox:", hasValidBox,
                       "videoBox:", JSON.stringify(root.trackingBox),
                       "uiBox:", JSON.stringify(uiBox),
                       "overlaySize:", root.width, "x", root.height)
        }
        
        // Requirements: 7.1 绿色（正常跟踪）, 7.2 黄色（临时丢失）, 7.3 红色（跟踪失败）
        border.color: {
            switch(root.trackingState) {
                case "tracking": return "#00FF00"   // 绿色 - 正常跟踪
                case "searching": return "#FFFF00" // 黄色 - 临时丢失
                case "lost": return "#FF0000"      // 红色 - 跟踪失败
                default: return "transparent"
            }
        }
        border.width: 2
        radius: 2
        
        // Requirements: 7.3 闪烁动画（丢失状态）
        SequentialAnimation on opacity {
            id: blinkAnimation
            running: root.trackingState === "lost"
            loops: Animation.Infinite
            NumberAnimation { to: 0.3; duration: 500 }
            NumberAnimation { to: 1.0; duration: 500 }
        }
        
        // 跟踪框角标
        Rectangle {
            width: 8; height: 8
            anchors.top: parent.top
            anchors.left: parent.left
            color: parent.border.color
        }
        Rectangle {
            width: 8; height: 8
            anchors.top: parent.top
            anchors.right: parent.right
            color: parent.border.color
        }
        Rectangle {
            width: 8; height: 8
            anchors.bottom: parent.bottom
            anchors.left: parent.left
            color: parent.border.color
        }
        Rectangle {
            width: 8; height: 8
            anchors.bottom: parent.bottom
            anchors.right: parent.right
            color: parent.border.color
        }
    }
    
    // ========== 跟踪状态显示 ==========
    // 显示跟踪状态（替代原来的置信度显示）
    Rectangle {
        id: trackingStatusDisplay
        visible: (root.trackingState === "tracking" || root.trackingState === "lost") && trackingBoxDisplay.hasValidBox
        anchors.top: trackingBoxDisplay.bottom
        anchors.left: trackingBoxDisplay.left
        anchors.topMargin: 4
        width: statusText.width + 12
        height: statusText.height + 6
        color: "#AA000000"
        radius: 3
        
        // 根据跟踪状态获取显示文本和颜色
        // AITrackStatusCode: 0=NormalAI, 1=IntermittentLost, 2=Lost, 3=Cancelled, 4=NormalArbitrary
        // 特殊值: 255=无目标(跟踪未开启)
        property string statusLabel: {
            var status = root.trackingBox ? root.trackingBox.trackStatus : -1
            switch(status) {
                case 0: return "AI跟踪中"      // NormalAI
                case 1: return "短暂遮挡"      // IntermittentLost
                case 2: return "目标丢失"      // Lost
                case 3: return "已取消"        // Cancelled
                case 4: return "跟踪中"        // NormalArbitrary
                case 255: return "无目标"      // 跟踪未开启/无目标
                default: return root.trackingState === "tracking" ? "识别中..." : "无目标"
            }
        }
        
        property color statusColor: {
            var status = root.trackingBox ? root.trackingBox.trackStatus : -1
            switch(status) {
                case 0:  // NormalAI
                case 4:  // NormalArbitrary
                    return "#00FF00"  // 绿色
                case 1:  // IntermittentLost
                    return "#FFFF00"  // 黄色
                case 2:  // Lost
                case 3:  // Cancelled
                case 255: // 无目标
                    return "#FF0000"  // 红色
                default:
                    return root.trackingState === "tracking" ? "#FFFF00" : "#FF0000"
            }
        }
        
        Text {
            id: statusText
            anchors.centerIn: parent
            text: parent.statusLabel
            color: parent.statusColor
            font.pixelSize: 11
            font.bold: true
        }
    }

    // ========== AI跟踪状态栏（右上角，与CameraParameterOverlay水平对齐） ==========
    // Requirements: 1.1, 3.1, 3.2, 3.3, 3.4
    AITrackingOverlay {
        id: aiTrackingOverlay
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.margins: 8
        anchors.topMargin: 35  // 与CameraParameterOverlay对齐
        
        camerasVM: root.camerasVM
        cameraId: root.cameraId
        trackingState: root.trackingState
        trackingBox: root.trackingBox
        
        // Requirements: 1.1 点击"启动AI跟踪"按钮进入框选模式
        onStartTrackingClicked: {
            root.isSelecting = true
            root.trackingState = "selecting"
            root.selectionRect = Qt.rect(0, 0, 0, 0)
            if (root.camerasVM) {
                root.camerasVM.enterSelectionMode(root.cameraId)
            }
        }
        
        // Requirements: 3.2 点击"停止跟踪"按钮
        onStopTrackingClicked: {
            if (root.camerasVM) {
                root.camerasVM.stopTracking(root.cameraId)
            }
        }
        
        // Requirements: 3.4 点击"取消"按钮退出框选模式
        onCancelSelectionClicked: {
            root.isSelecting = false
            root.trackingState = "idle"
            root.selectionRect = Qt.rect(0, 0, 0, 0)
            if (root.camerasVM) {
                root.camerasVM.exitSelectionMode(root.cameraId)
            }
        }
        
        // 点击"重新跟踪"按钮
        onRetryTrackingClicked: {
            root.isSelecting = true
            root.trackingState = "selecting"
            root.selectionRect = Qt.rect(0, 0, 0, 0)
            if (root.camerasVM) {
                root.camerasVM.enterSelectionMode(root.cameraId)
            }
        }
    }
    
    // ========== 确认对话框 ==========
    // Requirements: 1.4, 1.5
    Dialog {
        id: confirmDialog
        title: "确认跟踪"
        modal: true
        anchors.centerIn: parent
        standardButtons: Dialog.Ok | Dialog.Cancel
        
        Label {
            text: "是否开始跟踪选中的目标？"
            font.pixelSize: 14
        }
        
        // Requirements: 1.5 确认后调用startTracking
        onAccepted: {
            if (root.camerasVM) {
                // 将UI坐标转换为视频坐标
                var videoRect = root.uiToVideoRect(root.selectionRect)
                
                console.log("[CameraVideoOverlay] 坐标转换: UI框:", JSON.stringify(root.selectionRect),
                           "-> 视频框:", JSON.stringify(videoRect),
                           "overlay尺寸:", root.width, "x", root.height,
                           "视频尺寸:", root.videoWidth, "x", root.videoHeight)
                
                // 保存选择的区域作为初始跟踪框（使用视频坐标）
                var initialBox = {
                    x: videoRect.x,
                    y: videoRect.y,
                    width: videoRect.width,
                    height: videoRect.height,
                    confidence: 0.5  // 初始置信度
                }
                
                // 使用视频坐标调用startTracking
                var success = root.camerasVM.startTracking(
                    root.cameraId,
                    videoRect.x,
                    videoRect.y,
                    videoRect.width,
                    videoRect.height
                )
                
                if (success) {
                    root.isSelecting = false
                    root.trackingState = "tracking"
                    // 立即设置初始跟踪框，这样在跟踪器返回结果之前就能显示
                    root.trackingBox = initialBox
                    console.log("[CameraVideoOverlay] 跟踪启动成功，初始框(视频坐标):", JSON.stringify(initialBox))
                } else {
                    // 启动失败时退出框选模式，恢复到空闲状态
                    root.isSelecting = false
                    root.trackingState = "idle"
                    if (root.camerasVM) {
                        root.camerasVM.exitSelectionMode(root.cameraId)
                    }
                    // 显示错误提示
                    errorTip.show("启动跟踪失败，请检查相机连接状态")
                }
            }
            root.selectionRect = Qt.rect(0, 0, 0, 0)
        }
        
        // 取消后保持框选模式，允许重新框选
        onRejected: {
            root.selectionRect = Qt.rect(0, 0, 0, 0)
        }
    }

    // ========== 错误提示组件 ==========
    // Requirements: 1.6, 2.4
    // 错误提示浮层 - 显示在视频区域底部中央
    Rectangle {
        id: errorTip
        visible: false
        anchors.bottom: parent.bottom
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottomMargin: 60
        width: errorText.width + 32
        height: errorText.height + 16
        color: "#E74C3C"
        radius: 6
        z: 100  // 确保在最上层
        
        // 错误图标和文本
        Row {
            id: errorContent
            anchors.centerIn: parent
            spacing: 8
            
            Text {
                text: "⚠️"
                font.pixelSize: 14
                anchors.verticalCenter: parent.verticalCenter
            }
            
            Text {
                id: errorText
                text: ""
                color: "white"
                font.pixelSize: 12
                font.bold: true
                anchors.verticalCenter: parent.verticalCenter
            }
        }
        
        // 显示错误提示的函数
        function show(message) {
            errorText.text = message
            visible = true
            hideTimer.restart()
        }
        
        // 自动隐藏定时器
        Timer {
            id: hideTimer
            interval: 3000
            onTriggered: errorTip.visible = false
        }
        
        // 淡入淡出动画
        Behavior on visible {
            enabled: true
            SequentialAnimation {
                PropertyAnimation {
                    target: errorTip
                    property: "opacity"
                    from: errorTip.visible ? 1.0 : 0.0
                    to: errorTip.visible ? 0.0 : 1.0
                    duration: 200
                }
            }
        }
        
        // 点击关闭
        MouseArea {
            anchors.fill: parent
            onClicked: errorTip.visible = false
            cursorShape: Qt.PointingHandCursor
        }
    }
    
    // ========== 跟踪丢失提示 ==========
    // Requirements: 7.3 - 跟踪失败时显示红色边界框和"Tracking Lost"消息
    Rectangle {
        id: lostTip
        visible: root.trackingState === "lost"
        anchors.centerIn: parent
        width: lostContent.width + 32
        height: lostContent.height + 20
        color: "#DD000000"
        radius: 8
        border.color: "#FF0000"  // 红色边框 (Requirements: 7.3)
        border.width: 2
        z: 99  // 确保在上层但低于错误提示
        
        Column {
            id: lostContent
            anchors.centerIn: parent
            spacing: 4
            
            Row {
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: 8
                
                Text {
                    text: "⚠️"
                    font.pixelSize: 18
                    anchors.verticalCenter: parent.verticalCenter
                }
                
                // Requirements: 7.3 - "Tracking Lost" 消息
                Text {
                    text: "Tracking Lost"
                    color: "#FF0000"  // 红色文字
                    font.pixelSize: 16
                    font.bold: true
                    anchors.verticalCenter: parent.verticalCenter
                }
            }
            
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "请点击\"重新跟踪\"重新框选目标"
                color: "#AAAAAA"
                font.pixelSize: 10
            }
        }
        
        // 淡入淡出动画
        SequentialAnimation on opacity {
            running: root.trackingState === "lost"
            loops: Animation.Infinite
            NumberAnimation { to: 0.6; duration: 1000 }
            NumberAnimation { to: 1.0; duration: 1000 }
        }
    }
    
    // ========== 框选模式提示 ==========
    // Requirements: 1.2
    Rectangle {
        id: selectionModeTip
        visible: root.isSelecting && root.selectionRect.width === 0
        anchors.bottom: parent.bottom
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottomMargin: 60
        width: selectionTipText.width + 32
        height: selectionTipText.height + 16
        color: "#DD2980B9"
        radius: 6
        z: 98
        
        Row {
            anchors.centerIn: parent
            spacing: 8
            
            Text {
                text: "🎯"
                font.pixelSize: 14
                anchors.verticalCenter: parent.verticalCenter
            }
            
            Text {
                id: selectionTipText
                text: "请在视频画面上拖拽框选目标区域"
                color: "white"
                font.pixelSize: 12
                font.bold: true
                anchors.verticalCenter: parent.verticalCenter
            }
        }
        
        // 呼吸动画
        SequentialAnimation on opacity {
            running: selectionModeTip.visible
            loops: Animation.Infinite
            NumberAnimation { to: 0.7; duration: 1500 }
            NumberAnimation { to: 1.0; duration: 1500 }
        }
    }
    
    // ========== 状态更新连接 ==========
    Connections {
        target: camerasVM
        enabled: camerasVM !== null
        
        function onTrackingStateChanged(camId, state) {
            if (camId === root.cameraId) {
                root.trackingState = state
                
                // 同步框选模式状态
                if (state === "selecting") {
                    root.isSelecting = true
                } else if (state !== "selecting") {
                    root.isSelecting = false
                    root.selectionRect = Qt.rect(0, 0, 0, 0)
                }
            }
        }
        
        function onTrackingUpdated(camId, box) {
            if (camId === root.cameraId) {
                console.log("[CameraVideoOverlay] 收到跟踪更新，相机:", camId, 
                           "box:", JSON.stringify(box))
                root.trackingBox = box
                if (root.trackingState !== "tracking") {
                    root.trackingState = "tracking"
                }
            }
        }
        
        function onTrackingLost(camId) {
            if (camId === root.cameraId) {
                root.trackingState = "lost"
            }
        }
    }
    
    // ========== 初始化 ==========
    Component.onCompleted: {
        if (camerasVM !== null) {
            root.trackingState = camerasVM.getTrackingState(cameraId)
            root.trackingBox = camerasVM.getTrackingBox(cameraId)
        }
    }
}
