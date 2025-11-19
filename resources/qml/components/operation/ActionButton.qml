import QtQuick 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12

/**
 * @brief 动作按钮组件
 * 
 * 用于自动控制面板中的动作控制按钮
 * 支持不同状态的显示和依赖检查
 */
Button {
    id: root
    
    // ==================== 属性 ====================
    
    property int actionNumber: 1
    property string actionName: "动作"
    property bool canExecute: true
    property bool isRunning: false
    property bool isCompleted: false
    
    // ==================== 信号 ====================
    
    signal actionTriggered(int actionNumber)
    
    // ==================== 样式属性 ====================
    
    property color enabledColor: "#3498db"
    property color runningColor: "#f39c12"
    property color completedColor: "#27ae60"
    property color disabledColor: "#bdc3c7"
    
    // ==================== 按钮配置 ====================
    
    text: actionName
    enabled: canExecute && !isRunning
    Layout.preferredHeight: 35
    
    onClicked: {
        if (canExecute && !isRunning) {
            actionTriggered(actionNumber)
        }
    }
    
    // ==================== 背景样式 ====================
    
    background: Rectangle {
        id: buttonBackground
        color: {
            if (isCompleted) return completedColor
            if (isRunning) return runningColor
            if (canExecute) return enabledColor
            return disabledColor
        }
        radius: 4
        opacity: parent.enabled ? 1.0 : 0.7
        
        Behavior on color {
            ColorAnimation { duration: 300 }
        }
        
        // 运行中的动画效果 - 只针对按钮背景
        SequentialAnimation {
            running: isRunning
            loops: Animation.Infinite
            
            PropertyAnimation {
                target: buttonBackground  // 修改：只针对按钮背景本身
                property: "opacity"
                from: 1.0
                to: 0.6
                duration: 800
            }
            PropertyAnimation {
                target: buttonBackground  // 修改：只针对按钮背景本身
                property: "opacity"
                from: 0.6
                to: 1.0
                duration: 800
            }
            
            // 确保动画停止时opacity恢复到正常值
            onRunningChanged: {
                if (!running) {
                    buttonBackground.opacity = parent.enabled ? 1.0 : 0.7
                }
            }
        }
    }
    
    // ==================== 内容样式 ====================
    
    contentItem: RowLayout {
        spacing: 6
        
        // 状态图标
        Text {
            text: {
                if (isCompleted) return "✓"
                if (isRunning) return "⟳"
                if (canExecute) return actionNumber.toString()
                return "✗"
            }
            color: "#ffffff"
            font.pixelSize: 12
            font.bold: true
        }
        
        // 动作名称
        Text {
            Layout.fillWidth: true
            text: root.actionName
            color: "#ffffff"
            font.pixelSize: 10
            font.bold: true
            horizontalAlignment: Text.AlignLeft
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
    }
    
    // ==================== 工具提示 ====================
    
    ToolTip.visible: hovered
    ToolTip.text: {
        if (isCompleted) return "动作" + actionNumber + "已完成"
        if (isRunning) return "动作" + actionNumber + "执行中..."
        if (canExecute) return "点击执行动作" + actionNumber
        return "动作" + actionNumber + "不可执行：前置条件未满足"
    }
}