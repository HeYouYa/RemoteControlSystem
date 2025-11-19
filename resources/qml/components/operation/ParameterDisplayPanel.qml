import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import QtGraphicalEffects 1.15

/**
 * 参数显示面板（通用组件 - 大尺寸美化版，预留曲线显示区域）
 */
Rectangle {
    id: root
    
    // 控制对象属性
    property string controlType: ""  // "motor", "cylinder", "camera"
    property string controlId: ""
    property string handSide: "L"   // "L" or "R"
    // 真实数据源
    property var motorViewModel: null
    property var cylinderViewModel: null
    
    // 显示模式切换
    property bool showCurve: false  // false=数值显示, true=曲线显示
    
    signal curveToggled(bool enabled)
    
    // 样式属性
    color: "#ffffff"
    border.color: "#3498db"
    border.width: 3
    radius: 12
    
    // 添加阴影效果
    layer.enabled: true
    layer.effect: DropShadow {
        horizontalOffset: 0
        verticalOffset: 4
        radius: 12
        samples: 24
        color: "#60000000"
    }
    
    // 从controlId中提取数字ID
    function extractNumericId(id) {
        if (!id) return 0
        var match = id.match(/\d+/)
        return match ? parseInt(match[0]) : 0
    }
    
    // 获取控制对象的显示名称
    function getControlDisplayName() {
        var numericId = extractNumericId(controlId)
        switch (controlType) {
        case "motor":
            return "电机 " + numericId
        case "cylinder":
            return "油缸 " + numericId
        case "camera":
            return "相机 " + numericId
        default:
            return "未选择"
        }
    }
    
    // 获取控制对象的图标
    function getControlIcon() {
        switch (controlType) {
        case "motor":
            return "⚙️"
        case "cylinder":
            return "🔧"
        case "camera":
            return "📷"
        default:
            return "❓"
        }
    }
    
    // 获取状态颜色
    function getStatusColor() {
        if (!controlType) return "#6c757d"  // 未选择：灰色
        
        if (controlType === "motor" && motorViewModel) {
            var status = motorViewModel.motorStatus
            
            // ✅ 修复：直接检查状态文本，而不是检查总连接数
            if (status === "未连接" || status === "未知") {
                return "#95a5a6"  // 未连接：浅灰色
            }
            
            if (motorViewModel.hasError || status === "错误") return "#e74c3c"  // 错误：红色
            if (motorViewModel.isRunning || status === "运行中") return "#3498db"  // 运行中：蓝色
            if (status === "已校准") return "#27ae60"  // 已校准：绿色
            return "#4caf50"  // 停止/待机：绿色（已连接但未运行）
        }
        
        if (controlType === "cylinder" && cylinderViewModel && controlId) {
            var cylState = cylinderViewModel.getCylinderStateText(extractNumericId(controlId))
            if (cylState === "未连接" || cylState === "无效ID") return "#95a5a6"  // 未连接：浅灰色
            if (cylState === "错误") return "#e74c3c"  // 错误：红色
            if (cylState === "正在伸出" || cylState === "正在缩回") return "#3498db"  // 运行中：蓝色
            if (cylState === "已伸出到位" || cylState === "已缩回到位") return "#27ae60"  // 到位：绿色
            return "#4caf50"  // 待机：绿色（已连接但未运行）
        }
        
        return "#6c757d"  // 默认：灰色
    }
    
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 0
        spacing: 0
        
        // 标题栏 - 渐变背景
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 55
            
            gradient: Gradient {
                GradientStop { position: 0.0; color: getStatusColor() }
                GradientStop { position: 1.0; color: Qt.darker(getStatusColor(), 1.3) }
            }
            
            // 只给顶部圆角
            Rectangle {
                anchors.fill: parent
                color: "transparent"
                radius: 12
                clip: true
                
                Rectangle {
                    anchors.fill: parent
                    anchors.bottomMargin: -radius
                    radius: parent.radius
                    gradient: parent.parent.gradient
                }
            }
            
            RowLayout {
                anchors.fill: parent
                anchors.margins: 5
                spacing: 12
                
                // 手柄图标
                Rectangle {
                    width: 40
                    height: 40
                    radius: 20
                    color: "#ffffff"
                    opacity: 0.25
                    
                    Text {
                        anchors.centerIn: parent
                        text: handSide
                        font.pixelSize: 20
                        color: "#ffffff"
                        font.bold: true
                    }
                }
                
                // 控制对象图标
                Text {
                    text: getControlIcon()
                    font.pixelSize: 28
                }
                
                // 标题文本
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    
                    Text {
                        text: controlType ? getControlDisplayName() : handSide + "手柄"
                        color: "#ffffff"
                        font.pixelSize: 20
                        font.bold: true
                    }
                    
                    Text {
                        text: controlType ? "实时监控" : "等待选择"
                        color: "#ffffff"
                        font.pixelSize: 12
                        opacity: 0.8
                    }
                }
                
                // 曲线切换按钮（仅电机模式显示）
                Button {
                    visible: controlType === "motor"
                    Layout.preferredWidth: 80
                    Layout.preferredHeight: 32
                    
                    background: Rectangle {
                        color: showCurve ? "#ffffff" : "transparent"
                        border.color: "#ffffff"
                        border.width: 2
                        radius: 16
                        
                        Behavior on color {
                            ColorAnimation { duration: 200 }
                        }
                    }
                    
                    contentItem: Row {
                        anchors.centerIn: parent
                        spacing: 4
                        
                        Text {
                            text: showCurve ? "📈" : "📊"
                            font.pixelSize: 14
                            anchors.verticalCenter: parent.verticalCenter
                        }
                        
                        Text {
                            text: showCurve ? "曲线" : "数值"
                            color: showCurve ? getStatusColor() : "#ffffff"
                            font.pixelSize: 11
                            font.bold: true
                            anchors.verticalCenter: parent.verticalCenter
                        }
                    }
                    
                    onClicked: {
                        showCurve = !showCurve
                        curveToggled(showCurve)
                        console.log("[ParameterPanel] 切换显示模式:", showCurve ? "曲线" : "数值")
                    }
                    
                    ToolTip.visible: hovered
                    ToolTip.text: showCurve ? "切换到数值显示" : "切换到曲线显示"
                }
                
                // 状态指示灯 - 带动画
                Rectangle {
                    width: 18
                    height: 18
                    radius: 9
                    color: controlType ? "#ffffff" : "#bdc3c7"
                    border.width: 3
                    border.color: "#ffffff"
                    
                    SequentialAnimation on opacity {
                        running: controlType !== ""
                        loops: Animation.Infinite
                        NumberAnimation { from: 1.0; to: 0.3; duration: 1000 }
                        NumberAnimation { from: 0.3; to: 1.0; duration: 1000 }
                    }
                }
            }
        }
        
        // 参数显示区域
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true
            
            // 电机参数显示
            Rectangle {
                anchors.fill: parent
                anchors.margins: 15
                visible: controlType === "motor"
                color: "transparent"
                
                ColumnLayout {
                    anchors.fill: parent
                    spacing: 15
                    
                    // 状态栏
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 45
                        color: "#f8f9fa"
                        radius: 8
                        border.color: "#dee2e6"
                        border.width: 2
                        
                        RowLayout {
                            anchors.fill: parent
                            anchors.margins: 10
                            spacing: 12
                            
                            Text {
                                text: "状态:"
                                font.pixelSize: 16
                                font.bold: true
                                color: "#495057"
                            }
                            Text {
                                Layout.fillWidth: true
                                text: motorViewModel ? motorViewModel.motorStatus : "--"
                                font.pixelSize: 16
                                color: motorViewModel && motorViewModel.hasError ? "#e74c3c" : "#27ae60"
                                font.bold: true
                                horizontalAlignment: Text.AlignRight
                            }
                        }
                    }
                    
                    // 参数网格 - 横向单行显示
                    GridLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        columns: 2
                        rowSpacing: 10
                        columnSpacing: 10
                        
                        // 速度
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            color: "#e8f4fd"
                            radius: 8
                            border.color: "#3498db"
                            border.width: 2
                            
                            RowLayout {
                                anchors.fill: parent
                                anchors.margins: 10
                                spacing: 8
                                
                                Rectangle {
                                    width: 8
                                    height: 8
                                    radius: 4
                                    color: "#3498db"
                                }
                                
                                Text {
                                    text: "速度"
                                    font.pixelSize: 14
                                    color: "#3498db"
                                    font.bold: true
                                }
                                
                                Item { Layout.fillWidth: true }
                                
                                Text {
                                    text: motorViewModel ? motorViewModel.currentSpeed.toFixed(0) : "--"
                                    font.pixelSize: 24
                                    color: "#2c3e50"
                                    font.bold: true
                                }
                                
                                Text {
                                    text: "RPM"
                                    font.pixelSize: 12
                                    color: "#6c757d"
                                    font.bold: true
                                }
                            }
                        }
                        
                        // 位置
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            color: "#fff3cd"
                            radius: 8
                            border.color: "#ffc107"
                            border.width: 2
                            
                            RowLayout {
                                anchors.fill: parent
                                anchors.margins: 10
                                spacing: 8
                                
                                Rectangle {
                                    width: 8
                                    height: 8
                                    radius: 4
                                    color: "#ffc107"
                                }
                                
                                Text {
                                    text: "位置"
                                    font.pixelSize: 14
                                    color: "#f39c12"
                                    font.bold: true
                                }
                                
                                Item { Layout.fillWidth: true }
                                
                                Text {
                                    text: motorViewModel ? motorViewModel.currentPosition.toFixed(1) : "--"
                                    font.pixelSize: 24
                                    color: "#2c3e50"
                                    font.bold: true
                                }
                                
                                Text {
                                    text: "度"
                                    font.pixelSize: 12
                                    color: "#6c757d"
                                    font.bold: true
                                }
                            }
                        }
                        
                        // 扭矩
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            color: "#d4edda"
                            radius: 8
                            border.color: "#28a745"
                            border.width: 2
                            
                            RowLayout {
                                anchors.fill: parent
                                anchors.margins: 10
                                spacing: 8
                                
                                Rectangle {
                                    width: 8
                                    height: 8
                                    radius: 4
                                    color: "#28a745"
                                }
                                
                                Text {
                                    text: "扭矩"
                                    font.pixelSize: 14
                                    color: "#28a745"
                                    font.bold: true
                                }
                                
                                Item { Layout.fillWidth: true }
                                
                                Text {
                                    text: motorViewModel ? motorViewModel.currentTorque.toFixed(1) : "--"
                                    font.pixelSize: 24
                                    color: "#2c3e50"
                                    font.bold: true
                                }
                                
                                Text {
                                    text: "Nm"
                                    font.pixelSize: 12
                                    color: "#6c757d"
                                    font.bold: true
                                }
                            }
                        }
                        
                        // 电压
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            color: "#f8d7da"
                            radius: 8
                            border.color: "#dc3545"
                            border.width: 2
                            
                            RowLayout {
                                anchors.fill: parent
                                anchors.margins: 10
                                spacing: 8
                                
                                Rectangle {
                                    width: 8
                                    height: 8
                                    radius: 4
                                    color: "#dc3545"
                                }
                                
                                Text {
                                    text: "电压"
                                    font.pixelSize: 14
                                    color: "#dc3545"
                                    font.bold: true
                                }
                                
                                Item { Layout.fillWidth: true }
                                
                                Text {
                                    text: motorViewModel ? motorViewModel.currentVoltage.toFixed(1) : "--"
                                    font.pixelSize: 24
                                    color: "#2c3e50"
                                    font.bold: true
                                }
                                
                                Text {
                                    text: "V"
                                    font.pixelSize: 12
                                    color: "#6c757d"
                                    font.bold: true
                                }
                            }
                        }
                    }
                }
            }
            
            // 油缸参数显示
            Rectangle {
                anchors.fill: parent
                anchors.margins: 15
                visible: controlType === "cylinder"
                color: "transparent"
                
                ColumnLayout {
                    anchors.fill: parent
                    spacing: 15
                    
                    // 状态栏
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 45
                        color: "#f8f9fa"
                        radius: 8
                        border.color: "#dee2e6"
                        border.width: 2
                        
                        RowLayout {
                            anchors.fill: parent
                            anchors.margins: 5
                            spacing: 12
                            
                            Text {
                                text: "状态:"
                                font.pixelSize: 16
                                font.bold: true
                                color: "#495057"
                            }
                            Text {
                                Layout.fillWidth: true
                                text: (cylinderViewModel && controlId) ? cylinderViewModel.getCylinderStateText(extractNumericId(controlId)) : "--"
                                font.pixelSize: 16
                                color: "#3498db"
                                font.bold: true
                                horizontalAlignment: Text.AlignRight
                            }
                        }
                    }
                    
                    // 位置显示（横向单行，与电机风格一致）
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        color: "#e8f4fd"
                        radius: 8
                        border.color: "#3498db"
                        border.width: 2
                        
                        RowLayout {
                            anchors.fill: parent
                            anchors.margins: 10
                            spacing: 8
                            
                            Rectangle {
                                width: 8
                                height: 8
                                radius: 4
                                color: "#3498db"
                            }
                            
                            Text {
                                text: "位置"
                                font.pixelSize: 14
                                color: "#3498db"
                                font.bold: true
                            }
                            
                            Item { Layout.fillWidth: true }
                            
                            Text {
                                text: (cylinderViewModel && controlId) ? cylinderViewModel.getCylinderPosition(extractNumericId(controlId)).toFixed(1) : "--"
                                font.pixelSize: 24
                                color: "#2c3e50"
                                font.bold: true
                            }
                            
                            Text {
                                text: "%"
                                font.pixelSize: 12
                                color: "#6c757d"
                                font.bold: true
                            }
                        }
                    }
                }
            }
            
            // 相机控制提示
            Rectangle {
                anchors.fill: parent
                anchors.margins: 15
                visible: controlType === "camera"
                color: "transparent"
                
                Rectangle {
                    anchors.centerIn: parent
                    width: parent.width * 0.85
                    height: parent.height * 0.7
                    color: "#e8f4fd"
                    border.color: "#3498db"
                    border.width: 3
                    radius: 12
                    
                    ColumnLayout {
                        anchors.centerIn: parent
                        spacing: 20
                        
                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            text: "📷"
                            font.pixelSize: 64
                        }
                        
                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            text: "相机控制模式"
                            color: "#2c3e50"
                            font.pixelSize: 24
                            font.bold: true
                        }
                        
                        Rectangle {
                            Layout.alignment: Qt.AlignHCenter
                            width: 200
                            height: 40
                            color: "#3498db"
                            radius: 20
                            
                            Text {
                                anchors.centerIn: parent
                                text: "使用摇杆控制"
                                color: "#ffffff"
                                font.pixelSize: 16
                                font.bold: true
                            }
                        }
                    }
                }
            }
            
            // 未选择时的提示
            Rectangle {
                anchors.fill: parent
                anchors.margins: 15
                visible: !controlType
                color: "transparent"
                
                Rectangle {
                    anchors.centerIn: parent
                    width: parent.width * 0.85
                    height: parent.height * 0.75
                    color: "#f8f9fa"
                    border.color: "#dee2e6"
                    border.width: 3
                    radius: 12
                    
                    ColumnLayout {
                        anchors.centerIn: parent
                        spacing: 20
                        
                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            text: "🎮"
                            font.pixelSize: 64
                        }
                        
                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            text: handSide + "手柄控制"
                            color: "#495057"
                            font.pixelSize: 24
                            font.bold: true
                        }
                        
                        Rectangle {
                            Layout.alignment: Qt.AlignHCenter
                            width: 220
                            height: 70
                            color: "#6c757d"
                            radius: 12
                            
                            Text {
                                anchors.centerIn: parent
                                text: "按下手柄按键\n选择控制对象"
                                color: "#ffffff"
                                font.pixelSize: 16
                                font.bold: true
                                horizontalAlignment: Text.AlignHCenter
                                lineHeight: 1.4
                            }
                        }
                    }
                }
            }
        }
    }

    // 当选择变为电机时，同步 MotorTestViewModel 的选中项
    onControlIdChanged: {
        if (controlType === "motor" && motorViewModel && controlId) {
            motorViewModel.selectedMotorId = extractNumericId(controlId)
        } else if (controlType === "cylinder" && cylinderViewModel && controlId) {
            cylinderViewModel.selectedCylinderId = extractNumericId(controlId)
        }
    }
}
