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
    property real camDistance: 2.5
    property real cameraYaw: 0        // 水平角度
    property real cameraPitch: 0      // 垂直角度
    // 视角步进（度/次）
    property real cameraStepDeg: 5
    // 拖动灵敏度
    property real dragSensitivity: 0.1
    // 模型中心点偏移（用于调整视角对准模型中心）
    property real modelCenterY: -0.5   // 模型中心Y轴偏移
    
    // 初始化
    Component.onCompleted: {
        if (typeof threeDViewModel !== 'undefined') {
            threeDViewModel.initialize()
        }
        // 默认使用 Assimp 加载模型
        useAssimpCheckbox.checked = true
        Qt.callLater(function() {
            if (typeof threeDViewModel !== 'undefined') {
                console.log("[ThreeDView] 默认使用 Assimp 加载模型")
                threeDViewModel.loadModelWithAssimp(modelSourceField.text, assimpModelEntity)
            }
        })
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
                text: "qrc:/models/Assembly_Machine.fbx"
            }
            Button { 
                text: "SceneLoader" 
                onClicked: {
                    useAssimpCheckbox.checked = false
                    loader.source = modelSourceField.text 
                }
            }
            Button { 
                text: "Assimp加载"
                highlighted: true
                onClicked: {
                    useAssimpCheckbox.checked = true
                    if (typeof threeDViewModel !== 'undefined') {
                        // 使用 Assimp 加载模型
                        threeDViewModel.loadModelWithAssimp(modelSourceField.text, assimpModelEntity)
                    }
                }
            }
            CheckBox {
                id: useAssimpCheckbox
                text: "使用Assimp"
                checked: false
            }

            TextField { 
                id: mappingField
                Layout.preferredWidth: 250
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
                from: 0.5; to: 60
                value: root.camDistance
                onValueChanged: root.camDistance = value
                Layout.preferredWidth: 150
            }
            Label { text: (Math.round(root.camDistance*10)/10) + " m"; Layout.preferredWidth: 50 }
            
            Label { text: "水平角度" }
            Slider { 
                from: -180; to: 180; stepSize: 1
                value: root.cameraYaw
                onValueChanged: root.cameraYaw = value
                Layout.preferredWidth: 300
            }
            Label { text: Math.round(root.cameraYaw) + "°"; font.bold: true; color: "lime"; Layout.preferredWidth: 50 }
            
            Label { text: "垂直角度" }
            Slider { 
                from: -90; to: 90; stepSize: 1
                value: root.cameraPitch
                onValueChanged: root.cameraPitch = value
                Layout.preferredWidth: 300
            }
            Label { text: Math.round(root.cameraPitch) + "°"; font.bold: true; color: "lime"; Layout.preferredWidth: 50 }
            
            Label { text: "中心偏移" }
            Slider { 
                from: -2; to: 2; stepSize: 0.1
                value: root.modelCenterY
                onValueChanged: root.modelCenterY = value
                Layout.preferredWidth: 100
            }
            Label { text: root.modelCenterY.toFixed(1); font.bold: true; color: "cyan"; Layout.preferredWidth: 40 }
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
        
        // 电机测试控制面板（使用配置文件中的映射）
        GroupBox {
            id: motorTestPanel
            title: "电机测试控制（手动） - Assimp模式 - 使用配置文件映射"
            Layout.fillWidth: true
            visible: typeof threeDViewModel !== 'undefined' && useAssimpCheckbox.checked
            
            GridLayout {
                anchors.fill: parent
                columns: 3
                rowSpacing: 8
                columnSpacing: 10
                
                // 第一行：电机1-3
                // 电机1
                ColumnLayout {
                    spacing: 4
                    RowLayout {
                        spacing: 4
                        Label { text: "M1肩:"; font.pixelSize: 11; Layout.preferredWidth: 50 }
                        Label { 
                            text: typeof threeDViewModel !== 'undefined' && threeDViewModel.hasMotorMapping(1) ? 
                                  ("轴:" + threeDViewModel.getMotorAxis(1)) : "轴:z"; 
                            font.pixelSize: 9; Layout.preferredWidth: 35; color: "gray"
                        }
                        Label { 
                            text: {
                                var unit = (typeof threeDViewModel !== 'undefined' && threeDViewModel.hasMotorMapping(1) && 
                                           threeDViewModel.getMotorTransformType(1) === "translation") ? "mm" : "°";
                                return Math.round(motor1Slider.value) + unit;
                            }
                            Layout.preferredWidth: 45; font.pixelSize: 10; font.bold: true
                        }
                        Button { text: "0"; Layout.preferredWidth: 30; onClicked: motor1Slider.value = 0 }
                    }
                    Slider { 
                        id: motor1Slider
                        from: -90; to: 90; value: 0
                        Layout.fillWidth: true
                        onValueChanged: { 
                            if (typeof threeDViewModel !== 'undefined' && useAssimpCheckbox.checked && threeDViewModel.hasMotorMapping(1)) {
                                var nodeName = threeDViewModel.getMotorNodeName(1);
                                var axis = threeDViewModel.getMotorAxis(1);
                                var transformType = threeDViewModel.getMotorTransformType(1);
                                if (transformType === "translation") {
                                    threeDViewModel.setNodeTranslation(nodeName, axis, value / 1000.0);
                                } else {
                                    threeDViewModel.setNodeRotation(nodeName, axis, value);
                                }
                            }
                        }
                    }
                }
                
                // 电机2
                ColumnLayout {
                    spacing: 4
                    RowLayout {
                        spacing: 4
                        Label { text: "M2肘:"; font.pixelSize: 11; Layout.preferredWidth: 50 }
                        Label { 
                            text: typeof threeDViewModel !== 'undefined' && threeDViewModel.hasMotorMapping(2) ? 
                                  ("轴:" + threeDViewModel.getMotorAxis(2)) : "轴:x"; 
                            font.pixelSize: 9; Layout.preferredWidth: 35; color: "gray"
                        }
                        Label { 
                            text: {
                                var unit = (typeof threeDViewModel !== 'undefined' && threeDViewModel.hasMotorMapping(2) && 
                                           threeDViewModel.getMotorTransformType(2) === "translation") ? "mm" : "°";
                                return Math.round(motor2Slider.value) + unit;
                            }
                            Layout.preferredWidth: 45; font.pixelSize: 10; font.bold: true
                        }
                        Button { text: "0"; Layout.preferredWidth: 30; onClicked: motor2Slider.value = 0 }
                    }
                    Slider { 
                        id: motor2Slider
                        from: -135; to: 135; value: 0
                        Layout.fillWidth: true
                        onValueChanged: { 
                            if (typeof threeDViewModel !== 'undefined' && useAssimpCheckbox.checked && threeDViewModel.hasMotorMapping(2)) {
                                var nodeName = threeDViewModel.getMotorNodeName(2);
                                var axis = threeDViewModel.getMotorAxis(2);
                                var transformType = threeDViewModel.getMotorTransformType(2);
                                if (transformType === "translation") {
                                    threeDViewModel.setNodeTranslation(nodeName, axis, value / 1000.0);
                                } else {
                                    threeDViewModel.setNodeRotation(nodeName, axis, value);
                                }
                            }
                        }
                    }
                }
                
                // 电机3
                ColumnLayout {
                    spacing: 4
                    RowLayout {
                        spacing: 4
                        Label { text: "M3腕:"; font.pixelSize: 11; Layout.preferredWidth: 50 }
                        Label { 
                            text: typeof threeDViewModel !== 'undefined' && threeDViewModel.hasMotorMapping(3) ? 
                                  ("轴:" + threeDViewModel.getMotorAxis(3)) : "轴:x"; 
                            font.pixelSize: 9; Layout.preferredWidth: 35; color: "gray"
                        }
                        Label { 
                            text: {
                                var unit = (typeof threeDViewModel !== 'undefined' && threeDViewModel.hasMotorMapping(3) && 
                                           threeDViewModel.getMotorTransformType(3) === "translation") ? "mm" : "°";
                                return Math.round(motor3Slider.value) + unit;
                            }
                            Layout.preferredWidth: 45; font.pixelSize: 10; font.bold: true
                        }
                        Button { text: "0"; Layout.preferredWidth: 30; onClicked: motor3Slider.value = 0 }
                    }
                    Slider { 
                        id: motor3Slider
                        from: -180; to: 180; value: 0
                        Layout.fillWidth: true
                        onValueChanged: { 
                            if (typeof threeDViewModel !== 'undefined' && useAssimpCheckbox.checked && threeDViewModel.hasMotorMapping(3)) {
                                var nodeName = threeDViewModel.getMotorNodeName(3);
                                var axis = threeDViewModel.getMotorAxis(3);
                                var transformType = threeDViewModel.getMotorTransformType(3);
                                if (transformType === "translation") {
                                    threeDViewModel.setNodeTranslation(nodeName, axis, value / 1000.0);
                                } else {
                                    threeDViewModel.setNodeRotation(nodeName, axis, value);
                                }
                            }
                        }
                    }
                }
                
                // 第二行：电机4-6
                // 电机4
                ColumnLayout {
                    spacing: 4
                    RowLayout {
                        spacing: 4
                        Label { text: "M4爪:"; font.pixelSize: 11; Layout.preferredWidth: 50 }
                        Label { 
                            text: typeof threeDViewModel !== 'undefined' && threeDViewModel.hasMotorMapping(4) ? 
                                  ("轴:" + threeDViewModel.getMotorAxis(4)) : "轴:x"; 
                            font.pixelSize: 9; Layout.preferredWidth: 35; color: "gray"
                        }
                        Label { 
                            text: {
                                var unit = (typeof threeDViewModel !== 'undefined' && threeDViewModel.hasMotorMapping(4) && 
                                           threeDViewModel.getMotorTransformType(4) === "translation") ? "mm" : "°";
                                return Math.round(motor4Slider.value) + unit;
                            }
                            Layout.preferredWidth: 45; font.pixelSize: 10; font.bold: true
                        }
                        Button { text: "0"; Layout.preferredWidth: 30; onClicked: motor4Slider.value = 0 }
                    }
                    Slider { 
                        id: motor4Slider
                        from: -100; to: 100; value: 0
                        Layout.fillWidth: true
                        onValueChanged: { 
                            if (typeof threeDViewModel !== 'undefined' && useAssimpCheckbox.checked && threeDViewModel.hasMotorMapping(4)) {
                                var nodeName = threeDViewModel.getMotorNodeName(4);
                                var axis = threeDViewModel.getMotorAxis(4);
                                var transformType = threeDViewModel.getMotorTransformType(4);
                                if (transformType === "translation") {
                                    threeDViewModel.setNodeTranslation(nodeName, axis, value / 1000.0);
                                } else {
                                    threeDViewModel.setNodeRotation(nodeName, axis, value);
                                }
                            }
                        }
                    }
                }
                
                // 电机5
                ColumnLayout {
                    spacing: 4
                    RowLayout {
                        spacing: 4
                        Label { text: "M5转:"; font.pixelSize: 11; Layout.preferredWidth: 50 }
                        Label { 
                            text: typeof threeDViewModel !== 'undefined' && threeDViewModel.hasMotorMapping(5) ? 
                                  ("轴:" + threeDViewModel.getMotorAxis(5)) : "轴:z"; 
                            font.pixelSize: 9; Layout.preferredWidth: 35; color: "gray"
                        }
                        Label { 
                            text: {
                                var unit = (typeof threeDViewModel !== 'undefined' && threeDViewModel.hasMotorMapping(5) && 
                                           threeDViewModel.getMotorTransformType(5) === "translation") ? "mm" : "°";
                                return Math.round(motor5Slider.value) + unit;
                            }
                            Layout.preferredWidth: 45; font.pixelSize: 10; font.bold: true
                        }
                        Button { text: "0"; Layout.preferredWidth: 30; onClicked: motor5Slider.value = 0 }
                    }
                    Slider { 
                        id: motor5Slider
                        from: -360; to: 360; value: 0
                        Layout.fillWidth: true
                        onValueChanged: { 
                            if (typeof threeDViewModel !== 'undefined' && useAssimpCheckbox.checked && threeDViewModel.hasMotorMapping(5)) {
                                var nodeName = threeDViewModel.getMotorNodeName(5);
                                var axis = threeDViewModel.getMotorAxis(5);
                                var transformType = threeDViewModel.getMotorTransformType(5);
                                if (transformType === "translation") {
                                    threeDViewModel.setNodeTranslation(nodeName, axis, value / 1000.0);
                                } else {
                                    threeDViewModel.setNodeRotation(nodeName, axis, value);
                                }
                            }
                        }
                    }
                }
                
                // 电机6
                ColumnLayout {
                    spacing: 4
                    RowLayout {
                        spacing: 4
                        Label { text: "M6 Z:"; font.pixelSize: 11; Layout.preferredWidth: 50 }
                        Label { 
                            text: typeof threeDViewModel !== 'undefined' && threeDViewModel.hasMotorMapping(6) ? 
                                  ("轴:" + threeDViewModel.getMotorAxis(6)) : "轴:x"; 
                            font.pixelSize: 9; Layout.preferredWidth: 35; color: "gray"
                        }
                        Label { 
                            text: {
                                var unit = (typeof threeDViewModel !== 'undefined' && threeDViewModel.hasMotorMapping(6) && 
                                           threeDViewModel.getMotorTransformType(6) === "translation") ? "mm" : "°";
                                return Math.round(motor6Slider.value) + unit;
                            }
                            Layout.preferredWidth: 45; font.pixelSize: 10; font.bold: true
                        }
                        Button { text: "0"; Layout.preferredWidth: 30; onClicked: motor6Slider.value = 0 }
                    }
                    Slider { 
                        id: motor6Slider
                        from: -100; to: 100; value: 0
                        Layout.fillWidth: true
                        onValueChanged: { 
                            if (typeof threeDViewModel !== 'undefined' && useAssimpCheckbox.checked && threeDViewModel.hasMotorMapping(6)) {
                                var nodeName = threeDViewModel.getMotorNodeName(6);
                                var axis = threeDViewModel.getMotorAxis(6);
                                var transformType = threeDViewModel.getMotorTransformType(6);
                                if (transformType === "translation") {
                                    threeDViewModel.setNodeTranslation(nodeName, axis, value / 1000.0);
                                } else {
                                    threeDViewModel.setNodeRotation(nodeName, axis, value);
                                }
                            }
                        }
                    }
                }
                
                // 第三行：控制按钮
                RowLayout {
                    Layout.columnSpan: 3
                    Layout.fillWidth: true
                    spacing: 10
                    Item { Layout.fillWidth: true } // 左侧占位
                    Button { 
                        text: "全部归零"
                        Layout.preferredWidth: 100
                        onClicked: { 
                            motor1Slider.value = 0
                            motor2Slider.value = 0
                            motor3Slider.value = 0
                            motor4Slider.value = 0
                            motor5Slider.value = 0
                            motor6Slider.value = 0
                        }
                    }
                    CheckBox { 
                        id: autoUpdateCheckBox
                        text: "自动更新"
                        font.pixelSize: 10
                        checked: typeof threeDViewModel !== 'undefined' ? threeDViewModel.autoUpdate : true
                        onCheckedChanged: { 
                            if (typeof threeDViewModel !== 'undefined') {
                                threeDViewModel.autoUpdate = checked
                            }
                        }
                    }
                    Item { Layout.fillWidth: true } // 右侧占位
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
                        
                        // 标准球坐标公式，相机位置相对于模型中心
                        var x = r * Math.cos(pitchRad) * Math.sin(yawRad)
                        var y = r * Math.sin(pitchRad) + root.modelCenterY
                        var z = r * Math.cos(pitchRad) * Math.cos(yawRad)
                        
                        // 视角中心指向模型中心
                        camera.viewCenter = Qt.vector3d(0, root.modelCenterY, 0)
                        camera.position = Qt.vector3d(x, y, z)
                        camera.upVector = Qt.vector3d(0, 1, 0)
                    }
                }

                // 主方向光（增强亮度）
                Entity { 
                    components: [ 
                        DirectionalLight { 
                            color: "white"
                            intensity: 2.0
                            worldDirection: Qt.vector3d(-1,-1,-1) 
                        } 
                    ] 
                }
                
                // 辅助方向光（从另一侧照亮）
                Entity { 
                    components: [ 
                        DirectionalLight { 
                            color: "white"
                            intensity: 1.5
                            worldDirection: Qt.vector3d(1,1,1) 
                        } 
                    ] 
                }
                
                // 环境光（让所有地方都亮）
                Entity {
                    components: [
                        DirectionalLight {
                            color: "white"
                            intensity: 0.8
                            worldDirection: Qt.vector3d(0, -1, 0)
                        }
                    ]
                }

                // ============ SceneLoader 模式（旧方式，Transform 控制有问题）============
                Entity {
                    id: machineEntity
                    enabled: !useAssimpCheckbox.checked  // 只在不使用 Assimp 时启用
                    components: [ 
                        Transform { id: machineXf },
                        SceneLoader { 
                            id: loader
                            onStatusChanged: {
                                if (status === SceneLoader.Ready) {
                                    // 先设置根实体（解析节点树）
                                    if (typeof threeDViewModel !== 'undefined' && threeDViewModel.sceneAdapter) {
                                        threeDViewModel.sceneAdapter.setRootEntity(machineEntity)
                                    }
                                    // 然后加载映射配置
                                    if (typeof threeDViewModel !== 'undefined') {
                                        threeDViewModel.loadMapping(mappingField.text)
                                    }
                                    
                                    if (machineXf) {
                                        machineXf.rotationX = 0
                                    }
                                    
                                    if (typeof threeDViewModel !== 'undefined') {
                                        threeDViewModel.syncAllFromState()
                                    }
                                }
                            }
                        }
                    ]
                }
                
                // ============ Assimp 模式（新方式，完全控制 Transform）============
                Entity {
                    id: assimpModelEntity
                    enabled: useAssimpCheckbox.checked  // 只在使用 Assimp 时启用
                    components: [
                        Transform { 
                            id: assimpModelTransform
                            rotationX: 90  // 矫正 FBX 坐标系
                        }
                    ]
                    // Assimp 加载的模型会作为这个 Entity 的子节点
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
