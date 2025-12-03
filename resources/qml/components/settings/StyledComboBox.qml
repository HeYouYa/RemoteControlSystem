import QtQuick 2.12
import QtQuick.Controls 2.12
import "../../styles"

/**
 * @brief 美化的 ComboBox 组件
 * 
 * 带有圆角边框、悬停效果和自定义下拉样式
 */
ComboBox {
    id: control
    
    // ==================== 自定义属性 ====================
    
    /** 主题色 */
    property color accentColor: SettingsStyle.primaryColor
    
    /** 是否紧凑模式 */
    property bool compact: false
    
    // ==================== 默认属性 ====================
    
    implicitWidth: compact ? 80 : 100
    implicitHeight: compact ? 26 : 32
    font.pixelSize: compact ? 12 : 16
    
    // ==================== 内容项 ====================
    
    contentItem: Text {
        leftPadding: 10
        rightPadding: control.indicator.width + 8
        text: control.displayText
        font: control.font
        color: control.enabled ? SettingsStyle.textInput : SettingsStyle.disabledColor
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
    
    // ==================== 下拉指示器 ====================
    
    indicator: Item {
        x: control.width - width - 6
        y: (control.height - height) / 2
        width: 16
        height: 16
        
        // 下拉箭头
        Canvas {
            anchors.fill: parent
            onPaint: {
                var ctx = getContext("2d")
                ctx.reset()
                ctx.strokeStyle = control.enabled ? SettingsStyle.textSecondary : SettingsStyle.disabledColor
                ctx.lineWidth = 2
                ctx.lineCap = "round"
                ctx.lineJoin = "round"
                ctx.beginPath()
                ctx.moveTo(4, 6)
                ctx.lineTo(8, 10)
                ctx.lineTo(12, 6)
                ctx.stroke()
            }
        }
    }
    
    // ==================== 背景 ====================
    
    background: Rectangle {
        implicitWidth: control.implicitWidth
        implicitHeight: control.implicitHeight
        color: control.enabled ? SettingsStyle.inputBackground : SettingsStyle.tableAlternateRowBackground
        border.color: control.pressed ? accentColor 
                    : control.hovered ? SettingsStyle.primaryColor
                    : SettingsStyle.inputBorder
        border.width: control.pressed ? 2 : 1
        radius: SettingsStyle.inputRadius
    }
    
    // ==================== 下拉弹出框 ====================
    
    popup: Popup {
        y: control.height + 2
        width: control.width
        implicitHeight: contentItem.implicitHeight + 4
        padding: 2
        
        contentItem: ListView {
            clip: true
            implicitHeight: contentHeight
            model: control.popup.visible ? control.delegateModel : null
            currentIndex: control.highlightedIndex
            boundsBehavior: Flickable.StopAtBounds
            
            ScrollIndicator.vertical: ScrollIndicator { }
        }
        
        background: Rectangle {
            // 阴影层
            Rectangle {
                anchors.fill: parent
                anchors.margins: -3
                color: "#30000000"
                radius: SettingsStyle.inputRadius + 3
                z: -1
            }
            
            // 主背景 - 完全不透明的白色
            color: "#ffffff"
            border.color: SettingsStyle.inputBorder
            border.width: 1
            radius: SettingsStyle.inputRadius
        }
    }
    
    // ==================== 下拉项 ====================
    
    delegate: ItemDelegate {
        width: control.width - 4
        height: control.compact ? 28 : 32
        
        contentItem: Text {
            text: modelData
            color: highlighted ? SettingsStyle.textWhite : SettingsStyle.textInput
            font: control.font
            elide: Text.ElideRight
            verticalAlignment: Text.AlignVCenter
            leftPadding: 8
        }
        
        background: Rectangle {
            // 完全不透明的背景
            color: highlighted ? accentColor : "#ffffff"
            radius: SettingsStyle.inputRadius - 1
        }
        
        highlighted: control.highlightedIndex === index
    }
}
