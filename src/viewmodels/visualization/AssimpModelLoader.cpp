#include "AssimpModelLoader.h"

#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>

#include <Qt3DCore/QEntity>
#include <Qt3DCore/QTransform>
#include <Qt3DRender/QGeometryRenderer>
#include <Qt3DRender/QAttribute>
#include <Qt3DRender/QBuffer>
#include <Qt3DExtras/QPhongMaterial>
#include <Qt3DExtras/QDiffuseSpecularMaterial>
#include <Qt3DRender/QGeometry>

#include <QDebug>
#include <QFile>
#include <QFileInfo>
#include <QColor>
#include <QMatrix4x4>
#include <QQuaternion>
#include <QSet>
#include <cmath>

namespace RCS {

AssimpModelLoader::AssimpModelLoader(QObject *parent)
    : QObject(parent)
    , m_rootEntity(nullptr)
{
}

AssimpModelLoader::~AssimpModelLoader()
{
}

bool AssimpModelLoader::loadModel(const QString &filePath, Qt3DCore::QEntity *parentEntity)
{
    if (!parentEntity) {
        qWarning() << "[AssimpLoader] 父实体为空";
        emit modelLoaded(false, "父实体为空");
        return false;
    }

    m_rootEntity = parentEntity;
    
    // 处理 qrc 路径
    QString actualPath = filePath;
    if (filePath.startsWith("qrc:")) {
        actualPath = filePath.mid(3);  // 去掉 "qrc"，保留 ":/..."
    }
    
    // 如果是资源文件，需要先复制到临时文件
    QByteArray fileData;
    QString loadPath = actualPath;
    
    if (actualPath.startsWith(":/")) {
        QFile resourceFile(actualPath);
        if (!resourceFile.open(QIODevice::ReadOnly)) {
            qWarning() << "[AssimpLoader] 无法打开资源文件:" << actualPath;
            emit modelLoaded(false, "无法打开资源文件");
            return false;
        }
        fileData = resourceFile.readAll();
        resourceFile.close();
        
        // Assimp 需要文件扩展名来判断格式
        QString ext = QFileInfo(actualPath).suffix();
        loadPath = QString("/tmp/assimp_temp_model.%1").arg(ext);
        
        QFile tempFile(loadPath);
        if (!tempFile.open(QIODevice::WriteOnly)) {
            qWarning() << "[AssimpLoader] 无法创建临时文件";
            emit modelLoaded(false, "无法创建临时文件");
            return false;
        }
        tempFile.write(fileData);
        tempFile.close();
        
        qDebug() << "[AssimpLoader] 资源文件已复制到临时路径:" << loadPath;
    }

    // 使用 Assimp 加载模型
    Assimp::Importer importer;
    
    // 设置后处理（不保留 FBX 的额外 pivot 节点）
    importer.SetPropertyInteger(AI_CONFIG_IMPORT_FBX_PRESERVE_PIVOTS, 0);
    
    const aiScene *scene = importer.ReadFile(
        loadPath.toStdString(),
        aiProcess_Triangulate |           // 三角化
        aiProcess_GenNormals |            // 生成法线
        aiProcess_FlipUVs |               // 翻转UV
        aiProcess_CalcTangentSpace |      // 计算切线
        aiProcess_JoinIdenticalVertices   // 合并相同顶点
    );

    if (!scene || scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE || !scene->mRootNode) {
        qWarning() << "[AssimpLoader] Assimp 加载失败:" << importer.GetErrorString();
        emit modelLoaded(false, QString("加载失败: %1").arg(importer.GetErrorString()));
        return false;
    }

    qDebug() << "[AssimpLoader] 模型加载成功:" << loadPath;
    qDebug() << "[AssimpLoader] 网格数量:" << scene->mNumMeshes;
    qDebug() << "[AssimpLoader] 材质数量:" << scene->mNumMaterials;

    // 清空旧的映射
    m_nodeEntities.clear();
    m_nodeTransforms.clear();
    m_nodeInitialTransforms.clear();
    m_nodeMaterials.clear();
    m_nodeOriginalDiffuse.clear();
    m_nodeOriginalAmbient.clear();

    // 递归处理节点
    qDebug() << "[AssimpLoader] ===== 开始构建节点层级 =====";
    processNode(scene->mRootNode, parentEntity, scene);
    qDebug() << "[AssimpLoader] ===== 节点层级构建完成，共" << m_nodeEntities.size() << "个节点 =====";
    
    // 调试：检查 parentEntity 的子节点
    qDebug() << "[AssimpLoader] parentEntity 名称:" << parentEntity->objectName() 
             << " 子节点数:" << parentEntity->children().count();
    
    // 打印 Pivot_Rotary 的父子关系
    if (m_nodeEntities.contains("Pivot_Rotary")) {
        Qt3DCore::QEntity *pivotRotary = m_nodeEntities["Pivot_Rotary"];
        qDebug() << "[AssimpLoader] Pivot_Rotary 父节点:" 
                 << (pivotRotary->parentEntity() ? pivotRotary->parentEntity()->objectName() : "null");
        qDebug() << "[AssimpLoader] Pivot_Rotary 子节点数:" << pivotRotary->children().count();
        for (auto *child : pivotRotary->children()) {
            if (auto *entity = qobject_cast<Qt3DCore::QEntity*>(child)) {
                qDebug() << "[AssimpLoader]   - 子Entity:" << entity->objectName();
            }
        }
    }

    emit nodeTreeParsed(m_nodeEntities.size());
    emit modelLoaded(true, QString("加载成功，共 %1 个节点").arg(m_nodeEntities.size()));
    
    return true;
}

void AssimpModelLoader::processNode(aiNode *node, Qt3DCore::QEntity *parentEntity, const aiScene *scene, const QString &prefix)
{
    if (!node || !parentEntity) return;

    QString nodeName = QString::fromUtf8(node->mName.C_Str());
    // 输出所有节点（调试用）
    qDebug() << prefix << "节点:" << nodeName << "子节点数:" << node->mNumChildren << "网格数:" << node->mNumMeshes;

    // 创建当前节点的 Entity
    Qt3DCore::QEntity *nodeEntity = new Qt3DCore::QEntity(parentEntity);
    nodeEntity->setObjectName(nodeName);

    // 创建 Transform 组件
    Qt3DCore::QTransform *transform = new Qt3DCore::QTransform(nodeEntity);
    nodeEntity->addComponent(transform);

    // 直接从 Assimp 矩阵创建 QMatrix4x4
    // Assimp 使用行主序矩阵，Qt 的 QMatrix4x4 构造函数也是按行传入
    aiMatrix4x4 m = node->mTransformation;
    QMatrix4x4 qtMatrix(
        m.a1, m.a2, m.a3, m.a4,
        m.b1, m.b2, m.b3, m.b4,
        m.c1, m.c2, m.c3, m.c4,
        m.d1, m.d2, m.d3, m.d4
    );
    
    // 直接使用矩阵设置变换
    transform->setMatrix(qtMatrix);
    
    // 同时提取位置、旋转、缩放用于后续修改
    QVector3D position, rotation, scale;
    extractTransform(node, position, rotation, scale);

    // 保存映射
    m_nodeEntities[nodeName] = nodeEntity;
    m_nodeTransforms[nodeName] = transform;
    m_nodeInitialTransforms[nodeName] = {position, rotation, scale};
    m_nodeInitialMatrices[nodeName] = qtMatrix;  // 保存原始矩阵

    // 只输出 Pivot 节点的详细信息
    if (nodeName.startsWith("Pivot")) {
        qDebug() << prefix << "  位置:" << position << "旋转:" << rotation;
    }

    // 处理该节点的所有网格
    for (unsigned int i = 0; i < node->mNumMeshes; i++) {
        aiMesh *mesh = scene->mMeshes[node->mMeshes[i]];
        createMeshEntity(mesh, scene, nodeEntity);
    }

    // 递归处理子节点
    for (unsigned int i = 0; i < node->mNumChildren; i++) {
        processNode(node->mChildren[i], nodeEntity, scene, prefix + "  ");
    }
}

void AssimpModelLoader::extractTransform(aiNode *node, QVector3D &position, QVector3D &rotation, QVector3D &scale)
{
    // Assimp 的变换矩阵是列主序的 4x4 矩阵
    aiMatrix4x4 m = node->mTransformation;
    
    // 提取位移（第4列）
    position = QVector3D(m.a4, m.b4, m.c4);
    
    // 提取缩放（各轴向量的长度）
    float scaleX = std::sqrt(m.a1*m.a1 + m.b1*m.b1 + m.c1*m.c1);
    float scaleY = std::sqrt(m.a2*m.a2 + m.b2*m.b2 + m.c2*m.c2);
    float scaleZ = std::sqrt(m.a3*m.a3 + m.b3*m.b3 + m.c3*m.c3);
    scale = QVector3D(scaleX, scaleY, scaleZ);
    
    // 归一化旋转矩阵
    if (scaleX > 0.0001f) { m.a1 /= scaleX; m.b1 /= scaleX; m.c1 /= scaleX; }
    if (scaleY > 0.0001f) { m.a2 /= scaleY; m.b2 /= scaleY; m.c2 /= scaleY; }
    if (scaleZ > 0.0001f) { m.a3 /= scaleZ; m.b3 /= scaleZ; m.c3 /= scaleZ; }
    
    // 从旋转矩阵提取欧拉角 (XYZ 顺序)
    float pitch, yaw, roll;
    
    // 检查万向锁
    if (std::abs(m.c1) < 0.9999f) {
        pitch = std::asin(-m.c1);
        yaw = std::atan2(m.c2, m.c3);
        roll = std::atan2(m.b1, m.a1);
    } else {
        // 万向锁情况
        pitch = (m.c1 < 0) ? M_PI / 2.0f : -M_PI / 2.0f;
        yaw = std::atan2(-m.a3, m.b3);
        roll = 0;
    }
    
    // 转换为度
    rotation = QVector3D(
        pitch * 180.0f / M_PI,
        yaw * 180.0f / M_PI,
        roll * 180.0f / M_PI
    );
}

Qt3DCore::QEntity* AssimpModelLoader::createMeshEntity(aiMesh *mesh, const aiScene *scene, Qt3DCore::QEntity *parentEntity)
{
    if (!mesh || !parentEntity) return nullptr;

    // 为每个网格创建独立的子 Entity（关键：不要直接添加组件到父节点）
    Qt3DCore::QEntity *meshEntity = new Qt3DCore::QEntity(parentEntity);
    QString meshName = QString::fromUtf8(mesh->mName.C_Str());
    meshEntity->setObjectName(meshName);

    // 创建几何数据
    Qt3DRender::QGeometry *geometry = new Qt3DRender::QGeometry(meshEntity);

    // 顶点位置
    QByteArray positionData;
    positionData.resize(mesh->mNumVertices * 3 * sizeof(float));
    float *posPtr = reinterpret_cast<float*>(positionData.data());
    for (unsigned int i = 0; i < mesh->mNumVertices; i++) {
        *posPtr++ = mesh->mVertices[i].x;
        *posPtr++ = mesh->mVertices[i].y;
        *posPtr++ = mesh->mVertices[i].z;
    }

    Qt3DRender::QBuffer *positionBuffer = new Qt3DRender::QBuffer(geometry);
    positionBuffer->setData(positionData);

    Qt3DRender::QAttribute *positionAttribute = new Qt3DRender::QAttribute(geometry);
    positionAttribute->setName(Qt3DRender::QAttribute::defaultPositionAttributeName());
    positionAttribute->setVertexBaseType(Qt3DRender::QAttribute::Float);
    positionAttribute->setVertexSize(3);
    positionAttribute->setAttributeType(Qt3DRender::QAttribute::VertexAttribute);
    positionAttribute->setBuffer(positionBuffer);
    positionAttribute->setByteStride(3 * sizeof(float));
    positionAttribute->setCount(mesh->mNumVertices);
    geometry->addAttribute(positionAttribute);

    // 法线
    if (mesh->HasNormals()) {
        QByteArray normalData;
        normalData.resize(mesh->mNumVertices * 3 * sizeof(float));
        float *normPtr = reinterpret_cast<float*>(normalData.data());
        for (unsigned int i = 0; i < mesh->mNumVertices; i++) {
            *normPtr++ = mesh->mNormals[i].x;
            *normPtr++ = mesh->mNormals[i].y;
            *normPtr++ = mesh->mNormals[i].z;
        }

        Qt3DRender::QBuffer *normalBuffer = new Qt3DRender::QBuffer(geometry);
        normalBuffer->setData(normalData);

        Qt3DRender::QAttribute *normalAttribute = new Qt3DRender::QAttribute(geometry);
        normalAttribute->setName(Qt3DRender::QAttribute::defaultNormalAttributeName());
        normalAttribute->setVertexBaseType(Qt3DRender::QAttribute::Float);
        normalAttribute->setVertexSize(3);
        normalAttribute->setAttributeType(Qt3DRender::QAttribute::VertexAttribute);
        normalAttribute->setBuffer(normalBuffer);
        normalAttribute->setByteStride(3 * sizeof(float));
        normalAttribute->setCount(mesh->mNumVertices);
        geometry->addAttribute(normalAttribute);
    }

    // 索引
    QByteArray indexData;
    unsigned int indexCount = 0;
    for (unsigned int i = 0; i < mesh->mNumFaces; i++) {
        indexCount += mesh->mFaces[i].mNumIndices;
    }
    indexData.resize(indexCount * sizeof(unsigned int));
    unsigned int *indexPtr = reinterpret_cast<unsigned int*>(indexData.data());
    for (unsigned int i = 0; i < mesh->mNumFaces; i++) {
        for (unsigned int j = 0; j < mesh->mFaces[i].mNumIndices; j++) {
            *indexPtr++ = mesh->mFaces[i].mIndices[j];
        }
    }

    Qt3DRender::QBuffer *indexBuffer = new Qt3DRender::QBuffer(geometry);
    indexBuffer->setData(indexData);

    Qt3DRender::QAttribute *indexAttribute = new Qt3DRender::QAttribute(geometry);
    indexAttribute->setVertexBaseType(Qt3DRender::QAttribute::UnsignedInt);
    indexAttribute->setAttributeType(Qt3DRender::QAttribute::IndexAttribute);
    indexAttribute->setBuffer(indexBuffer);
    indexAttribute->setCount(indexCount);
    geometry->addAttribute(indexAttribute);

    // 创建几何渲染器
    Qt3DRender::QGeometryRenderer *geometryRenderer = new Qt3DRender::QGeometryRenderer(meshEntity);
    geometryRenderer->setGeometry(geometry);
    geometryRenderer->setPrimitiveType(Qt3DRender::QGeometryRenderer::Triangles);

    // 创建材质
    Qt3DExtras::QPhongMaterial *material = new Qt3DExtras::QPhongMaterial(meshEntity);
    
    // 尝试从 Assimp 材质中获取颜色
    if (mesh->mMaterialIndex < scene->mNumMaterials) {
        aiMaterial *aiMat = scene->mMaterials[mesh->mMaterialIndex];
        aiColor3D diffuse(0.7f, 0.7f, 0.7f);
        aiMat->Get(AI_MATKEY_COLOR_DIFFUSE, diffuse);
        material->setDiffuse(QColor::fromRgbF(diffuse.r, diffuse.g, diffuse.b));
        
        // 增强环境光，让模型更亮
        aiColor3D ambient(0.4f, 0.4f, 0.4f);  // 从0.1增加到0.4
        aiMat->Get(AI_MATKEY_COLOR_AMBIENT, ambient);
        material->setAmbient(QColor::fromRgbF(ambient.r, ambient.g, ambient.b));
    } else {
        material->setDiffuse(QColor(200, 200, 200));  // 更亮的默认颜色
        material->setAmbient(QColor(120, 120, 120));    // 更强的环境光
    }
    
    // 增强镜面反射，让模型更亮
    material->setSpecular(QColor(255, 255, 255));
    material->setShininess(50.0f);

    // 添加组件到网格实体
    meshEntity->addComponent(geometryRenderer);
    meshEntity->addComponent(material);

    return meshEntity;
}

Qt3DCore::QTransform* AssimpModelLoader::getNodeTransform(const QString &nodeName) const
{
    return m_nodeTransforms.value(nodeName, nullptr);
}

Qt3DCore::QEntity* AssimpModelLoader::getNodeEntity(const QString &nodeName) const
{
    return m_nodeEntities.value(nodeName, nullptr);
}

QStringList AssimpModelLoader::getNodeNames() const
{
    return m_nodeEntities.keys();
}

AssimpModelLoader::NodeInitialTransform AssimpModelLoader::getNodeInitialTransform(const QString &nodeName) const
{
    return m_nodeInitialTransforms.value(nodeName, {{0,0,0}, {0,0,0}, {1,1,1}});
}

void AssimpModelLoader::setNodeRotation(const QString &nodeName, const QString &axis, float angle, 
                                       const QVector3D &pivotOffset)
{
    Qt3DCore::QTransform *transform = getNodeTransform(nodeName);
    if (!transform) {
        return;
    }

    // 获取原始矩阵（相对于父节点的变换）
    // 这个矩阵包含了SolidWorks中设置的坐标系信息
    QMatrix4x4 originalMatrix = m_nodeInitialMatrices.value(nodeName);
    
    // 提取原始矩阵的平移部分（节点的局部原点位置，相对于父节点）
    // 这个位置就是SolidWorks中设置的坐标系原点
    QVector3D localOrigin = originalMatrix.column(3).toVector3D();
    
    // 应用旋转中心偏移量（如果有）
    // pivotOffset是在节点的局部坐标系中的偏移量
    QVector3D actualRotationCenter = localOrigin;
    if (!pivotOffset.isNull()) {
        // 将局部坐标系的偏移量转换到父节点坐标系
        QMatrix4x4 rotationScaleMatrix = originalMatrix;
        rotationScaleMatrix.setColumn(3, QVector4D(0, 0, 0, 1));
        rotationScaleMatrix.setRow(3, QVector4D(0, 0, 0, 1));
        
        QVector4D pivotOffset4D(pivotOffset, 0.0f);
        QVector4D worldPivotOffset4D = rotationScaleMatrix * pivotOffset4D;
        QVector3D worldPivotOffset = worldPivotOffset4D.toVector3D();
        
        actualRotationCenter = localOrigin + worldPivotOffset;
    }
    
    // 提取原始矩阵的旋转和缩放部分（左上3x3矩阵）
    // 这个矩阵定义了节点的局部坐标系方向（相对于父节点）
    QMatrix4x4 localRotationScale = originalMatrix;
    localRotationScale.setColumn(3, QVector4D(0, 0, 0, 1)); // 清除平移
    localRotationScale.setRow(3, QVector4D(0, 0, 0, 1));     // 清除第4行
    
    // 提取局部坐标系的三个轴向量（相对于父节点的坐标系）
    // 这些向量定义了节点在SolidWorks中建立的坐标系方向
    QVector3D localX = localRotationScale.column(0).toVector3D();
    QVector3D localY = localRotationScale.column(1).toVector3D();
    QVector3D localZ = localRotationScale.column(2).toVector3D();
    
    // 归一化轴向量（去除缩放影响）
    if (localX.length() > 0.0001f) localX.normalize();
    if (localY.length() > 0.0001f) localY.normalize();
    if (localZ.length() > 0.0001f) localZ.normalize();
    
    // 根据轴名称选择局部坐标系的旋转轴
    QVector3D rotationAxis;
    float sign = 1.0f;
    QString realAxis = axis;
    
    if (axis.startsWith("-")) {
        sign = -1.0f;
        realAxis = axis.mid(1);
    }
    
    if (realAxis == "x") {
        rotationAxis = localX;
    } else if (realAxis == "y") {
        rotationAxis = localY;
    } else if (realAxis == "z") {
        rotationAxis = localZ;
    } else {
        return; // 无效轴
    }
    
    // 调试信息：打印节点的坐标系信息
    static QSet<QString> debuggedNodes;
    if (!debuggedNodes.contains(nodeName)) {
        Qt3DCore::QEntity *entity = m_nodeEntities.value(nodeName);
        QString parentName = entity && entity->parentEntity() ? entity->parentEntity()->objectName() : "Root";
        qDebug() << "[AssimpLoader] ===== 节点" << nodeName << "的坐标系信息 =====";
        qDebug() << "  父节点:" << parentName;
        qDebug() << "  局部原点位置（localOrigin）:" << localOrigin << "<-- SolidWorks零件原点位置";
        if (!pivotOffset.isNull()) {
            qDebug() << "  旋转中心偏移量（pivotOffset）:" << pivotOffset << "(局部坐标系)";
        }
        qDebug() << "  实际旋转中心:" << actualRotationCenter << "<-- 用于旋转的中心点";
        qDebug() << "  局部X轴:" << localX;
        qDebug() << "  局部Y轴:" << localY;
        qDebug() << "  局部Z轴:" << localZ;
        qDebug() << "  选择的旋转轴:" << realAxis << "->" << rotationAxis;
        qDebug() << "[AssimpLoader] ==========================================";
        debuggedNodes.insert(nodeName);
    }
    
    // 在Qt3D中，Transform矩阵表示相对于父节点的变换
    // 变换顺序是：先缩放S，再旋转R，最后平移T
    // 原始矩阵 M = T * R * S，其中：
    // - T是localOrigin的平移（相对于父节点）
    // - R * S是localRotationScale（旋转和缩放，相对于父节点）
    
    // 我们想要围绕节点的局部原点旋转，正确的做法是：
    // 新矩阵 = T * (R_new * R) * S
    // 其中R_new是在节点的局部坐标系中进行的旋转
    
    // 在Qt3D中，Transform矩阵的变换顺序是：先缩放S，再旋转R，最后平移T
    // 所以矩阵M = T * R * S（矩阵乘法从右到左）
    
    // 原始矩阵 M = T * R * S，其中：
    // - T是localOrigin的平移（相对于父节点）- 这就是SolidWorks中坐标系的原点位置
    // - R * S是localRotationScale（旋转和缩放，相对于父节点）
    
    // 关键：SolidWorks中建立的坐标系原点位置就是节点的旋转中心
    // 如果坐标系不在原点上（比如Pivot_Shoulder的localOrigin是(0.023, 0, 0)），
    // 那么旋转必须围绕这个localOrigin进行，而不是围绕世界原点
    
    // 我们想要围绕节点的局部原点旋转，正确的做法是：
    // 新矩阵 = T * (R_new * R) * S
    // 这意味着：先应用S，再应用R_new * R，最后应用T
    
    // 但是，由于Qt3D的变换顺序，旋转是在平移之前进行的（围绕原点）
    // 如果我们想要围绕localOrigin旋转，我们需要：
    // 1. 先平移回原点：T^(-1)
    // 2. 旋转：R_new
    // 3. 平移回去：T
    // 4. 然后应用原始的旋转和缩放：R * S
    // 组合：T * R_new * T^(-1) * (R * S)
    
    // 使用四元数创建旋转矩阵（围绕原点，使用局部坐标系的轴）
    QQuaternion rotationQuat = QQuaternion::fromAxisAndAngle(rotationAxis, angle * sign);
    QMatrix4x4 newRotation;
    newRotation.rotate(rotationQuat);
    
    // 创建平移矩阵（相对于父节点）
    // 使用actualRotationCenter而不是localOrigin，这样可以支持旋转中心偏移
    QMatrix4x4 translateToOrigin;
    translateToOrigin.translate(-actualRotationCenter);
    
    QMatrix4x4 translateBack;
    translateBack.translate(actualRotationCenter);
    
    // 组合：围绕actualRotationCenter旋转，然后应用原始的旋转和缩放
    // 新矩阵 = T * R_new * T^(-1) * (R * S)
    // 由于矩阵乘法从右到左，我们需要：translateBack * newRotation * translateToOrigin * localRotationScale
    QMatrix4x4 newRotationScale = translateBack * newRotation * translateToOrigin * localRotationScale;
    
    // 重新组合：保持平移不变（localOrigin），更新旋转和缩放
    QMatrix4x4 newMatrix = newRotationScale;
    newMatrix.setColumn(3, QVector4D(localOrigin, 1.0f));
    
    transform->setMatrix(newMatrix);
}

void AssimpModelLoader::setNodeTranslation(const QString &nodeName, const QString &axis, float offset)
{
    Qt3DCore::QTransform *transform = getNodeTransform(nodeName);
    if (!transform) {
        return;
    }

    // 获取原始矩阵
    QMatrix4x4 originalMatrix = m_nodeInitialMatrices.value(nodeName);
    
    // 提取原始矩阵的平移部分（第4列）
    QVector3D originalTranslation = originalMatrix.column(3).toVector3D();
    
    // 提取原始矩阵的旋转和缩放部分（左上3x3矩阵）
    QMatrix4x4 rotationScaleMatrix = originalMatrix;
    rotationScaleMatrix.setColumn(3, QVector4D(0, 0, 0, 1));
    rotationScaleMatrix.setRow(3, QVector4D(0, 0, 0, 1));
    
    // 计算局部坐标系中的平移向量
    QVector3D localOffset;
    if (axis == "x") {
        localOffset = QVector3D(offset, 0.0f, 0.0f);
    } else if (axis == "y") {
        localOffset = QVector3D(0.0f, offset, 0.0f);
    } else if (axis == "z") {
        localOffset = QVector3D(0.0f, 0.0f, offset);
    } else {
        return; // 无效轴
    }
    
    // 将局部坐标系的平移向量转换到世界坐标系
    // 通过矩阵乘法：worldOffset = rotationScaleMatrix * localOffset
    QVector4D localOffset4D(localOffset, 0.0f); // w=0 表示方向向量，不受平移影响
    QVector4D worldOffset4D = rotationScaleMatrix * localOffset4D;
    QVector3D worldOffset = worldOffset4D.toVector3D();
    
    // 计算新的平移位置
    QVector3D newTranslation = originalTranslation + worldOffset;
    
    // 重新组合矩阵：保持旋转和缩放，更新平移
    QMatrix4x4 newMatrix = rotationScaleMatrix;
    newMatrix.setColumn(3, QVector4D(newTranslation, 1.0f));
    
    transform->setMatrix(newMatrix);
}

void AssimpModelLoader::setNodeHighlighted(const QString &nodeName, bool highlighted)
{
    qDebug() << "[AssimpLoader] ===== setNodeHighlighted 开始 =====";
    qDebug() << "[AssimpLoader] 节点名称:" << nodeName << "高亮:" << highlighted;
    qDebug() << "[AssimpLoader] 已知节点数:" << m_nodeEntities.size();
    
    // 查找该节点及其所有子节点的材质
    Qt3DCore::QEntity *nodeEntity = m_nodeEntities.value(nodeName);
    if (!nodeEntity) {
        qWarning() << "[AssimpLoader] setNodeHighlighted: 节点不存在:" << nodeName;
        qDebug() << "[AssimpLoader] 可用节点列表:";
        for (auto it = m_nodeEntities.begin(); it != m_nodeEntities.end(); ++it) {
            qDebug() << "  -" << it.key();
        }
        return;
    }
    
    qDebug() << "[AssimpLoader] 找到节点实体:" << nodeEntity->objectName() 
             << "子节点数:" << nodeEntity->children().count();
    
    // 递归查找所有子节点的材质
    QList<Qt3DExtras::QPhongMaterial*> materials;
    QList<Qt3DCore::QEntity*> entitiesToCheck;
    entitiesToCheck.append(nodeEntity);
    int checkedCount = 0;
    
    while (!entitiesToCheck.isEmpty()) {
        Qt3DCore::QEntity *entity = entitiesToCheck.takeFirst();
        checkedCount++;
        
        // 查找该实体的材质组件
        QVector<Qt3DCore::QComponent*> components = entity->components();
        qDebug() << "[AssimpLoader] 检查实体:" << entity->objectName() 
                 << "组件数:" << components.size();
        
        for (auto *component : components) {
            if (auto *material = qobject_cast<Qt3DExtras::QPhongMaterial*>(component)) {
                materials.append(material);
                
                // 保存原始颜色（如果还没有保存）
                QString materialKey = QString("%1_%2").arg(nodeName).arg(materials.size());
                if (!m_nodeOriginalDiffuse.contains(materialKey)) {
                    m_nodeOriginalDiffuse[materialKey] = material->diffuse();
                    m_nodeOriginalAmbient[materialKey] = material->ambient();
                    qDebug() << "[AssimpLoader] 找到材质并保存原始颜色:" << materialKey 
                             << "diffuse:" << material->diffuse() 
                             << "ambient:" << material->ambient();
                } else {
                    qDebug() << "[AssimpLoader] 材质已存在:" << materialKey;
                }
            }
        }
        
        // 添加子实体到检查列表
        for (auto *child : entity->children()) {
            if (auto *childEntity = qobject_cast<Qt3DCore::QEntity*>(child)) {
                entitiesToCheck.append(childEntity);
            }
        }
    }
    
    qDebug() << "[AssimpLoader] 检查了" << checkedCount << "个实体";
    
    if (materials.isEmpty()) {
        qWarning() << "[AssimpLoader] setNodeHighlighted: 节点" << nodeName << "没有找到材质";
        return;
    }
    
    qDebug() << "[AssimpLoader] setNodeHighlighted: 节点" << nodeName 
             << (highlighted ? "高亮" : "取消高亮") << "找到" << materials.size() << "个材质";
    
    // 应用或移除高亮
    int index = 0;
    for (auto *material : materials) {
        QString materialKey = QString("%1_%2").arg(nodeName).arg(++index);
        
        if (highlighted) {
            // 应用高亮：使用明亮的黄色/橙色
            QColor highlightColor(255, 200, 0);  // 金黄色
            material->setDiffuse(highlightColor);
            material->setAmbient(QColor(200, 150, 0));  // 环境光也增强
            material->setSpecular(QColor(255, 255, 200));
            material->setShininess(100.0f);
            qDebug() << "[AssimpLoader] 应用高亮到材质" << index << "颜色:" << highlightColor;
        } else {
            // 恢复原始颜色
            if (m_nodeOriginalDiffuse.contains(materialKey)) {
                material->setDiffuse(m_nodeOriginalDiffuse[materialKey]);
                material->setAmbient(m_nodeOriginalAmbient[materialKey]);
                qDebug() << "[AssimpLoader] 恢复材质" << index << "原始颜色";
            }
        }
    }
    
    qDebug() << "[AssimpLoader] ===== setNodeHighlighted 完成 =====";
}

// collectNodeMaterials 函数已移除，改为在 setNodeHighlighted 中实时查找材质

void AssimpModelLoader::debugPrintNodeTree() const
{
    qDebug() << "[AssimpLoader] ===== 节点列表 =====";
    for (auto it = m_nodeEntities.begin(); it != m_nodeEntities.end(); ++it) {
        NodeInitialTransform t = m_nodeInitialTransforms.value(it.key());
        qDebug() << "节点:" << it.key() 
                 << "位置:" << t.position 
                 << "旋转:" << t.rotation 
                 << "缩放:" << t.scale;
    }
    qDebug() << "[AssimpLoader] ===== 共" << m_nodeEntities.size() << "个节点 =====";
}

} // namespace RCS
