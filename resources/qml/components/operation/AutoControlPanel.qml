import QtQuick 2.12
import QtQml 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12
import QtGraphicalEffects 1.12

/**
 * @brief 自动控制操作面板
 * 
 * 在自动模式下替换手动模式的参数显示面板
 * 布局：左操作栏 | 中间状态显示 | 右操作栏
 * 
 * 主要特性：
 * - 中间状态显示：6个电机 + 6个油缸的实时状态（3列2行布局）
 * - 左右操作栏：各种自动控制动作
 * - 动作依赖：前一个动作未完成时后续动作不可执行
 * - 状态监控：实时显示设备状态和到位情况
 */
Rectangle {
    id: root
    
    // ==================== 数据源属性 ====================
    
    /**
     * @brief AutoModeViewModel引用
     */
    property var autoModeViewModel: null
    
    /**
     * @brief MotorsViewModel引用（用于状态和控制）
     */
    property var motorsViewModel: null
    
    /**
     * @brief CylindersViewModel引用（用于状态和控制）
     */
    property var cylindersViewModel: null
    
    // 状态更新计数器（用于强制刷新绑定）
    property int motorStateUpdateCounter: 0
    property int cylinderStateUpdateCounter: 0
    
    // 获取电机状态的函数（每次调用都从 ViewModel 获取最新数据）
    function getMotorStateAt(index) {
        if (motorsViewModel && motorsViewModel.motorStates && index < motorsViewModel.motorStates.length) {
            return motorsViewModel.motorStates[index]
        }
        return null
    }
    
    // 获取油缸状态的函数（每次调用都从 ViewModel 获取最新数据）
    function getCylinderStateAt(index) {
        if (cylindersViewModel && cylindersViewModel.cylinderStates && index < cylindersViewModel.cylinderStates.length) {
            return cylindersViewModel.cylinderStates[index]
        }
        return null
    }
    
    // 监听 ViewModel 状态变化
    Connections {
        target: motorsViewModel
        enabled: motorsViewModel !== null
        function onMotorStatesChanged() {
            motorStateUpdateCounter++
        }
        function onMotorStateChanged(motorId) {
            motorStateUpdateCounter++
        }
    }
    
    Connections {
        target: cylindersViewModel
        enabled: cylindersViewModel !== null
        function onCylinderStatesChanged() {
            cylinderStateUpdateCounter++
        }
        function onCylinderStateChanged(cylinderId) {
            cylinderStateUpdateCounter++
        }
    }
    
    // 组件加载完成时初始化
    Component.onCompleted: {
        // 触发初始刷新
        motorStateUpdateCounter++
        cylinderStateUpdateCounter++
    }
    
    // ==================== 自动动作状态属性 ====================
    
    /**
     * @brief 动作执行状态
     */
    property int currentActionStep: 0  // 当前执行的动作步骤 (0-未开始, 1-动作1, 2-动作2, ...)
    property bool action1Completed: false  // 动作1完成状态
    property bool action2Completed: false  // 动作2完成状态
    property bool action3Completed: false  // 动作3完成状态
    property bool action4Completed: false  // 动作4完成状态
    property bool action5Completed: false  // 动作5完成状态
    property bool action6Completed: false  // 动作6完成状态
    
    /**
     * @brief 动作执行中状态
     */
    property bool action1Running: false
    property bool action2Running: false
    property bool action3Running: false
    property bool action4Running: false
    property bool action5Running: false
    property bool action6Running: false
    
    /**
     * @brief 油缸运行状态（独立于动作状态）
     */
    property bool cylinder1Running: false
    property bool cylinder2Running: false
    property bool cylinder3Running: false
    property bool cylinder4Running: false
    property bool cylinder5Running: false
    property bool cylinder6Running: false
    
    /**
     * @brief 系统状态
     */
    property bool systemReady: true
    property bool emergencyStop: false
    
    // ==================== 样式属性 ====================
    
    property color backgroundColor: "#f8f9fa"
    property color borderColor: "#4a90e2"
    property color activeColor: "#27ae60"
    property color inactiveColor: "#95a5a6"
    property color warningColor: "#f39c12"
    property color dangerColor: "#e74c3c"
    property color completedColor: "#2ecc71"
    property color runningColor: "#3498db"
    
    // 应用样式
    color: backgroundColor
    border.color: borderColor
    border.width: 1
    radius: 6
    
    // ==================== 动作依赖检查函数 ====================
    
    /**
     * @brief 检查动作是否可以执行
     */
    function canExecuteAction(actionNumber) {
        if (!systemReady || emergencyStop) return false
        
        switch (actionNumber) {
        case 1:
            return true  // 第一个动作总是可以执行
        case 2:
            return action1Completed
        case 3:
            return action1Completed && action2Completed
        case 4:
            return action1Completed && action2Completed && action3Completed
        case 5:
            return action1Completed && action2Completed && action3Completed && action4Completed
        case 6:
            return action1Completed && action2Completed && action3Completed && action4Completed && action5Completed
        default:
            return false
        }
    }
    
    /**
     * @brief 执行指定动作
     */
    function executeAction(actionNumber) {
        if (!canExecuteAction(actionNumber)) {
            console.log("动作" + actionNumber + "不能执行：前置条件未满足")
            return
        }
        
        currentActionStep = actionNumber
        
        // 设置对应的运行状态
        switch (actionNumber) {
        case 1:
            action1Running = true
            cylinder1Running = true  // 初始化动作：油缸1运动
            console.log("开始执行动作1")
            // 模拟动作执行
            action1Timer.start()
            break
        case 2:
            action2Running = true
            cylinder2Running = true  // 定位动作：油缸2运动
            console.log("开始执行动作2")
            action2Timer.start()
            break
        case 3:
            action3Running = true
            cylinder3Running = true  // 抓取动作：油缸3运动
            console.log("开始执行动作3")
            action3Timer.start()
            break
        case 4:
            action4Running = true
            cylinder1Running = true  // 移动动作：油缸1,2运动
            cylinder2Running = true
            console.log("开始执行动作4")
            action4Timer.start()
            break
        case 5:
            action5Running = true
            cylinder3Running = true  // 放置动作：油缸3运动
            console.log("开始执行动作5")
            action5Timer.start()
            break
        case 6:
            action6Running = true
            cylinder1Running = true  // 复位动作：所有油缸运动
            cylinder2Running = true
            cylinder3Running = true
            console.log("开始执行动作6")
            action6Timer.start()
            break
        }
    }
    
    /**
     * @brief 重置所有动作状态
     */
    function resetAllActions() {
        currentActionStep = 0
        action1Completed = false
        action2Completed = false
        action3Completed = false
        action4Completed = false
        action5Completed = false
        action6Completed = false
        
        action1Running = false
        action2Running = false
        action3Running = false
        action4Running = false
        action5Running = false
        action6Running = false
        
        // 重置所有油缸运行状态
        cylinder1Running = false
        cylinder2Running = false
        cylinder3Running = false
        cylinder4Running = false
        cylinder5Running = false
        cylinder6Running = false
        
        console.log("重置所有动作状态")
    }
    
    // ==================== 模拟动作执行定时器 ====================
    
    Timer {
        id: action1Timer
        interval: 3000  // 3秒模拟执行时间
        onTriggered: {
            action1Running = false
            action1Completed = true
            cylinder1Running = false  // 停止油缸1运动
            currentActionStep = 0  // 重置当前步骤
            console.log("动作1执行完成")
        }
    }
    
    Timer {
        id: action2Timer
        interval: 2500
        onTriggered: {
            action2Running = false
            action2Completed = true
            cylinder2Running = false  // 停止油缸2运动
            currentActionStep = 0  // 重置当前步骤
            console.log("动作2执行完成")
        }
    }
    
    Timer {
        id: action3Timer
        interval: 4000
        onTriggered: {
            action3Running = false
            action3Completed = true
            cylinder3Running = false  // 停止油缸3运动
            currentActionStep = 0  // 重置当前步骤
            console.log("动作3执行完成")
        }
    }
    
    Timer {
        id: action4Timer
        interval: 3500
        onTriggered: {
            action4Running = false
            action4Completed = true
            cylinder1Running = false  // 停止油缸1,2运动
            cylinder2Running = false
            currentActionStep = 0  // 重置当前步骤
            console.log("动作4执行完成")
        }
    }
    
    Timer {
        id: action5Timer
        interval: 2000
        onTriggered: {
            action5Running = false
            action5Completed = true
            cylinder3Running = false  // 停止油缸3运动
            currentActionStep = 0  // 重置当前步骤
            console.log("动作5执行完成")
        }
    }
    
    Timer {
        id: action6Timer
        interval: 3000
        onTriggered: {
            action6Running = false
            action6Completed = true
            cylinder1Running = false  // 停止所有油缸运动
            cylinder2Running = false
            cylinder3Running = false
            currentActionStep = 0  // 重置当前步骤
            console.log("动作6执行完成")
        }
    }
    
    // ==================== 辅助函数 ====================
    
    function getCompletedActionsCount() {
        var count = 0
        if (action1Completed) count++
        if (action2Completed) count++
        if (action3Completed) count++
        if (action4Completed) count++
        if (action5Completed) count++
        if (action6Completed) count++
        return count
    }
    
    function getCurrentStepText() {
        switch (currentActionStep) {
        case 0:
            return "待机中"
        case 1:
            return action1Running ? "初始化" : (action1Completed ? "待机中" : "初始化")
        case 2:
            return action2Running ? "定位" : (action2Completed ? "待机中" : "定位")
        case 3:
            return action3Running ? "抓取" : (action3Completed ? "待机中" : "抓取")
        case 4:
            return action4Running ? "移动" : (action4Completed ? "待机中" : "移动")
        case 5:
            return action5Running ? "放置" : (action5Completed ? "待机中" : "放置")
        case 6:
            return action6Running ? "复位" : (action6Completed ? "待机中" : "复位")
        default:
            return "待机中"
        }
    }
    
    function getProgressText() {
        return "进度: " + getCompletedActionsCount() + "/6"
    }
    
    function getProgressValue() {
        return getCompletedActionsCount() / 6.0
    }
    
    // ==================== 主布局 ====================
    
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 6
        spacing: 8
        
        // ==================== 标题栏 ====================
        
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 30
            radius: 4
            color: "#3498db"
            
            RowLayout {
                anchors.fill: parent
                anchors.margins: 6
                spacing: 8
                
                Text {
                    text: "🤖"
                    font.pixelSize: 16
                    color: "#ffffff"
                }
                
                Text {
                    Layout.fillWidth: true
                    text: "自动控制操作面板"
                    color: "#ffffff"
                    font.pixelSize: 14
                    font.bold: true
                }
                
                // 系统状态指示
                Rectangle {
                    width: 12
                    height: 12
                    radius: 6
                    color: {
                        if (emergencyStop) return dangerColor
                        if (!systemReady) return warningColor
                        if (currentActionStep > 0) return runningColor
                        return activeColor
                    }
                    border.width: 1
                    border.color: "#ffffff"
                    
                    Behavior on color {
                        ColorAnimation { duration: 300 }
                    }
                }
                
                Text {
                    text: {
                        if (emergencyStop) return "急停"
                        if (!systemReady) return "未就绪"
                        if (currentActionStep > 0) return "执行中"
                        return "就绪"
                    }
                    color: "#ffffff"
                    font.pixelSize: 11
                    font.bold: true
                }
            }
        }
        
        // ==================== 主控制区域 ====================
        
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 8
            
            // ========== 左操作栏 ==========
            Rectangle {
                Layout.preferredWidth: 120
                Layout.fillHeight: true
                color: "#ffffff"
                border.color: "#dee2e6"
                border.width: 1
                radius: 6
                
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 6
                    spacing: 6
                    
                    Text {
                        Layout.fillWidth: true
                        text: "动作控制"
                        font.pixelSize: 13
                        font.bold: true
                        color: "#2c3e50"
                        horizontalAlignment: Text.AlignHCenter
                    }
                    
                    Rectangle {
                        Layout.fillWidth: true
                        height: 1
                        color: "#dee2e6"
                    }
                    
                    // 动作1-3
                    ActionButton {
                        Layout.fillWidth: true
                        actionNumber: 1
                        actionName: "初始化"
                        canExecute: canExecuteAction(1)
                        isRunning: action1Running
                        isCompleted: action1Completed
                        onActionTriggered: executeAction(1)
                    }
                    
                    ActionButton {
                        Layout.fillWidth: true
                        actionNumber: 2
                        actionName: "定位"
                        canExecute: canExecuteAction(2)
                        isRunning: action2Running
                        isCompleted: action2Completed
                        onActionTriggered: executeAction(2)
                    }
                    
                    ActionButton {
                        Layout.fillWidth: true
                        actionNumber: 3
                        actionName: "抓取"
                        canExecute: canExecuteAction(3)
                        isRunning: action3Running
                        isCompleted: action3Completed
                        onActionTriggered: executeAction(3)
                    }
                    
                    Item { Layout.fillHeight: true }
                    
                    // 系统控制
                    Button {
                        Layout.fillWidth: true
                        text: "重置"
                        enabled: currentActionStep === 0
                        
                        onClicked: resetAllActions()
                        
                        background: Rectangle {
                            color: parent.enabled ? "#95a5a6" : "#bdc3c7"
                            radius: 4
                        }
                        
                        contentItem: Text {
                            text: parent.text
                            color: "#ffffff"
                            font.pixelSize: 11
                            font.bold: true
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                    }
                }
            }
            
            // ========== 中间状态显示区域 ==========
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: "#ffffff"
                border.color: "#3498db"
                border.width: 2
                radius: 6
                
                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 8
                    spacing: 8
                    
                    // 左侧：电机状态区域（3列2行）
                    GridLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        columns: 3  // 3列布局
                        rows: 2     // 2行布局
                        rowSpacing: 4
                        columnSpacing: 4
                        
                        Repeater {
                            model: 6
                            
                            DeviceStatusItem {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                Layout.minimumHeight: 50
                                deviceType: "motor"
                                deviceId: "motor" + (index + 1)
                                deviceName: "电机" + (index + 1)
                                
                                // 使用函数调用获取电机状态，依赖 motorStateUpdateCounter 触发刷新
                                property var motorState: {
                                    // 依赖 motorStateUpdateCounter 强制重新计算
                                    var _ = motorStateUpdateCounter
                                    return getMotorStateAt(index)
                                }
                                
                                // 连接和状态
                                isConnected: motorState ? motorState.isConnected : false
                                isRunning: motorState ? motorState.isRunning : false
                                hasError: motorState ? (motorState.errorCode !== 0) : false
                                isIdle: motorState ? (!motorState.isRunning && motorState.errorCode === 0) : true
                                
                                // 电机数据（从状态对象获取真实数据）
                                position: motorState ? motorState.position : 0.0
                                speed: motorState ? motorState.speed : 0.0
                                torque: motorState ? motorState.torque : 0.0
                                voltage: motorState ? motorState.voltage : 0.0
                            }
                        }
                    }
                    
                    // 分隔线
                    Rectangle {
                        Layout.preferredWidth: 1
                        Layout.fillHeight: true
                        color: "#dee2e6"
                    }
                    
                    // 右侧：油缸状态区域（3列2行）
                    GridLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        columns: 3  // 3列布局
                        rows: 2     // 2行布局
                        rowSpacing: 4
                        columnSpacing: 4
                        
                        Repeater {
                            model: 6
                            
                            DeviceStatusItem {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                Layout.minimumHeight: 50
                                deviceType: "cylinder"
                                deviceId: "cylinder" + (index + 1)
                                deviceName: "油缸" + (index + 1)
                                
                                // 使用函数调用获取油缸状态，依赖 cylinderStateUpdateCounter 触发刷新
                                property var cylinderState: {
                                    // 依赖 cylinderStateUpdateCounter 强制重新计算
                                    var _ = cylinderStateUpdateCounter
                                    return getCylinderStateAt(index)
                                }
                                
                                // 连接和状态
                                isConnected: cylinderState ? cylinderState.isConnected : false
                                
                                // 运行状态判断：基于stateText
                                isRunning: {
                                    if (cylinderState) {
                                        var state = cylinderState.stateText || ""
                                        return state === "伸出中" || state === "缩回中"
                                    }
                                    // 如果没有状态数据，使用本地运行状态
                                    switch (index) {
                                    case 0: return cylinder1Running
                                    case 1: return cylinder2Running
                                    case 2: return cylinder3Running
                                    case 3: return cylinder4Running
                                    case 4: return cylinder5Running
                                    case 5: return cylinder6Running
                                    default: return false
                                    }
                                }
                                
                                hasError: cylinderState ? (cylinderState.errorCode !== 0) : false
                                isIdle: !isRunning && !hasError
                                
                                // 油缸数据（只有位置数据，前3个有传感器）
                                position: {
                                    if (cylinderState && cylinderState.hasSensor) {
                                        return cylinderState.position || 0.0
                                    }
                                    return 0.0  // 没有传感器的油缸位置为0
                                }
                            }
                        }
                    }
                }
            }
            
            // ========== 右操作栏 ==========
            Rectangle {
                Layout.preferredWidth: 120
                Layout.fillHeight: true
                color: "#ffffff"
                border.color: "#dee2e6"
                border.width: 1
                radius: 6
                
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 6
                    spacing: 6
                    
                    Text {
                        Layout.fillWidth: true
                        text: "动作控制"
                        font.pixelSize: 13
                        font.bold: true
                        color: "#2c3e50"
                        horizontalAlignment: Text.AlignHCenter
                    }
                    
                    Rectangle {
                        Layout.fillWidth: true
                        height: 1
                        color: "#dee2e6"
                    }
                    
                    // 动作4-6
                    ActionButton {
                        Layout.fillWidth: true
                        actionNumber: 4
                        actionName: "移动"
                        canExecute: canExecuteAction(4)
                        isRunning: action4Running
                        isCompleted: action4Completed
                        onActionTriggered: executeAction(4)
                    }
                    
                    ActionButton {
                        Layout.fillWidth: true
                        actionNumber: 5
                        actionName: "放置"
                        canExecute: canExecuteAction(5)
                        isRunning: action5Running
                        isCompleted: action5Completed
                        onActionTriggered: executeAction(5)
                    }
                    
                    ActionButton {
                        Layout.fillWidth: true
                        actionNumber: 6
                        actionName: "复位"
                        canExecute: canExecuteAction(6)
                        isRunning: action6Running
                        isCompleted: action6Completed
                        onActionTriggered: executeAction(6)
                    }
                    
                    Item { Layout.fillHeight: true }
                    
                    // 急停按钮
                    Button {
                        Layout.fillWidth: true
                        text: "急停"
                        
                        onClicked: {
                            emergencyStop = !emergencyStop
                            if (emergencyStop) {
                                // 停止所有正在执行的动作
                                action1Timer.stop()
                                action2Timer.stop()
                                action3Timer.stop()
                                action4Timer.stop()
                                action5Timer.stop()
                                action6Timer.stop()
                                
                                action1Running = false
                                action2Running = false
                                action3Running = false
                                action4Running = false
                                action5Running = false
                                action6Running = false
                                
                                // 停止所有油缸运行
                                cylinder1Running = false
                                cylinder2Running = false
                                cylinder3Running = false
                                cylinder4Running = false
                                cylinder5Running = false
                                cylinder6Running = false
                                
                                console.log("系统急停")
                            } else {
                                console.log("解除急停")
                            }
                        }
                        
                        background: Rectangle {
                            color: emergencyStop ? "#27ae60" : "#e74c3c"
                            radius: 4
                        }
                        
                        contentItem: Text {
                            text: emergencyStop ? "解除" : parent.text
                            color: "#ffffff"
                            font.pixelSize: 11
                            font.bold: true
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                    }
                }
            }
        }
    }
}