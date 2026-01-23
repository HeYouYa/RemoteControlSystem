#ifndef ASSIMPMODELLOADER_H
#define ASSIMPMODELLOADER_H

#include <QObject>
#include <Qt3DCore/QEntity>
#include <Qt3DCore/QTransform>
#include <QMap>
#include <QString>
#include <QVector3D>
#include <QMatrix4x4>
#include <Qt3DExtras/QPhongMaterial>

// 前向声明 Assimp 类型
struct aiScene;
struct aiNode;
struct aiMesh;

namespace RCS {

/**
 * @brief Assimp 模型加载器 - 手动构建 Qt3D 层级，完全控制 Transform
 * 
 * 优点：
 * 1. 保留原始 FBX 的装配关系和位置
 * 2. 每个节点的 Transform 完全由我们控制
 * 3. 可以动态修改任意节点的旋转/位移
 */
class AssimpModelLoader : public QObject
{
    Q_OBJECT

public:
    explicit AssimpModelLoader(QObject *parent = nullptr);
    ~AssimpModelLoader() override;

    /**
     * @brief 加载模型文件
     * @param filePath 模型文件路径（支持 FBX, OBJ, GLTF 等）
     * @param parentEntity 父实体，加载的模型将作为其子节点
     * @return 成功返回 true
     */
    bool loadModel(const QString &filePath, Qt3DCore::QEntity *parentEntity);

    /**
     * @brief 获取节点的 Transform 组件
     * @param nodeName 节点名称
     * @return Transform 指针，未找到返回 nullptr
     */
    Qt3DCore::QTransform* getNodeTransform(const QString &nodeName) const;

    /**
     * @brief 获取节点的 Entity
     * @param nodeName 节点名称
     * @return Entity 指针，未找到返回 nullptr
     */
    Qt3DCore::QEntity* getNodeEntity(const QString &nodeName) const;

    /**
     * @brief 获取所有节点名称
     */
    QStringList getNodeNames() const;

    /**
     * @brief 获取节点的初始变换
     */
    struct NodeInitialTransform {
        QVector3D position;
        QVector3D rotation;  // 欧拉角
        QVector3D scale;
    };
    NodeInitialTransform getNodeInitialTransform(const QString &nodeName) const;

    /**
     * @brief 设置节点旋转（基于初始旋转的增量）
     * @param nodeName 节点名称
     * @param axis 旋转轴 ("x", "y", "z")
     * @param angle 旋转角度（度）
     * @param pivotOffset 旋转中心偏移量（米），相对于localOrigin的偏移，默认(0,0,0)
     */
    void setNodeRotation(const QString &nodeName, const QString &axis, float angle, 
                        const QVector3D &pivotOffset = QVector3D(0, 0, 0));
    
    /**
     * @brief 设置节点平移（基于初始位置的增量）
     * @param nodeName 节点名称
     * @param axis 平移轴 ("x", "y", "z")
     * @param offset 平移距离（米）
     */
    void setNodeTranslation(const QString &nodeName, const QString &axis, float offset);
    
    /**
     * @brief 设置节点高亮（用于提示运动部件）
     * @param nodeName 节点名称
     * @param highlighted 是否高亮
     */
    void setNodeHighlighted(const QString &nodeName, bool highlighted);

    /**
     * @brief 打印节点树（调试用）
     */
    void debugPrintNodeTree() const;

signals:
    void modelLoaded(bool success, const QString &message);
    void nodeTreeParsed(int nodeCount);

private:
    // 递归构建 Qt3D 层级
    void processNode(aiNode *node, Qt3DCore::QEntity *parentEntity, const aiScene *scene, const QString &prefix = "");
    
    // 创建网格几何
    Qt3DCore::QEntity* createMeshEntity(aiMesh *mesh, const aiScene *scene, Qt3DCore::QEntity *parentEntity);
    
    // 从 Assimp 矩阵提取变换
    void extractTransform(aiNode *node, QVector3D &position, QVector3D &rotation, QVector3D &scale);

    // 节点映射
    QMap<QString, Qt3DCore::QEntity*> m_nodeEntities;
    QMap<QString, Qt3DCore::QTransform*> m_nodeTransforms;
    QMap<QString, NodeInitialTransform> m_nodeInitialTransforms;
    QMap<QString, QMatrix4x4> m_nodeInitialMatrices;  // 保存原始矩阵
    
    // 材质映射（用于高亮功能）
    QMap<QString, Qt3DExtras::QPhongMaterial*> m_nodeMaterials;  // 节点名称 -> 材质
    QMap<QString, QColor> m_nodeOriginalDiffuse;  // 保存原始漫反射颜色
    QMap<QString, QColor> m_nodeOriginalAmbient;   // 保存原始环境光颜色
    
    // 根实体
    Qt3DCore::QEntity *m_rootEntity;
};

} // namespace RCS

#endif // ASSIMPMODELLOADER_H
