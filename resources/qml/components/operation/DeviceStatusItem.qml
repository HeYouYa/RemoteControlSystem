import QtQuick 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12

/**
 * @brief 设备状态项组件（自动模式专用）
 * 
 * 从V1移植的设备状态显示组件，适用于自动模式下的设备监控
 * 支持传统模式（左右布局）和触控模式（上下布局）
 * 状态通过背景颜色和图标颜色来区分
 */
Rectangle {
    id: root
    
    // ==================== 属性 ====================
    
    property string deviceType: "motor"  // "motor" 或 "cylinder"
    property string deviceId: "device1"
    property string deviceName: "设备1"
    property bool isConnected: false
    property bool isRunning: false
    property bool hasError: false
    property bool isIdle: true
    
    // 电机数据属性
    property real position: 0.0        // 位置
    property real speed: 0.0           // 速度
    property real torque: 0.0          // 力矩
    property real voltage: 0.0         // 电压
    
    // 油缸数据属性
    property real pressure: 0.0        // 压力
    property real flow: 0.0           // 流量
    property real temperature: 0.0     // 温度
    
    // 油缸传感器数据属性（基于配置文件判断）
    property bool hasProximitySensor: false      // 是否有接近开关（配置 has_proximity_sensor）
    property bool hasDistanceSensor: false       // 是否有距离传感器（配置 has_distance_sensor）
    property bool hasPositionSensor: false       // 是否有位移传感器（配置 has_position_sensor）
    property bool proximityTriggered: false      // 接近开关状态
    property int distanceValue: 0                // 距离传感器值
    property int positionAdc: 0                  // 位移传感器ADC值
    
    // ==================== 状态颜色定义 ====================
    
    property color idleColor: "#95a5a6"        // 待机：灰色
    property color runningColor: "#3498db"     // 运行中：蓝色
    property color errorColor: "#e74c3c"       // 报错：红色
    property color disconnectedColor: "#bdc3c7" // 未连接：浅灰色
    property color connectedColor: "#27ae60"   // 已连接：绿色
    
    // ==================== 计算当前状态颜色 ====================
    
    property color currentStatusColor: {
        if (!isConnected) return disconnectedColor
        if (hasError) return errorColor
        if (isRunning) return runningColor
        return connectedColor  // 已连接但空闲时显示绿色
    }
    
    // ==================== 字体大小 ====================
    
    property int titleFontSize: 14
    property int labelFontSize: 10
    property int valueFontSize: 12
    property int iconSize: 20
    
    // ==================== 组件样式 ====================
    
    color: "#ffffff"
    border.color: currentStatusColor
    border.width: 2
    radius: 6
    
    Behavior on border.color {
        ColorAnimation { duration: 300 }
    }
    
    // ==================== 主布局 ====================
    
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 6
        spacing: 4
        
        // ==================== 上层：图标和设备名 ====================
        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 24
            spacing: 8
            
            // 设备状态图标
            Rectangle {
                id: statusIcon
                Layout.preferredWidth: iconSize
                Layout.preferredHeight: iconSize
                radius: iconSize / 2
                color: currentStatusColor
                
                Behavior on color {
                    ColorAnimation { duration: 300 }
                }
                
                // 运行中的闪烁动画 - 只针对状态图标
                SequentialAnimation {
                    running: isRunning && isConnected
                    loops: Animation.Infinite
                    
                    PropertyAnimation {
                        target: statusIcon  // 修改：只针对状态图标本身
                        property: "opacity"
                        from: 1.0
                        to: 0.4
                        duration: 800
                    }
                    PropertyAnimation {
                        target: statusIcon  // 修改：只针对状态图标本身
                        property: "opacity"
                        from: 0.4
                        to: 1.0
                        duration: 800
                    }
                    
                    // 确保动画停止时opacity恢复到1.0
                    onRunningChanged: {
                        if (!running) {
                            statusIcon.opacity = 1.0
                        }
                    }
                }
                
                // 设备类型和状态图标
                Text {
                    anchors.centerIn: parent
                    text: {
                        if (!isConnected) return "✗"
                        if (hasError) return "!"
                        if (isRunning) return "▶"
                        return deviceType === "motor" ? "M" : "C"
                    }
                    color: "#ffffff"
                    font.pixelSize: 10
                    font.bold: true
                }
            }
            
            // 设备名称
            Text {
                Layout.fillWidth: true
                text: deviceName
                color: "#2c3e50"
                font.pixelSize: titleFontSize
                font.bold: true
                elide: Text.ElideRight
                verticalAlignment: Text.AlignVCenter
            }
        }
        
        // ==================== 下层：数据显示区域 ====================
        // 电机：2x2网格显示4个参数（位置、速度、力矩、电压）
        // 油缸：2x2网格显示3个传感器（接近、距离、位移）+ 预留
        
        GridLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            columns: 2
            rows: 2
            columnSpacing: 4
            rowSpacing: 2
            
            // ========== 电机数据项1：速度（蓝色）==========
            Rectangle {
                visible: deviceType === "motor"
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: root.isConnected ? "#e8f4fd" : "#f8f9fa"
                border.color: root.isConnected ? "#3498db" : "#dee2e6"
                border.width: 1
                radius: 3
                opacity: root.isConnected ? 1.0 : 0.5
                
                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 3
                    spacing: 2
                    
                    Text {
                        text: "速度"
                        color: root.isConnected ? "#3498db" : "#7f8c8d"
                        font.pixelSize: labelFontSize
                        font.bold: true
                        Layout.preferredWidth: 28
                    }
                    
                    Text {
                        Layout.fillWidth: true
                        text: root.isConnected ? (Math.abs(speed) < 0.1 ? "0" : speed.toFixed(0)) + " rpm" : "(无)"
                        color: root.isConnected ? "#2c3e50" : "#bdc3c7"
                        font.pixelSize: valueFontSize
                        font.bold: true
                        horizontalAlignment: Text.AlignRight
                        elide: Text.ElideRight
                        rightPadding: 4
                    }
                }
            }
            
            // ========== 油缸数据项1：接近开关（蓝色，与电机速度统一）==========
            Rectangle {
                visible: deviceType === "cylinder"
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: root.isConnected ? "#e8f4fd" : "#f8f9fa"
                border.color: root.isConnected ? "#3498db" : "#dee2e6"
                border.width: 1
                radius: 3
                opacity: root.isConnected ? 1.0 : 0.5
                
                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 3
                    spacing: 2
                    
                    Text {
                        text: "接近"
                        color: root.isConnected ? "#3498db" : "#7f8c8d"
                        font.pixelSize: labelFontSize
                        font.bold: true
                    }
                    
                    Item { Layout.fillWidth: true }
                    
                    Text {
                        text: {
                            if (!hasProximitySensor) return "无"
                            if (!root.isConnected) return "(无)"
                            return proximityTriggered ? "是" : "否"
                        }
                        color: {
                            if (!root.isConnected) return "#bdc3c7"
                            if (!hasProximitySensor) return "#bdc3c7"
                            return proximityTriggered ? "#28a745" : "#2c3e50"
                        }
                        font.pixelSize: valueFontSize
                        font.bold: true
                    }
                }
            }
            
            // ========== 电机数据项2：位置（黄色）==========
            Rectangle {
                visible: deviceType === "motor"
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: root.isConnected ? "#fff3cd" : "#f8f9fa"
                border.color: root.isConnected ? "#ffc107" : "#dee2e6"
                border.width: 1
                radius: 3
                opacity: root.isConnected ? 1.0 : 0.5
                
                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 3
                    spacing: 2
                    
                    Text {
                        text: "位置"
                        color: root.isConnected ? "#f39c12" : "#7f8c8d"
                        font.pixelSize: labelFontSize
                        font.bold: true
                        Layout.preferredWidth: 28
                    }
                    
                    Text {
                        Layout.fillWidth: true
                        text: root.isConnected ? (Math.abs(position) < 0.1 ? "0.0" : position.toFixed(1)) + "°" : "(无)"
                        color: root.isConnected ? "#2c3e50" : "#bdc3c7"
                        font.pixelSize: valueFontSize
                        font.bold: true
                        horizontalAlignment: Text.AlignRight
                        elide: Text.ElideRight
                        rightPadding: 4
                    }
                }
            }
            
            // ========== 油缸数据项2：距离传感器（黄色，与电机位置统一）==========
            Rectangle {
                visible: deviceType === "cylinder"
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: root.isConnected ? "#fff3cd" : "#f8f9fa"
                border.color: root.isConnected ? "#ffc107" : "#dee2e6"
                border.width: 1
                radius: 3
                opacity: root.isConnected ? 1.0 : 0.5
                
                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 3
                    spacing: 2
                    
                    Text {
                        text: "距离"
                        color: root.isConnected ? "#f39c12" : "#7f8c8d"
                        font.pixelSize: labelFontSize
                        font.bold: true
                    }
                    
                    Item { Layout.fillWidth: true }
                    
                    Text {
                        text: {
                            if (!hasDistanceSensor) return "无"
                            if (!root.isConnected) return "(无)"
                            return distanceValue.toString()
                        }
                        color: {
                            if (!root.isConnected) return "#bdc3c7"
                            if (!hasDistanceSensor) return "#bdc3c7"
                            return "#2c3e50"
                        }
                        font.pixelSize: valueFontSize
                        font.bold: true
                    }
                }
            }
            
            // ========== 电机数据项3：力矩（绿色）==========
            Rectangle {
                visible: deviceType === "motor"
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: root.isConnected ? "#d4edda" : "#f8f9fa"
                border.color: root.isConnected ? "#28a745" : "#dee2e6"
                border.width: 1
                radius: 3
                opacity: root.isConnected ? 1.0 : 0.5
                
                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 3
                    spacing: 2
                    
                    Text {
                        text: "力矩"
                        color: root.isConnected ? "#28a745" : "#7f8c8d"
                        font.pixelSize: labelFontSize
                        font.bold: true
                        Layout.preferredWidth: 28
                    }
                    
                    Text {
                        Layout.fillWidth: true
                        text: root.isConnected ? torque.toFixed(1) + " Nm" : "(无)"
                        color: root.isConnected ? "#2c3e50" : "#bdc3c7"
                        font.pixelSize: valueFontSize
                        font.bold: true
                        horizontalAlignment: Text.AlignRight
                        elide: Text.ElideRight
                        rightPadding: 4
                    }
                }
            }
            
            // ========== 油缸数据项3：位移传感器ADC（绿色，与电机力矩统一）==========
            Rectangle {
                visible: deviceType === "cylinder"
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: root.isConnected ? "#d4edda" : "#f8f9fa"
                border.color: root.isConnected ? "#28a745" : "#dee2e6"
                border.width: 1
                radius: 3
                opacity: root.isConnected ? 1.0 : 0.5
                
                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 3
                    spacing: 2
                    
                    Text {
                        text: "位移"
                        color: root.isConnected ? "#28a745" : "#7f8c8d"
                        font.pixelSize: labelFontSize
                        font.bold: true
                    }
                    
                    Item { Layout.fillWidth: true }
                    
                    Text {
                        text: {
                            if (!hasPositionSensor) return "无"
                            if (!root.isConnected) return "(无)"
                            return positionAdc.toString()
                        }
                        color: {
                            if (!root.isConnected) return "#bdc3c7"
                            if (!hasPositionSensor) return "#bdc3c7"
                            return "#2c3e50"
                        }
                        font.pixelSize: valueFontSize
                        font.bold: true
                    }
                }
            }
            
            // ========== 电机数据项4：电压（红色）==========
            Rectangle {
                visible: deviceType === "motor"
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: root.isConnected ? "#f8d7da" : "#f8f9fa"
                border.color: root.isConnected ? "#dc3545" : "#dee2e6"
                border.width: 1
                radius: 3
                opacity: root.isConnected ? 1.0 : 0.5
                
                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 3
                    spacing: 2
                    
                    Text {
                        text: "电压"
                        color: root.isConnected ? "#dc3545" : "#7f8c8d"
                        font.pixelSize: labelFontSize
                        font.bold: true
                        Layout.preferredWidth: 28
                    }
                    
                    Text {
                        Layout.fillWidth: true
                        text: root.isConnected ? voltage.toFixed(1) + " V" : "(无)"
                        color: root.isConnected ? "#2c3e50" : "#bdc3c7"
                        font.pixelSize: valueFontSize
                        font.bold: true
                        horizontalAlignment: Text.AlignRight
                        elide: Text.ElideRight
                        rightPadding: 4
                    }
                }
            }
            
            // ========== 油缸数据项4：预留（红色，与电机电压统一）==========
            Rectangle {
                visible: deviceType === "cylinder"
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: root.isConnected ? "#f8d7da" : "#f8f9fa"
                border.color: root.isConnected ? "#dc3545" : "#dee2e6"
                border.width: 1
                radius: 3
                opacity: root.isConnected ? 1.0 : 0.5
                
                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 3
                    spacing: 2
                    
                    Text {
                        text: "预留"
                        color: root.isConnected ? "#dc3545" : "#7f8c8d"
                        font.pixelSize: labelFontSize
                        font.bold: true
                    }
                    
                    Item { Layout.fillWidth: true }
                    
                    Text {
                        text: root.isConnected ? "--" : "(无)"
                        color: "#bdc3c7"
                        font.pixelSize: valueFontSize
                        font.bold: true
                    }
                }
            }
        }
    }
    
    // ==================== 工具提示 ====================
    
    MouseArea {
        anchors.fill: parent
        hoverEnabled: true
        
        ToolTip.visible: containsMouse
        ToolTip.text: {
            var status = []
            status.push("设备: " + deviceName + " (" + deviceId + ")")
            status.push("类型: " + (deviceType === "motor" ? "电机" : "油缸"))
            status.push("连接: " + (isConnected ? "已连接" : "未连接"))
            
            if (isConnected) {
                if (hasError) {
                    status.push("状态: 报错")
                } else if (isRunning) {
                    status.push("状态: 运行中")
                } else {
                    status.push("状态: 待机")
                }
                
                if (deviceType === "motor") {
                    status.push("位置: " + position.toFixed(2) + " °")
                    status.push("速度: " + speed.toFixed(0) + " rpm")
                    status.push("力矩: " + torque.toFixed(2) + " Nm")
                    status.push("电压: " + voltage.toFixed(1) + " V")
                } else {
                    // 油缸传感器数据（基于配置）
                    if (hasProximitySensor) {
                        status.push("接近开关: " + (proximityTriggered ? "触发" : "未触发"))
                    }
                    if (hasDistanceSensor) {
                        status.push("距离传感器: " + distanceValue)
                    }
                    if (hasPositionSensor) {
                        status.push("位移ADC: " + positionAdc)
                    }
                    if (!hasProximitySensor && !hasDistanceSensor && !hasPositionSensor) {
                        status.push("无传感器反馈")
                    }
                }
            }
            
            return status.join("\n")
        }
    }
}