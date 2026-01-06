import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

/**
 * AI跟踪状态覆盖组件
 * 
 * 显示在视频画面右上角，提供：
 * - 跟踪状态显示（空闲/框选中/跟踪中/丢失）
 * - 启动/停止/取消按钮
 * - 目标信息显示（置信度）
 * 
 * Requirements: 5.1, 5.2, 5.3, 5.4, 5.5
 */
Rectangle {
    id: root
    
    // ========== 必需属性 ==========
    property var camerasVM: null  // CamerasViewModel
    property int cameraId: 1
    
    // ========== 状态属性 ==========
    property string trackingState: "idle"  // idle, selecting, tracking, lost
    property var trackingBox: ({})
    
    // ========== 信号 ==========
    signal startTrackingClicked()
    signal stopTrackingClicked()
    signal cancelSelectionClicked()
    signal retryTrackingClicked()
    
    // ========== 布局 ==========
    width: contentColumn.width + 16
    height: contentColumn.height + 12
    color: "#A0000000"  // 半透明黑色背景
    radius: 6
    
    Column {
        id: contentColumn
        anchors.centerIn: parent
        spacing: 4
        
        // 标题
        Text {
            text: "AI跟踪"
            color: "#00BFFF"
            font.pixelSize: 12
            font.bold: true
        }
        
        // 状态显示
        // Requirements: 7.1, 7.2, 7.3
        Text {
            id: statusText
            text: {
                switch(root.trackingState) {
                    case "idle": return "状态: 空闲"
                    case "selecting": return "状态: 请框选目标"
                    case "tracking": return "状态: 跟踪中"
                    case "searching": return "状态: 搜索中"  // 临时丢失
                    case "lost": return "状态: Tracking Lost"  // Requirements: 7.3
                    default: return "状态: 未知"
                }
            }
            color: {
                switch(root.trackingState) {
                    case "tracking": return "#00FF00"   // 绿色 - 跟踪中 (Requirements: 7.1)
                    case "searching": return "#FFFF00"  // 黄色 - 临时丢失 (Requirements: 7.2)
                    case "lost": return "#FF0000"       // 红色 - 跟踪失败 (Requirements: 7.3)
                    case "selecting": return "#FFD700"  // 金色 - 框选中
                    default: return "#FFFFFF"           // 白色 - 空闲
                }
            }
            font.pixelSize: 10
        }
        
        // 跟踪目标状态显示（仅跟踪中显示）
        // AITrackStatusCode: 0=NormalAI, 1=IntermittentLost, 2=Lost, 3=Cancelled, 4=NormalArbitrary, 255=无目标
        Text {
            property int trackStatus: root.trackingBox ? (root.trackingBox.trackStatus !== undefined ? root.trackingBox.trackStatus : -1) : -1
            text: {
                switch(trackStatus) {
                    case 0: return "目标: AI跟踪中"
                    case 1: return "目标: 短暂遮挡"
                    case 2: return "目标: 已丢失"
                    case 3: return "目标: 已取消"
                    case 4: return "目标: 跟踪中"
                    case 255: return "目标: 无目标"
                    default: return "目标: 识别中..."
                }
            }
            color: {
                switch(trackStatus) {
                    case 0:
                    case 4:
                        return "#00FF00"  // 绿色
                    case 1:
                        return "#FFFF00"  // 黄色
                    case 2:
                    case 3:
                    case 255:
                        return "#FF0000"  // 红色
                    default:
                        return "#FFFF00"  // 黄色
                }
            }
            font.pixelSize: 10
            visible: root.trackingState === "tracking" || root.trackingState === "lost"
        }
        
        // 按钮区域
        Row {
            spacing: 4
            
            // 启动跟踪按钮（空闲状态）
            Button {
                id: startButton
                text: "启动跟踪"
                visible: root.trackingState === "idle"
                width: 70
                height: 24
                
                // 检查相机连接状态，未连接时禁用按钮
                // 使用内部属性跟踪连接状态，确保绑定能正确更新
                property bool cameraConnected: false
                
                enabled: cameraConnected
                
                onClicked: {
                    // 双重检查（防御性编程）
                    if (root.camerasVM) {
                        var state = root.camerasVM.getCameraState(root.cameraId)
                        if (state.connectionState !== "Online") {
                            console.warn("[AITrackingOverlay] 相机" + root.cameraId + "未连接，无法启动跟踪")
                            return
                        }
                        root.startTrackingClicked()
                    }
                }
                
                background: Rectangle {
                    // 未连接时显示灰色
                    color: !startButton.enabled ? "#888888" :
                           (startButton.pressed ? "#1a8cff" : (startButton.hovered ? "#3399ff" : "#0080ff"))
                    radius: 4
                }
                contentItem: Text {
                    text: startButton.text
                    color: startButton.enabled ? "white" : "#cccccc"
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    font.pixelSize: 10
                    font.bold: true
                }
                
                // 未连接时显示提示
                ToolTip.visible: !startButton.enabled && startButton.hovered
                ToolTip.text: "相机未连接，无法启动跟踪"
            }
            
            // 停止跟踪按钮（跟踪中状态）
            Button {
                id: stopButton
                text: "停止跟踪"
                visible: root.trackingState === "tracking"
                width: 70
                height: 24
                
                onClicked: root.stopTrackingClicked()
                
                background: Rectangle {
                    color: stopButton.pressed ? "#cc3333" : (stopButton.hovered ? "#ff4444" : "#e74c3c")
                    radius: 4
                }
                contentItem: Text {
                    text: stopButton.text
                    color: "white"
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    font.pixelSize: 10
                    font.bold: true
                }
            }
            
            // 取消按钮（框选模式）
            Button {
                id: cancelButton
                text: "取消"
                visible: root.trackingState === "selecting"
                width: 50
                height: 24
                
                onClicked: root.cancelSelectionClicked()
                
                background: Rectangle {
                    color: cancelButton.pressed ? "#666666" : (cancelButton.hovered ? "#888888" : "#777777")
                    radius: 4
                }
                contentItem: Text {
                    text: cancelButton.text
                    color: "white"
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    font.pixelSize: 10
                    font.bold: true
                }
            }
            
            // 重新跟踪按钮（丢失状态）
            Button {
                id: retryButton
                text: "重新跟踪"
                visible: root.trackingState === "lost"
                width: 70
                height: 24
                
                onClicked: root.retryTrackingClicked()
                
                background: Rectangle {
                    color: retryButton.pressed ? "#cc9900" : (retryButton.hovered ? "#ffcc00" : "#f39c12")
                    radius: 4
                }
                contentItem: Text {
                    text: retryButton.text
                    color: "white"
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    font.pixelSize: 10
                    font.bold: true
                }
            }
        }
    }
    
    // ========== 状态更新连接 ==========
    // 注意：trackingState 和 trackingBox 从外部传入，由 CameraVideoOverlay 管理
    
    // 监听相机状态变化，更新按钮启用状态
    Connections {
        target: root.camerasVM
        enabled: root.camerasVM !== null
        
        function onCameraStateChanged(cameraId) {
            if (cameraId === root.cameraId) {
                updateCameraConnected()
            }
        }
        
        function onCameraStatesChanged() {
            updateCameraConnected()
        }
    }
    
    // 更新相机连接状态的函数
    function updateCameraConnected() {
        if (root.camerasVM === null) {
            startButton.cameraConnected = false
            return
        }
        var state = root.camerasVM.getCameraState(root.cameraId)
        startButton.cameraConnected = (state.connectionState === "Online")
    }
    
    // 组件加载完成时初始化连接状态
    Component.onCompleted: {
        updateCameraConnected()
    }
    
    // camerasVM 或 cameraId 变化时更新连接状态
    onCamerasVMChanged: updateCameraConnected()
    onCameraIdChanged: updateCameraConnected()
}
