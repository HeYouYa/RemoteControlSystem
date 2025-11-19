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
        // 油缸：只显示位置和状态（状态通过图标和边框颜色显示）
        
        GridLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            columns: deviceType === "motor" ? 2 : 1  // 电机2列，油缸1列
            rows: deviceType === "motor" ? 2 : 1     // 电机2行，油缸1行
            columnSpacing: 4
            rowSpacing: 2
            
            // 数据项1：位置（电机和油缸都显示）
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: "#f8f9fa"
                border.color: "#dee2e6"
                border.width: 1
                radius: 3
                opacity: root.isConnected ? 1.0 : 0.5
                
                // 左右布局
                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 3
                    spacing: 2
                    
                    Text {
                        text: "位置"
                        color: root.isConnected ? "#2c3e50" : "#7f8c8d"
                        font.pixelSize: labelFontSize
                        font.bold: true
                        Layout.preferredWidth: parent.width * 0.4
                    }
                    
                    Text {
                        Layout.fillWidth: true
                        text: {
                            // 对于接近0的小数值（绝对值小于0.1），显示为"0.0"
                            var pos = position
                            if (Math.abs(pos) < 0.1) {
                                return deviceType === "motor" ? "0.0°" : "0.0mm"
                            }
                            return deviceType === "motor" ? pos.toFixed(1) + "°" : pos.toFixed(1) + "mm"
                        }
                        color: root.isConnected ? "#007bff" : "#bdc3c7"
                        font.pixelSize: valueFontSize
                        font.bold: true
                        horizontalAlignment: Text.AlignRight
                        verticalAlignment: Text.AlignVCenter
                        elide: Text.ElideRight
                        rightPadding: 6
                    }
                }
            }
            
            // 数据项2：速度（仅电机显示）
            Rectangle {
                visible: deviceType === "motor"
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: "#f8f9fa"
                border.color: "#dee2e6"
                border.width: 1
                radius: 3
                opacity: root.isConnected ? 1.0 : 0.5
                
                // 左右布局
                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 3
                    spacing: 2
                    
                    Text {
                        text: "速度"
                        color: root.isConnected ? "#2c3e50" : "#7f8c8d"
                        font.pixelSize: labelFontSize
                        font.bold: true
                        Layout.preferredWidth: parent.width * 0.4
                    }
                    
                    Text {
                        Layout.fillWidth: true
                        text: {
                            var spd = speed
                            if (Math.abs(spd) < 0.1) {
                                return "0 rpm"
                            }
                            return spd.toFixed(0) + " rpm"
                        }
                        color: root.isConnected ? "#28a745" : "#bdc3c7"
                        font.pixelSize: valueFontSize
                        font.bold: true
                        horizontalAlignment: Text.AlignRight
                        verticalAlignment: Text.AlignVCenter
                        elide: Text.ElideRight
                        rightPadding: 6
                    }
                }
            }
            
            // 数据项3：力矩（仅电机显示）
            Rectangle {
                visible: deviceType === "motor"
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: "#f8f9fa"
                border.color: "#dee2e6"
                border.width: 1
                radius: 3
                opacity: root.isConnected ? 1.0 : 0.5
                
                // 左右布局
                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 3
                    spacing: 2
                    
                    Text {
                        text: "力矩"
                        color: root.isConnected ? "#2c3e50" : "#7f8c8d"
                        font.pixelSize: labelFontSize
                        font.bold: true
                        Layout.preferredWidth: parent.width * 0.4
                    }
                    
                    Text {
                        Layout.fillWidth: true
                        text: torque.toFixed(1) + " Nm"
                        color: root.isConnected ? "#fd7e14" : "#bdc3c7"
                        font.pixelSize: valueFontSize
                        font.bold: true
                        horizontalAlignment: Text.AlignRight
                        verticalAlignment: Text.AlignVCenter
                        elide: Text.ElideRight
                        rightPadding: 6
                    }
                }
            }
            
            // 数据项4：电压（仅电机显示）
            Rectangle {
                visible: deviceType === "motor"
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: "#f8f9fa"
                border.color: "#dee2e6"
                border.width: 1
                radius: 3
                opacity: root.isConnected ? 1.0 : 0.5
                
                // 左右布局
                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 3
                    spacing: 2
                    
                    Text {
                        text: "电压"
                        color: root.isConnected ? "#2c3e50" : "#7f8c8d"
                        font.pixelSize: labelFontSize
                        font.bold: true
                        Layout.preferredWidth: parent.width * 0.4
                    }
                    
                    Text {
                        Layout.fillWidth: true
                        text: voltage.toFixed(1) + " V"
                        color: {
                            if (!root.isConnected) return "#bdc3c7"
                            var v = voltage
                            if (v < 10) return "#dc3545"   // 红色：电压过低
                            if (v < 12) return "#ffc107"   // 黄色：电压较低
                            return "#28a745"              // 绿色：电压正常
                        }
                        font.pixelSize: valueFontSize
                        font.bold: true
                        horizontalAlignment: Text.AlignRight
                        verticalAlignment: Text.AlignVCenter
                        elide: Text.ElideRight
                        rightPadding: 6
                        
                        Behavior on color {
                            ColorAnimation { duration: 300 }
                        }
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
                    // 油缸只显示位置，状态已通过图标和边框颜色显示
                    status.push("位置: " + position.toFixed(2) + " mm")
                }
            }
            
            return status.join("\n")
        }
    }
}