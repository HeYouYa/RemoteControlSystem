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
#include <QRegExp>
#include <QTimer>
#include <QMatrix4x4>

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
    qDebug() << "[ThreeDSceneAdapter] 映射配置已加载，开始建立节点映射";
    
    // 如果根实体已设置，立即建立映射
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
    m_nodeCache.clear(); // 清空缓存，按需查找时重新填充
    
    setStatus("根实体已设置，开始解析节点树...");
    qDebug() << "[ThreeDSceneAdapter] 根实体已设置，开始解析节点树";
    
    // 打印节点树，查看所有可用节点名称
    debugPrintNodeTree();
    
    setStatus(QString("节点解析完成，共 %1 个节点").arg(m_nodeCache.size()));
}

void ThreeDSceneAdapter::parseNodeTree(Qt3DCore::QEntity *entity, const QString &prefix)
{
    if (!entity) return;
    
    QString nodeName = entity->objectName();
    if (!nodeName.isEmpty()) {
        m_nodeCache[nodeName] = entity;
        
        // 只打印非碎片节点，减少日志噪音
        QRegExp fragmentPattern(".*-\\d+$");
        if (!fragmentPattern.exactMatch(nodeName)) {
            qDebug() << prefix << "节点:" << nodeName;
        }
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
    
    // 先从缓存查找（已查找过的节点直接返回）
    if (m_nodeCache.contains(name)) {
        return m_nodeCache[name];
    }
    
    // 递归查找（按需查找，找到后缓存结果）
    Qt3DCore::QEntity* found = findNodeByNameRecursive(root, name);
    if (found) {
        m_nodeCache[name] = found; // 缓存查找结果
    }
    
    return found;
}

Qt3DCore::QEntity* ThreeDSceneAdapter::findNodeByNameRecursive(Qt3DCore::QEntity *root, const QString &name)
{
    if (!root) return nullptr;
    
    // 检查当前节点
    QString nodeName = root->objectName();
    if (nodeName == name) {
        return root;
    }
    
    // 如果节点名是碎片节点（以-数字结尾），跳过其子节点（碎片节点通常没有有意义的子节点）
    // 这样可以大幅减少遍历的节点数量
    QRegExp fragmentPattern(".*-\\d+$");
    if (fragmentPattern.exactMatch(nodeName)) {
        return nullptr; // 碎片节点，不继续查找子节点
    }
    
    // 只查找直接子节点，不递归到深层（因为映射配置中的节点名通常是顶层或第二层节点）
    // 这样可以避免遍历整个树，大幅提升性能
    for (QObject *child : root->children()) {
        if (auto childEntity = qobject_cast<Qt3DCore::QEntity*>(child)) {
            QString childName = childEntity->objectName();
            if (childName == name) {
                return childEntity; // 找到直接子节点
            }
            
            // 只递归一层（查找第二层节点），避免深层递归
            // 如果节点名包含常见的前缀（如 Pivot_, Motor_, Static_），说明可能是目标节点
            if (name.startsWith("Pivot_") || name.startsWith("Motor_") || 
                name.startsWith("Static_") || name.startsWith("Cylinder_") ||
                name.startsWith("Gripper_") || name.startsWith("Elbow_") ||
                name.startsWith("Shoulder_") || name.startsWith("Wrist_") ||
                name.startsWith("LinearSlider_") || name.startsWith("Rotary_")) {
                // 继续递归一层查找
                for (QObject *grandChild : childEntity->children()) {
                    if (auto grandChildEntity = qobject_cast<Qt3DCore::QEntity*>(grandChild)) {
                        if (grandChildEntity->objectName() == name) {
                            return grandChildEntity;
                        }
                    }
                }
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
            qDebug() << "[ThreeDSceneAdapter] 找到现有Transform:" << entity->objectName() 
                     << "rotation=" << transform->rotation().toEulerAngles()
                     << "translation=" << transform->translation()
                     << "scale3D=" << transform->scale3D();
            
            // 断开可能的动画连接，确保我们能完全控制这个 Transform
            transform->disconnect();
            
            return transform;
        }
    }
    
    // 创建新的Transform
    qDebug() << "[ThreeDSceneAdapter] 创建新Transform:" << entity->objectName();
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
//        mapping.entity = findNodeByName(m_rootEntity, mapping.nodeName);
//        if (mapping.entity) {
//            mapping.transform = getOrCreateTransform(mapping.entity);
//            // 保存初始变换值
//            if (mapping.transform) {
//                mapping.initialRotation = mapping.transform->rotation().toEulerAngles();
//                mapping.initialTranslation = mapping.transform->translation();
//                mapping.initialScale = mapping.transform->scale3D();
//                // 如果 scale3D 返回 (0,0,0)，使用默认值 (1,1,1)
//                if (mapping.initialScale.isNull() || mapping.initialScale.length() < 0.001f) {
//                    mapping.initialScale = QVector3D(1.0f, 1.0f, 1.0f);
//                }
//            }
//            m_motorNodes[motorId] = mapping;
//            qDebug() << "[ThreeDSceneAdapter] 电机" << motorId << "映射到节点:" << mapping.nodeName;
//            qDebug() << "[ThreeDSceneAdapter]   - 初始旋转:" << mapping.initialRotation;
//            qDebug() << "[ThreeDSceneAdapter]   - 初始位置:" << mapping.initialTranslation;
//            qDebug() << "[ThreeDSceneAdapter]   - 初始缩放:" << mapping.initialScale;
//        } else {
//            qDebug() << "[ThreeDSceneAdapter] 警告：未找到电机" << motorId << "的节点:" << mapping.nodeName;
//            emit nodeNotFound(mapping.nodeName);
//        }
    }
    
    m_isReady = true;
    emit isReadyChanged();
    emit motorCountChanged();
    emit cylinderCountChanged();
    
    setStatus(QString("就绪 - 已映射 %1 个电机")
              .arg(m_motorNodes.size()));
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
        // 方法: 使用 setRotationX/Y/Z 分量设置（参考用户提供的代码）
        // 这可能触发不同的属性变化通知
        float newAngle = mapping.initialRotation.x();
        if (mapping.axis == "x") {
            newAngle = mapping.initialRotation.x() + transformedValue;
            mapping.transform->setRotationX(newAngle);
        } else if (mapping.axis == "y") {
            newAngle = mapping.initialRotation.y() + transformedValue;
            mapping.transform->setRotationY(newAngle);
        } else if (mapping.axis == "z") {
            newAngle = mapping.initialRotation.z() + transformedValue;
            mapping.transform->setRotationZ(newAngle);
        }
        
        qDebug() << "[ThreeDSceneAdapter] 旋转应用 node=" << mapping.nodeName
                 << " axis=" << mapping.axis << " angle=" << newAngle;
        
    } else if (mapping.transformType == "translation") {
        // 基于初始位置计算新位置
        QVector3D newTranslation = mapping.initialTranslation;
        
        if (mapping.axis == "x") {
            newTranslation.setX(mapping.initialTranslation.x() + transformedValue);
        } else if (mapping.axis == "y") {
            newTranslation.setY(mapping.initialTranslation.y() + transformedValue);
        } else if (mapping.axis == "z") {
            newTranslation.setZ(mapping.initialTranslation.z() + transformedValue);
        }
        
        mapping.transform->setTranslation(newTranslation);
        
        qDebug() << "[ThreeDSceneAdapter] 平移应用 node=" << mapping.nodeName
                 << " translation=" << newTranslation;
    }
}

QStringList ThreeDSceneAdapter::getAvailableNodes() const
{
    // 如果缓存为空，说明还没有解析过，需要先解析（延迟解析）
    // 注意：虽然这是const方法，但延迟解析是合理的副作用
    if (m_nodeCache.isEmpty() && m_rootEntity) {
        const_cast<ThreeDSceneAdapter*>(this)->parseNodeTree(m_rootEntity);
        qDebug() << "[ThreeDSceneAdapter] 延迟解析节点树完成，共" << m_nodeCache.size() << "个节点";
    }
    
    QStringList result;
    QRegExp fragmentPattern(".*-\\d+$"); // 匹配以 "-数字" 结尾的节点名（网格碎片）
    
    for (const QString &nodeName : m_nodeCache.keys()) {
        // 过滤掉网格碎片节点（如 Static_Frame-0, Elbow_Motor-123 等）
        if (!fragmentPattern.exactMatch(nodeName)) {
            result.append(nodeName);
        }
    }
    
    return result;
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
