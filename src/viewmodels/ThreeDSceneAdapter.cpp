#include "ThreeDSceneAdapter.h"
#include <QFile>
#include <QJsonDocument>
#include <QJsonArray>
#include <QDebug>
#include <Qt3DCore/QNode>
#include <Qt3DRender/QSceneLoader>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>

namespace RCS {

ThreeDSceneAdapter::ThreeDSceneAdapter(QObject *parent)
    : QObject(parent)
    , m_isReady(false)
    , m_rootEntity(nullptr)
{
    setStatus("未初始化");
}

ThreeDSceneAdapter::~ThreeDSceneAdapter()
{
}

void ThreeDSceneAdapter::setStatus(const QString &status)
{
    if (m_status != status) {
        m_status = status;
        emit statusChanged();
        qDebug() << "[ThreeDSceneAdapter]" << status;
    }
}

bool ThreeDSceneAdapter::loadMappingConfig(const QString &configPath)
{
    setStatus("正在加载映射配置...");
    
    QString actualPath = configPath;
    if (actualPath.startsWith("qrc:/")) {
        actualPath = actualPath.mid(3); // 移除 "qrc:"
    }
    if (actualPath.startsWith(":/")) {
        actualPath = actualPath.mid(1); // 移除 ":"
    }
    
    // 尝试多种候选路径，解决运行目录差异导致的相对路径问题
    QStringList candidates;
    candidates << actualPath;
    // 程序所在目录
    const QString appDir = QCoreApplication::applicationDirPath();
    candidates << QDir(appDir).filePath(actualPath);
    // 常见的构建输出层级（bin/ → .., release/bin/ → ../..）
    candidates << QDir(appDir).filePath(QString("../%1").arg(actualPath));
    candidates << QDir(appDir).filePath(QString("../../%1").arg(actualPath));
    candidates << QDir(appDir).filePath(QString("../../../%1").arg(actualPath));
    // 当前工作目录（保险起见再次添加）
    candidates << QDir::current().filePath(actualPath);
    
    QFile file;
    QString openedPath;
    for (const QString &p : candidates) {
        QFileInfo fi(p);
        if (fi.exists() && fi.isFile()) {
            file.setFileName(fi.absoluteFilePath());
            if (file.open(QIODevice::ReadOnly)) {
                openedPath = fi.absoluteFilePath();
                break;
            }
        }
    }
    if (!file.isOpen()) {
        QString error = QString("无法打开配置文件: %1").arg(configPath);
        setStatus(error);
        emit mappingLoaded(false, error);
        return false;
    }
    
    QJsonParseError parseError;
    QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parseError);
    file.close();
    
    if (parseError.error != QJsonParseError::NoError) {
        QString error = QString("配置文件解析失败: %1").arg(parseError.errorString());
        setStatus(error);
        emit mappingLoaded(false, error);
        return false;
    }
    
    m_mappingConfig = doc.object();
    setStatus(QString("映射配置加载成功: %1").arg(openedPath.isEmpty() ? actualPath : openedPath));
    
    // 若已设置根实体，则立即重建映射（支持运行时热加载映射）
    if (m_rootEntity) {
        rebuildMappings();
    }
    emit mappingLoaded(true, "配置加载成功");
    return true;
}

void ThreeDSceneAdapter::setRootEntity(Qt3DCore::QEntity *rootEntity)
{
    if (!rootEntity) {
        setStatus("错误：根实体为空");
        return;
    }
    
    m_rootEntity = rootEntity;
    m_nodeCache.clear();
    
    setStatus("正在解析3D模型节点树...");
    parseNodeTree(rootEntity);
    
    rebuildMappings();
}

void ThreeDSceneAdapter::parseNodeTree(Qt3DCore::QEntity *entity, const QString &prefix)
{
    if (!entity) return;
    
    QString nodeName = entity->objectName();
    if (!nodeName.isEmpty()) {
        m_nodeCache[nodeName] = entity;
        qDebug() << prefix << "节点:" << nodeName;
    }
    
    // 递归遍历子节点
    for (QObject *child : entity->children()) {
        if (auto childEntity = qobject_cast<Qt3DCore::QEntity*>(child)) {
            parseNodeTree(childEntity, prefix + "  ");
        }
    }
}

