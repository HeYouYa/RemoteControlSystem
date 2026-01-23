import QtQuick 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12
import "../../components/settings"
import "../../styles"

/**
 * ManualSettings - 手动模式设置界面（重构版）
 * 
 * 布局结构：
 * - 电机参数表格卡片 (50% 高度)
 * - 油缸参数表格卡片 (50% 高度)
 * - 底部操作按钮行 (50px 高度)
 * 
 * Requirements: 3.1, 3.2, 3.3, 3.4, 3.5, 3.6, 3.7, 3.8, 4.1, 4.2, 7.1, 7.2, 7.3, 7.4
 */
Rectangle {
    id: root
    color: SettingsStyle.contentBackground
    
    // ==================== 属性 ====================
    
    property bool hasUnsavedChanges: false
    property int selectedMotorIndex: -1
    property int selectedCylinderIndex: -1
    property bool isInitialized: false  // 防止初始化时触发更新
    
    // ==================== 信号 ====================
    
    signal configSaved()
    signal configApplied()
    
    // ==================== 生命周期 ====================
    
    Component.onCompleted: {
        loadCurrentConfig()
        // 延迟设置初始化标志，等待所有绑定完成
        initTimer.start()
    }
    
    Timer {
        id: initTimer
        interval: 100
        repeat: false
        onTriggered: root.isInitialized = true
    }
    
    // ==================== 函数 ====================
    
    function loadCurrentConfig() {
        hasUnsavedChanges = false
        isInitialized = false
    }
    
    function markAsChanged() {
        if (isInitialized) {
            hasUnsavedChanges = true
        }
    }
    
    // 保存按钮点击 - 显示确认对话框
    function saveConfig() {
        showConfirmDialog("确认保存", "确定要保存当前配置吗？", doSaveConfig)
    }
    
    // 实际执行保存操作
    function doSaveConfig() {
        var success = true
        var errorMsg = ""
        
        if (deviceConfigViewModel) {
            success = deviceConfigViewModel.saveConfig()
            if (!success) {
                errorMsg = deviceConfigViewModel.errorMessage || "保存配置失败"
            }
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
        showMessageDialog("应用成功", "配置已成功应用！", true)
        configApplied()
    }
    
    // 重置按钮点击 - 显示确认对话框
    function resetToDefault() {
        showConfirmDialog("确认重置", "确定要恢复默认配置吗？\n未保存的修改将丢失。", doResetToDefault)
    }
    
    // 实际执行重置操作
    function doResetToDefault() {
        if (deviceConfigViewModel) {
            deviceConfigViewModel.reloadConfig()
        }
        loadCurrentConfig()
        showMessageDialog("重置成功", "已恢复到上次保存的配置。", true)
    }
    
    // ==================== 辅助函数 ====================
    
    function getControlModeText(mode) {
        switch (mode) {
            case 0: return "长动"
            case 1: return "点动"
            case 2: return "力矩"
            default: return "长动"
        }
    }
    
    function getControlValueKey(mode) {
        switch (mode) {
            case 0: return "speed_value"
            case 1: return "position_value"
            case 2: return "torque_value"
            default: return "speed_value"
        }
    }

    // ==================== 主布局 ====================
    
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: SettingsStyle.pageMargin
        spacing: SettingsStyle.cardSpacing
        
        // ========== 电机参数表格卡片 (50% 高度) ==========
        SettingsCard {
            id: motorCard
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredHeight: (parent.height - SettingsStyle.footerHeight - SettingsStyle.cardSpacing * 2) * 0.5
            title: "电机参数设置"
            icon: "⚙️"
            fillHeight: true
            
            // 计算数据行高度：最多显示6行，超过则滚动
            // Requirements: 2.1, 2.3
            property int maxVisibleRows: 6
            property int motorCount: deviceConfigViewModel ? deviceConfigViewModel.motorCount : 0
            // 数据区域高度 = 卡片高度 - 卡片内边距(上下各12) - 标题栏高度(32) - 元素间距(8) - 表头高度(36)
            property int cardOverhead: SettingsStyle.cardPadding * 2 + SettingsStyle.cardHeaderHeight + SettingsStyle.elementSpacing + SettingsStyle.tableRowHeight
            property int dataAreaHeight: Math.max(0, motorCard.height - cardOverhead)
            // 行高计算：当行数<=6时，平分可用高度；当行数>6时，固定为可用高度/6
            property int calculatedRowHeight: {
                if (motorCount <= 0) return 40  // 默认高度
                var visibleRows = Math.min(motorCount, maxVisibleRows)
                return Math.max(36, dataAreaHeight / visibleRows)  // 最小36px
            }
            
            headerActions: [
                ActionButton {
                    text: "+ 添加"
                    buttonType: "success"
                    width: 80
                    height: 34
                    onClicked: {
                        if (deviceConfigViewModel) {
                            var newId = deviceConfigViewModel.addMotor("")
                            if (newId !== "") {
                                root.markAsChanged()
                            }
                        }
                    }
                },
                ActionButton {
                    text: "- 删除"
                    buttonType: "danger"
                    width: 80
                    height: 34
                    enabled: root.selectedMotorIndex >= 0
                    onClicked: {
                        if (deviceConfigViewModel && root.selectedMotorIndex >= 0) {
                            var motorIds = deviceConfigViewModel.getMotorIds()
                            if (root.selectedMotorIndex < motorIds.length) {
                                var motorId = motorIds[root.selectedMotorIndex]
                                if (deviceConfigViewModel.removeMotor(motorId)) {
                                    root.selectedMotorIndex = -1
                                    root.markAsChanged()
                                }
                            }
                        }
                    }
                }
            ]
            
            // 电机表格
            Rectangle {
                anchors.fill: parent
                color: SettingsStyle.cardBackground
                border.color: SettingsStyle.cardBorder
                border.width: 1
                radius: SettingsStyle.tableRadius
                clip: true
                
                ColumnLayout {
                    anchors.fill: parent
                    spacing: 0
                    
                    // 表头 (固定)
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: SettingsStyle.tableRowHeight
                        color: SettingsStyle.tableHeaderBackground
                        
                        Rectangle {
                            anchors.bottom: parent.bottom
                            width: parent.width
                            height: 1
                            color: SettingsStyle.cardBorder
                        }
                        
                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 10
                            spacing: 8
                            
                            Text { text: "名称"; font.pixelSize: SettingsStyle.tableHeaderSize; font.bold: SettingsStyle.tableHeaderBold; color: SettingsStyle.textSecondary; horizontalAlignment: Text.AlignHCenter; Layout.preferredWidth: parent.width * 0.12 }
                            Text { text: "设备ID"; font.pixelSize: SettingsStyle.tableHeaderSize; font.bold: SettingsStyle.tableHeaderBold; color: SettingsStyle.textSecondary; horizontalAlignment: Text.AlignHCenter; Layout.preferredWidth: parent.width * 0.08 }
                            Text { text: "控制模式"; font.pixelSize: SettingsStyle.tableHeaderSize; font.bold: SettingsStyle.tableHeaderBold; color: SettingsStyle.textSecondary; horizontalAlignment: Text.AlignHCenter; Layout.preferredWidth: parent.width * 0.10 }
                            Text { text: "控制值"; font.pixelSize: SettingsStyle.tableHeaderSize; font.bold: SettingsStyle.tableHeaderBold; color: SettingsStyle.textSecondary; horizontalAlignment: Text.AlignHCenter; Layout.preferredWidth: parent.width * 0.10 }
                            Text { text: "最大速度"; font.pixelSize: SettingsStyle.tableHeaderSize; font.bold: SettingsStyle.tableHeaderBold; color: SettingsStyle.textSecondary; horizontalAlignment: Text.AlignHCenter; Layout.preferredWidth: parent.width * 0.10 }
                            Text { text: "最小速度"; font.pixelSize: SettingsStyle.tableHeaderSize; font.bold: SettingsStyle.tableHeaderBold; color: SettingsStyle.textSecondary; horizontalAlignment: Text.AlignHCenter; Layout.preferredWidth: parent.width * 0.10 }
                            Text { text: "最大位置"; font.pixelSize: SettingsStyle.tableHeaderSize; font.bold: SettingsStyle.tableHeaderBold; color: SettingsStyle.textSecondary; horizontalAlignment: Text.AlignHCenter; Layout.preferredWidth: parent.width * 0.10 }
                            Text { text: "最小位置"; font.pixelSize: SettingsStyle.tableHeaderSize; font.bold: SettingsStyle.tableHeaderBold; color: SettingsStyle.textSecondary; horizontalAlignment: Text.AlignHCenter; Layout.preferredWidth: parent.width * 0.10 }
                            Text { text: "最大力矩"; font.pixelSize: SettingsStyle.tableHeaderSize; font.bold: SettingsStyle.tableHeaderBold; color: SettingsStyle.textSecondary; horizontalAlignment: Text.AlignHCenter; Layout.preferredWidth: parent.width * 0.10 }
                            Text { text: "最大温度"; font.pixelSize: SettingsStyle.tableHeaderSize; font.bold: SettingsStyle.tableHeaderBold; color: SettingsStyle.textSecondary; horizontalAlignment: Text.AlignHCenter; Layout.fillWidth: true }
                        }
                    }
                    
                    // 数据区域 (可滚动，最多显示6行)
                    ListView {
                        id: motorListView
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        model: deviceConfigViewModel ? deviceConfigViewModel.motorConfigs : []
                        boundsBehavior: Flickable.StopAtBounds
                        
                        // 引用外部root，供delegate使用
                        property var rootRef: root
                        
                        ScrollBar.vertical: ScrollBar {
                            policy: ScrollBar.AsNeeded
                        }
                        
                        delegate: Rectangle {
                            id: motorRow
                            width: motorListView.width
                            height: motorCard.calculatedRowHeight  // 使用计算的行高 (Requirements: 2.1, 2.3)
                            
                            // 捕获当前行的索引，避免闭包问题
                            property int rowIndex: index
                            property var rowData: modelData
                            // 引用ListView的rootRef
                            property var rootItem: motorListView.rootRef
                            
                            color: {
                                if (index === rootItem.selectedMotorIndex) return SettingsStyle.tableSelectedRowBackground
                                return index % 2 === 0 ? SettingsStyle.tableRowBackground : SettingsStyle.tableAlternateRowBackground
                            }
                            
                            Rectangle {
                                anchors.bottom: parent.bottom
                                width: parent.width
                                height: 1
                                color: SettingsStyle.cardBorder
                            }
                            
                            MouseArea {
                                anchors.fill: parent
                                onClicked: rootItem.selectedMotorIndex = motorRow.rowIndex
                            }
                            
                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 10
                                anchors.rightMargin: 10
                                spacing: 8
                                
                                // 统一输入控件高度
                                property int inputHeight: 36
                                
                                // 名称 (Requirements: 5.1 - 显示 name 或 id 字段)
                                TextField {
                                    Layout.preferredWidth: parent.width * 0.12
                                    Layout.preferredHeight: parent.inputHeight
                                    text: motorRow.rowData.name || motorRow.rowData.id || ""
                                    font.pixelSize: 12
                                    font.bold: true
                                    selectByMouse: true
                                    background: Rectangle {
                                        color: SettingsStyle.inputBackground
                                        border.color: parent.activeFocus ? SettingsStyle.primaryColor : SettingsStyle.inputBorder
                                        border.width: parent.activeFocus ? 2 : 1
                                        radius: SettingsStyle.inputRadius
                                    }
                                    onTextChanged: {
                                        if (!motorRow.rootItem.isInitialized) return
                                        var currentName = motorRow.rowData.name || motorRow.rowData.id || ""
                                        if (text !== currentName && deviceConfigViewModel) {
                                            var config = deviceConfigViewModel.getMotorConfig(motorRow.rowIndex + 1)
                                            config.name = text
                                            deviceConfigViewModel.setMotorConfig(motorRow.rowIndex + 1, config)
                                            motorRow.rootItem.markAsChanged()
                                        }
                                    }
                                }
                                
                                // 设备ID (Requirements: 5.2)
                                StyledSpinBox {
                                    Layout.preferredWidth: parent.width * 0.08
                                    Layout.preferredHeight: parent.inputHeight
                                    from: 1; to: 255
                                    value: motorRow.rowData.device_id || 1
                                    compact: false
                                    onValueChanged: {
                                        if (motorRow.rootItem.isInitialized && value !== motorRow.rowData.device_id && deviceConfigViewModel) {
                                            var config = deviceConfigViewModel.getMotorConfig(motorRow.rowIndex + 1)
                                            config.device_id = value
                                            deviceConfigViewModel.setMotorConfig(motorRow.rowIndex + 1, config)
                                            motorRow.rootItem.markAsChanged()
                                        }
                                    }
                                }
                                
                                // 控制模式 (Requirements: 5.3)
                                StyledComboBox {
                                    id: controlModeCombo
                                    Layout.preferredWidth: parent.width * 0.10
                                    Layout.preferredHeight: parent.inputHeight
                                    model: ["长动", "点动", "力矩"]
                                    currentIndex: motorRow.rowData.control_mode || 0
                                    compact: false
                                    onActivated: function(selectedIndex) {
                                        if (selectedIndex !== motorRow.rowData.control_mode && deviceConfigViewModel) {
                                            var config = deviceConfigViewModel.getMotorConfig(motorRow.rowIndex + 1)
                                            config.control_mode = selectedIndex
                                            deviceConfigViewModel.setMotorConfig(motorRow.rowIndex + 1, config)
                                            motorRow.rootItem.markAsChanged()
                                        }
                                    }
                                }
                                
                                // 控制值 (Requirements: 5.4 - 根据 control_mode 显示 speed_value/position_value/torque_value)
                                StyledSpinBox {
                                    Layout.preferredWidth: parent.width * 0.10
                                    Layout.preferredHeight: parent.inputHeight
                                    from: -10000; to: 10000
                                    value: {
                                        var mode = motorRow.rowData.control_mode || 0
                                        switch (mode) {
                                            case 0: return motorRow.rowData.speed_value || 0
                                            case 1: return motorRow.rowData.position_value || 0
                                            case 2: return motorRow.rowData.torque_value || 0
                                            default: return 0
                                        }
                                    }
                                    compact: false
                                    onValueChanged: {
                                        if (motorRow.rootItem.isInitialized && deviceConfigViewModel) {
                                            var config = deviceConfigViewModel.getMotorConfig(motorRow.rowIndex + 1)
                                            var mode = config.control_mode || 0
                                            var key = motorRow.rootItem.getControlValueKey(mode)
                                            if (value !== config[key]) {
                                                config[key] = value
                                                deviceConfigViewModel.setMotorConfig(motorRow.rowIndex + 1, config)
                                                motorRow.rootItem.markAsChanged()
                                            }
                                        }
                                    }
                                }
                                
                                // 最大速度 (Requirements: 5.5)
                                StyledSpinBox {
                                    Layout.preferredWidth: parent.width * 0.10
                                    Layout.preferredHeight: parent.inputHeight
                                    from: -3000; to: 3000
                                    value: motorRow.rowData.max_speed || 20
                                    compact: false
                                    onValueChanged: {
                                        if (motorRow.rootItem.isInitialized && value !== motorRow.rowData.max_speed && deviceConfigViewModel) {
                                            var config = deviceConfigViewModel.getMotorConfig(motorRow.rowIndex + 1)
                                            config.max_speed = value
                                            deviceConfigViewModel.setMotorConfig(motorRow.rowIndex + 1, config)
                                            motorRow.rootItem.markAsChanged()
                                        }
                                    }
                                }
                                
                                // 最小速度 (Requirements: 5.5)
                                StyledSpinBox {
                                    Layout.preferredWidth: parent.width * 0.10
                                    Layout.preferredHeight: parent.inputHeight
                                    from: -3000; to: 3000
                                    value: motorRow.rowData.min_speed || -20
                                    compact: false
                                    onValueChanged: {
                                        if (root.isInitialized && value !== motorRow.rowData.min_speed && deviceConfigViewModel) {
                                            var config = deviceConfigViewModel.getMotorConfig(motorRow.rowIndex + 1)
                                            config.min_speed = value
                                            deviceConfigViewModel.setMotorConfig(motorRow.rowIndex + 1, config)
                                            root.markAsChanged()
                                        }
                                    }
                                }
                                
                                // 最大位置 (Requirements: 5.5)
                                StyledSpinBox {
                                    Layout.preferredWidth: parent.width * 0.10
                                    Layout.preferredHeight: parent.inputHeight
                                    from: -10000; to: 10000
                                    value: motorRow.rowData.max_position || 1000
                                    compact: false
                                    suffix: "°"
                                    onValueChanged: {
                                        if (root.isInitialized && value !== motorRow.rowData.max_position && deviceConfigViewModel) {
                                            var config = deviceConfigViewModel.getMotorConfig(motorRow.rowIndex + 1)
                                            config.max_position = value
                                            deviceConfigViewModel.setMotorConfig(motorRow.rowIndex + 1, config)
                                            root.markAsChanged()
                                        }
                                    }
                                }
                                
                                // 最小位置 (Requirements: 5.5)
                                StyledSpinBox {
                                    Layout.preferredWidth: parent.width * 0.10
                                    Layout.preferredHeight: parent.inputHeight
                                    from: -10000; to: 10000
                                    value: motorRow.rowData.min_position || -1000
                                    compact: false
                                    suffix: "°"
                                    onValueChanged: {
                                        if (root.isInitialized && value !== motorRow.rowData.min_position && deviceConfigViewModel) {
                                            var config = deviceConfigViewModel.getMotorConfig(motorRow.rowIndex + 1)
                                            config.min_position = value
                                            deviceConfigViewModel.setMotorConfig(motorRow.rowIndex + 1, config)
                                            root.markAsChanged()
                                        }
                                    }
                                }
                                
                                // 最大力矩 (Requirements: 5.5)
                                StyledSpinBox {
                                    Layout.preferredWidth: parent.width * 0.10
                                    Layout.preferredHeight: parent.inputHeight
                                    from: 0; to: 1000
                                    value: motorRow.rowData.max_torque || 100
                                    compact: false
                                    onValueChanged: {
                                        if (root.isInitialized && value !== motorRow.rowData.max_torque && deviceConfigViewModel) {
                                            var config = deviceConfigViewModel.getMotorConfig(motorRow.rowIndex + 1)
                                            config.max_torque = value
                                            deviceConfigViewModel.setMotorConfig(motorRow.rowIndex + 1, config)
                                            root.markAsChanged()
                                        }
                                    }
                                }
                                
                                // 最大温度 (Requirements: 5.5)
                                StyledSpinBox {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: parent.inputHeight
                                    from: 0; to: 150
                                    value: motorRow.rowData.max_temperature || 60
                                    compact: false
                                    suffix: "°C"
                                    onValueChanged: {
                                        if (root.isInitialized && value !== motorRow.rowData.max_temperature && deviceConfigViewModel) {
                                            var config = deviceConfigViewModel.getMotorConfig(motorRow.rowIndex + 1)
                                            config.max_temperature = value
                                            deviceConfigViewModel.setMotorConfig(motorRow.rowIndex + 1, config)
                                            root.markAsChanged()
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }


        // ========== 油缸参数表格卡片 (50% 高度) ==========
        SettingsCard {
            id: cylinderCard
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredHeight: (parent.height - SettingsStyle.footerHeight - SettingsStyle.cardSpacing * 2) * 0.5
            title: "油缸参数设置"
            icon: "🛢️"
            fillHeight: true
            
            // 计算数据行高度：最多显示6行，超过则滚动
            // Requirements: 2.2, 2.4
            property int maxVisibleRows: 6
            property int cylinderCount: deviceConfigViewModel ? deviceConfigViewModel.cylinderCount : 0
            // 数据区域高度 = 卡片高度 - 卡片内边距(上下各12) - 标题栏高度(32) - 元素间距(8) - 表头高度(36)
            property int cardOverhead: SettingsStyle.cardPadding * 2 + SettingsStyle.cardHeaderHeight + SettingsStyle.elementSpacing + SettingsStyle.tableRowHeight
            property int dataAreaHeight: Math.max(0, cylinderCard.height - cardOverhead)
            // 行高计算：当行数<=6时，平分可用高度；当行数>6时，固定为可用高度/6
            property int calculatedRowHeight: {
                if (cylinderCount <= 0) return 40  // 默认高度
                var visibleRows = Math.min(cylinderCount, maxVisibleRows)
                return Math.max(36, dataAreaHeight / visibleRows)  // 最小36px
            }
            
            headerActions: [
                ActionButton {
                    text: "+ 添加"
                    buttonType: "success"
                    width: 80
                    height: 34
                    onClicked: {
                        if (deviceConfigViewModel) {
                            var newId = deviceConfigViewModel.addCylinder("")
                            if (newId !== "") {
                                root.markAsChanged()
                            }
                        }
                    }
                },
                ActionButton {
                    text: "- 删除"
                    buttonType: "danger"
                    width: 80
                    height: 34
                    enabled: root.selectedCylinderIndex >= 0
                    onClicked: {
                        if (deviceConfigViewModel && root.selectedCylinderIndex >= 0) {
                            var cylinderIds = deviceConfigViewModel.getCylinderIds()
                            if (root.selectedCylinderIndex < cylinderIds.length) {
                                var cylinderId = cylinderIds[root.selectedCylinderIndex]
                                if (deviceConfigViewModel.removeCylinder(cylinderId)) {
                                    root.selectedCylinderIndex = -1
                                    root.markAsChanged()
                                }
                            }
                        }
                    }
                }
            ]
            
            // 油缸表格
            Rectangle {
                anchors.fill: parent
                color: SettingsStyle.cardBackground
                border.color: SettingsStyle.cardBorder
                border.width: 1
                radius: SettingsStyle.tableRadius
                clip: true
                
                ColumnLayout {
                    anchors.fill: parent
                    spacing: 0
                    
                    // 表头 (固定)
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: SettingsStyle.tableRowHeight
                        color: SettingsStyle.tableHeaderBackground
                        
                        Rectangle {
                            anchors.bottom: parent.bottom
                            width: parent.width
                            height: 1
                            color: SettingsStyle.cardBorder
                        }
                        
                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 10
                            spacing: 10
                            
                            Text { text: "名称"; font.pixelSize: SettingsStyle.labelSize; font.bold: SettingsStyle.tableHeaderBold; color: SettingsStyle.textSecondary; horizontalAlignment: Text.AlignHCenter; Layout.preferredWidth: parent.width * 0.18 }
                            Text { text: "设备ID"; font.pixelSize: SettingsStyle.labelSize; font.bold: SettingsStyle.tableHeaderBold; color: SettingsStyle.textSecondary; horizontalAlignment: Text.AlignHCenter; Layout.preferredWidth: parent.width * 0.10 }
                            Text { text: "接近开关"; font.pixelSize: SettingsStyle.labelSize; font.bold: SettingsStyle.tableHeaderBold; color: SettingsStyle.textSecondary; horizontalAlignment: Text.AlignHCenter; Layout.preferredWidth: parent.width * 0.12 }
                            Text { text: "距离传感器"; font.pixelSize: SettingsStyle.labelSize; font.bold: SettingsStyle.tableHeaderBold; color: SettingsStyle.textSecondary; horizontalAlignment: Text.AlignHCenter; Layout.preferredWidth: parent.width * 0.12 }
                            Text { text: "位移传感器"; font.pixelSize: SettingsStyle.labelSize; font.bold: SettingsStyle.tableHeaderBold; color: SettingsStyle.textSecondary; horizontalAlignment: Text.AlignHCenter; Layout.preferredWidth: parent.width * 0.12 }
                            Text { text: "最大位置"; font.pixelSize: SettingsStyle.labelSize; font.bold: SettingsStyle.tableHeaderBold; color: SettingsStyle.textSecondary; horizontalAlignment: Text.AlignHCenter; Layout.preferredWidth: parent.width * 0.18 }
                            Text { text: "最小位置"; font.pixelSize: SettingsStyle.labelSize; font.bold: SettingsStyle.tableHeaderBold; color: SettingsStyle.textSecondary; horizontalAlignment: Text.AlignHCenter; Layout.fillWidth: true }
                        }
                    }
                    
                    // 数据区域 (可滚动)
                    ListView {
                        id: cylinderListView
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        model: deviceConfigViewModel ? deviceConfigViewModel.cylinderConfigs : []
                        boundsBehavior: Flickable.StopAtBounds
                        
                        ScrollBar.vertical: ScrollBar {
                            policy: ScrollBar.AsNeeded
                        }
                        
                        delegate: Rectangle {
                            id: cylinderRow
                            width: cylinderListView.width
                            height: cylinderCard.calculatedRowHeight  // 使用计算的行高 (Requirements: 2.2, 2.4)
                            
                            // 捕获当前行的索引，避免闭包问题
                            property int rowIndex: index
                            property var rowData: modelData
                            
                            color: {
                                if (index === root.selectedCylinderIndex) return SettingsStyle.tableSelectedRowBackground
                                return index % 2 === 0 ? SettingsStyle.tableRowBackground : SettingsStyle.tableAlternateRowBackground
                            }
                            
                            Rectangle {
                                anchors.bottom: parent.bottom
                                width: parent.width
                                height: 1
                                color: SettingsStyle.cardBorder
                            }
                            
                            MouseArea {
                                anchors.fill: parent
                                onClicked: root.selectedCylinderIndex = cylinderRow.rowIndex
                            }
                            
                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 10
                                anchors.rightMargin: 10
                                spacing: 12
                                
                                // 统一输入控件高度
                                property int inputHeight: 36
                                
                                // 名称 (Requirements: 5.6 - 显示 name 字段)
                                TextField {
                                    Layout.preferredWidth: parent.width * 0.18
                                    Layout.preferredHeight: parent.inputHeight
                                    text: cylinderRow.rowData.name || cylinderRow.rowData.id || ""
                                    font.pixelSize: 12
                                    font.bold: true
                                    selectByMouse: true
                                    background: Rectangle {
                                        color: SettingsStyle.inputBackground
                                        border.color: parent.activeFocus ? SettingsStyle.primaryColor : SettingsStyle.inputBorder
                                        border.width: parent.activeFocus ? 2 : 1
                                        radius: SettingsStyle.inputRadius
                                    }
                                    onTextChanged: {
                                        if (!root.isInitialized) return
                                        var currentName = cylinderRow.rowData.name || cylinderRow.rowData.id || ""
                                        if (text !== currentName && deviceConfigViewModel) {
                                            var config = deviceConfigViewModel.getCylinderConfig(cylinderRow.rowIndex + 1)
                                            config.name = text
                                            deviceConfigViewModel.setCylinderConfig(cylinderRow.rowIndex + 1, config)
                                            root.markAsChanged()
                                        }
                                    }
                                }
                                
                                // 设备ID (Requirements: 5.6)
                                StyledSpinBox {
                                    Layout.preferredWidth: parent.width * 0.10
                                    Layout.preferredHeight: parent.inputHeight
                                    from: 1; to: 255
                                    value: cylinderRow.rowData.device_id || 1
                                    compact: false
                                    onValueChanged: {
                                        if (root.isInitialized && value !== cylinderRow.rowData.device_id && deviceConfigViewModel) {
                                            var config = deviceConfigViewModel.getCylinderConfig(cylinderRow.rowIndex + 1)
                                            config.device_id = value
                                            deviceConfigViewModel.setCylinderConfig(cylinderRow.rowIndex + 1, config)
                                            root.markAsChanged()
                                        }
                                    }
                                }
                                
                                // 接近开关 (has_proximity_sensor)
                                Item {
                                    Layout.preferredWidth: parent.width * 0.12
                                    Layout.preferredHeight: parent.inputHeight
                                    
                                    Switch {
                                        anchors.centerIn: parent
                                        checked: cylinderRow.rowData.has_proximity_sensor || false
                                        onCheckedChanged: {
                                            if (root.isInitialized && checked !== cylinderRow.rowData.has_proximity_sensor && deviceConfigViewModel) {
                                                var config = deviceConfigViewModel.getCylinderConfig(cylinderRow.rowIndex + 1)
                                                config.has_proximity_sensor = checked
                                                deviceConfigViewModel.setCylinderConfig(cylinderRow.rowIndex + 1, config)
                                                root.markAsChanged()
                                            }
                                        }
                                    }
                                }
                                
                                // 距离传感器 (has_distance_sensor)
                                Item {
                                    Layout.preferredWidth: parent.width * 0.12
                                    Layout.preferredHeight: parent.inputHeight
                                    
                                    Switch {
                                        anchors.centerIn: parent
                                        checked: cylinderRow.rowData.has_distance_sensor || false
                                        onCheckedChanged: {
                                            if (root.isInitialized && checked !== cylinderRow.rowData.has_distance_sensor && deviceConfigViewModel) {
                                                var config = deviceConfigViewModel.getCylinderConfig(cylinderRow.rowIndex + 1)
                                                config.has_distance_sensor = checked
                                                deviceConfigViewModel.setCylinderConfig(cylinderRow.rowIndex + 1, config)
                                                root.markAsChanged()
                                            }
                                        }
                                    }
                                }
                                
                                // 位移传感器 (has_position_sensor)
                                Item {
                                    Layout.preferredWidth: parent.width * 0.12
                                    Layout.preferredHeight: parent.inputHeight
                                    
                                    Switch {
                                        anchors.centerIn: parent
                                        checked: cylinderRow.rowData.has_position_sensor || false
                                        onCheckedChanged: {
                                            if (root.isInitialized && checked !== cylinderRow.rowData.has_position_sensor && deviceConfigViewModel) {
                                                var config = deviceConfigViewModel.getCylinderConfig(cylinderRow.rowIndex + 1)
                                                config.has_position_sensor = checked
                                                deviceConfigViewModel.setCylinderConfig(cylinderRow.rowIndex + 1, config)
                                                root.markAsChanged()
                                            }
                                        }
                                    }
                                }
                                
                                // 最大位置 (Requirements: 5.6)
                                StyledSpinBox {
                                    Layout.preferredWidth: parent.width * 0.18
                                    Layout.preferredHeight: parent.inputHeight
                                    from: 0; to: 10000
                                    value: Math.round(cylinderRow.rowData.max_position || 150)
                                    compact: false
                                    suffix: "mm"
                                    onValueChanged: {
                                        if (root.isInitialized && Math.abs(value - (cylinderRow.rowData.max_position || 150)) > 0.1 && deviceConfigViewModel) {
                                            var config = deviceConfigViewModel.getCylinderConfig(cylinderRow.rowIndex + 1)
                                            config.max_position = value
                                            deviceConfigViewModel.setCylinderConfig(cylinderRow.rowIndex + 1, config)
                                            root.markAsChanged()
                                        }
                                    }
                                }
                                
                                // 最小位置 (Requirements: 5.6)
                                StyledSpinBox {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: parent.inputHeight
                                    from: 0; to: 10000
                                    value: Math.round(cylinderRow.rowData.min_position || 0)
                                    compact: false
                                    suffix: "mm"
                                    onValueChanged: {
                                        if (root.isInitialized && Math.abs(value - (cylinderRow.rowData.min_position || 0)) > 0.1 && deviceConfigViewModel) {
                                            var config = deviceConfigViewModel.getCylinderConfig(cylinderRow.rowIndex + 1)
                                            config.min_position = value
                                            deviceConfigViewModel.setCylinderConfig(cylinderRow.rowIndex + 1, config)
                                            root.markAsChanged()
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
        
        // ========== 底部操作按钮行 (50px 高度) ==========
        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: SettingsStyle.footerHeight
            spacing: SettingsStyle.cardSpacing
            
            // 恢复默认按钮 (33%)
            ActionButton {
                Layout.fillWidth: true
                Layout.preferredHeight: 40
                text: "↩ 恢复默认"
                buttonIcon: ""
                buttonType: "secondary"
                fillWidth: true
                onClicked: resetToDefault()
            }
            
            // 应用按钮 (33%)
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
            
            // 保存按钮 (33%)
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
