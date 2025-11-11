import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import QtQuick.Scene3D 2.15
import Qt3D.Core 2.0
import Qt3D.Render 2.0
import Qt3D.Input 2.0
import Qt3D.Extras 2.0
import Qt3D.Logic 2.0

Page {
    id: root
    title: "三维视图（开发）"

    signal backRequested()

    property alias modelSource: modelSourceField.text
    property alias mappingPath: mappingField.text

    // 相机参数
    property real camDistance: 10
    property real cameraYaw: 0        // 水平角度
    property real cameraPitch: 0      // 垂直角度
    // 视角步进（度/次）
    property real cameraStepDeg: 5
    // 拖动灵敏度
    property real dragSensitivity: 0.1
    
    // 初始化
    Component.onCompleted: {
        if (typeof threeDViewModel !== 'undefined') {
            threeDViewModel.initialize()
        }
        // 自动加载模型，避免必须手动点击按钮
        loader.source = modelSourceField.text
    }

    function clampPitch(p) {
        if (p > 89) return 89
        if (p < -89) return -89
        return p
    }
    function wrapYaw(y) {
        if (y > 180) return y - 360
        if (y < -180) return y + 360
        return y
    }
    function moveLeft()  { cameraYaw   = wrapYaw(cameraYaw - cameraStepDeg) }
    function moveRight() { cameraYaw   = wrapYaw(cameraYaw + cameraStepDeg) }
    function moveUp()    { cameraPitch = clampPitch(cameraPitch + cameraStepDeg) }
    function moveDown()  { cameraPitch = clampPitch(cameraPitch - cameraStepDeg) }
    
    function setView(name) {
        // 基于模型已矫正（rotationX=90°），标准球坐标系
        switch(name) {
        case "front":
            cameraYaw = 0; cameraPitch = 0; break       // 前视：水平平视
        case "back":
            cameraYaw = 180; cameraPitch = 0; break     // 后视：水平转180°
        case "left":
            cameraYaw = -90; cameraPitch = 0; break     // 左视：水平转-90°
        case "right":
            cameraYaw = 90; cameraPitch = 0; break      // 右视：水平转90°
        case "top":
            cameraYaw = 0; cameraPitch = 89; break      // 俯视：从上往下
        case "bottom":
            cameraYaw = 0; cameraPitch = -89; break     // 仰视：从下往上
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 10
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Button { text: "返回"; onClicked: root.backRequested() }

            TextField { 
                id: modelSourceField
                Layout.fillWidth: true
                placeholderText: "模型文件（glb/fbx）qrc或路径"
                text: "qrc:/models/MainAssembly_fixed.fbx"
            }
            Button { text: "加载模型"; onClicked: loader.source = modelSourceField.text }

            TextField { 
                id: mappingField
                Layout.preferredWidth: 320
                placeholderText: "映射JSON路径"
                text: "config/3d_mapping.json"
            }
            Button { text: "加载映射"; onClicked: threeDViewModel.loadMapping(mappingField.text) }
            
            Button { text: "前视"; onClicked: setView("front") }
            Button { text: "后视"; onClicked: setView("back") }
            Button { text: "左视"; onClicked: setView("left") }
            Button { text: "右视"; onClicked: setView("right") }
            Button { text: "俯视"; onClicked: setView("top") }
            Button { text: "仰视"; onClicked: setView("bottom") }
        }

        // 相机角度调节
        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            Label { text: "距离" }
            Slider { 
                from: 2; to: 60
                value: root.camDistance
                onValueChanged: root.camDistance = value
                Layout.preferredWidth: 200
            }
            Label { text: (Math.round(root.camDistance*10)/10) + " m" }
            
            Label { text: "水平角度(Yaw)" }
            Slider { 
                from: -180; to: 180; stepSize: 1
                value: root.cameraYaw
                onValueChanged: root.cameraYaw = value
                Layout.preferredWidth: 400
            }
            Label { text: Math.round(root.cameraYaw) + "°"; font.bold: true; color: "lime"; Layout.preferredWidth: 60 }
            
            Label { text: "垂直角度(Pitch)" }
            Slider { 
                from: -90; to: 90; stepSize: 1
                value: root.cameraPitch
                onValueChanged: root.cameraPitch = value
                Layout.preferredWidth: 400
            }
            Label { text: Math.round(root.cameraPitch) + "°"; font.bold: true; color: "lime"; Layout.preferredWidth: 60 }
        }

        // 视角方向控制 + 速度调节（只改变单一角度）
        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            Label { text: "视角步进(°/次)" }
            Slider { from: 1; to: 30; stepSize: 1; value: root.cameraStepDeg; onValueChanged: root.cameraStepDeg = value; Layout.preferredWidth: 180 }
            Label { text: Math.round(root.cameraStepDeg) + "°"; Layout.preferredWidth: 40 }
            
            Label { text: "拖动灵敏度" }
            Slider { from: 0.05; to: 1.0; stepSize: 0.05; value: root.dragSensitivity; onValueChanged: root.dragSensitivity = value; Layout.preferredWidth: 180 }
            Label { text: root.dragSensitivity.toFixed(2); Layout.preferredWidth: 40 }

            Item { width: 20 }
            Label { text: "方向控制" }
            RowLayout {
                spacing: 6
                ColumnLayout {
                    spacing: 6
                    Button { text: "↑"; onClicked: root.moveUp(); Layout.preferredWidth: 50 }
                    RowLayout {
                        spacing: 6
                        Button { text: "←"; onClicked: root.moveLeft(); Layout.preferredWidth: 50 }
                        Button { text: "→"; onClicked: root.moveRight(); Layout.preferredWidth: 50 }
                    }
                    Button { text: "↓"; onClicked: root.moveDown(); Layout.preferredWidth: 50 }
                }
            }
            // 键盘快捷键
            Shortcut { sequence: Qt.Key_Left;  onActivated: root.moveLeft() }
            Shortcut { sequence: Qt.Key_Right; onActivated: root.moveRight() }
            Shortcut { sequence: Qt.Key_Up;    onActivated: root.moveUp() }
            Shortcut { sequence: Qt.Key_Down;  onActivated: root.moveDown() }
        }
        
        // 设备测试控制面板
        GroupBox {
            title: "设备测试控制（手动）"
            Layout.fillWidth: true
            visible: typeof threeDViewModel !== 'undefined'
            
            ColumnLayout {
                anchors.fill: parent
                
                // 电机测试
                RowLayout {
                    Label { text: "电机1位置:" }
                    Slider { 
                        id: motor1Slider
                        from: -1000; to: 1000; value: 0
                        Layout.preferredWidth: 200
                        onValueChanged: {
                            if (typeof threeDViewModel !== 'undefined') {
                                threeDViewModel.manualUpdateMotor(1, value)
                            }
                        }
                    }
                    Label { text: Math.round(motor1Slider.value) }
                }
                
                // 油缸测试
                RowLayout {
                    Label { text: "油缸1位置:" }
                    Slider { 
                        id: cylinder1Slider
                        from: 0; to: 150; value: 0
                        Layout.preferredWidth: 200
                        onValueChanged: {
                            if (typeof threeDViewModel !== 'undefined') {
                                threeDViewModel.manualUpdateCylinder(1, value)
                            }
                        }
                    }
                    Label { text: Math.round(cylinder1Slider.value) + " mm" }
                }
                
                RowLayout {
                    CheckBox {
                        id: autoUpdateCheckBox
                        text: "自动更新（监听实际设备数据）"
                        checked: typeof threeDViewModel !== 'undefined' ? threeDViewModel.autoUpdate : true
                        onCheckedChanged: {
                            if (typeof threeDViewModel !== 'undefined') {
                                threeDViewModel.autoUpdate = checked
                            }
                        }
                    }
                    
                    Label {
                        text: typeof threeDSceneAdapter !== 'undefined' ? 
                              ("已映射: " + threeDSceneAdapter.motorCount + "电机, " + threeDSceneAdapter.cylinderCount + "油缸") : ""
                        color: "lime"
                    }
                }
            }
        }

        // 3D 场景容器，支持触摸手势
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true
            
            Scene3D {
                id: scene3d
                anchors.fill: parent
                aspects: ["input","logic","render"]
                multisample: true
                focus: true

            Entity {
                id: root3d
                components: [
                    RenderSettings { 
                        activeFrameGraph: ForwardRenderer { 
                            clearColor: "#202225"
                            camera: camera 
                        } 
                    },
                    InputSettings { }
                ]

                Camera {
                    id: camera
                    position: Qt.vector3d(0, 20, 60)
                    viewCenter: Qt.vector3d(0, 0, 0)
                    upVector: Qt.vector3d(0, 1, 0)
                    projectionType: CameraLens.PerspectiveProjection
                    fieldOfView: 45
                    nearPlane: 0.01
                    farPlane: 2000
                }

                // 标准球坐标相机
                FrameAction {
                    onTriggered: {
                        var yawRad = root.cameraYaw * Math.PI / 180.0
                        var pitchRad = root.cameraPitch * Math.PI / 180.0
                        var r = root.camDistance
                        
                        // 标准球坐标公式
                        var x = r * Math.cos(pitchRad) * Math.sin(yawRad)
                        var y = r * Math.sin(pitchRad)
                        var z = r * Math.cos(pitchRad) * Math.cos(yawRad)
                        
                        camera.viewCenter = Qt.vector3d(0, 0, 0)
                        camera.position = Qt.vector3d(x, y, z)
                        camera.upVector = Qt.vector3d(0, 1, 0)
                    }
                }

                Entity { 
                    components: [ 
                        DirectionalLight { 
                            color: "white"
                            intensity: 1.2
                            worldDirection: Qt.vector3d(-1,-1,-1) 
                        } 
                    ] 
                }
                
                Entity { 
                    components: [ 
                        DirectionalLight { 
                            color: "white"
                            intensity: 0.6
                            worldDirection: Qt.vector3d(1,1,1) 
                        } 
                    ] 
                }

                Entity {
                    id: machineEntity
                    components: [ 
                        Transform { id: machineXf },
                        SceneLoader { 
                            id: loader
                            onStatusChanged: {
                                if (status === SceneLoader.Ready) {
                                    // 先确保映射已加载（避免先设root导致未映射）
                                    if (typeof threeDViewModel !== 'undefined') {
                                        threeDViewModel.loadMapping(mappingField.text)
                                    }
                                    threeDSceneAdapter.setRootEntity(machineEntity)
                                    
                                    if (machineXf) {
                                        machineXf.rotationX = 90
                                    }
                                    
                                    if (typeof threeDViewModel !== 'undefined') {
                                        threeDViewModel.syncAllFromState()
                                    }
                                }
                            }
                        }
                    ]
                }
            }
            }
            
            // 触摸手势控制（降低灵敏度）
            MultiPointTouchArea {
                anchors.fill: parent
                minimumTouchPoints: 1
                maximumTouchPoints: 2
                
                property real lastDist: 0
                
                onPressed: {
                    if (touchPoints.length === 2) {
                        var dx = touchPoints[1].x - touchPoints[0].x
                        var dy = touchPoints[1].y - touchPoints[0].y
                        lastDist = Math.sqrt(dx*dx + dy*dy)
                    }
                }
                
                onUpdated: {
                    if (touchPoints.length === 1) {
                        // 单指拖动：旋转视角（使用可调灵敏度）
                        var dx = touchPoints[0].x - touchPoints[0].previousX
                        var dy = touchPoints[0].y - touchPoints[0].previousY
                        root.cameraYaw = root.wrapYaw(root.cameraYaw - dx * root.dragSensitivity)
                        root.cameraPitch = root.clampPitch(root.cameraPitch - dy * root.dragSensitivity)
                    } else if (touchPoints.length === 2) {
                        // 双指缩放：改变距离
                        var dx = touchPoints[1].x - touchPoints[0].x
                        var dy = touchPoints[1].y - touchPoints[0].y
                        var newDist = Math.sqrt(dx*dx + dy*dy)
                        if (lastDist > 0) {
                            var scale = newDist / lastDist
                            root.camDistance = Math.max(2, Math.min(60, root.camDistance / scale))
                        }
                        lastDist = newDist
                    }
                }
            }
        }
    }
}
