import QtQuick 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12
import "../../styles"

/**
 * SettingsPage - 参数设置主界面
 * 
 * 重构后的设置界面框架，包含：
 * - 60px 顶部标题栏
 * - 220px 固定宽度左侧导航栏
 * - 自适应内容区
 * 
 * Requirements: 1.1, 1.2, 1.3, 1.4, 1.5, 7.1, 7.2, 7.3, 7.4
 */
Rectangle {
    id: root
    color: SettingsStyle.navigationSelected
    
    // ==================== 信号定义 ====================
    signal backRequested()
    
    // ==================== 属性定义 ====================
    // 当前选中的设置项索引
    property int currentIndex: 0
    
    // 是否有未保存的更改
    property bool hasUnsavedChanges: false
    
    // ==================== 权限控制 ====================
    // 用户角色枚举值: Operator=0, Engineer=1, Developer=2
    // 只有 Engineer(1) 和 Developer(2) 可以访问设置
    property int userRole: rootViewModel ? rootViewModel.currentUserRole : 0
    property bool hasPermission: userRole >= 1  // Engineer=1, Developer=2
    
    // 权限检查 - 组件加载时检查
    Component.onCompleted: {
        console.log("[SettingsPage] 初始化，用户角色:", userRole, "有权限:", hasPermission)
        if (!hasPermission) {
            console.warn("[SettingsPage] 权限不足，Operator 用户尝试访问设置界面")
        }
    }
    
    // ==================== 导航项数据模型 ====================
    // Requirements: 1.5 - 支持通过 ListModel 添加新导航项
    ListModel {
        id: navigationModel
        ListElement { name: "通用设置"; icon: "⚙️" }
        ListElement { name: "手动模式设置"; icon: "🔧" }
        // 可在此添加新的导航项，无需修改其他代码
    }
    
    // ==================== 权限不足提示界面 ====================
    Rectangle {
        id: permissionDeniedOverlay
        anchors.fill: parent
        color: SettingsStyle.navigationSelected
        visible: !root.hasPermission
        z: 100  // 确保在最上层
        
        ColumnLayout {
            anchors.centerIn: parent
            spacing: SettingsStyle.pageMargin + 4
            
            // 警告图标
            Text {
                Layout.alignment: Qt.AlignHCenter
                text: "🚫"
                font.pixelSize: 72
            }
            
            // 标题
            Text {
                Layout.alignment: Qt.AlignHCenter
                text: "权限不足"
                font.pixelSize: 28
                font.bold: true
                color: SettingsStyle.dangerColor
            }
            
            // 说明文字
            Text {
                Layout.alignment: Qt.AlignHCenter
                text: "您没有访问参数设置界面的权限"
                font.pixelSize: 16
                color: SettingsStyle.contentBackground
            }
            
            Text {
                Layout.alignment: Qt.AlignHCenter
                text: "请联系管理员获取 Engineer 或 Developer 权限"
                font.pixelSize: SettingsStyle.navTextSize
                color: SettingsStyle.textMuted
            }
            
            // 返回按钮
            Rectangle {
                Layout.alignment: Qt.AlignHCenter
                Layout.topMargin: SettingsStyle.pageMargin + 4
                width: 120
                height: 44
                color: permissionBackMouseArea.containsMouse ? SettingsStyle.primaryColor : SettingsStyle.primaryHoverColor
                radius: SettingsStyle.cardRadius
                
                MouseArea {
                    id: permissionBackMouseArea
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.backRequested()
                }
                
                Text {
                    anchors.centerIn: parent
                    text: "返回"
                    font.pixelSize: 16
                    font.bold: true
                    color: SettingsStyle.textWhite
                }
            }
        }
    }
    
    // ==================== 主布局 ====================
    // 仅在有权限时显示
    ColumnLayout {
        anchors.fill: parent
        spacing: 0
        visible: root.hasPermission
        
        // ==================== 顶部标题栏 (60px) ====================
        // Requirements: 1.3
        Rectangle {
            id: headerBar
            Layout.fillWidth: true
            Layout.preferredHeight: SettingsStyle.headerHeight
            
            // 渐变背景
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: SettingsStyle.gradientStart }
                GradientStop { position: 1.0; color: SettingsStyle.gradientEnd }
            }
            
            // 底部阴影效果
            Rectangle {
                anchors.bottom: parent.bottom
                anchors.left: parent.left
                anchors.right: parent.right
                height: 3
                gradient: Gradient {
                    GradientStop { position: 0.0; color: "#40000000" }
                    GradientStop { position: 1.0; color: "transparent" }
                }
            }
            
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: SettingsStyle.pageMargin + 8
                anchors.rightMargin: SettingsStyle.pageMargin + 8
                spacing: SettingsStyle.pageMargin

                // 返回/登出按钮 - 美化版
                Rectangle {
                    id: logoutBtn
                    Layout.preferredWidth: 100
                    Layout.preferredHeight: 42
                    radius: 21
                    
                    // 渐变背景
                    gradient: Gradient {
                        orientation: Gradient.Horizontal
                        GradientStop { position: 0.0; color: backMouseArea.containsMouse ? "#ff6b6b" : "#ee5a5a" }
                        GradientStop { position: 1.0; color: backMouseArea.containsMouse ? "#ee5a5a" : "#dc3545" }
                    }
                    
                    // 内阴影效果
                    Rectangle {
                        anchors.fill: parent
                        radius: parent.radius
                        color: "transparent"
                        border.color: "#30ffffff"
                        border.width: 1
                    }
                    
                    MouseArea {
                        id: backMouseArea
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.backRequested()
                    }
                    
                    RowLayout {
                        anchors.centerIn: parent
                        spacing: 6
                        
                        Text {
                            text: userRole === 1 ? "🚪" : "←"
                            font.pixelSize: 18
                            color: SettingsStyle.textWhite
                        }
                        
                        Text {
                            text: userRole === 1 ? "登出" : "返回"
                            font.pixelSize: 16
                            font.bold: true
                            color: SettingsStyle.textWhite
                        }
                    }
                    
                    // 按钮按下效果
                    scale: backMouseArea.pressed ? 0.95 : 1.0
                    Behavior on scale { NumberAnimation { duration: 100 } }
                }
                
                // 标题 - 带图标
                Item {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    
                    Row {
                        anchors.centerIn: parent
                        spacing: 12
                        
                        Text {
                            text: "⚙️"
                            font.pixelSize: 28
                            anchors.verticalCenter: parent.verticalCenter
                        }
                        
                        Text {
                            text: "参数设置"
                            font.pixelSize: SettingsStyle.pageTitleSize
                            font.bold: SettingsStyle.pageTitleBold
                            color: SettingsStyle.textWhite
                            anchors.verticalCenter: parent.verticalCenter
                            
                            // 文字阴影效果
                            layer.enabled: true
                            layer.effect: null
                        }
                    }
                }
                
                // 占位，保持标题居中
                Item {
                    Layout.preferredWidth: 100
                }
            }
        }
        
        // ==================== 内容区域（左侧导航 + 右侧内容）====================
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            // ==================== 左侧导航栏 (220px) ====================
            // Requirements: 1.1
            Rectangle {
                id: navigationPanel
                Layout.preferredWidth: SettingsStyle.navWidth
                Layout.fillHeight: true
                
                // 渐变背景
                gradient: Gradient {
                    GradientStop { position: 0.0; color: SettingsStyle.navGradientStart }
                    GradientStop { position: 1.0; color: SettingsStyle.navGradientEnd }
                }
                
                // 右侧分隔线
                Rectangle {
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    width: 1
                    color: "#30ffffff"
                }
                
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 0
                    spacing: 0
                    
                    // 导航列表
                    ListView {
                        id: navigationList
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.topMargin: 8
                        model: navigationModel
                        currentIndex: root.currentIndex
                        clip: true
                        spacing: 4
                        
                        delegate: Item {
                            width: navigationList.width
                            height: SettingsStyle.navItemHeight
                            
                            Rectangle {
                                id: navItemBg
                                anchors.fill: parent
                                anchors.leftMargin: 8
                                anchors.rightMargin: 8
                                radius: 8
                                
                                // 选中或悬停时的背景
                                color: {
                                    if (index === navigationList.currentIndex) {
                                        return SettingsStyle.navItemHoverGradient
                                    } else if (navMouseArea.containsMouse) {
                                        return "#20ffffff"
                                    }
                                    return "transparent"
                                }
                                
                                // 选中时的边框发光效果
                                border.color: index === navigationList.currentIndex ? SettingsStyle.gradientStart : "transparent"
                                border.width: index === navigationList.currentIndex ? 2 : 0
                                
                                Behavior on color { ColorAnimation { duration: 150 } }
                                Behavior on border.color { ColorAnimation { duration: 150 } }
                            }
                            
                            // 选中指示条 - 渐变色
                            Rectangle {
                                width: 4
                                height: parent.height - 16
                                anchors.left: parent.left
                                anchors.leftMargin: 8
                                anchors.verticalCenter: parent.verticalCenter
                                radius: 2
                                visible: index === navigationList.currentIndex
                                
                                gradient: Gradient {
                                    GradientStop { position: 0.0; color: SettingsStyle.gradientStart }
                                    GradientStop { position: 1.0; color: SettingsStyle.gradientEnd }
                                }
                            }
                            
                            MouseArea {
                                id: navMouseArea
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    // Requirements: 1.4 - 点击导航项切换内容
                                    root.currentIndex = index
                                }
                            }
                            
                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 24
                                anchors.rightMargin: 16
                                spacing: 12
                                
                                // 图标背景圆
                                Rectangle {
                                    width: 36
                                    height: 36
                                    radius: 18
                                    color: index === navigationList.currentIndex ? "#20ffffff" : "#10ffffff"
                                    
                                    Text {
                                        anchors.centerIn: parent
                                        text: model.icon
                                        font.pixelSize: 18
                                    }
                                }
                                
                                Text {
                                    Layout.fillWidth: true
                                    text: model.name
                                    font.pixelSize: SettingsStyle.navTextSize
                                    font.bold: index === navigationList.currentIndex
                                    color: index === navigationList.currentIndex ? SettingsStyle.textWhite : "#b0b0b0"
                                    
                                    Behavior on color { ColorAnimation { duration: 150 } }
                                }
                                
                                // 选中箭头
                                Text {
                                    text: "›"
                                    font.pixelSize: 20
                                    font.bold: true
                                    color: SettingsStyle.gradientStart
                                    visible: index === navigationList.currentIndex
                                    opacity: index === navigationList.currentIndex ? 1 : 0
                                    
                                    Behavior on opacity { NumberAnimation { duration: 150 } }
                                }
                            }
                        }
                    }
                    
                    // 底部版本信息
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 40
                        color: "transparent"
                        
                        Text {
                            anchors.centerIn: parent
                            text: "v2.0.0"
                            font.pixelSize: 12
                            color: "#606060"
                        }
                    }
                }
            }

            // ==================== 右侧内容区 ====================
            // Requirements: 1.2 - 填充剩余水平空间
            Rectangle {
                id: contentArea
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: SettingsStyle.contentBackground
                
                // Requirements: 1.4 - 使用 StackLayout 切换内容面板
                StackLayout {
                    id: contentStack
                    anchors.fill: parent
                    currentIndex: root.currentIndex
                    
                    // 通用设置界面
                    GeneralSettings {
                        id: generalSettings
                    }
                    
                    // 手动模式设置界面
                    ManualSettings {
                        id: manualSettings
                    }
                    
                    // 可在此添加新的设置界面
                    // Requirements: 1.5 - 添加新界面只需在此处添加组件并在 navigationModel 中添加条目
                }
                
                // 绑定未保存更改状态
                Binding {
                    target: root
                    property: "hasUnsavedChanges"
                    value: generalSettings.hasUnsavedChanges || manualSettings.hasUnsavedChanges
                }
            }
        }
    }
}
