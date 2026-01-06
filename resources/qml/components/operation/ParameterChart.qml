import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import QtCharts 2.3

/**
 * ParameterChart - 单参数实时曲线图表组件
 * 
 * 用于显示电机参数（速度、位置、扭矩、电压）的实时曲线
 * 支持自动Y轴缩放、数据点管理和紧凑标题显示
 * 
 * Requirements: 2.1, 3.1, 3.2, 3.3, 3.4, 3.5, 4.1
 */
Item {
    id: root
    
    // 公共属性
    property string paramName: ""           // 参数名称 "速度"
    property string unit: ""                // 单位 "RPM"
    property color lineColor: "#3498db"     // 曲线颜色
    property real currentValue: 0           // 当前值（显示在标题）
    property bool isConnected: true         // 是否连接
    property int maxPoints: 300             // 最大数据点数 (30秒 * 10点/秒)
    property int historyDuration: 30        // 历史时长（秒）
    
    // 内部属性
    property real startTime: 0              // 数据起始时间
    property bool hasData: lineSeries.count > 0
    
    // 组件加载完成时初始化Y轴范围
    Component.onCompleted: {
        var minRange = getMinRange()
        axisY.min = minRange.min
        axisY.max = minRange.max
    }
    
    // 格式化数值显示
    function formatValue(value, decimals) {
        if (value === undefined || value === null) return "--"
        var threshold = Math.pow(10, -decimals) / 2
        if (Math.abs(value) < threshold) {
            return (0).toFixed(decimals)
        }
        return value.toFixed(decimals)
    }
    
    /**
     * 添加数据点到曲线
     * @param x - 相对时间（秒）
     * @param y - 数值
     */
    function appendPoint(x, y) {
        // 添加新点
        lineSeries.append(x, y)
        
        // 移除超出时间窗口的旧数据点
        while (lineSeries.count > 0 && lineSeries.at(0).x < x - historyDuration) {
            lineSeries.remove(0)
        }
        
        // 限制最大点数
        while (lineSeries.count > maxPoints) {
            lineSeries.remove(0)
        }
        
        // 更新X轴范围
        if (lineSeries.count > 0) {
            var latestX = lineSeries.at(lineSeries.count - 1).x
            axisX.max = Math.max(latestX, historyDuration)
            axisX.min = Math.max(0, latestX - historyDuration)
        }
        
        // 更新Y轴范围
        updateYAxisRange()
    }
    
    /**
     * 清空所有曲线数据
     */
    function clear() {
        lineSeries.clear()
        startTime = 0
        axisX.min = 0
        axisX.max = historyDuration
        // 使用参数对应的最小范围
        var minRange = getMinRange()
        axisY.min = minRange.min
        axisY.max = minRange.max
    }
    
    /**
     * 根据数据自动调整Y轴范围
     * Property 3: Y-axis auto-scale calculation
     * 对于非空且有变化的数据，Y轴范围应包含所有数据点，并在两端添加10%的边距
     */
    function updateYAxisRange() {
        var range = calculateYRange()
        
        // 使用动画平滑过渡Y轴范围
        yAxisAnimation.stop()
        yAxisMinAnimation.to = range.min
        yAxisMaxAnimation.to = range.max
        yAxisAnimation.start()
    }
    
    /**
     * 获取参数的最小Y轴范围
     * 速度: ±10, 电压: ±30, 位置: ±100, 扭矩: ±25
     */
    function getMinRange() {
        switch (paramName) {
            case "速度": return { min: -10, max: 10 }
            case "电压": return { min: -30, max: 30 }
            case "位置": return { min: -100, max: 100 }
            case "扭矩": return { min: -25, max: 25 }
            default: return { min: -10, max: 10 }
        }
    }
    
    /**
     * 计算Y轴范围（纯计算函数，便于测试）
     * @returns {min: number, max: number}
     * 
     * 逻辑：先使用最小范围，如果数据超出则扩展
     */
    function calculateYRange() {
        var minRange = getMinRange()
        
        if (lineSeries.count === 0) {
            return minRange
        }
        
        var dataMin = Number.MAX_VALUE
        var dataMax = -Number.MAX_VALUE
        
        for (var i = 0; i < lineSeries.count; i++) {
            var point = lineSeries.at(i)
            if (point.y < dataMin) dataMin = point.y
            if (point.y > dataMax) dataMax = point.y
        }
        
        // 使用最小范围作为基础，数据超出时扩展
        var resultMin = Math.min(minRange.min, dataMin)
        var resultMax = Math.max(minRange.max, dataMax)
        
        // 如果数据超出最小范围，添加10%边距
        if (dataMin < minRange.min) {
            resultMin = dataMin - Math.abs(dataMin) * 0.1
        }
        if (dataMax > minRange.max) {
            resultMax = dataMax + Math.abs(dataMax) * 0.1
        }
        
        return { 
            min: resultMin, 
            max: resultMax 
        }
    }
    
    // Y轴范围动画（Requirements 4.4: 200ms内平滑过渡）
    ParallelAnimation {
        id: yAxisAnimation
        NumberAnimation {
            id: yAxisMinAnimation
            target: axisY
            property: "min"
            duration: 200
            easing.type: Easing.OutQuad
        }
        NumberAnimation {
            id: yAxisMaxAnimation
            target: axisY
            property: "max"
            duration: 200
            easing.type: Easing.OutQuad
        }
    }
    
    // 图表区域 - 占满整个空间
    ChartView {
        id: chartView
        anchors.fill: parent
        // 使用负边距扩大绘图区域
        anchors.leftMargin: -28
        anchors.rightMargin: -38
        anchors.topMargin: -30
        anchors.bottomMargin: -40
        
        antialiasing: true
        legend.visible: false
        backgroundColor: "transparent"
        plotAreaColor: "#fafafa"

        // X轴：时间（秒）
        ValueAxis {
            id: axisX
            min: 0
            max: historyDuration
            tickCount: 4
            labelsVisible: false          // 隐藏X轴标签
            gridLineColor: "#e5e7eb"
            gridVisible: true
            lineVisible: false
            minorGridVisible: false
            titleVisible: false
        }
        
        // Y轴：数值 - 显示标签
        ValueAxis {
            id: axisY
            min: -10
            max: 10
            tickCount: 3
            labelFormat: "%.0f"
            labelsFont.pixelSize: 10
            labelsColor: "#6b7280"
            labelsVisible: true           // 显示Y轴标签
            gridLineColor: "#e5e7eb"
            gridVisible: true
            lineVisible: false
            minorGridVisible: false
            titleVisible: false
        }
        
        // 数据曲线
        LineSeries {
            id: lineSeries
            name: paramName
            color: lineColor
            width: 2.5
            axisX: axisX
            axisY: axisY
            useOpenGL: true
        }
    }
    
    // 浮动标题栏：右上角，参数名 + 当前值 + 单位
    Rectangle {
        id: titleBar
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.topMargin: 6
        anchors.rightMargin: 6
        height: 16
        width: titleRow.width + 12
        color: Qt.rgba(Qt.lighter(lineColor, 1.8).r, Qt.lighter(lineColor, 1.8).g, Qt.lighter(lineColor, 1.8).b, 0.9)
        radius: 3
        
        Row {
            id: titleRow
            anchors.centerIn: parent
            spacing: 4
            
            // 颜色指示点
            Rectangle {
                width: 6
                height: 6
                radius: 3
                color: lineColor
                anchors.verticalCenter: parent.verticalCenter
            }
            
            // 参数名
            Text {
                text: paramName
                font.pixelSize: 10
                font.bold: true
                color: Qt.darker(lineColor, 1.3)
                anchors.verticalCenter: parent.verticalCenter
            }
            
            // 当前值
            Text {
                text: isConnected ? formatValue(currentValue, paramName === "速度" ? 0 : 1) : "--"
                font.pixelSize: 11
                font.bold: true
                color: "#2c3e50"
                anchors.verticalCenter: parent.verticalCenter
            }
            
            // 单位
            Text {
                text: unit
                font.pixelSize: 9
                color: "#6c757d"
                anchors.verticalCenter: parent.verticalCenter
            }
        }
    }
}
