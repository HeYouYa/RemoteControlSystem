import QtQuick 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12
import Qt.labs.platform 1.1 as Platform
import "../../styles"

/**
 * CameraPanel - 单个相机的设置面板组件
 * 
 * 包含该相机的所有配置项：
 * - 连接设置区域（包含连接状态）
 * - 设备信息区域
 * - 视频设置区域
 * - 云台设置区域
 * - AI跟踪设置区域
 * 
 * Requirements: 2.5, 2.8, 3.1-3.7, 4.1-4.5, 5.1-5.5, 6.1-6.4, 7.1-7.6
 */
Item {
    id: root
    
    // ==================== 属性 ====================
    
    /** 相机索引 (0 或 1) */
    property int cameraIndex: 0
    
    /** 相机配置对象（来自 deviceConfigViewModel） */
    property var cameraConfig: ({})
    
    /** 相机状态对象（来自 camerasViewModel） */
    property var cameraState: ({})
    
    // ==================== 常量 ====================
    
    /** 输入框行高 */
    readonly property int inputRowHeight: 36
    
    /** 卡片内部底部边距 */
    readonly property int cardBottomPadding: 1
    
    // ==================== 信号 ====================
    
    /** 配置发生变化信号 */
    signal configChanged()
    
    /** 刷新连接请求信号 */
    signal refreshConnectionRequested(int cameraId)
    
    // ==================== 布局属性 ====================
    
    Layout.fillWidth: true
    Layout.fillHeight: true
    
    // ==================== 辅助函数 ====================
    
    /** IPv4 地址格式验证 */
    function isValidIPv4(ip) {
        if (!ip || ip === "") return false
        var parts = ip.split(".")
        if (parts.length !== 4) return false
        for (var i = 0; i < 4; i++) {
            var num = parseInt(parts[i], 10)
            if (isNaN(num) || num < 0 || num > 255) return false
            if (parts[i] !== num.toString()) return false  // 检查前导零
        }
        return true
    }
    
    /** 端口号范围验证 (1-65535) */
    function isValidPort(port) {
        var num = parseInt(port, 10)
        return !isNaN(num) && num >= 1 && num <= 65535
    }
    
    /** 帧率范围验证 (1-25) */
    function isValidFrameRate(rate) {
        var num = parseInt(rate, 10)
        return !isNaN(num) && num >= 1 && num <= 25
    }
    
    /** 速度范围验证 (0-100) */
    function isValidSpeed(speed) {
        var num = parseInt(speed, 10)
        return !isNaN(num) && num >= 0 && num <= 100
    }

    /** 获取安装方向文本 */
    function getMountingDirectionText(direction) {
        if (!direction || direction === "") return "未知"
        return direction
    }
    
    /** 获取当前配置（用于保存） */
    function getCurrentConfig() {
        return {
            "id": cameraConfig.id || ("cam0" + (cameraIndex + 1)),
            "name": nameInput.text,
            "camera_id": cameraIndex + 1,
            "ip": ipInput.text,
            "port": portInput.value,
            "retry_interval_ms": retryIntervalInput.value,
            "rtsp_url": rtspUrlInput.text,
            "codec": codecInput.currentIndex === 1 ? "h265" : "h264",
            "resolution": resolutionInput.currentIndex === 1 ? "1280x720" : "1920x1080",
            "frameRate": frameRateInput.value,
            "recording_path": recordingPathInput.text,
            "panSpeed": Math.round(panSpeedSlider.value),
            "tiltSpeed": Math.round(tiltSpeedSlider.value),
            "flip_vertical": false,
            "motion_mode": motionModeInput.currentIndex,
            "attitude_stream_freq": attitudeFreqInput.currentIndex,
            "ai_tracking": {
                "enabled": aiEnabledSwitch.checked,
                "type": trackingTypeInput.currentIndex === 1 ? "software" : "hardware",
                "ip": aiIpInput.text,
                "port": aiPortInput.value
            }
        }
    }
    
    // ==================== 文件对话框 ====================
    
    Platform.FolderDialog {
        id: recordingFolderDialog
        title: "选择录制路径"
        onAccepted: {
            var path = folder.toString()
            // 移除 file:// 前缀
            if (path.startsWith("file://")) {
                path = path.substring(7)
            }
            recordingPathInput.text = path
            root.configChanged()
        }
    }
    
    // ==================== 主布局 ====================
    
    ScrollView {
        id: scrollView
        anchors.fill: parent
        clip: true
        contentWidth: availableWidth
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
        ScrollBar.vertical.policy: ScrollBar.AsNeeded
        
        ColumnLayout {
            width: scrollView.availableWidth
            spacing: SettingsStyle.cardSpacing
            
            // ========== 连接设置区域 ==========
            SettingsCard {
                id: connectionCard
                Layout.fillWidth: true
                title: "连接设置"
                icon: "🔗"
                
                headerActions: [
                    ActionButton {
                        text: "刷新"
                        buttonType: "primary"
                        width: 80
                        height: 34
                        onClicked: {
                            root.refreshConnectionRequested(cameraIndex + 1)
                        }
                    }
                ]
                
                ColumnLayout {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    spacing: SettingsStyle.rowSpacing
                    
                    GridLayout {
                        Layout.fillWidth: true
                        columns: 4
                        columnSpacing: SettingsStyle.columnSpacing
                        rowSpacing: SettingsStyle.rowSpacing
                        
                        // 第1行：相机名称 + 连接状态
                        Text {
                            text: "相机名称:"
                            font.pixelSize: SettingsStyle.labelSize
                            color: SettingsStyle.textSecondary
                            Layout.preferredWidth: 75
                            Layout.alignment: Qt.AlignVCenter
                        }
                        TextField {
                            id: nameInput
                            Layout.fillWidth: true
                            Layout.preferredHeight: root.inputRowHeight
                            text: cameraConfig.name || ""
                            font.pixelSize: SettingsStyle.inputSize
                            font.bold: true
                            selectByMouse: true
                            verticalAlignment: Text.AlignVCenter
                            background: Rectangle {
                                color: SettingsStyle.inputBackground
                                border.color: nameInput.activeFocus ? SettingsStyle.inputFocusBorder : SettingsStyle.inputBorder
                                border.width: 1
                                radius: SettingsStyle.inputRadius
                            }
                            onTextChanged: {
                                if (text !== (cameraConfig.name || "")) {
                                    root.configChanged()
                                }
                            }
                        }
                        
                        Text {
                            text: "连接状态:"
                            font.pixelSize: SettingsStyle.labelSize
                            color: SettingsStyle.textSecondary
                            Layout.preferredWidth: 75
                            Layout.alignment: Qt.AlignVCenter
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Layout.preferredHeight: root.inputRowHeight
                            spacing: 6
                            
                            Rectangle {
                                id: statusIndicator
                                width: 12
                                height: 12
                                radius: 6
                                color: cameraState.isConnected ? SettingsStyle.statusConnected : SettingsStyle.statusDisconnected
                            }
                            
                            Text {
                                text: cameraState.isConnected ? "已连接" : "未连接"
                                font.pixelSize: SettingsStyle.labelSize
                                color: cameraState.isConnected ? SettingsStyle.successColor : SettingsStyle.dangerColor
                                font.bold: true
                            }
                            
                            Item { Layout.fillWidth: true }
                        }
                        
                        // 第2行：IP地址 + 命令端口
                        Text {
                            text: "IP地址:"
                            font.pixelSize: SettingsStyle.labelSize
                            color: SettingsStyle.textSecondary
                            Layout.preferredWidth: 75
                            Layout.alignment: Qt.AlignVCenter
                        }
                        TextField {
                            id: ipInput
                            Layout.fillWidth: true
                            Layout.preferredHeight: root.inputRowHeight
                            text: cameraConfig.ip || ""
                            placeholderText: "192.168.1.1"
                            font.pixelSize: SettingsStyle.inputSize
                            selectByMouse: true
                            verticalAlignment: Text.AlignVCenter
                            property bool isValid: root.isValidIPv4(text) || text === ""
                            background: Rectangle {
                                color: SettingsStyle.inputBackground
                                border.color: {
                                    if (ipInput.activeFocus) return SettingsStyle.inputFocusBorder
                                    if (!ipInput.isValid && ipInput.text !== "") return SettingsStyle.dangerColor
                                    return SettingsStyle.inputBorder
                                }
                                border.width: 1
                                radius: SettingsStyle.inputRadius
                            }
                            onTextChanged: {
                                if (text !== (cameraConfig.ip || "")) {
                                    root.configChanged()
                                }
                            }
                        }
                        
                        Text {
                            text: "命令端口:"
                            font.pixelSize: SettingsStyle.labelSize
                            color: SettingsStyle.textSecondary
                            Layout.preferredWidth: 75
                            Layout.alignment: Qt.AlignVCenter
                        }
                        StyledSpinBox {
                            id: portInput
                            Layout.fillWidth: true
                            Layout.preferredHeight: root.inputRowHeight
                            from: 1
                            to: 65535
                            value: cameraConfig.port || 37260
                            onValueChanged: {
                                if (value !== (cameraConfig.port || 37260)) {
                                    root.configChanged()
                                }
                            }
                        }
                        
                        // 第3行：重试间隔（占一半宽度）
                        Text {
                            text: "重试间隔:"
                            font.pixelSize: SettingsStyle.labelSize
                            color: SettingsStyle.textSecondary
                            Layout.preferredWidth: 75
                            Layout.alignment: Qt.AlignVCenter
                        }
                        StyledSpinBox {
                            id: retryIntervalInput
                            Layout.fillWidth: true
                            Layout.preferredHeight: root.inputRowHeight
                            from: 100
                            to: 10000
                            stepSize: 100
                            value: cameraConfig.retry_interval_ms || 300
                            suffix: "ms"
                            onValueChanged: {
                                if (value !== (cameraConfig.retry_interval_ms || 300)) {
                                    root.configChanged()
                                }
                            }
                        }
                        
                        // 占位
                        Item { Layout.preferredWidth: 75 }
                        Item { Layout.fillWidth: true }
                    }
                }
            }
            
            // ========== 设备信息区域 ==========
            SettingsCard {
                id: deviceInfoCard
                Layout.fillWidth: true
                title: "设备信息"
                icon: "📊"
                
                ColumnLayout {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    spacing: SettingsStyle.rowSpacing
                    
                    GridLayout {
                        Layout.fillWidth: true
                        columns: 4
                        columnSpacing: SettingsStyle.columnSpacing
                        rowSpacing: SettingsStyle.rowSpacing
                        
                        // 第1行：相机固件版本 + 云台固件版本
                        Text {
                            text: "相机固件:"
                            font.pixelSize: SettingsStyle.labelSize
                            color: SettingsStyle.textSecondary
                            Layout.preferredWidth: 75
                        }
                        Text {
                            text: cameraState.cameraFirmwareVer || "--"
                            font.pixelSize: SettingsStyle.labelSize
                            color: SettingsStyle.textPrimary
                            Layout.fillWidth: true
                        }
                        
                        Text {
                            text: "云台固件:"
                            font.pixelSize: SettingsStyle.labelSize
                            color: SettingsStyle.textSecondary
                            Layout.preferredWidth: 75
                        }
                        Text {
                            text: cameraState.gimbalFirmwareVer || "--"
                            font.pixelSize: SettingsStyle.labelSize
                            color: SettingsStyle.textPrimary
                            Layout.fillWidth: true
                        }
                        
                        // 第2行：硬件ID + 安装方向
                        Text {
                            text: "硬件ID:"
                            font.pixelSize: SettingsStyle.labelSize
                            color: SettingsStyle.textSecondary
                            Layout.preferredWidth: 75
                        }
                        Text {
                            text: cameraState.hardwareId || "--"
                            font.pixelSize: SettingsStyle.labelSize
                            color: SettingsStyle.textPrimary
                            Layout.fillWidth: true
                        }
                        
                        Text {
                            text: "安装方向:"
                            font.pixelSize: SettingsStyle.labelSize
                            color: SettingsStyle.textSecondary
                            Layout.preferredWidth: 75
                        }
                        Text {
                            text: getMountingDirectionText(cameraState.mountingDirection)
                            font.pixelSize: SettingsStyle.labelSize
                            color: SettingsStyle.textPrimary
                            Layout.fillWidth: true
                        }
                        
                        // 第3行：最大变倍 + 当前变倍
                        Text {
                            text: "最大变倍:"
                            font.pixelSize: SettingsStyle.labelSize
                            color: SettingsStyle.textSecondary
                            Layout.preferredWidth: 75
                        }
                        Text {
                            text: cameraState.zoomMax ? cameraState.zoomMax.toFixed(1) + "x" : "--"
                            font.pixelSize: SettingsStyle.labelSize
                            color: SettingsStyle.textPrimary
                            Layout.fillWidth: true
                        }
                        
                        Text {
                            text: "当前变倍:"
                            font.pixelSize: SettingsStyle.labelSize
                            color: SettingsStyle.textSecondary
                            Layout.preferredWidth: 75
                        }
                        Text {
                            text: cameraState.zoom ? cameraState.zoom.toFixed(1) + "x" : "--"
                            font.pixelSize: SettingsStyle.labelSize
                            color: SettingsStyle.textPrimary
                            Layout.fillWidth: true
                        }
                    }
                }
            }

            
            // ========== 视频设置区域 ==========
            SettingsCard {
                id: videoCard
                Layout.fillWidth: true
                title: "视频设置"
                icon: "🎬"
                
                ColumnLayout {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    spacing: SettingsStyle.rowSpacing
                    
                    // 第1行：RTSP URL（占满整行）
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: SettingsStyle.columnSpacing
                        
                        Text {
                            text: "RTSP URL:"
                            font.pixelSize: SettingsStyle.labelSize
                            color: SettingsStyle.textSecondary
                            Layout.preferredWidth: 75
                            Layout.alignment: Qt.AlignVCenter
                        }
                        TextField {
                            id: rtspUrlInput
                            Layout.fillWidth: true
                            Layout.preferredHeight: root.inputRowHeight
                            text: cameraConfig.rtsp_url || ""
                            placeholderText: "rtsp://192.168.1.1:8554/main.264"
                            font.pixelSize: SettingsStyle.inputSize
                            selectByMouse: true
                            verticalAlignment: Text.AlignVCenter
                            background: Rectangle {
                                color: SettingsStyle.inputBackground
                                border.color: rtspUrlInput.activeFocus ? SettingsStyle.inputFocusBorder : SettingsStyle.inputBorder
                                border.width: 1
                                radius: SettingsStyle.inputRadius
                            }
                            onTextChanged: {
                                if (text !== (cameraConfig.rtsp_url || "")) {
                                    root.configChanged()
                                }
                            }
                        }
                    }
                    
                    // 第2行：编码类型 + 分辨率 + 帧率（三列）
                    GridLayout {
                        Layout.fillWidth: true
                        columns: 6
                        columnSpacing: SettingsStyle.columnSpacing
                        rowSpacing: SettingsStyle.rowSpacing
                        
                        Text {
                            text: "编码类型:"
                            font.pixelSize: SettingsStyle.labelSize
                            color: SettingsStyle.textSecondary
                            Layout.preferredWidth: 75
                            Layout.alignment: Qt.AlignVCenter
                        }
                        StyledComboBox {
                            id: codecInput
                            Layout.fillWidth: true
                            Layout.preferredHeight: root.inputRowHeight
                            model: ["H264", "H265"]
                            currentIndex: {
                                var codec = (cameraConfig.codec || "h264").toUpperCase()
                                return codec === "H265" ? 1 : 0
                            }
                            onActivated: function(index) {
                                root.configChanged()
                            }
                        }
                        
                        Text {
                            text: "分辨率:"
                            font.pixelSize: SettingsStyle.labelSize
                            color: SettingsStyle.textSecondary
                            Layout.preferredWidth: 55
                            Layout.alignment: Qt.AlignVCenter
                        }
                        StyledComboBox {
                            id: resolutionInput
                            Layout.fillWidth: true
                            Layout.preferredHeight: root.inputRowHeight
                            model: ["1920x1080", "1280x720"]
                            currentIndex: {
                                var res = cameraConfig.resolution || "1920x1080"
                                return res === "1280x720" ? 1 : 0
                            }
                            onActivated: function(index) {
                                root.configChanged()
                            }
                        }
                        
                        Text {
                            text: "帧率:"
                            font.pixelSize: SettingsStyle.labelSize
                            color: SettingsStyle.textSecondary
                            Layout.preferredWidth: 40
                            Layout.alignment: Qt.AlignVCenter
                        }
                        StyledSpinBox {
                            id: frameRateInput
                            Layout.fillWidth: true
                            Layout.preferredHeight: root.inputRowHeight
                            from: 1
                            to: 25
                            value: cameraConfig.frameRate || 25
                            suffix: "fps"
                            onValueChanged: {
                                if (value !== (cameraConfig.frameRate || 25)) {
                                    root.configChanged()
                                }
                            }
                        }
                    }
                    
                    // 第3行：录制路径（单独一行，带选择按钮）
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: SettingsStyle.columnSpacing
                        
                        Text {
                            text: "录制路径:"
                            font.pixelSize: SettingsStyle.labelSize
                            color: SettingsStyle.textSecondary
                            Layout.preferredWidth: 75
                            Layout.alignment: Qt.AlignVCenter
                        }
                        TextField {
                            id: recordingPathInput
                            Layout.fillWidth: true
                            Layout.preferredHeight: root.inputRowHeight
                            text: cameraConfig.recording_path || ""
                            placeholderText: "./video/cam01"
                            font.pixelSize: SettingsStyle.inputSize
                            selectByMouse: true
                            verticalAlignment: Text.AlignVCenter
                            background: Rectangle {
                                color: SettingsStyle.inputBackground
                                border.color: recordingPathInput.activeFocus ? SettingsStyle.inputFocusBorder : SettingsStyle.inputBorder
                                border.width: 1
                                radius: SettingsStyle.inputRadius
                            }
                            onTextChanged: {
                                if (text !== (cameraConfig.recording_path || "")) {
                                    root.configChanged()
                                }
                            }
                        }
                        ActionButton {
                            text: "..."
                            buttonType: "secondary"
                            width: 40
                            height: root.inputRowHeight
                            onClicked: recordingFolderDialog.open()
                        }
                    }
                    
                    // 底部间距
                    Item { Layout.preferredHeight: root.cardBottomPadding }
                }
            }
            
            // ========== 云台设置区域 ==========
            SettingsCard {
                id: ptzCard
                Layout.fillWidth: true
                title: "云台设置"
                icon: "🎯"
                
                ColumnLayout {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    spacing: SettingsStyle.rowSpacing
                    
                    // 运动模式 + 姿态反馈频率（同一行）
                    GridLayout {
                        Layout.fillWidth: true
                        columns: 4
                        columnSpacing: SettingsStyle.columnSpacing
                        rowSpacing: SettingsStyle.rowSpacing
                        
                        Text {
                            text: "运动模式:"
                            font.pixelSize: SettingsStyle.labelSize
                            color: SettingsStyle.textSecondary
                            Layout.preferredWidth: 75
                            Layout.alignment: Qt.AlignVCenter
                        }
                        
                        StyledComboBox {
                            id: motionModeInput
                            Layout.fillWidth: true
                            Layout.preferredHeight: root.inputRowHeight
                            model: ["锁定模式", "跟随模式", "FPV模式"]
                            currentIndex: cameraConfig.motion_mode || 0
                            onActivated: function(index) {
                                root.configChanged()
                            }
                        }
                        
                        Text {
                            text: "姿态反馈:"
                            font.pixelSize: SettingsStyle.labelSize
                            color: SettingsStyle.textSecondary
                            Layout.preferredWidth: 75
                            Layout.alignment: Qt.AlignVCenter
                        }
                        
                        StyledComboBox {
                            id: attitudeFreqInput
                            Layout.fillWidth: true
                            Layout.preferredHeight: root.inputRowHeight
                            model: ["关闭", "2Hz", "4Hz", "5Hz", "10Hz", "20Hz", "50Hz", "100Hz"]
                            currentIndex: {
                                var freq = cameraConfig.attitude_stream_freq
                                // 默认10Hz (index 4)
                                return (freq !== undefined && freq >= 0 && freq <= 7) ? freq : 4
                            }
                            onActivated: function(index) {
                                root.configChanged()
                            }
                        }
                    }
                    
                    // 水平速度 + 俯仰速度（同一行）
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: SettingsStyle.columnSpacing
                        
                        // 水平速度
                        Text {
                            text: "水平速度:"
                            font.pixelSize: SettingsStyle.labelSize
                            color: SettingsStyle.textSecondary
                            Layout.preferredWidth: 75
                            Layout.alignment: Qt.AlignVCenter
                        }
                        
                        Slider {
                            id: panSpeedSlider
                            Layout.fillWidth: true
                            from: 0
                            to: 100
                            stepSize: 1
                            value: cameraConfig.panSpeed || 50
                            onValueChanged: {
                                if (value !== (cameraConfig.panSpeed || 50)) {
                                    root.configChanged()
                                }
                            }
                        }
                        
                        Text {
                            text: Math.round(panSpeedSlider.value)
                            font.pixelSize: SettingsStyle.labelSize
                            color: SettingsStyle.textPrimary
                            font.bold: true
                            Layout.preferredWidth: 25
                            horizontalAlignment: Text.AlignRight
                        }
                        
                        // 俯仰速度
                        Text {
                            text: "俯仰速度:"
                            font.pixelSize: SettingsStyle.labelSize
                            color: SettingsStyle.textSecondary
                            Layout.preferredWidth: 75
                            Layout.alignment: Qt.AlignVCenter
                        }
                        
                        Slider {
                            id: tiltSpeedSlider
                            Layout.fillWidth: true
                            from: 0
                            to: 100
                            stepSize: 1
                            value: cameraConfig.tiltSpeed || 50
                            onValueChanged: {
                                if (value !== (cameraConfig.tiltSpeed || 50)) {
                                    root.configChanged()
                                }
                            }
                        }
                        
                        Text {
                            text: Math.round(tiltSpeedSlider.value)
                            font.pixelSize: SettingsStyle.labelSize
                            color: SettingsStyle.textPrimary
                            font.bold: true
                            Layout.preferredWidth: 25
                            horizontalAlignment: Text.AlignRight
                        }
                    }
                }
            }
            
            // ========== AI跟踪设置区域 ==========
            SettingsCard {
                id: aiTrackingCard
                Layout.fillWidth: true
                title: "AI跟踪设置"
                icon: "🤖"
                
                // 内部属性：获取AI跟踪配置
                property var aiConfig: cameraConfig.ai_tracking || {}
                property bool aiEnabled: aiConfig.enabled || false
                property string aiType: aiConfig.type || "hardware"
                property bool isSoftwareTracking: aiType === "software"
                
                ColumnLayout {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    spacing: SettingsStyle.rowSpacing
                    
                    GridLayout {
                        Layout.fillWidth: true
                        columns: 4
                        columnSpacing: SettingsStyle.columnSpacing
                        rowSpacing: SettingsStyle.rowSpacing
                        
                        // 第1行：启用AI跟踪 + 跟踪类型
                        Text {
                            text: "启用跟踪:"
                            font.pixelSize: SettingsStyle.labelSize
                            color: SettingsStyle.textSecondary
                            Layout.preferredWidth: 75
                            Layout.alignment: Qt.AlignVCenter
                        }
                        Switch {
                            id: aiEnabledSwitch
                            checked: aiTrackingCard.aiEnabled
                            onCheckedChanged: {
                                root.configChanged()
                            }
                        }
                        
                        Text {
                            text: "跟踪类型:"
                            font.pixelSize: SettingsStyle.labelSize
                            color: SettingsStyle.textSecondary
                            Layout.preferredWidth: 75
                            Layout.alignment: Qt.AlignVCenter
                            opacity: aiEnabledSwitch.checked ? 1.0 : 0.5
                        }
                        StyledComboBox {
                            id: trackingTypeInput
                            Layout.fillWidth: true
                            Layout.preferredHeight: root.inputRowHeight
                            model: ["硬件跟踪", "软件跟踪"]
                            currentIndex: aiTrackingCard.aiType === "software" ? 1 : 0
                            enabled: aiEnabledSwitch.checked
                            opacity: enabled ? 1.0 : 0.5
                            onActivated: function(index) {
                                root.configChanged()
                            }
                        }
                        
                        // 第2行：IP地址 + 端口
                        Text {
                            text: "IP地址:"
                            font.pixelSize: SettingsStyle.labelSize
                            color: SettingsStyle.textSecondary
                            Layout.preferredWidth: 75
                            Layout.alignment: Qt.AlignVCenter
                            opacity: (aiEnabledSwitch.checked && trackingTypeInput.currentIndex === 0) ? 1.0 : 0.5
                        }
                        TextField {
                            id: aiIpInput
                            Layout.fillWidth: true
                            Layout.preferredHeight: root.inputRowHeight
                            text: aiTrackingCard.aiConfig.ip || ""
                            placeholderText: "192.168.144.60"
                            font.pixelSize: SettingsStyle.inputSize
                            selectByMouse: true
                            verticalAlignment: Text.AlignVCenter
                            enabled: aiEnabledSwitch.checked && trackingTypeInput.currentIndex === 0
                            opacity: enabled ? 1.0 : 0.5
                            property bool isValid: root.isValidIPv4(text) || text === ""
                            background: Rectangle {
                                color: SettingsStyle.inputBackground
                                border.color: {
                                    if (aiIpInput.activeFocus) return SettingsStyle.inputFocusBorder
                                    if (!aiIpInput.isValid && aiIpInput.text !== "") return SettingsStyle.dangerColor
                                    return SettingsStyle.inputBorder
                                }
                                border.width: 1
                                radius: SettingsStyle.inputRadius
                            }
                            onTextChanged: {
                                root.configChanged()
                            }
                        }
                        
                        Text {
                            text: "端口:"
                            font.pixelSize: SettingsStyle.labelSize
                            color: SettingsStyle.textSecondary
                            Layout.preferredWidth: 75
                            Layout.alignment: Qt.AlignVCenter
                            opacity: (aiEnabledSwitch.checked && trackingTypeInput.currentIndex === 0) ? 1.0 : 0.5
                        }
                        StyledSpinBox {
                            id: aiPortInput
                            Layout.fillWidth: true
                            Layout.preferredHeight: root.inputRowHeight
                            from: 1
                            to: 65535
                            value: aiTrackingCard.aiConfig.port || 37260
                            enabled: aiEnabledSwitch.checked && trackingTypeInput.currentIndex === 0
                            opacity: enabled ? 1.0 : 0.5
                            onValueChanged: {
                                root.configChanged()
                            }
                        }
                    }
                    
                    // 底部间距
                    Item { Layout.preferredHeight: root.cardBottomPadding }
                }
            }
        }
    }
}
