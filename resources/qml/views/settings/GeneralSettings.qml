import QtQuick 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12
import QtQuick.Dialogs 1.3
import Qt.labs.platform 1.1 as Platform
import "../../components/settings"
import "../../styles"

/**
 * GeneralSettings - 通用设置界面
 * 
 * 布局结构：
 * - 顶部行：串口设置(50%) + 路径设置(50%)，高度140px
 * - 中间：手柄设置卡片，填满剩余高度
 * - 底部：操作按钮行，高度50px
 * 
 * Requirements: 2.1, 2.4, 2.5, 2.6, 2.7, 7.1, 7.2, 7.3, 7.4
 */
Rectangle {
    id: root
    color: SettingsStyle.contentBackground
    
    // ==================== 属性 ====================
    
    property string selectedPort: ""
    property int selectedBaudRate: 115200
    property int selectedDataBits: 8
    property int selectedStopBits: 1
    property string selectedParity: "None"
    property double currentDeadzone: joysticksViewModel ? joysticksViewModel.currentDeadzone : 0.1
    property int currentLongPressTime: joysticksViewModel ? joysticksViewModel.currentLongPressTime : 500
    property bool currentRequireLongPress: joysticksViewModel ? joysticksViewModel.currentRequireLongPress : false
    property string modelPath: ""
    property string logsPath: ""
    property string databasePath: ""
    property bool hasUnsavedChanges: false
    
    // 手柄映射数据（用于绑定到 JoystickMappingTable）
    property var leftJoystickMappings: []
    property var rightJoystickMappings: []
    
    // 手柄连接状态（响应式属性，用于状态显示）
    property bool leftJoystickConnected: false
    property bool rightJoystickConnected: false
    
    // ==================== 信号 ====================
    
    signal configSaved()
    signal configApplied()
    
    // ==================== 手柄状态监听 ====================
    
    // 监听 joysticksViewModel 的状态变化信号
    Connections {
        target: joysticksViewModel
        enabled: joysticksViewModel !== null
        
        function onDeviceStatesChanged() {
            root.updateJoystickConnectionStatus()
        }
        
        function onJoystickStatesChanged() {
            root.updateJoystickConnectionStatus()
        }
        
        function onConnectedCountChanged() {
            root.updateJoystickConnectionStatus()
        }
    }
    
    // 更新手柄连接状态的辅助函数
    function updateJoystickConnectionStatus() {
        if (joysticksViewModel) {
            var leftState = joysticksViewModel.getDeviceState(0)
            var rightState = joysticksViewModel.getDeviceState(1)
            leftJoystickConnected = leftState && leftState.isConnected
            rightJoystickConnected = rightState && rightState.isConnected
        } else {
            leftJoystickConnected = false
            rightJoystickConnected = false
        }
    }
    
    // ==================== 生命周期 ====================
    
    Component.onCompleted: loadCurrentConfig()
    
    // ==================== 函数 ====================
    
    function loadCurrentConfig() {
        // 从 deviceConfigViewModel 加载串口配置（配置文件中的值）
        if (deviceConfigViewModel) {
            var serialConfig = deviceConfigViewModel.getSerialPortConfig()
            if (serialConfig) {
                selectedPort = serialConfig.portName || ""
                selectedBaudRate = serialConfig.baudRate || 115200
                selectedDataBits = serialConfig.dataBits || 8
                selectedStopBits = serialConfig.stopBits || 1
                selectedParity = serialConfig.parity || "None"
            }
            
            var pathConfig = deviceConfigViewModel.getPathConfig()
            if (pathConfig) {
                modelPath = pathConfig.model || ""
                logsPath = pathConfig.logs || ""
                databasePath = pathConfig.database || ""
            }
        }
        
        // 刷新可用串口列表
        if (serialPortsViewModel) {
            serialPortsViewModel.refreshAvailablePorts()
        }
        
        // 加载手柄参数
        if (joysticksViewModel) {
            currentDeadzone = joysticksViewModel.currentDeadzone
            currentLongPressTime = joysticksViewModel.currentLongPressTime
            currentRequireLongPress = joysticksViewModel.currentRequireLongPress
        }
        
        // 加载手柄映射配置
        leftJoystickMappings = getButtonMappingsFromConfig(0)
        rightJoystickMappings = getButtonMappingsFromConfig(1)
        
        console.log("[GeneralSettings] 左手柄映射加载:", JSON.stringify(leftJoystickMappings))
        console.log("[GeneralSettings] 右手柄映射加载:", JSON.stringify(rightJoystickMappings))
        
        // 初始化手柄连接状态
        updateJoystickConnectionStatus()
        
        hasUnsavedChanges = false
    }
    
    function markAsChanged() { 
        hasUnsavedChanges = true 
    }
    
    // 保存按钮点击 - 显示确认对话框
    function saveConfig() {
        showConfirmDialog("确认保存", "确定要保存当前配置吗？", doSaveConfig)
    }
    
    // 实际执行保存操作
    function doSaveConfig() {
        var success = true
        var errorMsg = ""
        
        // 保存串口配置到 deviceConfigViewModel
        if (deviceConfigViewModel) {
            deviceConfigViewModel.setSerialPortConfig({
                "portName": selectedPort, 
                "baudRate": selectedBaudRate,
                "dataBits": selectedDataBits, 
                "stopBits": selectedStopBits, 
                "parity": selectedParity
            })
            
            deviceConfigViewModel.setPathConfig({
                "model": modelPath,
                "logs": logsPath,
                "database": databasePath
            })
            
            success = deviceConfigViewModel.saveConfig()
            if (!success) {
                errorMsg = deviceConfigViewModel.errorMessage || "保存配置失败"
            }
        }
        
        // 保存手柄参数
        if (joysticksViewModel) {
            joysticksViewModel.setCurrentDeadzone(currentDeadzone)
            joysticksViewModel.setCurrentLongPressTime(currentLongPressTime)
            joysticksViewModel.setCurrentRequireLongPress(currentRequireLongPress)
            joysticksViewModel.saveMappings()
        }
        
        // 显示保存结果提示
        if (success) {
            showMessageDialog("保存成功", "配置已成功保存！", true)
            hasUnsavedChanges = false
            configSaved()
        } else {
            showMessageDialog("保存失败", errorMsg || "配置保存失败，请检查文件权限。", false)
        }
    }
    
    // 应用按钮点击 - 显示确认对话框
    function applyConfig() {
        showConfirmDialog("确认应用", "确定要应用当前配置吗？", doApplyConfig)
    }
    
    // 实际执行应用操作
    function doApplyConfig() {
        if (serialPortsViewModel && selectedPort !== "") {
            serialPortsViewModel.setConnectionConfig(0, {
                "portName": selectedPort, 
                "baudRate": selectedBaudRate,
                "dataBits": selectedDataBits, 
                "stopBits": selectedStopBits, 
                "parity": selectedParity
            })
        }
        if (joysticksViewModel) {
            joysticksViewModel.setCurrentDeadzone(currentDeadzone)
            joysticksViewModel.setCurrentLongPressTime(currentLongPressTime)
            joysticksViewModel.setCurrentRequireLongPress(currentRequireLongPress)
        }
        showMessageDialog("应用成功", "配置已成功应用！", true)
        configApplied()
    }
    
    // 重置按钮点击 - 显示确认对话框
    function resetToDefault() {
        showConfirmDialog("确认重置", "确定要恢复默认配置吗？\n未保存的修改将丢失。", doResetToDefault)
    }
    
    // 实际执行重置操作
    function doResetToDefault() {
        // 重新加载配置，放弃未保存的修改
        // 注意：手柄映射的重置通过重新加载当前配置实现
        // 因为未保存的修改只存在于UI层，ViewModel中保持的是最后保存的值
        if (deviceConfigViewModel) {
            deviceConfigViewModel.reloadConfig()
        }
        loadCurrentConfig()
    }
    
    // ==================== 辅助函数 ====================
    
    function findTargetIndex(targetId) {
        if (!targetId) return 0
        if (targetId === "all") return 13
        var map = {
            "motor_1":1, "motor_2":2, "motor_3":3, "motor_4":4, "motor_5":5, "motor_6":6,
            "cylinder_1":7, "cylinder_2":8, "cylinder_3":9, "cylinder_4":10, "cylinder_5":11, "cylinder_6":12
        }
        return map[targetId] || 0
    }
    
    function targetToId(idx) {
        var ids = ["", "motor_1", "motor_2", "motor_3", "motor_4", "motor_5", "motor_6",
                   "cylinder_1", "cylinder_2", "cylinder_3", "cylinder_4", "cylinder_5", "cylinder_6", "all"]
        return ids[idx] || ""
    }
    
    function findActionIndex(action) {
        var actions = ["forward", "reverse", "stop", "extend", "retract"]
        return Math.max(0, actions.indexOf(action ? action.toLowerCase() : ""))
    }
    
    function updateMappingTarget(idx, targetIdx) { 
        if (joysticksViewModel) { 
            joysticksViewModel.updateButtonMapping(idx, "targetId", targetToId(targetIdx))
            markAsChanged() 
        } 
    }
    
    function updateMappingAxis(idx, axis) { 
        if (joysticksViewModel) { 
            joysticksViewModel.updateButtonMapping(idx, "controlAxis", axis)
            markAsChanged() 
        } 
    }
    
    function updateMappingAction(idx, actionIdx) { 
        if (joysticksViewModel) { 
            var actions = ["forward", "reverse", "stop", "extend", "retract"]
            joysticksViewModel.updateButtonMapping(idx, "action", actions[actionIdx])
            markAsChanged() 
        } 
    }
    
    function updateMappingFixed(idx, fixed) { 
        if (joysticksViewModel) { 
            joysticksViewModel.updateButtonMapping(idx, "useFixed", fixed)
            markAsChanged() 
        } 
    }
    
    // 从配置中获取手柄按钮映射
    // 优先使用 joysticksViewModel，如果未初始化则从 deviceConfigViewModel 获取
    function getButtonMappingsFromConfig(joystickIndex) {
        // 优先尝试从 joysticksViewModel 获取（如果服务已注入）
        if (joysticksViewModel) {
            var mappings = joysticksViewModel.getButtonMappingsForJoystick(joystickIndex)
            // 检查是否有有效的映射（不是全部为空）
            if (mappings && mappings.length > 0) {
                var hasValidMapping = false
                for (var i = 0; i < mappings.length; i++) {
                    if (mappings[i].targetId && mappings[i].targetId !== "") {
                        hasValidMapping = true
                        break
                    }
                }
                if (hasValidMapping) {
                    return mappings
                }
            }
        }
        
        // 从 deviceConfigViewModel 获取配置
        if (deviceConfigViewModel) {
            var config = deviceConfigViewModel.getJoystickConfig(joystickIndex)
            if (config && config.button_mappings) {
                var result = []
                var buttonMappings = config.button_mappings
                
                // button_mappings 是一个对象，键为 "0", "1", "2", ...
                for (var btnIdx = 0; btnIdx < 7; btnIdx++) {
                    var btnKey = btnIdx.toString()
                    var mapping = buttonMappings[btnKey]
                    
                    if (mapping) {
                        var item = {
                            "buttonId": btnIdx,
                            "buttonName": "B" + btnIdx,
                            "targetId": mapping.target || "",
                            "controlAxis": mapping.control_axis !== undefined ? mapping.control_axis : -1,
                            "action": mapping.action || "forward",
                            "useFixed": mapping.use_fixed !== undefined ? mapping.use_fixed : true
                        }
                        result.push(item)
                    } else {
                        // 默认空映射
                        result.push({
                            "buttonId": btnIdx,
                            "buttonName": "B" + btnIdx,
                            "targetId": "",
                            "controlAxis": -1,
                            "action": "forward",
                            "useFixed": true
                        })
                    }
                }
                return result
            }
        }
        
        // 返回默认空映射
        var defaultMappings = []
        for (var j = 0; j < 7; j++) {
            defaultMappings.push({
                "buttonId": j,
                "buttonName": "B" + j,
                "targetId": "",
                "controlAxis": -1,
                "action": "forward",
                "useFixed": true
            })
        }
        return defaultMappings
    }

    // ==================== 主布局 ====================
    
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: SettingsStyle.pageMargin
        spacing: SettingsStyle.pageMargin
        
        // ========== 顶部行：串口设置 + 路径设置 ==========
        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 180
            spacing: SettingsStyle.pageMargin
            
            // 串口设置卡片 (50% 宽度)
            SettingsCard {
                id: serialCard
                Layout.fillWidth: true
                Layout.preferredHeight: 180
                title: "串口设置"
                icon: "🔌"
                
                headerActions: [
                    ActionButton {
                        text: "刷新"
                        buttonType: "primary"
                        width: 80
                        height: 34
                        onClicked: {
                            if (serialPortsViewModel) {
                                serialPortsViewModel.refreshAvailablePorts()
                            }
                        }
                    }
                ]
                
                GridLayout {
                    anchors.fill: parent
                    columns: 4
                    columnSpacing: SettingsStyle.columnSpacing
                    rowSpacing: SettingsStyle.rowSpacing
                    
                    // 第1行：串口选择
                    Text { 
                        text: "串口名:"
                        font.pixelSize: SettingsStyle.labelSize 
                        color: SettingsStyle.textSecondary
                        Layout.preferredWidth: 50
                    }
                    StyledComboBox {
                        id: portCombo
                        Layout.fillWidth: true
                        implicitHeight: SettingsStyle.inputHeight
                        model: serialPortsViewModel ? serialPortsViewModel.availablePorts : []
                        currentIndex: {
                            if (!serialPortsViewModel) return -1
                            var ports = serialPortsViewModel.availablePorts
                            for (var i = 0; i < ports.length; i++) {
                                if (ports[i] === selectedPort) return i
                            }
                            return -1
                        }
                        onActivated: { 
                            if (currentText !== "") {
                                selectedPort = currentText
                                markAsChanged() 
                            }
                        }
                    }
                    Text { text: "" }
                    Text { text: "" }
                    
                    // 第2行：波特率 + 数据位
                    Text { 
                        text: "波特率:" 
                        font.pixelSize: SettingsStyle.labelSize 
                        color: SettingsStyle.textSecondary
                        Layout.preferredWidth: 50
                    }
                    StyledComboBox {
                        id: baudRateCombo
                        Layout.fillWidth: true
                        implicitHeight: SettingsStyle.inputHeight
                        model: ["9600", "19200", "38400", "57600", "115200", "230400"]
                        currentIndex: model.indexOf(selectedBaudRate.toString())
                        onActivated: { 
                            selectedBaudRate = parseInt(currentText)
                            markAsChanged() 
                        }
                    }
                    Text { 
                        text: "数据位:" 
                        font.pixelSize: SettingsStyle.labelSize 
                        color: SettingsStyle.textSecondary
                        Layout.preferredWidth: 50
                    }
                    StyledComboBox {
                        id: dataBitsCombo
                        Layout.fillWidth: true
                        implicitHeight: SettingsStyle.inputHeight
                        model: ["5", "6", "7", "8"]
                        currentIndex: model.indexOf(selectedDataBits.toString())
                        onActivated: { 
                            selectedDataBits = parseInt(currentText)
                            markAsChanged() 
                        }
                    }
                    
                    // 第3行：停止位 + 校验
                    Text { 
                        text: "停止位:" 
                        font.pixelSize: SettingsStyle.labelSize 
                        color: SettingsStyle.textSecondary
                        Layout.preferredWidth: 50
                    }
                    StyledComboBox {
                        id: stopBitsCombo
                        Layout.fillWidth: true
                        implicitHeight: SettingsStyle.inputHeight
                        model: ["1", "1.5", "2"]
                        currentIndex: model.indexOf(selectedStopBits.toString())
                        onActivated: { 
                            selectedStopBits = parseFloat(currentText)
                            markAsChanged() 
                        }
                    }
                    Text { 
                        text: "校验位:"
                        font.pixelSize: SettingsStyle.labelSize 
                        color: SettingsStyle.textSecondary
                        Layout.preferredWidth: 50
                    }
                    StyledComboBox {
                        id: parityCombo
                        Layout.fillWidth: true
                        implicitHeight: SettingsStyle.inputHeight
                        model: ["None", "Even", "Odd"]
                        currentIndex: model.indexOf(selectedParity)
                        onActivated: { 
                            selectedParity = currentText
                            markAsChanged() 
                        }
                    }
                }
            }
            
            // 路径设置卡片 (50% 宽度)
            SettingsCard {
                id: pathCard
                Layout.fillWidth: true
                Layout.preferredHeight: 180
                title: "路径设置"
                icon: "📁"
                
                ColumnLayout {
                    anchors.fill: parent
                    spacing: SettingsStyle.rowSpacing
                    
                    // 模型路径
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: SettingsStyle.elementSpacing
                        
                        Text { 
                            text: "模型路径:" 
                            font.pixelSize: SettingsStyle.labelSize 
                            color: SettingsStyle.textSecondary
                            Layout.preferredWidth: 90
                        }
                        TextField {
                            id: modelPathField
                            Layout.fillWidth: true
                            Layout.preferredHeight: SettingsStyle.inputHeight
                            font.pixelSize: SettingsStyle.inputSize
                            text: modelPath
                            placeholderText: "3D模型文件路径"
                            onTextChanged: { 
                                modelPath = text
                                markAsChanged() 
                            }
                        }
                        ActionButton {
                            text: "..."
                            buttonType: "secondary"
                            width: 40
                            height: SettingsStyle.inputHeight
                            onClicked: modelFileDialog.open()
                        }
                    }
                    
                    // 日志路径
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: SettingsStyle.elementSpacing
                        
                        Text {
                            text: "日志路径:"
                            font.pixelSize: SettingsStyle.labelSize
                            color: SettingsStyle.textSecondary
                            Layout.preferredWidth: 90
                        }
                        TextField {
                            id: logsPathField
                            Layout.fillWidth: true
                            Layout.preferredHeight: SettingsStyle.inputHeight
                            font.pixelSize: SettingsStyle.inputSize
                            text: logsPath
                            placeholderText: "日志保存目录"
                            onTextChanged: {
                                logsPath = text
                                markAsChanged()
                            }
                        }
                        ActionButton {
                            text: "..."
                            buttonType: "secondary"
                            width: 40
                            height: SettingsStyle.inputHeight
                            onClicked: logsFolderDialog.open()
                        }
                    }
                    
                    // 数据库路径
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: SettingsStyle.elementSpacing
                        
                        Text {
                            text: "数据库路径:"
                            font.pixelSize: SettingsStyle.labelSize
                            color: SettingsStyle.textSecondary
                            Layout.preferredWidth: 90
                        }
                        TextField {
                            id: databasePathField
                            Layout.fillWidth: true
                            Layout.preferredHeight: SettingsStyle.inputHeight
                            font.pixelSize: SettingsStyle.inputSize
                            text: databasePath
                            placeholderText: "数据库保存目录"
                            onTextChanged: {
                                databasePath = text
                                markAsChanged()
                            }
                        }
                        ActionButton {
                            text: "..."
                            buttonType: "secondary"
                            width: 40
                            height: SettingsStyle.inputHeight
                            onClicked: databaseFolderDialog.open()
                        }
                    }
                }
            }
        }

        // ========== 手柄设置卡片 (填满剩余高度) ==========
        SettingsCard {
            id: joystickCard
            Layout.fillWidth: true
            Layout.fillHeight: true
            title: "手柄设置"
            icon: "🎮"
            fillHeight: true
            
            headerActions: [
                Switch {
                    id: joystickSwitch
                    checked: joysticksViewModel ? joysticksViewModel.joystickEnabled : false
                    onCheckedChanged: { 
                        if (joysticksViewModel) {
                            joysticksViewModel.setJoystickEnabled(checked)
                        }
                    }
                },
                Text { 
                    text: joystickSwitch.checked ? "已启用" : "已禁用"
                    font.pixelSize: SettingsStyle.helperSize
                    color: joystickSwitch.checked ? SettingsStyle.successColor : SettingsStyle.secondaryColor
                    anchors.verticalCenter: parent ? parent.verticalCenter : undefined
                }
            ]
            
            ColumnLayout {
                anchors.fill: parent
                spacing: SettingsStyle.rowSpacing
                
                // 状态栏：连接状态 + 配置选择 + 刷新
                RowLayout {
                    Layout.fillWidth: true
                    Layout.preferredHeight: SettingsStyle.tableHeaderHeight
                    spacing: SettingsStyle.pageMargin + SettingsStyle.elementSpacing  // 20px for status bar items
                    
                    // 左手柄状态
                    Row {
                        spacing: 4
                        Text { 
                            text: "左手柄:"
                            font.pixelSize: SettingsStyle.labelSize
                            color: SettingsStyle.textSecondary
                        }
                        Text { 
                            text: root.leftJoystickConnected ? "已连接" : "未连接"
                            font.pixelSize: SettingsStyle.labelSize
                            color: root.leftJoystickConnected ? SettingsStyle.successColor : SettingsStyle.textMuted
                        }
                    }
                    
                    // 右手柄状态
                    Row {
                        spacing: 4
                        Text { 
                            text: "右手柄:"
                            font.pixelSize: SettingsStyle.labelSize
                            color: SettingsStyle.textSecondary
                        }
                        Text { 
                            text: root.rightJoystickConnected ? "已连接" : "未连接"
                            font.pixelSize: SettingsStyle.labelSize
                            color: root.rightJoystickConnected ? SettingsStyle.successColor : SettingsStyle.textMuted
                        }
                    }
                    
                    // 死区设置
                    Row {
                        spacing: SettingsStyle.elementSpacing
                        Text {
                            text: "死区:"
                            font.pixelSize: SettingsStyle.labelSize
                            color: SettingsStyle.textSecondary
                            anchors.verticalCenter: parent.verticalCenter
                        }
                        StyledSpinBox {
                            id: deadzoneSpinBox
                            from: 0
                            to: 50
                            value: Math.round(currentDeadzone * 100)
                            stepSize: 5
                            implicitWidth: 120
                            implicitHeight: 32
                            textFromValue: function(v) { return (v/100).toFixed(2) }
                            onValueChanged: {
                                currentDeadzone = value / 100
                                markAsChanged()
                            }
                        }
                    }

                    // 长按时间设置
                    Row {
                        spacing: SettingsStyle.elementSpacing
                        Text {
                            text: "长按时间:"
                            font.pixelSize: SettingsStyle.labelSize
                            color: SettingsStyle.textSecondary
                            anchors.verticalCenter: parent.verticalCenter
                        }
                        StyledSpinBox {
                            id: longPressSpinBox
                            from: 100
                            to: 2000
                            value: currentLongPressTime
                            stepSize: 50
                            implicitWidth: 130
                            implicitHeight: 32
                            suffix: "ms"
                            onValueChanged: {
                                currentLongPressTime = value
                                markAsChanged()
                            }
                        }
                    }

                    // 需要长按开关
                    Row {
                        spacing: SettingsStyle.elementSpacing
                        Text {
                            text: "需要长按:"
                            font.pixelSize: SettingsStyle.labelSize
                            color: SettingsStyle.textSecondary
                            anchors.verticalCenter: parent.verticalCenter
                        }
                        Switch {
                            id: requireLongPressSwitch
                            checked: currentRequireLongPress
                            onCheckedChanged: {
                                currentRequireLongPress = checked
                                markAsChanged()
                            }
                        }
                    }

                    Item { Layout.fillWidth: true }
                    
                    // 刷新按钮
                    ActionButton {
                        text: "刷新"
                        buttonType: "primary"
                        Layout.preferredWidth: 80
                        Layout.preferredHeight: 34
                        onClicked: { 
                            if (joysticksViewModel) {
                                joysticksViewModel.refreshDevices()
                            }
                        }
                    }
                }

                // 分隔线
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 1
                    color: SettingsStyle.cardBorder
                }
                
                // 左右手柄按钮映射并排显示
                RowLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.topMargin: 4
                    spacing: SettingsStyle.pageMargin
                    
                    // 左手柄按钮映射
                    JoystickMappingTable {
                        id: leftJoystickTable
                        joystickIndex: 0
                        mappingsModel: root.leftJoystickMappings
                        viewModel: joysticksViewModel
                        onMappingChanged: markAsChanged()
                        Layout.margins: 2
                    }
                    
                    // 右手柄按钮映射
                    JoystickMappingTable {
                        id: rightJoystickTable
                        joystickIndex: 1
                        mappingsModel: root.rightJoystickMappings
                        viewModel: joysticksViewModel
                        onMappingChanged: markAsChanged()
                        Layout.margins: 2
                    }
                }
            }
        }
        
        // ========== 操作按钮行 (50px) ==========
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
                onClicked: resetToDefault()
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
                onClicked: applyConfig()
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
                onClicked: saveConfig()
            }
        }
    }
    
    // ==================== 文件对话框 ====================
    
    Platform.FileDialog {
        id: modelFileDialog
        title: "选择3D模型文件"
        folder: Platform.StandardPaths.writableLocation(Platform.StandardPaths.HomeLocation)
        nameFilters: ["3D模型 (*.fbx *.obj *.gltf)", "所有文件 (*)"]
        fileMode: Platform.FileDialog.OpenFile
        onAccepted: { 
            var p = file.toString()
            if (p.startsWith("file://")) p = p.substring(7)
            modelPath = p
            markAsChanged() 
        }
    }
    
    Platform.FolderDialog {
        id: logsFolderDialog
        title: "选择日志目录"
        folder: Platform.StandardPaths.writableLocation(Platform.StandardPaths.HomeLocation)
        onAccepted: {
            var p = folder.toString()
            if (p.startsWith("file://")) p = p.substring(7)
            logsPath = p
            markAsChanged()
        }
    }
    
    Platform.FolderDialog {
        id: databaseFolderDialog
        title: "选择数据库目录"
        folder: Platform.StandardPaths.writableLocation(Platform.StandardPaths.HomeLocation)
        onAccepted: {
            var p = folder.toString()
            if (p.startsWith("file://")) p = p.substring(7)
            databasePath = p
            markAsChanged()
        }
    }
    
    // ==================== 自定义对话框组件 ====================
    
    // 通用确认对话框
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
            color: "#ffffff"
            radius: 10
            border.color: "#d0d0d0"
            border.width: 1
            
            layer.enabled: true
            layer.effect: Item {
                // 简单阴影效果
            }
        }
        
        contentItem: ColumnLayout {
            spacing: 0
            
            // 标题栏
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 50
                color: SettingsStyle.primaryColor
                radius: 10
                
                Rectangle {
                    anchors.bottom: parent.bottom
                    width: parent.width
                    height: 10
                    color: SettingsStyle.primaryColor
                }
                
                Text {
                    anchors.centerIn: parent
                    text: confirmDialog.dialogTitle
                    font.pixelSize: 18
                    font.bold: true
                    color: "white"
                }
            }
            
            // 内容区域
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: "#ffffff"
                
                Text {
                    anchors.centerIn: parent
                    text: confirmDialog.dialogText
                    font.pixelSize: 16
                    color: "#333333"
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
                radius: 10
                
                Rectangle {
                    anchors.top: parent.top
                    width: parent.width
                    height: 10
                    color: "#f8f8f8"
                }
                
                RowLayout {
                    anchors.centerIn: parent
                    spacing: 30
                    
                    Button {
                        text: "取消"
                        implicitWidth: 110
                        implicitHeight: 40
                        background: Rectangle {
                            color: parent.pressed ? "#d0d0d0" : (parent.hovered ? "#e8e8e8" : "#f0f0f0")
                            radius: 6
                            border.color: "#cccccc"
                            border.width: 1
                        }
                        contentItem: Text {
                            text: parent.text
                            font.pixelSize: 15
                            color: "#666666"
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                        onClicked: confirmDialog.close()
                    }
                    
                    Button {
                        text: "确定"
                        implicitWidth: 110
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
    
    // 通用消息对话框（只有确定按钮）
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
            color: "#ffffff"
            radius: 10
            border.color: "#d0d0d0"
            border.width: 1
        }
        
        contentItem: ColumnLayout {
            spacing: 0
            
            // 标题栏
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 50
                color: messageDialog.isSuccess ? "#4CAF50" : "#f44336"
                radius: 10
                
                Rectangle {
                    anchors.bottom: parent.bottom
                    width: parent.width
                    height: 10
                    color: messageDialog.isSuccess ? "#4CAF50" : "#f44336"
                }
                
                Text {
                    anchors.centerIn: parent
                    text: messageDialog.dialogTitle
                    font.pixelSize: 18
                    font.bold: true
                    color: "white"
                }
            }
            
            // 内容区域
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: "#ffffff"
                
                Text {
                    anchors.centerIn: parent
                    text: messageDialog.dialogText
                    font.pixelSize: 16
                    color: "#333333"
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
                radius: 10
                
                Rectangle {
                    anchors.top: parent.top
                    width: parent.width
                    height: 10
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
    
    // 辅助函数：显示确认对话框
    function showConfirmDialog(title, text, callback) {
        confirmDialog.dialogTitle = title
        confirmDialog.dialogText = text
        confirmDialog.onConfirmed = callback
        confirmDialog.open()
    }
    
    // 辅助函数：显示消息对话框
    function showMessageDialog(title, text, success) {
        messageDialog.dialogTitle = title
        messageDialog.dialogText = text
        messageDialog.isSuccess = success !== false
        // 使用延迟确保前一个对话框完全关闭
        messageDialogTimer.start()
    }
    
    // 延迟显示消息对话框的定时器
    Timer {
        id: messageDialogTimer
        interval: 100
        repeat: false
        onTriggered: messageDialog.open()
    }
}
