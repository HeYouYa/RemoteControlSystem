#ifndef THREEDSCENEADAPTER_H
#define THREEDSCENEADAPTER_H

#include <QObject>
#include <QVariantMap>
#include <QJsonObject>
#include <Qt3DCore/QEntity>
#include <Qt3DCore/QTransform>
#include <QVector3D>

namespace RCS {

/**
 * @brief 3D场景适配器 - 连接设备状态与3D模型
 * 
 * 职责：
 * 1. 加载3D映射配置
 * 2. 解析FBX模型节点结构
 * 3. 监听StateStore中的设备状态
 * 4. 实时更新3D模型的Transform
 */
class ThreeDSceneAdapter : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool isReady READ isReady NOTIFY isReadyChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(int motorCount READ motorCount NOTIFY motorCountChanged)
    Q_PROPERTY(int cylinderCount READ cylinderCount NOTIFY cylinderCountChanged)

public:
    explicit ThreeDSceneAdapter(QObject *parent = nullptr);
    ~ThreeDSceneAdapter() override;

    bool isReady() const { return m_isReady; }
    QString status() const { return m_status; }
    int motorCount() const { return m_motorNodes.size(); }
    int cylinderCount() const { return m_cylinderNodes.size(); }

    // QML调用接口
    Q_INVOKABLE bool loadMappingConfig(const QString &configPath);
    Q_INVOKABLE void setRootEntity(Qt3DCore::QEntity *rootEntity);
    Q_INVOKABLE void updateMotorPosition(int motorId, double position);
    Q_INVOKABLE void updateCylinderPosition(int cylinderId, double position);
    Q_INVOKABLE QStringList getAvailableNodes() const;
    Q_INVOKABLE void debugPrintNodeTree();

signals:
    void isReadyChanged();
    void statusChanged();
    void motorCountChanged();
    void cylinderCountChanged();
    void mappingLoaded(bool success, const QString &message);
    void nodeNotFound(const QString &nodeName);

private slots:
    void onMotorStateChanged(int motorId, const QVariantMap &state);
    void onCylinderStateChanged(int cylinderId, const QVariantMap &state);

private:
    struct NodeMapping {
        QString nodeName;           // 3D模型中的节点名称
        Qt3DCore::QEntity *entity;  // 实体指针
        Qt3DCore::QTransform *transform; // Transform组件
        QString transformType;      // "rotation" 或 "translation"
        QString axis;               // "x", "y", "z"
        double scale;               // 缩放系数
        double offset;              // 偏移量
        double minValue;            // 最小值
        double maxValue;            // 最大值
        QVector3D initialRotation;  // 初始旋转（欧拉角）
        QVector3D initialTranslation; // 初始位置
        QVector3D initialScale;     // 初始缩放
    };

    void parseNodeTree(Qt3DCore::QEntity *entity, const QString &prefix = "");
    Qt3DCore::QEntity* findNodeByName(Qt3DCore::QEntity *root, const QString &name);
    Qt3DCore::QEntity* findNodeByNameRecursive(Qt3DCore::QEntity *root, const QString &name);
    Qt3DCore::QTransform* getOrCreateTransform(Qt3DCore::QEntity *entity);
    void applyTransform(NodeMapping &mapping, double value);
    void setStatus(const QString &status);
    void rebuildMappings(); // 根据 m_mappingConfig 与 m_rootEntity 重建电机/油缸映射

    bool m_isReady;
    QString m_status;
    Qt3DCore::QEntity *m_rootEntity;
    QJsonObject m_mappingConfig;
    
    QMap<int, NodeMapping> m_motorNodes;    // motorId -> NodeMapping
    QMap<int, NodeMapping> m_cylinderNodes; // cylinderId -> NodeMapping
    QMap<QString, Qt3DCore::QEntity*> m_nodeCache; // 节点名称缓存
};

} // namespace RCS

#endif // THREEDSCENEADAPTER_H
