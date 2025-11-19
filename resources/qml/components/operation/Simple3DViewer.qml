import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Scene3D 2.15
import Qt3D.Core 2.15
import Qt3D.Render 2.15
import Qt3D.Input 2.15
import Qt3D.Extras 2.15

/**
 * 简化的3D模型查看器
 * 用于在操作界面中显示3D模型
 */
Scene3D {
    id: scene3d
    aspects: ["input", "logic"]
    cameraAspectRatioMode: Scene3D.AutomaticAspectRatio
    
    property alias modelSource: sceneLoader.source
    property real cameraDistance: 10
    property real cameraYaw: 0
    property real cameraPitch: 0
    
    Entity {
        id: sceneRoot
        
        // 相机
        Camera {
            id: camera
            projectionType: CameraLens.PerspectiveProjection
            fieldOfView: 45
            aspectRatio: 16/9
            nearPlane: 0.1
            farPlane: 1000.0
            position: Qt.vector3d(
                cameraDistance * Math.cos(cameraPitch * Math.PI/180) * Math.sin(cameraYaw * Math.PI/180),
                cameraDistance * Math.sin(cameraPitch * Math.PI/180),
                cameraDistance * Math.cos(cameraPitch * Math.PI/180) * Math.cos(cameraYaw * Math.PI/180)
            )
            upVector: Qt.vector3d(0, 1, 0)
            viewCenter: Qt.vector3d(0, 0, 0)
        }
        
        // 鼠标控制
        OrbitCameraController {
            camera: camera
            linearSpeed: 5.0
            lookSpeed: 180.0
        }
        
        // 渲染设置
        components: [
            RenderSettings {
                activeFrameGraph: ForwardRenderer {
                    clearColor: Qt.rgba(0.1, 0.1, 0.1, 1.0)
                    camera: camera
                }
            },
            InputSettings { }
        ]
        
        // 光源
        Entity {
            components: [
                DirectionalLight {
                    color: "white"
                    intensity: 1.0
                    worldDirection: Qt.vector3d(-1, -1, -1)
                }
            ]
        }
        
        Entity {
            components: [
                PointLight {
                    color: "white"
                    intensity: 0.5
                    constantAttenuation: 1.0
                    linearAttenuation: 0.0
                    quadraticAttenuation: 0.0
                }
            ]
        }
        
        // 模型加载器
        Entity {
            id: modelEntity
            components: [
                SceneLoader {
                    id: sceneLoader
                    source: "qrc:/models/MainAssembly_fixed.fbx"
                },
                Transform {
                    id: modelTransform
                    rotation: fromAxisAndAngle(Qt.vector3d(1, 0, 0), 90)
                    scale: 0.01
                }
            ]
        }
        
        // 坐标轴辅助线（可选）
        Entity {
            components: [
                CuboidMesh {
                    xExtent: 10
                    yExtent: 0.02
                    zExtent: 0.02
                },
                PhongMaterial {
                    diffuse: "red"
                },
                Transform {
                    translation: Qt.vector3d(0, 0, 0)
                }
            ]
        }
        
        Entity {
            components: [
                CuboidMesh {
                    xExtent: 0.02
                    yExtent: 10
                    zExtent: 0.02
                },
                PhongMaterial {
                    diffuse: "green"
                },
                Transform {
                    translation: Qt.vector3d(0, 0, 0)
                }
            ]
        }
        
        Entity {
            components: [
                CuboidMesh {
                    xExtent: 0.02
                    yExtent: 0.02
                    zExtent: 10
                },
                PhongMaterial {
                    diffuse: "blue"
                },
                Transform {
                    translation: Qt.vector3d(0, 0, 0)
                }
            ]
        }
    }
}
