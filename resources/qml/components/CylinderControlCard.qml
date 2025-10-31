import QtQuick 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12
import QtQuick.Controls.Material 2.12

Rectangle {
    id: root
    color: "#ffffff"
    radius: 8
    border.color: "#e0e0e0"
    border.width: 1
    
    // ========== 属性 ==========
    property int cylinderId: 1
    property string state: "IDLE"
    property string stateText: "待机"
    property real position: 0.0
    property bool hasSensor: false
    property bool isOperating: false
    property string errorMessage: ""
    
    // ========== 信号 ==========
    signal extendRequested()
    signal retractRequested()
    signal stopRequested()
    
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 15
        spacing: 10
        
        // ========== 标题 ==========
        RowLayout {
            Layout.fillWidth: true
            
            Text {
                text: "油缸 " + cylinderId
                font.pixelSize: 18
                font.bold: true
            }
            
            Item { Layout.fillWidth: true }
            
            // 传感器标识
            Rectangle {
                width: 70
                height: 22
                radius: 11
                color: hasSensor ? "#4caf50" : "#9e9e9e"
                
                Text {
                    anchors.centerIn: parent
                    text: hasSensor ? "有传感器" : "无传感器"
                    font.pixelSize: 10
                    color: "#ffffff"
                }
            }
        }
        
        // ========== 状态显示 ==========
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 80
            radius: 4
            color: getStateColor()
            
            ColumnLayout {
                anchors.centerIn: parent
                spacing: 5
                
                Text {
                    text: stateText
                    font.pixelSize: 18
                    font.bold: true
                    color: "#ffffff"
                    Layout.alignment: Qt.AlignHCenter
                }
                
                // 位置显示（仅带传感器）
                Text {
                    visible: hasSensor
                    text: "位置: " + position.toFixed(1) + " mm"
                    font.pixelSize: 13
                    color: "#ffffff"
                    Layout.alignment: Qt.AlignHCenter
                }
            }
            
            // 运行指示器
            Rectangle {
                visible: isOperating
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: 8
                width: 16
                height: 16
                radius: 8
                color: "#ffffff"
                opacity: 0.8
                
                SequentialAnimation on opacity {
                    running: isOperating
                    loops: Animation.Infinite
                    NumberAnimation { to: 0.2; duration: 500 }
                    NumberAnimation { to: 0.8; duration: 500 }
                }
            }
        }
        
        // ========== 错误信息 ==========
        Rectangle {
            visible: errorMessage !== ""
            Layout.fillWidth: true
            Layout.preferredHeight: 40
            color: "#ffebee"
            radius: 4
            
            RowLayout {
                anchors.fill: parent
                anchors.margins: 8
                spacing: 8
                
                Text {
                    text: "⚠️"
                    font.pixelSize: 16
                }
                
                Text {
                    text: errorMessage
                    font.pixelSize: 12
                    color: "#c62828"
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }
            }
        }
        
        Item { Layout.fillHeight: true }
        
        // ========== 控制按钮 ==========
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            
            Button {
                text: "伸出"
                enabled: !isOperating && state !== "EXTENDING" && state !== "EXTENDED"
                Layout.fillWidth: true
                Material.background: Material.Green
                onClicked: root.extendRequested()
            }
            
            Button {
                text: "缩回"
                enabled: !isOperating && state !== "RETRACTING" && state !== "RETRACTED"
                Layout.fillWidth: true
                Material.background: Material.Orange
                onClicked: root.retractRequested()
            }
            
            Button {
                text: "停止"
                highlighted: true
                enabled: isOperating || state !== "IDLE"
                Layout.fillWidth: true
                Material.background: Material.Red
                onClicked: root.stopRequested()
            }
        }
    }
    
    // ========== 状态颜色映射 ==========
    function getStateColor() {
        switch(state) {
            case "IDLE":
            case "待机":
                return "#9e9e9e";
            case "EXTENDING":
            case "正在伸出":
                return "#2196f3";
            case "RETRACTING":
            case "正在缩回":
                return "#ff9800";
            case "EXTENDED":
            case "已伸出到位":
                return "#4caf50";
            case "RETRACTED":
            case "已缩回到位":
                return "#03a9f4";
            case "ERROR":
            case "错误":
                return "#f44336";
            default:
                return "#9e9e9e";
        }
    }
}
