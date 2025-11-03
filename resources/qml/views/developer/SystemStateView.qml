import QtQuick 2.15
import QtQuick.Controls 2.15

Page {
    id: root
    title: "系统状态"
    signal backRequested()

    Column {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 8

        Row {
            spacing: 12
            Button { text: "刷新"; onClicked: systemStateViewModel.refresh() }
            Button { text: "强制刷新(拉取服务状态)"; onClicked: systemStateViewModel.refreshAll() }
            Rectangle { radius: 6; color: "#eef7ff"; border.color: "#cfe8ff"; height: 28; width: 260
                Row { anchors.centerIn: parent; spacing: 8
                    Text { text: "设备: "; color: "#2c3e50" }
                    Text { text: "Cam "+systemStateViewModel.camerasCount; color: "#2980b9" }
                    Text { text: "Motor "+systemStateViewModel.motorsCount; color: "#27ae60" }
                    Text { text: "Cyl "+systemStateViewModel.cylindersCount; color: "#8e44ad" }
                }
            }
            Rectangle { radius: 6; color: "#fff6f6"; border.color: "#ffd6d6"; height: 28; width: 180
                Row { anchors.centerIn: parent; spacing: 8
                    Text { text: "连接:"; color: "#7f8c8d" }
                    Text { text: systemStateViewModel.activeConnections; color: "#16a085" }
                    Text { text: "错误:"; color: "#7f8c8d" }
                    Text { text: systemStateViewModel.totalErrors; color: "#e74c3c" }
                }
            }
            Button {
                text: "复制全量状态"
                onClicked: Qt.callLater(function(){
                    const txt = JSON.stringify(systemStateViewModel.fullState(), null, 2)
                    Qt.application.clipboard.setText(txt)
                })
            }
            Button {
                text: "返回"
                onClicked: root.backRequested()
            }
        }

        // 服务卡片（通信 / 日志 / 用户）
        Row { spacing: 8; width: parent.width
            Rectangle { radius: 8; color: "#f6fffb"; border.color: "#b5f5ec"; width: parent.width/3-6; height: 120
                Column { anchors.fill: parent; anchors.margins: 10; spacing: 6
                    Text { text: "通信服务"; font.bold: true; color: "#006d75" }
                    Row { spacing: 12
                        Text { text: "运行:"; color: "#7f8c8d" }
                        Rectangle { width: 54; height: 20; radius: 3; color: (systemStateViewModel.serialState.isRunning ? "#e8f8f2" : "#fdecea")
                            Text { anchors.centerIn: parent; text: (systemStateViewModel.serialState.isRunning ? "是" : "否"); color: (systemStateViewModel.serialState.isRunning ? "#1e8449" : "#c0392b") }
                        }
                    }
                    Row { spacing: 12
                        Text { text: "活跃连接:"; color: "#7f8c8d" }
                        Text { text: systemStateViewModel.activeConnections; color: "#27ae60" }
                        Text { text: "错误:"; color: "#7f8c8d" }
                        Text { text: systemStateViewModel.totalErrors; color: "#e74c3c" }
                    }
                }
            }
            Rectangle { radius: 8; color: "#fff7e6"; border.color: "#ffd591"; width: parent.width/3-6; height: 120
                Column { anchors.fill: parent; anchors.margins: 10; spacing: 6
                    Text { text: "日志服务"; font.bold: true; color: "#ad6800" }
                    Row { spacing: 12
                        Text { text: "初始化:"; color: "#7f8c8d" }
                        Rectangle { width: 54; height: 20; radius: 3; color: (systemStateViewModel.logState.initialized ? "#fff2e8" : "#fdecea")
                            Text { anchors.centerIn: parent; text: (systemStateViewModel.logState.initialized ? "是" : "否"); color: "#ad6800" }
                        }
                    }
                    Row { spacing: 12
                        Text { text: "最后更新时间:"; color: "#7f8c8d" }
                        Text { text: String(systemStateViewModel.logState.lastUpdate || "-"); color: "#2c3e50"; elide: Text.ElideRight }
                    }
                }
            }
            Rectangle { radius: 8; color: "#f0f5ff"; border.color: "#adc6ff"; width: parent.width/3-6; height: 120
                Column { anchors.fill: parent; anchors.margins: 10; spacing: 6
                    Text { text: "用户策略"; font.bold: true; color: "#1d39c4" }
                    Row { spacing: 12
                        Text { text: "最小密码长度:"; color: "#7f8c8d" }
                        Text { text: String(systemStateViewModel.userPolicyState.minPasswordLength || "-"); color: "#2c3e50" }
                    }
                    Row { spacing: 12
                        Text { text: "Token过期(小时):"; color: "#7f8c8d" }
                        Text { text: String(systemStateViewModel.userPolicyState.tokenExpiryHours || "-"); color: "#2c3e50" }
                    }
                }
            }
        }

        GroupBox { title: "设备摘要"; width: parent.width
            implicitHeight: 160; height: 160
            Column {
                anchors.fill: parent; anchors.margins: 8; spacing: 6
                Row { spacing: 16
                    Text { text: "ID"; font.bold: true; width: parent.width*0.35 }
                    Text { text: "State"; font.bold: true; width: parent.width*0.2 }
                    Text { text: "Connected"; font.bold: true; width: parent.width*0.15 }
                    Text { text: "Err"; font.bold: true; width: parent.width*0.3 }
                }
                Repeater {
                    model: systemStateViewModel.deviceSummary()
                    delegate: Row {
                        spacing: 16
                        property bool ok: (model.connected === true || model.connected === 1)
                        property bool hasErr: (model.err && model.err !== "")
                        Text { text: model.id; width: parent.width*0.35; color: hasErr ? "#e74c3c" : "#2c3e50" }
                        Text { text: model.state; width: parent.width*0.2; color: ok ? "#27ae60" : "#7f8c8d" }
                        Rectangle { width: parent.width*0.15; height: 20; radius: 3; color: ok ? "#e8f8f2" : "#fdecea"
                            Text { anchors.centerIn: parent; text: ok ? "在线" : "离线"; color: ok ? "#1e8449" : "#c0392b" }
                        }
                        Text { text: (model.err || ""); width: parent.width*0.3; color: hasErr ? "#e74c3c" : "#7f8c8d"; elide: Text.ElideRight }
                    }
                }
            }
        }
        // 详细 JSON 已移除，如需调试可后续增加折叠面板
        Keys.onEscapePressed: root.backRequested()
    }
}


