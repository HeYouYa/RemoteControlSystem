import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import QtCharts 2.3

/**
 * MotorCurveDisplay - 电机参数实时曲线显示容器
 *
 * 管理四个参数曲线（速度、位置、扭矩、电压）的2x2网格布局和数据更新
 *
 * Requirements: 2.1, 2.2, 2.3, 3.1, 3.2, 3.3, 3.4
 *
 * **Feature: motor-curve-display, Property 2: Data buffer size constraint**
 * **Feature: motor-curve-display, Property 4: Context change clears buffer**
 */
Item {
    id: root
    
    // 裁剪超出边界的内容，防止 ChartView 的负边距覆盖到其他组件
    clip: true

    // 公共属性
    property var motorState: ({})           // 电机状态对象
    property int motorId: -1                // 当前电机ID
    property int historyDuration: 30        // 历史数据时长(秒)
    property int updateInterval: 100        // 更新间隔(毫秒) - Requirements 2.2
    property bool isConnected: false        // 电机连接状态

    // 内部属性
    property real startTime: 0              // 数据起始时间戳
    property real elapsedTime: 0            // 已经过的时间（秒）

    // 图表配置 (Requirements 3.1, 3.2, 3.3, 3.4)
    readonly property var chartConfigs: [
        { paramName: "速度", unit: "RPM", color: "#3498db", row: 0, col: 0, key: "speed" },
        { paramName: "位置", unit: "度",  color: "#ffc107", row: 0, col: 1, key: "position" },
        { paramName: "扭矩", unit: "Nm",  color: "#28a745", row: 1, col: 0, key: "torque" },
        { paramName: "电压", unit: "V",   color: "#dc3545", row: 1, col: 1, key: "voltage" }
    ]

    /**
     * 清空所有历史数据
     * Property 4: Context change clears buffer
     */
    function clearAllData() {
        startTime = 0
        elapsedTime = 0
        speedChart.clear()
        positionChart.clear()
        torqueChart.clear()
        voltageChart.clear()
    }

    /**
     * 添加数据点到所有曲线
     */
    function addDataPoint() {
        if (!motorState) return

        // 初始化起始时间
        if (startTime === 0) {
            startTime = Date.now()
        }

        // 计算相对时间（秒）
        elapsedTime = (Date.now() - startTime) / 1000

        // 获取当前值，未连接时使用0
        var speed = isConnected ? (motorState.speed || 0) : 0
        var position = isConnected ? (motorState.position || 0) : 0
        var torque = isConnected ? (motorState.torque || 0) : 0
        var voltage = isConnected ? (motorState.voltage || 0) : 0

        // 添加数据点到各曲线
        speedChart.appendPoint(elapsedTime, speed)
        positionChart.appendPoint(elapsedTime, position)
        torqueChart.appendPoint(elapsedTime, torque)
        voltageChart.appendPoint(elapsedTime, voltage)
    }


    // 监听电机ID变化，清空数据 (Requirements 5.1, 5.2)
    onMotorIdChanged: {
        clearAllData()
    }

    // 数据更新定时器 (Requirements 2.2: 100ms间隔)
    Timer {
        id: updateTimer
        interval: updateInterval
        running: root.visible
        repeat: true
        onTriggered: addDataPoint()
    }

    // 2x2 网格布局 (Requirements 2.1)
    GridLayout {
        anchors.fill: parent
        anchors.margins: 0
        columns: 2
        rows: 2
        rowSpacing: 2
        columnSpacing: 2

        // 速度曲线 (Requirements 3.1: 蓝色 #3498db)
        ParameterChart {
            id: speedChart
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.row: 0
            Layout.column: 0

            paramName: "速度"
            unit: "RPM"
            lineColor: "#3498db"
            currentValue: motorState.speed || 0
            isConnected: root.isConnected
            historyDuration: root.historyDuration
        }

        // 位置曲线 (Requirements 3.2: 黄色 #ffc107)
        ParameterChart {
            id: positionChart
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.row: 0
            Layout.column: 1

            paramName: "位置"
            unit: "度"
            lineColor: "#ffc107"
            currentValue: motorState.position || 0
            isConnected: root.isConnected
            historyDuration: root.historyDuration
        }

        // 扭矩曲线 (Requirements 3.3: 绿色 #28a745)
        ParameterChart {
            id: torqueChart
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.row: 1
            Layout.column: 0

            paramName: "扭矩"
            unit: "Nm"
            lineColor: "#28a745"
            currentValue: motorState.torque || 0
            isConnected: root.isConnected
            historyDuration: root.historyDuration
        }

        // 电压曲线 (Requirements 3.4: 红色 #dc3545)
        ParameterChart {
            id: voltageChart
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.row: 1
            Layout.column: 1

            paramName: "电压"
            unit: "V"
            lineColor: "#dc3545"
            currentValue: motorState.voltage || 0
            isConnected: root.isConnected
            historyDuration: root.historyDuration
        }
    }

    // 未连接提示覆盖层 (Requirements 2.4: 优化未连接状态显示)
    Rectangle {
        id: disconnectedOverlay
        visible: !isConnected
        anchors.fill: parent
        color: "#50f8f9fa"
        radius: 8
        opacity: visible ? 1.0 : 0.0

        // 淡入淡出动画
        Behavior on opacity {
            NumberAnimation {
                duration: 250
                easing.type: Easing.InOutQuad
            }
        }

        // 居中的未连接提示卡片
        Rectangle {
            anchors.centerIn: parent
            width: 140
            height: 50
            color: "#95a5a6"
            radius: 25

            // 轻微的脉冲动画提示
            SequentialAnimation on scale {
                running: disconnectedOverlay.visible
                loops: Animation.Infinite
                NumberAnimation { from: 1.0; to: 1.02; duration: 1500; easing.type: Easing.InOutQuad }
                NumberAnimation { from: 1.02; to: 1.0; duration: 1500; easing.type: Easing.InOutQuad }
            }

            Row {
                anchors.centerIn: parent
                spacing: 8

                // 断开连接图标
                Text {
                    text: "⚠"
                    font.pixelSize: 18
                    color: "#ffffff"
                    anchors.verticalCenter: parent.verticalCenter
                }

                Text {
                    text: "电机未连接"
                    font.pixelSize: 16
                    font.bold: true
                    color: "#ffffff"
                    anchors.verticalCenter: parent.verticalCenter
                }
            }
        }
    }
}
