import QtQuick 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12
import "../../styles"

/**
 * @brief 手柄按钮映射表格组件
 * 
 * 可复用的手柄按钮映射配置表格
 * 支持配置按钮到电机/油缸的映射关系
 */
Rectangle {
    id: root
    
    // ==================== 属性 ====================
    
    /** 手柄索引 (0=左手柄, 1=右手柄) */
    property int joystickIndex: 0
    
    /** 表格标题 */
    property string title: joystickIndex === 0 ? "🎮 左手柄按钮映射" : "🎮 右手柄按钮映射"
    
    /** 标题栏颜色 - 统一使用蓝色系 */
    property color titleColor: SettingsStyle.primaryColor
    
    /** 按钮映射数据模型 */
    property var mappingsModel: []
    
    /** ViewModel 引用 */
    property var viewModel: null
    
    /** 是否已完成初始化（防止初始化时触发更新） */
    property bool initialized: false
    
    // ==================== 信号 ====================
    
    /** 映射变更信号 */
    signal mappingChanged(int buttonIndex, string field, var value)
    
    // ==================== 生命周期 ====================
    
    Component.onCompleted: {
        Qt.callLater(function() { initialized = true })
    }
    
    // ==================== 样式 ====================
    
    color: "transparent"
    Layout.fillWidth: true
    Layout.fillHeight: true
    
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
    
    function actionToString(idx) {
        var actions = ["forward", "reverse", "stop", "extend", "retract"]
        return actions[idx] || "forward"
    }

    // ==================== 内部布局 ====================
    
    ColumnLayout {
        anchors.fill: parent
        spacing: 0
        
        // 标题栏（带左右边框延伸效果）
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 40
            color: titleColor
            radius: SettingsStyle.tableRadius
            
            // 底部方角遮盖（与下方边框衔接）
            Rectangle {
                anchors.bottom: parent.bottom
                width: parent.width
                height: SettingsStyle.tableRadius
                color: titleColor
            }
            
            // 左边框延伸
            Rectangle {
                anchors.left: parent.left
                anchors.bottom: parent.bottom
                width: 2
                height: SettingsStyle.tableRadius
                color: SettingsStyle.primaryColor
            }
            
            // 右边框延伸
            Rectangle {
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                width: 2
                height: SettingsStyle.tableRadius
                color: SettingsStyle.primaryColor
            }
            
            Text {
                anchors.centerIn: parent
                text: title
                font.pixelSize: 18
                font.bold: true
                color: SettingsStyle.textWhite
            }
        }
        
        // 表头+数据行区域（只有左右下边框）
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.topMargin: 0
            color: "#f0f7ff"  // 统一使用蓝色系背景
            clip: true
            
            // 左边框
            Rectangle {
                anchors.left: parent.left
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                width: 2
                color: titleColor
            }
            
            // 右边框
            Rectangle {
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                width: 2
                color: titleColor
            }
            
            // 下边框
            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 2
                color: titleColor
            }
            
            ColumnLayout {
                anchors.fill: parent
                anchors.leftMargin: 2
                anchors.rightMargin: 2
                anchors.bottomMargin: 2
                spacing: 0
                
                // 表头
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 32
                    color: SettingsStyle.tableHeaderBackground
                    
                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 12
                        anchors.rightMargin: 12
                        spacing: 8
                        
                        Text { 
                            text: "按钮"
                            font.pixelSize: 16
                            font.bold: true
                            color: SettingsStyle.textSecondary
                            horizontalAlignment: Text.AlignHCenter
                            Layout.preferredWidth: 60
                        }
                        Text { 
                            text: "控制对象"
                            font.pixelSize: 16
                            font.bold: true
                            color: SettingsStyle.textSecondary
                            horizontalAlignment: Text.AlignHCenter
                            Layout.fillWidth: true
                            Layout.minimumWidth: 90
                        }
                        Text { 
                            text: "控制轴"
                            font.pixelSize: 16
                            font.bold: true
                            color: SettingsStyle.textSecondary
                            horizontalAlignment: Text.AlignHCenter
                            Layout.preferredWidth: 90
                        }
                        Text { 
                            text: "动作"
                            font.pixelSize: 16
                            font.bold: true
                            color: SettingsStyle.textSecondary
                            horizontalAlignment: Text.AlignHCenter
                            Layout.preferredWidth: 90
                        }
                        Text { 
                            text: "固定值"
                            font.pixelSize: 16
                            font.bold: true
                            color: SettingsStyle.textSecondary
                            horizontalAlignment: Text.AlignHCenter
                            Layout.preferredWidth: 50
                        }
                    }
                }

                // 数据行列表
                Item {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    
                    Column {
                        anchors.fill: parent
                        
                        Repeater {
                            id: mappingRepeater
                            model: mappingsModel
                            
                            delegate: Rectangle {
                                id: rowDelegate
                                width: parent.width
                                height: mappingsModel.length > 0 ? parent.height / mappingsModel.length : 36
                                color: {
                                    // 统一使用蓝色系背景
                                    if (rowMouseArea.containsMouse) {
                                        return "#d4e8ff"
                                    }
                                    if (index % 2 === 0) {
                                        return "#f8fbff"
                                    }
                                    return "#eef5ff"
                                }
                                
                                MouseArea {
                                    id: rowMouseArea
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    propagateComposedEvents: true
                                    onPressed: mouse.accepted = false
                                }
                                
                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 12
                                    anchors.rightMargin: 12
                                    spacing: 8
                                    
                                    // 按钮编号
                                    Item {
                                        Layout.preferredWidth: 56
                                        Layout.fillHeight: true
                                        
                                        Rectangle {
                                            anchors.centerIn: parent
                                            width: 40
                                            height: 40
                                            radius: 20
                                            color: SettingsStyle.primaryColor  // 统一使用蓝色
                                            
                                            Text {
                                                anchors.centerIn: parent
                                                text: modelData.buttonName || ("B" + index)
                                                font.pixelSize: 15
                                                font.bold: true
                                                color: SettingsStyle.textWhite
                                            }
                                        }
                                    }
                                    
                                    // 控制对象
                                    StyledComboBox {
                                        id: targetCombo
                                        Layout.fillWidth: true
                                        Layout.minimumWidth: 90
                                        implicitHeight: 40
                                        Layout.alignment: Qt.AlignVCenter
                                        accentColor: SettingsStyle.primaryColor  // 统一使用蓝色
                                        model: ["无", "电机1", "电机2", "电机3", "电机4", "电机5", "电机6",
                                               "油缸1", "油缸2", "油缸3", "油缸4", "油缸5", "油缸6", "所有"]
                                        currentIndex: findTargetIndex(modelData.targetId)
                                        onActivated: {
                                            if (root.initialized && viewModel) {
                                                viewModel.updateButtonMappingForJoystick(joystickIndex, index, "targetId", targetToId(currentIndex))
                                                root.mappingChanged(index, "targetId", targetToId(currentIndex))
                                            }
                                        }
                                    }
                                    
                                    // 控制轴
                                    StyledComboBox {
                                        id: axisCombo
                                        implicitWidth: 90
                                        implicitHeight: 40
                                        Layout.alignment: Qt.AlignVCenter
                                        accentColor: SettingsStyle.primaryColor  // 统一使用蓝色
                                        model: ["无", "X轴", "Y轴"]
                                        currentIndex: {
                                            var axis = modelData.controlAxis !== undefined ? modelData.controlAxis : -1
                                            if (axis < -1) axis = -1
                                            if (axis > 1) axis = 1
                                            return axis + 1
                                        }
                                        onActivated: {
                                            if (root.initialized && viewModel) {
                                                var axis = currentIndex - 1
                                                viewModel.updateButtonMappingForJoystick(joystickIndex, index, "controlAxis", axis)
                                                root.mappingChanged(index, "controlAxis", axis)
                                            }
                                        }
                                    }

                                    // 执行动作
                                    StyledComboBox {
                                        id: actionCombo
                                        implicitWidth: 90
                                        implicitHeight: 40
                                        Layout.alignment: Qt.AlignVCenter
                                        accentColor: SettingsStyle.primaryColor  // 统一使用蓝色
                                        model: ["正转", "反转", "停止", "伸出", "缩回"]
                                        currentIndex: findActionIndex(modelData.action)
                                        onActivated: {
                                            if (root.initialized && viewModel) {
                                                var action = actionToString(currentIndex)
                                                viewModel.updateButtonMappingForJoystick(joystickIndex, index, "action", action)
                                                root.mappingChanged(index, "action", action)
                                            }
                                        }
                                    }
                                    
                                    // 使用固定值
                                    Item {
                                        Layout.preferredWidth: 50
                                        Layout.fillHeight: true
                                        
                                        Rectangle {
                                            id: checkBoxBg
                                            anchors.centerIn: parent
                                            width: 32
                                            height: 32
                                            radius: 6
                                            color: fixedCheckBox.checked 
                                                   ? SettingsStyle.primaryColor  // 统一使用蓝色
                                                   : SettingsStyle.inputBackground
                                            border.color: fixedCheckBox.checked ? "transparent" : SettingsStyle.inputBorder
                                            border.width: 2
                                            
                                            Text {
                                                anchors.centerIn: parent
                                                text: "✓"
                                                font.pixelSize: 20
                                                font.bold: true
                                                color: SettingsStyle.textWhite
                                                visible: fixedCheckBox.checked
                                            }
                                            
                                            MouseArea {
                                                anchors.fill: parent
                                                cursorShape: Qt.PointingHandCursor
                                                onClicked: {
                                                    fixedCheckBox.checked = !fixedCheckBox.checked
                                                    if (root.initialized && viewModel) {
                                                        viewModel.updateButtonMappingForJoystick(joystickIndex, index, "useFixed", fixedCheckBox.checked)
                                                        root.mappingChanged(index, "useFixed", fixedCheckBox.checked)
                                                    }
                                                }
                                            }
                                        }
                                        
                                        CheckBox {
                                            id: fixedCheckBox
                                            visible: false
                                            checked: modelData.useFixed !== undefined ? modelData.useFixed : true
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
