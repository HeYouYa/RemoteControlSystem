import QtQuick 2.15
import QtQuick.Controls 2.15
import QtGraphicalEffects 1.15

/**
 * 手柄按钮组件（V1风格，适配V2架构）
 * 圆形手柄界面，包含7个按钮
 */
Item {
    id: gamepadButton
    width: 200
    height: 200
    
    // 属性定义
    property var buttonStates: [false, false, false, false, false, false, false]
    property int activeButton: -1
    property color defaultColor: "#B22222"
    property color activeColor: "#54FF9F"
    property color hoverColor: "#FFA500"
    property int updateTrigger: 0  // 用于强制更新UI
    
    // 与JoystickViewModel集成
    property var joystickViewModel: null
    property bool useRealJoystick: false
    property int joystickId: -1
    
    // 调试信息 - 增强版
    Component.onCompleted: {
        console.log("========================================")
        console.log("[GamepadButton] 组件初始化完成")
        console.log("[GamepadButton] joystickId =", joystickId)
        console.log("[GamepadButton] useRealJoystick =", useRealJoystick)
        console.log("[GamepadButton] joystickViewModel =", joystickViewModel)
        console.log("[GamepadButton] Connections.enabled =", connectionsToViewModel.enabled)
        console.log("========================================")
    }
    
    onJoystickIdChanged: {
        console.log("[GamepadButton] ⚠️ joystickId变化: 旧值 → 新值 =", joystickId)
    }
    
    onJoystickViewModelChanged: {
        console.log("[GamepadButton] ⚠️ joystickViewModel变化:", joystickViewModel)
    }
    
    // 信号定义
    signal buttonPressed(int buttonIndex)
    signal buttonReleased(int buttonIndex)
    
    // 大圆背景
    Rectangle {
        id: mainCircle
        anchors.centerIn: parent
        width: Math.min(parent.width, parent.height)
        height: width
        radius: width / 2
        color: "#2a2a2a"
        border.color: "#666666"
        border.width: 2
        
        // 7个小圆的配置
        property var buttonConfigs: [
            { x: 0.777, y: 0.66, radius: 0.13, name: "1", realId: 0 },
            { x: 0.777, y: 0.34, radius: 0.13, name: "2", realId: 1 },
            { x: 0.223, y: 0.34, radius: 0.13, name: "3", realId: 2 },
            { x: 0.223, y: 0.66, radius: 0.13, name: "4", realId: 3 },
            { x: 0.5, y: 0.18, radius: 0.13, name: "5", realId: 4 },
            { x: 0.5, y: 0.5, radius: 0.13, name: "6", realId: 5 },
            { x: 0.5, y: 0.82, radius: 0.13, name: "7", realId: 6 }
        ]
        
        // 创建7个小圆按钮
        Repeater {
            model: 7
            
            Rectangle {
                id: buttonCircle
                property int buttonIndex: mainCircle.buttonConfigs[index].realId
                property bool isPressed: {
                    if (useRealJoystick && joystickViewModel) {
                        // V2使用信号方式，检查buttonStates数组
                        return buttonStates[buttonIndex] || false
                    } else {
                        return buttonStates[buttonIndex] || false
                    }
                }
                property bool isHovered: mouseArea.containsMouse
                
                x: mainCircle.width * mainCircle.buttonConfigs[index].x - width / 2
                y: mainCircle.height * mainCircle.buttonConfigs[index].y - height / 2
                width: mainCircle.width * mainCircle.buttonConfigs[index].radius * 2
                height: width
                radius: width / 2
                
                color: {
                    if (isPressed) return activeColor
                    if (isHovered) return hoverColor
                    return defaultColor
                }
                
                border.color: "#888888"
                border.width: 1
                
                // 添加阴影效果
                layer.enabled: true
                layer.effect: DropShadow {
                    horizontalOffset: 2
                    verticalOffset: 2
                    radius: 4.0
                    samples: 9
                    color: "#40000000"
                }
                
                // 鼠标区域
                MouseArea {
                    id: mouseArea
                    anchors.fill: parent
                    hoverEnabled: true
                    enabled: true
                    
                    onPressed: {
                        // 鼠标点击时更新状态并发送信号
                        var newStates = buttonStates.slice()
                        newStates[buttonIndex] = true
                        buttonStates = newStates
                        activeButton = buttonIndex
                        updateTrigger++
                        gamepadButton.buttonPressed(buttonIndex)
                    }
                    
                    onReleased: {
                        // 鼠标释放时更新状态并发送信号
                        var newStates = buttonStates.slice()
                        newStates[buttonIndex] = false
                        buttonStates = newStates
                        if (activeButton === buttonIndex) {
                            activeButton = -1
                        }
                        updateTrigger++
                        gamepadButton.buttonReleased(buttonIndex)
                    }
                }
                
                // 按键标签
                Text {
                    anchors.centerIn: parent
                    text: mainCircle.buttonConfigs[index].name
                    color: "#000000"
                    font.pixelSize: Math.max(10, parent.width * 0.35)
                    font.bold: isPressed
                }
                
                // 动画效果
                Behavior on color {
                    ColorAnimation { duration: 150 }
                }
                
                Behavior on scale {
                    NumberAnimation { duration: 100 }
                }
                
                // 按下时的缩放效果
                scale: isPressed ? 0.9 : 1.0
            }
        }
    }
    
    // 监听真实手柄按键事件
    Connections {
        id: connectionsToViewModel
        target: joystickViewModel
        enabled: joystickViewModel !== null && joystickId >= 0
        
        // 添加调试信息
        Component.onCompleted: {
            console.log("[GamepadButton.Connections] 初始化")
            console.log("[GamepadButton.Connections] target =", target)
            console.log("[GamepadButton.Connections] enabled =", enabled)
        }
        
        function onButtonPressed(jsId, button) {
            console.log("[GamepadButton.Connections] 🔥 收到buttonPressed信号: jsId=" + jsId + ", button=" + button + ", 我的joystickId=" + joystickId)
            if (jsId !== joystickId) {
                console.log("[GamepadButton.Connections] ❌ joystickId不匹配，忽略")
                return
            }
            if (button >= 0 && button < 7) {
                console.log("[GamepadButton.Connections] ✅ 更新按钮状态: button=" + button)
                var newStates = buttonStates.slice()
                newStates[button] = true
                buttonStates = newStates
                activeButton = button
                updateTrigger++
                // 发出信号通知OperationView
                gamepadButton.buttonPressed(button)
            }
        }
        
        function onButtonReleased(jsId, button) {
            console.log("[GamepadButton.Connections] 🔥 收到buttonReleased信号: jsId=" + jsId + ", button=" + button)
            if (jsId !== joystickId) return
            if (button >= 0 && button < 7) {
                console.log("[GamepadButton.Connections] ✅ 释放按钮状态: button=" + button)
                var newStates = buttonStates.slice()
                newStates[button] = false
                buttonStates = newStates
                if (activeButton === button) activeButton = -1
                updateTrigger++
                // 发出信号通知OperationView
                gamepadButton.buttonReleased(button)
            }
        }
    }
    
    // 公共方法
    function pressButton(buttonIndex) {
        if (buttonIndex >= 0 && buttonIndex < 7) {
            if (!useRealJoystick) {
                var newStates = buttonStates.slice()
                newStates[buttonIndex] = true
                buttonStates = newStates
                activeButton = buttonIndex
                updateTrigger++
                buttonPressed(buttonIndex)
            }
        }
    }
    
    function releaseButton(buttonIndex) {
        if (buttonIndex >= 0 && buttonIndex < 7) {
            if (!useRealJoystick) {
                var newStates = buttonStates.slice()
                newStates[buttonIndex] = false
                buttonStates = newStates
                if (activeButton === buttonIndex) {
                    activeButton = -1
                }
                updateTrigger++
                buttonReleased(buttonIndex)
            }
        }
    }
    
    function resetAllButtons() {
        buttonStates = [false, false, false, false, false, false, false]
        activeButton = -1
        updateTrigger++
    }
    
    // 绑定到JoystickViewModel
    function bindToJoystickViewModel(viewModel) {
        console.log("[GamepadButton] bindToJoystickViewModel被调用, viewModel =", viewModel)
        joystickViewModel = viewModel
        useRealJoystick = (viewModel !== null)
        console.log("[GamepadButton] 绑定完成, joystickViewModel =", joystickViewModel, ", useRealJoystick =", useRealJoystick)
    }
    
}