Qt3DCore::QEntity* ThreeDSceneAdapter::findNodeByName(Qt3DCore::QEntity *root, const QString &name)
{
    if (!root || name.isEmpty()) return nullptr;
    
    // 先从缓存查找
    if (m_nodeCache.contains(name)) {
        return m_nodeCache[name];
    }
    
    // 递归查找
    if (root->objectName() == name) {
        return root;
    }
    
    for (QObject *child : root->children()) {
        if (auto childEntity = qobject_cast<Qt3DCore::QEntity*>(child)) {
            if (auto found = findNodeByName(childEntity, name)) {
                return found;
            }
        }
    }
    
    return nullptr;
}

Qt3DCore::QTransform* ThreeDSceneAdapter::getOrCreateTransform(Qt3DCore::QEntity *entity)
{
    if (!entity) return nullptr;
    
    // 查找现有Transform组件
    for (auto component : entity->components()) {
        if (auto transform = qobject_cast<Qt3DCore::QTransform*>(component)) {
            return transform;
        }
    }
    
    // 创建新的Transform
    auto transform = new Qt3DCore::QTransform(entity);
    entity->addComponent(transform);
    return transform;
}

void ThreeDSceneAdapter::rebuildMappings()
{
    // 建立映射关系
    if (m_mappingConfig.isEmpty()) {
        setStatus("警告：未加载映射配置");
        return;
    }
    if (!m_rootEntity) {
        setStatus("错误：根实体为空，无法建立映射");
        return;
    }
    
    // 清理旧映射
    m_motorNodes.clear();
    m_cylinderNodes.clear();
    
    // 映射电机节点
    QJsonObject motors = m_mappingConfig["motors"].toObject();
    for (auto it = motors.begin(); it != motors.end(); ++it) {
        int motorId = it.key().toInt();
        QJsonObject motorConfig = it.value().toObject();
        
        NodeMapping mapping;
        mapping.nodeName = motorConfig["node_name"].toString();
        mapping.transformType = motorConfig["transform_type"].toString();
        mapping.axis = motorConfig["axis"].toString();
        mapping.scale = motorConfig["scale"].toDouble(1.0);
        mapping.offset = motorConfig["offset"].toDouble(0.0);
        mapping.minValue = motorConfig["min_value"].toDouble();
        mapping.maxValue = motorConfig["max_value"].toDouble();
        
        // 查找节点
        mapping.entity = findNodeByName(m_rootEntity, mapping.nodeName);
        if (mapping.entity) {
            mapping.transform = getOrCreateTransform(mapping.entity);
            m_motorNodes[motorId] = mapping;
            qDebug() << "[ThreeDSceneAdapter] 电机" << motorId << "映射到节点:" << mapping.nodeName;
        } else {
            qDebug() << "[ThreeDSceneAdapter] 警告：未找到电机" << motorId << "的节点:" << mapping.nodeName;
            emit nodeNotFound(mapping.nodeName);
        }
    }
    
    // 映射油缸节点
    QJsonObject cylinders = m_mappingConfig["cylinders"].toObject();
    for (auto it = cylinders.begin(); it != cylinders.end(); ++it) {
        int cylinderId = it.key().toInt();
        QJsonObject cylinderConfig = it.value().toObject();
        
        NodeMapping mapping;
        mapping.nodeName = cylinderConfig["node_name"].toString();
        mapping.transformType = cylinderConfig["transform_type"].toString();
        mapping.axis = cylinderConfig["axis"].toString();
        mapping.scale = cylinderConfig["scale"].toDouble(1.0);
        mapping.offset = cylinderConfig["offset"].toDouble(0.0);
        mapping.minValue = cylinderConfig["min_value"].toDouble();
        mapping.maxValue = cylinderConfig["max_value"].toDouble();
        
        // 查找节点
        mapping.entity = findNodeByName(m_rootEntity, mapping.nodeName);
        if (mapping.entity) {
            mapping.transform = getOrCreateTransform(mapping.entity);
            m_cylinderNodes[cylinderId] = mapping;
            qDebug() << "[ThreeDSceneAdapter] 油缸" << cylinderId << "映射到节点:" << mapping.nodeName;
        } else {
            qDebug() << "[ThreeDSceneAdapter] 警告：未找到油缸" << cylinderId << "的节点:" << mapping.nodeName;
            emit nodeNotFound(mapping.nodeName);
        }
    }
    
    m_isReady = true;
    emit isReadyChanged();
    emit motorCountChanged();
    emit cylinderCountChanged();
    
    setStatus(QString("就绪 - 已映射 %1 个电机, %2 个油缸")
              .arg(m_motorNodes.size())
              .arg(m_cylinderNodes.size()));
}
void ThreeDSceneAdapter::updateMotorPosition(int motorId, double position)
{
    if (!m_motorNodes.contains(motorId)) {
        // qDebug() << "[ThreeDSceneAdapter] 未找到电机映射:" << motorId << "，忽略更新";
        return;
    }
    
    qDebug() << "[ThreeDSceneAdapter] 更新电机位置 motorId=" << motorId << " value=" << position
             << " node=" << m_motorNodes[motorId].nodeName
             << " axis=" << m_motorNodes[motorId].axis
             << " type=" << m_motorNodes[motorId].transformType
             << " scale=" << m_motorNodes[motorId].scale << " offset=" << m_motorNodes[motorId].offset;
    applyTransform(m_motorNodes[motorId], position);
}

