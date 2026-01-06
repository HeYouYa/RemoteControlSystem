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

    // 相机参数 - 与开发者视图保持一致
    property real camDistance: 10        // 相机距离
    property real cameraYaw: 30          // 水平角度（初始斜视角）
    property real cameraPitch: 20        // 垂直角度（初始俯视角）
    property real dragSensitivity: 0.2   // 拖动灵敏度

    // 安全检查 threeDViewModel 是否可用
    function isViewModelValid() {
        try {
            return typeof threeDViewModel !== 'undefined' && threeDViewModel !== null
        } catch (e) {
            return false
        }
    }

    Component.onCompleted: {
        console.log("[3D] OperationalThreeDView 初始化")
        console.log("[3D] 传入的 modelSource:", modelSource)
        
        // 如果没有指定模型路径，使用默认路径
        if (modelSource === "") {
            modelSource = "qrc:/models/MainAssembly_fixed.fbx"
            console.log("[3D] 使用默认3D模型路径:", modelSource)
        }
        
        // 初始化 threeDViewModel（如果可用）
        if (isViewModelValid()) {
            console.log("[3D] threeDViewModel 可用，初始化...")
            threeDViewModel.initialize()
        } else {
            console.log("[3D] threeDViewModel 不可用，仅显示静态模型")
        }
        
        // 延迟设置 source，确保 Scene3D 完全初始化
        Qt.callLater(function() {
            // 再次检查组件是否仍然有效
            if (root && root.visible) {
                console.log("[3D] 延迟设置 loader.source =", modelSource)
                loader.source = modelSource
            }
        })
    }
    
    Component.onDestruction: {
        console.log("[3D] OperationalThreeDView 销毁")
        // 不要在销毁时访问 threeDViewModel，它可能已经被删除或设置为 null
    }

    // 监听 threeDViewModel 变化，当它变为 null 时停止访问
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
        // 只保留必要的 render aspect，减少系统负担
        aspects: ["render"]
        // 关闭多重采样抗锯齿以提升性能
        multisample: false
        focus: true
        // 只在可见时激活，避免后台渲染消耗资源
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
                // 初始位置会被 updateCameraPosition 覆盖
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
                var y = r * Math.sin(pitchRad)
                var z = r * Math.cos(pitchRad) * Math.cos(yawRad)

                camera.viewCenter = Qt.vector3d(0, 0, 0)
                camera.position = Qt.vector3d(x, y, z)
                camera.upVector = Qt.vector3d(0, 1, 0)
            }
            
            // 初始化时设置相机位置
            Component.onCompleted: {
                updateCameraPosition()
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
                            console.log("[3D] SceneLoader 状态变化:", status, 
                                        "None=0, Loading=1, Ready=2, Error=3")
                            
                            if (status === SceneLoader.Error) {
                                console.log("[3D] ❌ 模型加载失败! source:", source)
                            } else if (status === SceneLoader.Ready) {
                                console.log("[3D] ✅ 模型加载成功:", source)
                                // 矫正模型 - FBX模型通常是Y-up，需要旋转到Z-up
                                // 注意：不缩放模型，与开发者视图保持一致
                                if (machineXf) {
                                    machineXf.rotationX = 90
                                    console.log("[3D] 模型变换已应用: rotationX=90")
                                }
                                // 模型加载后更新相机位置
                                root3d.updateCameraPosition()
                                console.log("[3D] 相机位置已更新, distance:", root.camDistance, 
                                           "yaw:", root.cameraYaw, "pitch:", root.cameraPitch)
                                
                                // 加载映射并同步状态（如果 threeDViewModel 可用）
                                if (isViewModelValid()) {
                                    console.log("[3D] 加载映射文件:", mappingPath)
                                    threeDViewModel.loadMapping(mappingPath)
                                    // 同步当前电机/油缸状态到3D模型
                                    threeDViewModel.syncAllFromState()
                                    console.log("[3D] 状态同步完成")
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
        
        // 双指缩放状态
        property real lastDist: 0
        property bool isPinching: false
        
        onPressed: function(touchPoints) {
            // 当触摸点数量变化时重置状态
            if (touchPoints.length === 2) {
                var dx = touchPoints[1].x - touchPoints[0].x
                var dy = touchPoints[1].y - touchPoints[0].y
                lastDist = Math.sqrt(dx*dx + dy*dy)
                isPinching = true
                console.log("[3D] 双指缩放开始, 初始距离:", lastDist, "当前camDistance:", root.camDistance)
            } else {
                isPinching = false
                lastDist = 0
            }
        }
        
        onTouchUpdated: function(touchPoints) {
            if (touchPoints.length === 1 && !isPinching) {
                // 单指拖动旋转
                var dx = touchPoints[0].x - touchPoints[0].previousX
                var dy = touchPoints[0].y - touchPoints[0].previousY
                root.cameraYaw = root.wrapYaw(root.cameraYaw - dx * root.dragSensitivity)
                root.cameraPitch = root.clampPitch(root.cameraPitch - dy * root.dragSensitivity)
                root3d.updateCameraPosition()
            } else if (touchPoints.length === 2) {
                // 双指缩放
                var dx2 = touchPoints[1].x - touchPoints[0].x
                var dy2 = touchPoints[1].y - touchPoints[0].y
                var newDist = Math.sqrt(dx2*dx2 + dy2*dy2)
                
                // 如果lastDist无效，先初始化它
                if (lastDist <= 0) {
                    lastDist = newDist
                    isPinching = true
                    console.log("[3D] 双指缩放初始化(onUpdated), 距离:", lastDist)
                    return
                }
                
                // 计算缩放比例并应用
                if (newDist > 0 && lastDist > 0) {
                    var scale = newDist / lastDist
                    // 只有当缩放比例变化足够大时才更新（避免抖动）
                    if (Math.abs(scale - 1.0) > 0.01) {
                        root.camDistance = Math.max(2, Math.min(60, root.camDistance / scale))
                        root3d.updateCameraPosition()
                    }
                }
                // 更新lastDist为当前距离，实现增量缩放
                lastDist = newDist
            }
        }
        
        onReleased: function(touchPoints) {
            // 当所有手指离开时重置状态
            if (touchPoints.length === 0) {
                isPinching = false
                lastDist = 0
                console.log("[3D] 触摸结束, 最终camDistance:", root.camDistance)
            } else if (touchPoints.length === 1) {
                // 从双指变为单指，重置缩放状态
                isPinching = false
                lastDist = 0
            }
        }
    }
}
