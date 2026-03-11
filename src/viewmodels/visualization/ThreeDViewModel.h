#ifndef THREEDVIEWMODEL_H
#define THREEDVIEWMODEL_H

#include <QObject>
#include <QVariantMap>
#include "ThreeDSceneAdapter.h"
#include "AssimpModelLoader.h"
#include "../../application/log/ThreeDDataLogger.h"
#include <QTimer>
#include <QMap>
#include <QElapsedTimer>
#include "../../common/types/CoreTypes.h"
#include <Qt3DCore/QEntity>

// Forward declarations
namespace RCS {
class MotorService;
}

namespace RCS {

/**
 * @brief 3D视图ViewModel
 * 
 * 职责：
 * 1. 管理ThreeDSceneAdapter
 * 2. 监听StateStore中的设备状态变化
 * 3. 自动更新3D场景
 */
class ThreeDViewModel : public QObject
{
    Q_OBJECT
    Q_PROPERTY(ThreeDSceneAdapter* sceneAdapter READ sceneAdapter CONSTANT)
    Q_PROPERTY(bool autoUpdate READ autoUpdate WRITE setAutoUpdate NOTIFY autoUpdateChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)

public:
    explicit ThreeDViewModel(QObject *parent = nullptr);
    ~ThreeDViewModel() override;

    ThreeDSceneAdapter* sceneAdapter() const { return m_sceneAdapter; }
    bool autoUpdate() const { return m_autoUpdate; }
    void setAutoUpdate(bool enabled);
    QString status() const { return m_status; }

    // 依赖注入接口
    void setMotorService(MotorService* motorService);

    // QML调用接口
    Q_INVOKABLE void initialize();
    Q_INVOKABLE void startMonitoring();
    Q_INVOKABLE void stopMonitoring();
    Q_INVOKABLE void manualUpdateMotor(int motorId, double position);
    Q_INVOKABLE bool loadMapping(const QString &path);
    Q_INVOKABLE void syncAllFromState();
    
    // Assimp 加载器接口（用于替代 SceneLoader，获得完全的 Transform 控制）
    Q_INVOKABLE bool loadModelWithAssimp(const QString &modelPath, Qt3DCore::QEntity *parentEntity);
    Q_INVOKABLE void setNodeRotation(const QString &nodeName, const QString &axis, float angle);
    Q_INVOKABLE void setNodeTranslation(const QString &nodeName, const QString &axis, float offset);
    AssimpModelLoader* assimpLoader() const { return m_assimpLoader; }
    
    // 获取电机映射信息（用于测试界面）
    Q_INVOKABLE QString getMotorNodeName(int motorId) const;
    Q_INVOKABLE QString getMotorAxis(int motorId) const;
    Q_INVOKABLE QString getMotorTransformType(int motorId) const;
    Q_INVOKABLE bool hasMotorMapping(int motorId) const;
    
    // 数据记录接口（用于论文实验）
    Q_INVOKABLE void setDataLoggingEnabled(bool enable, const QString& filePath = QString());
    Q_INVOKABLE int getLoggedDataCount() const;
    Q_INVOKABLE void saveLoggedData();

signals:
    void autoUpdateChanged();
    void statusChanged();
    void initialized();

private slots:
    void onStateChanged(const QString &key, const QVariant &value);
    void onFlushTimer();
    
    // 电机状态变化槽函数
    void onMotorStateChanged(quint8 motorId, const MotorInfo& info);

private:
    void setStatus(const QString &status);
    void subscribeToEvents();
    void unsubscribeFromEvents();
    void startFlushTimer();
    void stopFlushTimer();
    void flushPending();

    ThreeDSceneAdapter *m_sceneAdapter;
    AssimpModelLoader *m_assimpLoader;  // Assimp 加载器（替代 SceneLoader）
    bool m_autoUpdate;
    QString m_status;
    QStringList m_subscriptionIds;
    bool m_useAssimp = false;  // 是否使用 Assimp 加载模型

    // Service 依赖
    MotorService* m_motorService = nullptr;

    // 双层节流/合并（3D侧）：事件合并成最新快照，按帧率批量刷新
    QTimer m_flushTimer;
    QMap<int, double> m_pendingMotorPositions;     // motorId -> latest position
    QMap<int, double> m_lastAppliedPositions;       // motorId -> last applied position (用于死区检查)
    QMap<int, QDateTime> m_lastUpdateTime;          // motorId -> 上次更新时间（用于强制更新检查）
    static constexpr double POSITION_DEADBAND = 0.1; // 位置变化死区（度），小于此值不更新模型
    static constexpr int FORCE_UPDATE_INTERVAL_MS = 1000; // 强制更新间隔（毫秒），超过此时间即使变化小也更新
    
    // 运动高亮管理
    QMap<int, QTimer*> m_highlightTimers;  // motorId -> 高亮移除定时器（用于自动更新）
    QMap<int, QString> m_motorNodeNames;   // motorId -> nodeName (用于移除高亮)
    QMap<QString, QTimer*> m_nodeHighlightTimers;  // nodeName -> 高亮移除定时器（用于手动控制）
    static constexpr int HIGHLIGHT_DURATION_MS = 200; // 运动停止后200ms移除高亮
    
    // Assimp 模式下的电机-节点映射配置
    struct MotorNodeMapping {
        QString nodeName;
        QString transformType;  // "rotation" or "translation"
        QString axis;
        double scale;
        double offset;
    };
    QMap<int, MotorNodeMapping> m_motorNodeMappings;  // motorId -> 节点映射
    bool loadMotorNodeMappings(const QString &configPath);  // 加载映射配置
    
    // 数据记录器（用于论文实验）
    ThreeDDataLogger* m_dataLogger;  ///< 3D数据记录器
    QMap<quint8, QDateTime> m_motorReceiveTimes;  ///< 电机数据接收时间（用于记录）
    QElapsedTimer m_fpsTimer;  ///< FPS计算定时器
    int m_frameCount;  ///< 帧计数器（用于FPS计算）
};

} // namespace RCS

#endif // THREEDVIEWMODEL_H
