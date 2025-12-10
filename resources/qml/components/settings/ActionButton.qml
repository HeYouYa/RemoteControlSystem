import QtQuick 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12
import "../../styles"

/**
 * @brief 操作按钮组件
 * 
 * 用于设置界面中的操作按钮，支持多种样式类型
 * 支持 primary、success、danger、secondary 类型
 */
Button {
    id: root
    
    // ==================== 属性 ====================
    
    /** 按钮类型: "primary", "success", "danger", "secondary" */
    property string buttonType: "primary"
    
    /** 按钮图标（emoji或文字） */
    property string buttonIcon: ""
    
    /** 是否填满宽度 */
    property bool fillWidth: false
    
    /** 是否处于加载状态 */
    property bool loading: false
    
    /** 是否高亮显示（用于未保存状态等） */
    property bool isHighlighted: false
    
    // ==================== 样式属性 (使用 SettingsStyle 统一规范) ====================
    
    /** 主色 - 蓝色 */
    property color primaryColor: SettingsStyle.primaryColor
    property color primaryHoverColor: SettingsStyle.primaryHoverColor
    
    /** 成功色 - 绿色 */
    property color successColor: SettingsStyle.successColor
    property color successHoverColor: SettingsStyle.successHoverColor
    
    /** 危险色 - 红色 */
    property color dangerColor: SettingsStyle.dangerColor
    property color dangerHoverColor: SettingsStyle.dangerHoverColor
    
    /** 次要色 - 灰色 */
    property color secondaryColor: SettingsStyle.secondaryColor
    property color secondaryHoverColor: SettingsStyle.secondaryHoverColor
    
    /** 禁用色 */
    property color disabledColor: SettingsStyle.disabledColor
    
    /** 文字颜色 */
    property color textColor: SettingsStyle.textWhite
    
    /** 按钮高度 */
    property int buttonHeight: SettingsStyle.buttonHeight
    
    /** 按钮圆角 */
    property int buttonRadius: SettingsStyle.buttonRadius
    
    // ==================== 布局属性 ====================
    
    Layout.fillWidth: fillWidth
    Layout.preferredHeight: buttonHeight
    implicitHeight: buttonHeight
    implicitWidth: 50  // 统一的基础宽度，确保 fillWidth 时平分空间
    
    enabled: !loading
    
    // ==================== 内部属性 ====================
    
    readonly property color currentColor: {
        if (!enabled) return disabledColor
        
        var baseColor
        var hoverColor
        
        switch (buttonType) {
            case "success":
                baseColor = successColor
                hoverColor = successHoverColor
                break
            case "danger":
                baseColor = dangerColor
                hoverColor = dangerHoverColor
                break
            case "secondary":
                baseColor = secondaryColor
                hoverColor = secondaryHoverColor
                break
            case "primary":
            default:
                baseColor = primaryColor
                hoverColor = primaryHoverColor
                break
        }
        
        // 高亮状态使用更亮的颜色
        if (isHighlighted && buttonType === "secondary") {
            baseColor = successColor
            hoverColor = successHoverColor
        }
        
        return hovered ? hoverColor : baseColor
    }
    
    // ==================== 背景样式 ====================
    
    background: Rectangle {
        id: buttonBackground
        color: currentColor
        radius: buttonRadius
        
        Behavior on color {
            ColorAnimation { duration: 150 }
        }
    }
    
    // ==================== 内容样式 ====================
    
    contentItem: RowLayout {
        spacing: 6
        
        // 加载动画
        Item {
            visible: loading
            Layout.preferredWidth: 16
            Layout.preferredHeight: 16
            Layout.alignment: Qt.AlignVCenter
            
            Rectangle {
                id: loadingIndicator
                anchors.centerIn: parent
                width: 14
                height: 14
                radius: 7
                color: "transparent"
                border.color: textColor
                border.width: 2
                
                Rectangle {
                    width: 4
                    height: 4
                    radius: 2
                    color: textColor
                    anchors.top: parent.top
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.topMargin: 1
                }
                
                RotationAnimation on rotation {
                    running: loading
                    from: 0
                    to: 360
                    duration: 1000
                    loops: Animation.Infinite
                }
            }
        }
        
        // 图标
        Text {
            visible: buttonIcon !== "" && !loading
            text: buttonIcon
            font.pixelSize: SettingsStyle.cardTitleSize
            color: textColor
            Layout.alignment: Qt.AlignVCenter
        }
        
        // 文字
        Text {
            Layout.fillWidth: true
            text: root.text
            font.pixelSize: SettingsStyle.buttonTextSize
            font.bold: SettingsStyle.buttonTextBold
            color: enabled ? textColor : "#999999"  // 禁用时使用灰色文字，确保可见
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
    }
    
    // ==================== 工具提示 ====================
    
    ToolTip.visible: hovered && ToolTip.text !== ""
    ToolTip.delay: 500
}
