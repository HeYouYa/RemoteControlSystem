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

    property int motorId: 1
    property var motorViewModel: null
    property string controlMode: "Manual"   // "Manual" or "Auto"

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 15
        spacing: 10

        RowLayout {
            Layout.fillWidth: true
            Text { text: "电机 " + motorId; font.pixelSize: 18; font.bold: true }
            Item { Layout.fillWidth: true }
            Rectangle {
                width: 70; height: 22; radius: 11
                color: motorViewModel && motorViewModel.isRunning ? "#4caf50" : "#9e9e9e"
                Text { anchors.centerIn: parent; text: motorViewModel && motorViewModel.isRunning ? "运行中" : "空闲"; font.pixelSize: 10; color: "#ffffff" }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 80
            radius: 4
            color: "#f5f5f5"
            ColumnLayout {
                anchors.centerIn: parent
                spacing: 4
                Text { text: motorViewModel ? ("状态: " + motorViewModel.motorStatus) : "状态: -"; font.pixelSize: 14 }
                Text { text: motorViewModel ? ("速度: " + motorViewModel.currentSpeed.toFixed(1) + " rpm") : "速度: -"; font.pixelSize: 12 }
                Text { text: motorViewModel ? ("位置: " + motorViewModel.currentPosition.toFixed(1)) : "位置: -"; font.pixelSize: 12 }
                Text { text: motorViewModel ? ("扭矩: " + motorViewModel.currentTorque.toFixed(1)) : "扭矩: -"; font.pixelSize: 12 }
            }
        }

        Item { Layout.fillHeight: true }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Button {
                text: "启动"
                Layout.fillWidth: true
                Material.background: Material.Green
                enabled: motorViewModel && !motorViewModel.isRunning && controlMode !== "Auto"
                onClicked: if (motorViewModel) motorViewModel.startMotor()
            }
            Button {
                text: "停止"
                Layout.fillWidth: true
                highlighted: true
                Material.background: Material.Red
                enabled: motorViewModel && (motorViewModel.isRunning || motorViewModel.motorStatus !== "") && controlMode !== "Auto"
                onClicked: if (motorViewModel) motorViewModel.stopMotor()
            }
            Button {
                text: "校准"
                Layout.fillWidth: true
                Material.background: Material.Blue
                enabled: motorViewModel && controlMode !== "Auto"
                onClicked: if (motorViewModel && controlMode !== "Auto") motorViewModel.calibrateMotor()
            }
        }
    }
}
