import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import QtQuick.Scene3D 2.15
import Qt3D.Core 2.0
import Qt3D.Render 2.0
import Qt3D.Input 2.0
import Qt3D.Extras 2.0
import Qt3D.Logic 2.0

/*
 * OperationalThreeDView: 精简版3D视图（用于操作界面）
 * - 复用 threeDViewModel / threeDSceneAdapter
 * - 自动加载模型与映射
 * - 支持触摸与拖拽旋转/缩放
 */
Item {
    id: root
    anchors.fill: parent

    property string modelSource: ""
    property string mappingPath: "config/3d_mapping.json"

    // 相机参数
    property real camDistance: 12
    property real cameraYaw: 0        // 水平角度
    property real cameraPitch: 0      // 垂直角度
    property real dragSensitivity: 0.12

    Component.onCompleted: {
        // 从配置读取模型路径
        if (typeof configManager !== 'undefined') {
            var config = configManager.getConfig()
            if (config && config.paths && config.paths.model) {
                modelSource = config.paths.model
                console.log("从配置读取3D模型路径:", modelSource)
            }
        }
        
        // 如果配置中没有路径，使用默认 qrc 路径
        if (modelSource === "") {
            modelSource = "qrc:/models/MainAssembly_fixed.fbx"
            console.log("使用默认3D模型路径:", modelSource)
        }
        
        if (typeof threeDViewModel !== 'undefined') {
            threeDViewModel.initialize()
        }
        // 自动加载模型
        loader.source = modelSource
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

    // 3D 场景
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
                    DirectionalLight { color: "white"; intensity: 1.2; worldDirection: Qt.vector3d(-1,-1,-1) }
                ]
            }
            Entity {
                components: [
                    DirectionalLight { color: "white"; intensity: 0.6; worldDirection: Qt.vector3d(1,1,1) }
                ]
            }

            // 机器根节点
            Entity {
                id: machineEntity
                components: [
                    Transform { id: machineXf },
                    SceneLoader {
                        id: loader
                        onStatusChanged: {
                            if (status === SceneLoader.Ready) {
                                // 优先加载映射
                                if (typeof threeDViewModel !== 'undefined') {
                                    threeDViewModel.loadMapping(mappingPath)
                                }
                                // 设置根实体
                                threeDSceneAdapter.setRootEntity(machineEntity)
                                // 矫正模型
                                if (machineXf) {
                                    machineXf.rotationX = 90
                                    machineXf.scale = 0.01
                                }
                                // 同步一次当前状态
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

    // 触摸与拖拽交互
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
                var dx = touchPoints[0].x - touchPoints[0].previousX
                var dy = touchPoints[0].y - touchPoints[0].previousY
                root.cameraYaw = root.wrapYaw(root.cameraYaw - dx * root.dragSensitivity)
                root.cameraPitch = root.clampPitch(root.cameraPitch - dy * root.dragSensitivity)
            } else if (touchPoints.length === 2) {
                var dx2 = touchPoints[1].x - touchPoints[0].x
                var dy2 = touchPoints[1].y - touchPoints[0].y
                var newDist = Math.sqrt(dx2*dx2 + dy2*dy2)
                if (lastDist > 0) {
                    var scale = newDist / lastDist
                    root.camDistance = Math.max(2, Math.min(60, root.camDistance / scale))
                }
                lastDist = newDist
            }
        }
    }
}
