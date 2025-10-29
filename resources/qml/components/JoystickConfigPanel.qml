import QtQuick 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12

// 手柄配置面板 - 可复用组件
GroupBox {
    id: root
    
    // 公开属性
    property string joystickName: "手柄"
    property int joystickId: 0
    property string usbPort: "未知"
    property bool isLeft: true
    property color themeColor: "#2196F3"
    property color backgroundColor: "#f0f8ff"
    property var joystickConfig: ({})
    
    title: "🎮 " + joystickName + " (ID: " + joystickId + ", USB: " + usbPort + ")"
    font.pixelSize: 18
    font.bold: true
    Layout.fillWidth: true
    Layout.fillHeight: true
    Layout.minimumHeight: 600
    
    ColumnLayout {
        anchors.fill: parent
        spacing: 20
        
        // 基本信息
        Rectangle {
            Layout.fillWidth: true
            height: 70
            color: backgroundColor
            border.color: themeColor
            border.width: 2
            radius: 6
            
            RowLayout {
                anchors.fill: parent
                anchors.margins: 15
                spacing: 20
                
                Text { 
                    text: "设备名称:"; 
                    font.pixelSize: 15; 
                    font.bold: true 
                }
                TextField {
                    text: joystickConfig.name || joystickName
                    font.pixelSize: 15
                    Layout.preferredWidth: 150
                    Layout.preferredHeight: 40
                    
                    onEditingFinished: {
                        var config = joystickConfig
                        config.name = text
                        if (isLeft) {
                            deviceConfigTestViewModel.updateLeftJoystickConfig(config)
                        } else {
                            deviceConfigTestViewModel.updateRightJoystickConfig(config)
                        }
                    }
                }
                
                Rectangle {
                    width: 2
                    height: 40
                    color: "#ddd"
                }
                
                Text { 
                    text: "控制类型:"; 
                    font.pixelSize: 15; 
                    font.bold: true 
                }
                ComboBox {
                    id: controlTypeCombo
                    model: ["电机", "油缸"]
                    currentIndex: {
                        var type = joystickConfig.control_type || "motor"
                        return type === "cylinder" ? 1 : 0
                    }
                    Layout.preferredWidth: 120
                    Layout.preferredHeight: 40
                    font.pixelSize: 14
                    
                    onActivated: {
                        var config = joystickConfig
                        config.control_type = (currentIndex === 0) ? "motor" : "cylinder"
                        if (isLeft) {
                            deviceConfigTestViewModel.updateLeftJoystickConfig(config)
                        } else {
                            deviceConfigTestViewModel.updateRightJoystickConfig(config)
                        }
                    }
                }
                
                Item { Layout.fillWidth: true }
            }
        }
        
        // 按钮映射表格
        GroupBox {
            title: "🔘 按钮映射 (6个按钮)"
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 500
            font.pixelSize: 15
            font.bold: true
            
            GridLayout {
                anchors.fill: parent
                columns: 4
                rowSpacing: 15
                columnSpacing: 30
                
                // 表头
                Text { 
                    text: "按钮"; 
                    font.pixelSize: 15; 
                    font.bold: true; 
                    Layout.preferredWidth: 100
                    Layout.alignment: Qt.AlignLeft
                }
                Text { 
                    text: "目标设备"; 
                    font.pixelSize: 15; 
                    font.bold: true; 
                    Layout.preferredWidth: 180
                    Layout.alignment: Qt.AlignLeft
                }
                Text { 
                    text: "固定值模式"; 
                    font.pixelSize: 15; 
                    font.bold: true; 
                    Layout.preferredWidth: 150
                    Layout.alignment: Qt.AlignLeft
                }
                Item { Layout.fillWidth: true }
                
                // 分隔线
                Rectangle {
                    Layout.columnSpan: 4
                    Layout.fillWidth: true
                    height: 2
                    color: "#ccc"
                }
                
                // 按钮0-5
                Repeater {
                    model: 6
                    
                    Item {
                        Layout.columnSpan: 4
                        Layout.fillWidth: true
                        Layout.preferredHeight: 65
                        
                        property var buttonMapping: {
                            var mappings = joystickConfig.button_mappings
                            if (mappings && mappings[index.toString()]) {
                                return mappings[index.toString()]
                            }
                            return {"device_id": 1, "use_fixed": false}
                        }
                        
                        Rectangle {
                            anchors.fill: parent
                            color: index % 2 === 0 ? "#fafafa" : "#ffffff"
                            border.color: "#e0e0e0"
                            border.width: 1
                            radius: 6
                            
                            RowLayout {
                                anchors.fill: parent
                                anchors.margins: 12
                                spacing: 30
                                
                                Text { 
                                    text: "按钮" + index
                                    font.pixelSize: 17
                                    font.bold: true
                                    color: "#333"
                                    Layout.preferredWidth: 100
                                    Layout.alignment: Qt.AlignLeft | Qt.AlignVCenter
                                }
                                
                                ComboBox {
                                    id: deviceCombo
                                    model: controlTypeCombo.currentIndex === 0 
                                        ? ["电机1", "电机2", "电机3", "电机4", "电机5", "电机6"]
                                        : ["油缸1", "油缸2", "油缸3", "油缸4", "油缸5", "油缸6"]
                                    Layout.preferredWidth: 180
                                    Layout.preferredHeight: 45
                                    Layout.alignment: Qt.AlignLeft | Qt.AlignVCenter
                                    font.pixelSize: 15
                                    
                                    property bool initialized: false
                                    
                                    Component.onCompleted: {
                                        var deviceId = buttonMapping.device_id
                                        if (deviceId !== undefined && deviceId !== null) {
                                            currentIndex = deviceId - 1
                                        } else {
                                            currentIndex = 0
                                        }
                                        initialized = true
                                    }
                                    
                                    onActivated: {
                                        if (!initialized) return
                                        
                                        var useFixed = buttonMapping.use_fixed
                                        if (useFixed === undefined || useFixed === null) {
                                            useFixed = false
                                        }
                                        deviceConfigTestViewModel.updateJoystickButtonMapping(
                                            isLeft, index, currentIndex + 1, useFixed
                                        )
                                    }
                                }
                                
                                CheckBox {
                                    id: useFixedCheckBox
                                    checked: {
                                        var useFixed = buttonMapping.use_fixed
                                        return (useFixed === true)
                                    }
                                    text: checked ? "固定值" : "轴值比例"
                                    Layout.preferredWidth: 150
                                    Layout.alignment: Qt.AlignLeft | Qt.AlignVCenter
                                    font.pixelSize: 15
                                    
                                    onToggled: {
                                        var deviceId = buttonMapping.device_id
                                        if (deviceId === undefined || deviceId === null) {
                                            deviceId = 1
                                        }
                                        deviceConfigTestViewModel.updateJoystickButtonMapping(
                                            isLeft, index, deviceId, checked
                                        )
                                    }
                                }
                                
                                Item { Layout.fillWidth: true }
                            }
                        }
                    }
                }
                
                Item { Layout.fillHeight: true }
            }
        }
    }
}

