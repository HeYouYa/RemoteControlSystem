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
 * - 使用 Assimp 加载模型，完全控制 Transform
 * - 自动加载模型与映射
 * - 支持触摸与拖拽旋转/缩放
 */
Item {
    id: root
    anchors.fill: parent

    property string modelSource: "qrc:/models/Assembly_Machine.fbx"
    property string mappingPath: "config/3d_mapping.json"

    // 相机参数 - 与开发者视图保持一致
    property real camDistance: 2.5        // 相机距离
    property real cameraYaw: 30          // 水平角度（初始斜视角）
    property real cameraPitch: 20        // 垂直角度（初始俯视角）
    property real dragSensitivity: 0.2   // 拖动灵敏度
    property real modelCenterY: -0.5      // 模型中心Y轴偏移（提高以看到底部）

    // 安全检查 threeDViewModel 是否可用
    function isViewModelValid() {
        try {
            return typeof threeDViewModel !== 'undefined' && threeDViewModel !== null
        } catch (e) {
            return false
        }
    }

    Component.onCompleted: {
        console.log("[3D-Op] OperationalThreeDView 初始化 (Assimp模式)")
        console.log("[3D-Op] 模型路径:", modelSource)
        
        // 初始化 threeDViewModel（如果可用）
        if (isViewModelValid()) {
            console.log("[3D-Op] threeDViewModel 可用，初始化...")
            threeDViewModel.initialize()
            
            // 延迟使用 Assimp 加载模型，确保 Scene3D 完全初始化
            Qt.callLater(function() {
                if (root && root.visible && isViewModelValid()) {
                    console.log("[3D-Op] 使用 Assimp 加载模型:", modelSource)
                    threeDViewModel.loadModelWithAssimp(modelSource, assimpModelEntity)
                    // 更新相机位置
                    root3d.updateCameraPosition()
                }
            })
        } else {
            console.log("[3D-Op] threeDViewModel 不可用")
        }
    }
    
    Component.onDestruction: {
        console.log("[3D-Op] OperationalThreeDView 销毁")
    }

    // 监听 threeDViewModel 变化
    Connections {
        target: typeof threeDViewModel !== 'undefined' ? threeDViewModel : null
        enabled: isViewModelValid()
        ignoreUnknownSignals: true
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
        aspects: ["render"]
        multisample: false
        focus: true
        enabled: root.visible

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

            // 相机位置更新函数
            function updateCameraPosition() {
                var yawRad = root.cameraYaw * Math.PI / 180.0
                var pitchRad = root.cameraPitch * Math.PI / 180.0
                var r = root.camDistance

                var x = r * Math.cos(pitchRad) * Math.sin(yawRad)
                var y = r * Math.sin(pitchRad) + root.modelCenterY
                var z = r * Math.cos(pitchRad) * Math.cos(yawRad)

                // 视角中心指向模型中心
                camera.viewCenter = Qt.vector3d(0, root.modelCenterY, 0)
                camera.position = Qt.vector3d(x, y, z)
                camera.upVector = Qt.vector3d(0, 1, 0)
            }
            
            Component.onCompleted: {
                updateCameraPosition()
            }

            // 主方向光
            Entity {
                components: [
                    DirectionalLight { 
                        color: "white"
                        intensity: 1.5
                        worldDirection: Qt.vector3d(-1,-1,-1) 
                    }
                ]
            }
            
            // 辅助方向光（从另一侧照亮）
            Entity {
                components: [
                    DirectionalLight { 
                        color: "white"
                        intensity: 1.2
                        worldDirection: Qt.vector3d(1,1,1) 
                    }
                ]
            }
            
            // 环境光（让所有地方都亮，无论什么视角）
            Entity {
                components: [
                    DirectionalLight { 
                        color: "white"
                        intensity: 0.6
                        worldDirection: Qt.vector3d(0,1,0) 
                    }
                ]
            }
            
            // 底部补光（照亮底部）
            Entity {
                components: [
                    DirectionalLight { 
                        color: "white"
                        intensity: 0.4
                        worldDirection: Qt.vector3d(0,-1,0) 
                    }
                ]
            }

            // Assimp 模型根节点
            Entity {
                id: assimpModelEntity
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

    // 触摸与拖拽交互
    MultiPointTouchArea {
        anchors.fill: parent
        minimumTouchPoints: 1
        maximumTouchPoints: 2
        
        property real lastDist: 0
        property bool isPinching: false
        
        onPressed: function(touchPoints) {
            if (touchPoints.length === 2) {
                var dx = touchPoints[1].x - touchPoints[0].x
                var dy = touchPoints[1].y - touchPoints[0].y
                lastDist = Math.sqrt(dx*dx + dy*dy)
                isPinching = true
            } else {
                isPinching = false
                lastDist = 0
            }
        }
        
        onTouchUpdated: function(touchPoints) {
            if (touchPoints.length === 1 && !isPinching) {
                var dx = touchPoints[0].x - touchPoints[0].previousX
                var dy = touchPoints[0].y - touchPoints[0].previousY
                root.cameraYaw = root.wrapYaw(root.cameraYaw - dx * root.dragSensitivity)
                root.cameraPitch = root.clampPitch(root.cameraPitch - dy * root.dragSensitivity)
                root3d.updateCameraPosition()
            } else if (touchPoints.length === 2) {
                var dx2 = touchPoints[1].x - touchPoints[0].x
                var dy2 = touchPoints[1].y - touchPoints[0].y
                var newDist = Math.sqrt(dx2*dx2 + dy2*dy2)
                
                if (lastDist <= 0) {
                    lastDist = newDist
                    isPinching = true
                    return
                }
                
                if (newDist > 0 && lastDist > 0) {
                    var scale = newDist / lastDist
                    if (Math.abs(scale - 1.0) > 0.01) {
                        root.camDistance = Math.max(2, Math.min(60, root.camDistance / scale))
                        root3d.updateCameraPosition()
                    }
                }
                lastDist = newDist
            }
        }
        
        onReleased: function(touchPoints) {
            if (touchPoints.length === 0) {
                isPinching = false
                lastDist = 0
            } else if (touchPoints.length === 1) {
                isPinching = false
                lastDist = 0
            }
        }
    }
}