void ThreeDSceneAdapter::updateCylinderPosition(int cylinderId, double position)
{
    if (!m_cylinderNodes.contains(cylinderId)) {
        return;
    }
    
    applyTransform(m_cylinderNodes[cylinderId], position);
}

void ThreeDSceneAdapter::applyTransform(NodeMapping &mapping, double value)
{
    if (!mapping.transform) return;
    
    // 应用缩放和偏移
    double transformedValue = value * mapping.scale + mapping.offset;
    
    // 限制范围
    transformedValue = qBound(mapping.minValue * mapping.scale, 
                              transformedValue, 
                              mapping.maxValue * mapping.scale);
    
    if (mapping.transformType == "rotation") {
        // 旋转变换
        QVector3D rotation = mapping.transform->rotation().toEulerAngles();
        
        if (mapping.axis == "x") {
            rotation.setX(transformedValue);
        } else if (mapping.axis == "y") {
            rotation.setY(transformedValue);
        } else if (mapping.axis == "z") {
            rotation.setZ(transformedValue);
        }
        
        mapping.transform->setRotation(QQuaternion::fromEulerAngles(rotation));
        qDebug() << "[ThreeDSceneAdapter] 旋转应用 node=" << mapping.nodeName
                 << " euler=" << rotation;
        
    } else if (mapping.transformType == "translation") {
        // 平移变换
        QVector3D translation = mapping.transform->translation();
        
        if (mapping.axis == "x") {
            translation.setX(transformedValue);
        } else if (mapping.axis == "y") {
            translation.setY(transformedValue);
        } else if (mapping.axis == "z") {
            translation.setZ(transformedValue);
        }
        
        mapping.transform->setTranslation(translation);
        qDebug() << "[ThreeDSceneAdapter] 平移应用 node=" << mapping.nodeName
                 << " translation=" << translation;
    }
}

QStringList ThreeDSceneAdapter::getAvailableNodes() const
{
    return m_nodeCache.keys();
}

void ThreeDSceneAdapter::debugPrintNodeTree()
{
    if (!m_rootEntity) {
        qDebug() << "[ThreeDSceneAdapter] 根实体未设置";
        return;
    }
    
    qDebug() << "[ThreeDSceneAdapter] ===== 3D模型节点树 =====";
    parseNodeTree(m_rootEntity);
    qDebug() << "[ThreeDSceneAdapter] ===== 共" << m_nodeCache.size() << "个节点 =====";
}

void ThreeDSceneAdapter::onMotorStateChanged(int motorId, const QVariantMap &state)
{
    if (state.contains("position")) {
        updateMotorPosition(motorId, state["position"].toDouble());
    }
}

void ThreeDSceneAdapter::onCylinderStateChanged(int cylinderId, const QVariantMap &state)
{
    if (state.contains("position")) {
        updateCylinderPosition(cylinderId, state["position"].toDouble());
    }
}

} // namespace RCS
