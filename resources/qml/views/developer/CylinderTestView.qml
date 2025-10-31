import QtQuick 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12
import "../../components"
import QtQuick.Controls.Material 2.12

Rectangle {
    id: root
    color: "#f5f5f5"
    
    signal backRequested()
    
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 15
        
        // ========== 标题栏 ==========
        RowLayout {
            Layout.fillWidth: true
            spacing: 15
            
            Button {
                text: "← 返回"
                onClicked: root.backRequested()
            }
            
            Text {
                text: "油缸控制测试"
                font.pixelSize: 24
                font.bold: true
                Layout.fillWidth: true
            }
            
            // 连接状态指示
            Rectangle {
                width: 12
                height: 12
                radius: 6
                color: cylinderTestViewModel.isConnected ? "#4caf50" : "#f44336"
            }
            
            Text {
                text: cylinderTestViewModel.isConnected ? "已连接" : "未连接"
                font.pixelSize: 13
                color: "#666"
            }
        }
        
        // ========== 操作栏 ==========
        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            
            Button {
                text: "全部停止"
                highlighted: true
                Material.background: Material.Red
                onClicked: cylinderTestViewModel.stopAllCylinders()
            }
            
            Button {
                text: "刷新状态"
                onClicked: cylinderTestViewModel.refreshAllStates()
            }
            
            Item { Layout.fillWidth: true }
            
            Text {
                text: cylinderTestViewModel.statusMessage
                font.pixelSize: 14
                color: "#666"
            }
        }
        
        Rectangle {
            Layout.fillWidth: true
            height: 1
            color: "#e0e0e0"
        }
        
        // ========== 油缸控制面板 ==========
        GridLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            columns: 2
            columnSpacing: 15
            rowSpacing: 15
            
            // 循环创建 6 个油缸控制卡片
            Repeater {
                model: cylinderTestViewModel.cylinderStates
                
                delegate: CylinderControlCard {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.minimumHeight: 200
                    
                    cylinderId: modelData.cylinderId
                    state: modelData.state
                    stateText: modelData.stateText
                    position: modelData.position
                    hasSensor: modelData.hasSensor
                    isOperating: modelData.isOperating
                    errorMessage: modelData.error
                    
                    onExtendRequested: cylinderTestViewModel.extendCylinder(cylinderId)
                    onRetractRequested: cylinderTestViewModel.retractCylinder(cylinderId)
                    onStopRequested: cylinderTestViewModel.stopCylinder(cylinderId)
                }
            }
        }
    }
    
    // ========== 操作结果提示 ==========
    Connections {
        target: cylinderTestViewModel
        
        function onOperationResult(success, message) {
            resultDialog.isSuccess = success
            resultDialog.message = message
            resultDialog.open()
        }
    }
    
    Dialog {
        id: resultDialog
        title: isSuccess ? "操作成功" : "操作失败"
        x: (parent.width - width) / 2
        y: (parent.height - height) / 2
        width: 300
        
        property bool isSuccess: true
        property string message: ""
        
        contentItem: Text {
            text: resultDialog.message
            font.pixelSize: 14
            wrapMode: Text.WordWrap
            padding: 20
        }
        
        standardButtons: Dialog.Ok
    }
}
