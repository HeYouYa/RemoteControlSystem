import QtQuick 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12
import "../../styles"

/**
 * @brief 美化的 SpinBox 组件
 * 
 * 带有圆角边框、悬停效果和自定义按钮样式的数值输入框
 */
SpinBox {
    id: control
    
    // ==================== 自定义属性 ====================
    
    /** 主题色（用于聚焦边框） */
    property color accentColor: SettingsStyle.primaryColor
    
    /** 是否显示单位后缀 */
    property string suffix: ""
    
    /** 是否紧凑模式 */
    property bool compact: false
    
    // ==================== 默认属性 ====================
    
    implicitWidth: compact ? 80 : 120
    implicitHeight: compact ? 26 : 32
    font.pixelSize: compact ? 12 : 14
    editable: false  // 禁用输入，只能通过按钮修改
    
    // ==================== 内容项 ====================
    
    contentItem: Text {
        z: 2
        text: control.textFromValue(control.value, control.locale) + (suffix ? " " + suffix : "")
        font.pixelSize: control.font.pixelSize
        font.bold: true
        color: control.enabled ? SettingsStyle.textInput : SettingsStyle.disabledColor
        horizontalAlignment: Qt.AlignHCenter
        verticalAlignment: Qt.AlignVCenter
    }
    
    // ==================== 上按钮 ====================
    
    up.indicator: Rectangle {
        x: control.mirrored ? 0 : parent.width - width
        height: parent.height
        width: compact ? 22 : 26
        color: control.up.pressed ? SettingsStyle.primaryHoverColor 
             : control.up.hovered ? SettingsStyle.tableHoverRowBackground 
             : "transparent"
        radius: SettingsStyle.inputRadius
        
        // 左侧分隔线
        Rectangle {
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            width: 1
            height: parent.height * 0.6
            color: SettingsStyle.cardBorder
        }
        
        Text {
            anchors.centerIn: parent
            text: "+"
            font.pixelSize: compact ? 14 : 16
            font.bold: true
            color: control.up.pressed ? SettingsStyle.textWhite 
                 : control.enabled ? SettingsStyle.textSecondary 
                 : SettingsStyle.disabledColor
        }
    }
    
    // ==================== 下按钮 ====================
    
    down.indicator: Rectangle {
        x: control.mirrored ? parent.width - width : 0
        height: parent.height
        width: compact ? 22 : 26
        color: control.down.pressed ? SettingsStyle.primaryHoverColor 
             : control.down.hovered ? SettingsStyle.tableHoverRowBackground 
             : "transparent"
        radius: SettingsStyle.inputRadius
        
        // 右侧分隔线
        Rectangle {
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            width: 1
            height: parent.height * 0.6
            color: SettingsStyle.cardBorder
        }
        
        Text {
            anchors.centerIn: parent
            text: "−"
            font.pixelSize: compact ? 14 : 16
            font.bold: true
            color: control.down.pressed ? SettingsStyle.textWhite 
                 : control.enabled ? SettingsStyle.textSecondary 
                 : SettingsStyle.disabledColor
        }
    }
    
    // ==================== 背景 ====================
    
    background: Rectangle {
        implicitWidth: control.implicitWidth
        implicitHeight: control.implicitHeight
        color: control.enabled ? SettingsStyle.inputBackground : SettingsStyle.tableAlternateRowBackground
        border.color: control.activeFocus ? accentColor 
                    : bgMouseArea.containsMouse ? SettingsStyle.primaryColor
                    : SettingsStyle.inputBorder
        border.width: control.activeFocus ? 2 : 1
        radius: SettingsStyle.inputRadius
        
        // 悬停检测
        MouseArea {
            id: bgMouseArea
            anchors.fill: parent
            hoverEnabled: true
            acceptedButtons: Qt.NoButton
        }
        
        // 内发光效果（聚焦时）
        Rectangle {
            anchors.fill: parent
            anchors.margins: 1
            radius: SettingsStyle.inputRadius - 1
            color: "transparent"
            border.color: accentColor
            border.width: control.activeFocus ? 1 : 0
            opacity: 0.3
        }
    }
}
