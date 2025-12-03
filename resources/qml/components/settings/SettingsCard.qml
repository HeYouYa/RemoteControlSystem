import QtQuick 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12
import "../../styles"

/**
 * @brief 设置卡片组件
 * 
 * 用于设置界面中分组显示相关设置项的容器组件
 * 包含标题、图标和内容槽位
 * 
 * Requirements: 5.1, 7.1, 7.2, 7.3, 7.4
 */
Rectangle {
    id: root
    
    // ==================== 属性 ====================
    
    /** 卡片标题 */
    property string title: ""
    
    /** 卡片图标（emoji或文字） */
    property string icon: ""
    
    /** 是否显示标题栏 */
    property bool showHeader: true
    
    /** 标题栏高度 */
    property int headerHeight: SettingsStyle.cardHeaderHeight
    
    /** 内容区域的默认组件 */
    default property alias content: contentContainer.data
    
    /** 标题栏右侧额外内容 */
    property alias headerActions: headerActionsContainer.data
    
    /** 是否填满可用高度 */
    property bool fillHeight: false
    
    // ==================== 样式属性 (使用 SettingsStyle 统一规范) ====================
    
    /** 卡片背景色 */
    property color cardBackground: SettingsStyle.cardBackground
    
    /** 卡片边框色 */
    property color cardBorder: SettingsStyle.cardBorder
    
    /** 标题文字颜色 */
    property color titleColor: SettingsStyle.textPrimary
    
    /** 图标颜色 */
    property color iconColor: SettingsStyle.primaryColor
    
    /** 内边距 */
    property int cardPadding: SettingsStyle.cardPadding
    
    /** 圆角半径 */
    property int cardRadius: SettingsStyle.cardRadius
    
    // ==================== 布局属性 ====================
    
    Layout.fillWidth: true
    Layout.fillHeight: fillHeight
    
    implicitHeight: showHeader ? (headerHeight + contentContainer.implicitHeight + cardPadding * 2) : (contentContainer.implicitHeight + cardPadding * 2)
    
    // ==================== 外观 ====================
    
    color: cardBackground
    radius: cardRadius
    border.color: cardBorder
    border.width: 1
    
    // ==================== 内部布局 ====================
    
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: cardPadding
        spacing: SettingsStyle.elementSpacing
        
        // 标题栏
        RowLayout {
            id: headerRow
            Layout.fillWidth: true
            Layout.preferredHeight: headerHeight
            visible: showHeader && (title !== "" || icon !== "")
            spacing: SettingsStyle.elementSpacing
            
            // 图标
            Text {
                visible: icon !== ""
                text: icon
                font.pixelSize: SettingsStyle.iconSize
                color: iconColor
            }
            
            // 标题
            Text {
                Layout.fillWidth: true
                text: title
                font.pixelSize: SettingsStyle.cardTitleSize
                font.bold: SettingsStyle.cardTitleBold
                color: titleColor
                elide: Text.ElideRight
            }
            
            // 标题栏右侧操作区
            Row {
                id: headerActionsContainer
                spacing: SettingsStyle.elementSpacing
            }
        }
        
        // 内容区域
        Item {
            id: contentContainer
            Layout.fillWidth: true
            Layout.fillHeight: fillHeight
            Layout.preferredHeight: fillHeight ? -1 : implicitHeight
            
            implicitHeight: {
                var maxHeight = 0
                for (var i = 0; i < children.length; i++) {
                    if (children[i].implicitHeight > maxHeight) {
                        maxHeight = children[i].implicitHeight
                    }
                }
                return maxHeight
            }
        }
    }
}
