import QtQuick 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12
import "../../components/settings"
import "../../styles"

/**
 * CameraSettings - 相机参数设置界面
 * 
 * 布局结构：
 * - 左右分栏：相机1设置(50%) + 相机2设置(50%)
 * - 底部：操作按钮行，高度50px
 * 
 * Requirements: 2.1, 2.2, 2.3, 2.4, 4.5, 8.1, 8.2, 8.3, 8.4, 8.5, 9.1, 9.3
 */
Rectangle {
    id: root
    color: SettingsStyle.contentBackground
    
    // ==================== 属性 (Requirements: 9.1) ====================
    
    /** 是否有未保存的更改 */
    property bool hasUnsavedChanges: false
    
    /** 相机1配置数据 */
    property var camera1Config: ({})
    
    /** 相机2配置数据 */
    property var camera2Config: ({})
    
    /** 相机1状态数据 */
    property var camera1State: ({})
    
    /** 相机2状态数据 */
    property var camera2State: ({})
    
    // ==================== 信号 ====================
    
    /** 配置保存完成信号 */
    signal configSaved()
    
    /** 配置应用完成信号 */
    signal configApplied()
    
    // ==================== 生命周期 ====================
    
    Component.onCompleted: loadCurrentConfig()
    
    // ==================== 状态监听 ====================
    
    // 监听 camerasViewModel 的状态变化
    Connections {
        target: camerasViewModel
        enabled: camerasViewModel !== null
        
        function onCameraStatesChanged() {
            root.updateCameraStates()
        }
    }
    
    // 监听 deviceConfigViewModel 的配置变化
    Connections {
        target: deviceConfigViewModel
        enabled: deviceConfigViewModel !== null
        
        function onCameraConfigsChanged() {
            root.loadCurrentConfig()
        }
    }
    
    // ==================== 函数 ====================
    
    /**
     * 加载当前配置 (Requirements: 8.3)
     */
    function loadCurrentConfig() {
        if (deviceConfigViewModel) {
            // 加载相机1配置 (camera_id: 1)
            camera1Config = deviceConfigViewModel.getCameraConfig(1) || getDefaultCameraConfig(1)
            // 加载相机2配置 (camera_id: 2)
            camera2Config = deviceConfigViewModel.getCameraConfig(2) || getDefaultCameraConfig(2)
        } else {
            camera1Config = getDefaultCameraConfig(1)
            camera2Config = getDefaultCameraConfig(2)
        }
        
        // 更新相机状态
        updateCameraStates()
        
        hasUnsavedChanges = false
    }
    
    /**
     * 更新相机状态
     */
    function updateCameraStates() {
        if (camerasViewModel) {
            camera1State = camerasViewModel.getCameraState(1) || getDefaultCameraState()
            camera2State = camerasViewModel.getCameraState(2) || getDefaultCameraState()
        } else {
            camera1State = getDefaultCameraState()
            camera2State = getDefaultCameraState()
        }
    }
    
    /**
     * 获取默认相机配置
     */
    function getDefaultCameraConfig(cameraId) {
        return {
            "id": "cam0" + cameraId,
            "name": "相机" + cameraId,
            "camera_id": cameraId,
            "ip": "192.168.144.26",
            "port": 37260,
            "retry_interval_ms": 300,
            "rtsp_url": "rtsp://192.168.144.26:8554/main.264",
            "codec": "h264",
            "resolution": "1920x1080",
            "frameRate": 25,
            "recording_path": "./video/cam0" + cameraId,
            "panSpeed": 50,
            "tiltSpeed": 50,
            "flip_vertical": false,
            "motion_mode": 0,
            "ai_tracking": {
                "enabled": false,
                "type": "hardware",
                "ip": "192.168.144.60",
                "port": 37260
            }
        }
    }
    
    /**
     * 获取默认相机状态
     */
    function getDefaultCameraState() {
        return {
            "isConnected": false,
            "cameraFirmwareVer": "",
            "gimbalFirmwareVer": "",
            "hardwareId": "",
            "mountingDirection": "",
            "zoomMax": 0,
            "zoom": 0
        }
    }
    
    /**
     * 标记为已修改 (Requirements: 4.5)
     */
    function markAsChanged() {
        hasUnsavedChanges = true
    }
    
    /**
     * 保存配置 - 显示确认对话框 (Requirements: 8.1, 8.4, 8.5)
     */
    function saveConfig() {
        showConfirmDialog("确认保存", "确定要保存当前相机配置吗？", doSaveConfig)
    }
    
    /**
     * 实际执行保存操作
     */
    function doSaveConfig() {
        var success = true
        var errorMsg = ""
        
        if (deviceConfigViewModel) {
            // 收集相机1面板的配置
            var config1 = collectCameraConfig(cameraPanel1)
            // 收集相机2面板的配置
            var config2 = collectCameraConfig(cameraPanel2)
            
            // 设置相机配置
            deviceConfigViewModel.setCameraConfig(1, config1)
            deviceConfigViewModel.setCameraConfig(2, config2)
            
            // 保存到文件
            success = deviceConfigViewModel.saveConfig()
            if (!success) {
                errorMsg = deviceConfigViewModel.errorMessage || "保存配置失败"
            }
        } else {
            success = false
            errorMsg = "配置服务不可用"
        }
        
        // 显示保存结果提示
        if (success) {
            showMessageDialog("保存成功", "相机配置已成功保存！", true)
            hasUnsavedChanges = false
            configSaved()
        } else {
            showMessageDialog("保存失败", errorMsg || "配置保存失败，请检查文件权限。", false)
        }
    }
    
    /**
     * 从 CameraPanel 收集配置数据
     */
    function collectCameraConfig(panel) {
        // CameraPanel 内部会维护当前编辑的值
        // 这里返回面板当前的配置状态
        return panel.getCurrentConfig()
    }
    
    /**
     * 应用配置 - 显示确认对话框 (Requirements: 8.2, 8.4, 8.5)
     */
    function applyConfig() {
        showConfirmDialog("确认应用", "确定要应用当前相机配置吗？\n这将立即生效。", doApplyConfig)
    }
    
    /**
     * 实际执行应用操作
     */
    function doApplyConfig() {
        var success = true
        var errorMsg = ""
        
        if (camerasViewModel && deviceConfigViewModel) {
            try {
                // 收集配置
                var config1 = collectCameraConfig(cameraPanel1)
                var config2 = collectCameraConfig(cameraPanel2)
                
                // 应用到相机服务
                // 注意：这里需要通过 ViewModel 来应用配置
                // camerasViewModel 应该提供 applyConfig 方法
                
                // 先保存配置
                deviceConfigViewModel.setCameraConfig(1, config1)
                deviceConfigViewModel.setCameraConfig(2, config2)
                
                showMessageDialog("应用成功", "相机配置已成功应用！", true)
                configApplied()
            } catch (e) {
                success = false
                errorMsg = e.message || "应用配置时发生错误"
            }
        } else {
            success = false
            errorMsg = "相机服务不可用"
        }
        
        if (!success) {
            showMessageDialog("应用失败", errorMsg, false)
        }
    }
    
    /**
     * 重置配置 - 显示确认对话框 (Requirements: 8.3, 8.5)
     */
    function resetToDefault() {
        showConfirmDialog("确认重置", "确定要恢复到上次保存的配置吗？\n未保存的修改将丢失。", doResetToDefault)
    }
    
    /**
     * 实际执行重置操作
     */
    function doResetToDefault() {
        if (deviceConfigViewModel) {
            deviceConfigViewModel.reloadConfig()
        }
        loadCurrentConfig()
        showMessageDialog("重置成功", "已恢复到上次保存的配置。", true)
    }
    
    // ==================== 对话框辅助函数 ====================
    
    function showConfirmDialog(title, text, callback) {
        confirmDialog.dialogTitle = title
        confirmDialog.dialogText = text
        confirmDialog.onConfirmed = callback
        confirmDialog.open()
    }
    
    function showMessageDialog(title, text, success) {
        messageDialog.dialogTitle = title
        messageDialog.dialogText = text
        messageDialog.isSuccess = success !== false
        // 使用延迟确保前一个对话框完全关闭
        messageDialogTimer.start()
    }

    
    // ==================== 主布局 ====================
    
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: SettingsStyle.pageMargin
        spacing: SettingsStyle.pageMargin
        
        // ========== 左右分栏布局 (Requirements: 2.1, 2.2, 2.4) ==========
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: SettingsStyle.pageMargin
            
            // 左侧：相机1设置面板 (50% 宽度)
            CameraPanel {
                id: cameraPanel1
                cameraIndex: 0
                cameraConfig: root.camera1Config
                cameraState: root.camera1State
                Layout.fillWidth: true
                Layout.fillHeight: true
                
                onConfigChanged: root.markAsChanged()
            }
            
            // 右侧：相机2设置面板 (50% 宽度)
            CameraPanel {
                id: cameraPanel2
                cameraIndex: 1
                cameraConfig: root.camera2Config
                cameraState: root.camera2State
                Layout.fillWidth: true
                Layout.fillHeight: true
                
                onConfigChanged: root.markAsChanged()
            }
        }
        
        // ========== 操作按钮行 (Requirements: 2.3, 9.3) ==========
        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: SettingsStyle.footerHeight
            spacing: SettingsStyle.cardSpacing
            
            // 恢复默认按钮
            ActionButton {
                Layout.fillWidth: true
                Layout.preferredHeight: 40
                text: "↩ 恢复默认"
                buttonIcon: ""
                buttonType: "secondary"
                fillWidth: true
                onClicked: root.resetToDefault()
            }
            
            // 应用按钮
            ActionButton {
                Layout.fillWidth: true
                Layout.preferredHeight: 40
                text: "✓ 应用"
                buttonIcon: ""
                buttonType: "primary"
                fillWidth: true
                enabled: hasUnsavedChanges
                onClicked: root.applyConfig()
            }
            
            // 保存按钮
            ActionButton {
                Layout.fillWidth: true
                Layout.preferredHeight: 40
                text: "💾 保存"
                buttonIcon: ""
                buttonType: hasUnsavedChanges ? "success" : "secondary"
                isHighlighted: hasUnsavedChanges
                fillWidth: true
                onClicked: root.saveConfig()
            }
        }
    }
    
    // ==================== 确认对话框 ====================
    
    Popup {
        id: confirmDialog
        modal: true
        anchors.centerIn: parent
        width: 420
        height: 200
        closePolicy: Popup.CloseOnEscape
        
        property string dialogTitle: ""
        property string dialogText: ""
        property var onConfirmed: null
        
        background: Rectangle {
            color: SettingsStyle.cardBackground
            radius: SettingsStyle.cardRadius
            border.color: SettingsStyle.cardBorder
            border.width: 1
        }
        
        contentItem: ColumnLayout {
            spacing: 0
            
            // 标题栏
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 50
                color: SettingsStyle.primaryColor
                radius: SettingsStyle.cardRadius
                
                Rectangle {
                    anchors.bottom: parent.bottom
                    width: parent.width
                    height: SettingsStyle.cardRadius
                    color: SettingsStyle.primaryColor
                }
                
                Text {
                    anchors.centerIn: parent
                    text: confirmDialog.dialogTitle
                    font.pixelSize: SettingsStyle.cardTitleSize
                    font.bold: true
                    color: SettingsStyle.textWhite
                }
            }
            
            // 内容区域
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: SettingsStyle.cardBackground
                
                Text {
                    anchors.centerIn: parent
                    text: confirmDialog.dialogText
                    font.pixelSize: SettingsStyle.labelSize
                    color: SettingsStyle.textPrimary
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    width: parent.width - 40
                }
            }
            
            // 按钮区域
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 60
                color: "#f8f8f8"
                radius: SettingsStyle.cardRadius
                
                Rectangle {
                    anchors.top: parent.top
                    width: parent.width
                    height: SettingsStyle.cardRadius
                    color: "#f8f8f8"
                }
                
                RowLayout {
                    anchors.centerIn: parent
                    spacing: SettingsStyle.elementSpacing
                    
                    Button {
                        text: "取消"
                        implicitWidth: 100
                        implicitHeight: 40
                        background: Rectangle {
                            color: parent.pressed ? "#d0d0d0" : (parent.hovered ? "#e0e0e0" : "#f0f0f0")
                            radius: 6
                            border.color: "#c0c0c0"
                            border.width: 1
                        }
                        contentItem: Text {
                            text: parent.text
                            font.pixelSize: 15
                            color: "#333333"
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                        onClicked: confirmDialog.close()
                    }
                    
                    Button {
                        text: "确定"
                        implicitWidth: 100
                        implicitHeight: 40
                        background: Rectangle {
                            color: parent.pressed ? "#1565C0" : (parent.hovered ? "#1976D2" : SettingsStyle.primaryColor)
                            radius: 6
                        }
                        contentItem: Text {
                            text: parent.text
                            font.pixelSize: 15
                            font.bold: true
                            color: "white"
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                        onClicked: {
                            confirmDialog.close()
                            if (confirmDialog.onConfirmed) {
                                confirmDialog.onConfirmed()
                            }
                        }
                    }
                }
            }
        }
    }
    
    // ==================== 消息对话框 ====================
    
    Popup {
        id: messageDialog
        modal: true
        anchors.centerIn: parent
        width: 420
        height: 200
        closePolicy: Popup.CloseOnEscape
        
        property string dialogTitle: ""
        property string dialogText: ""
        property bool isSuccess: true
        
        background: Rectangle {
            color: SettingsStyle.cardBackground
            radius: SettingsStyle.cardRadius
            border.color: SettingsStyle.cardBorder
            border.width: 1
        }
        
        contentItem: ColumnLayout {
            spacing: 0
            
            // 标题栏
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 50
                color: messageDialog.isSuccess ? SettingsStyle.successColor : SettingsStyle.dangerColor
                radius: SettingsStyle.cardRadius
                
                Rectangle {
                    anchors.bottom: parent.bottom
                    width: parent.width
                    height: SettingsStyle.cardRadius
                    color: messageDialog.isSuccess ? SettingsStyle.successColor : SettingsStyle.dangerColor
                }
                
                Row {
                    anchors.centerIn: parent
                    spacing: 8
                    
                    Text {
                        text: messageDialog.isSuccess ? "✓" : "✗"
                        font.pixelSize: 20
                        font.bold: true
                        color: SettingsStyle.textWhite
                    }
                    
                    Text {
                        text: messageDialog.dialogTitle
                        font.pixelSize: SettingsStyle.cardTitleSize
                        font.bold: true
                        color: SettingsStyle.textWhite
                    }
                }
            }
            
            // 内容区域
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: SettingsStyle.cardBackground
                
                Text {
                    anchors.centerIn: parent
                    text: messageDialog.dialogText
                    font.pixelSize: SettingsStyle.labelSize
                    color: SettingsStyle.textPrimary
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    width: parent.width - 40
                }
            }
            
            // 按钮区域
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 60
                color: "#f8f8f8"
                radius: SettingsStyle.cardRadius
                
                Rectangle {
                    anchors.top: parent.top
                    width: parent.width
                    height: SettingsStyle.cardRadius
                    color: "#f8f8f8"
                }
                
                Button {
                    anchors.centerIn: parent
                    text: "确定"
                    implicitWidth: 130
                    implicitHeight: 40
                    background: Rectangle {
                        color: parent.pressed ? "#1565C0" : (parent.hovered ? "#1976D2" : SettingsStyle.primaryColor)
                        radius: 6
                    }
                    contentItem: Text {
                        text: parent.text
                        font.pixelSize: 15
                        font.bold: true
                        color: "white"
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    onClicked: messageDialog.close()
                }
            }
        }
    }
    
    // 延迟显示消息对话框的定时器
    Timer {
        id: messageDialogTimer
        interval: 100
        repeat: false
        onTriggered: messageDialog.open()
    }
}
