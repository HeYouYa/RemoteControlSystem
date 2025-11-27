#ifndef RCS_CYLINDER_TEST_VIEW_MODEL_H
#define RCS_CYLINDER_TEST_VIEW_MODEL_H

#include <QObject>
#include <QVariantList>
#include <QString>
#include <QSet>
#include <QTimer>
#include <QMap>
#include <QDateTime>
#include <memory>

namespace RCS {

// 前向声明
class IEventBus;
class CylinderService;

/**
 * @brief 油缸测试ViewModel
 *
 * 为QML提供油缸控制和状态显示接口
 * 使用EventBus架构进行事件通信
 */
class CylinderTestViewModel : public QObject
{
    Q_OBJECT
    
    // ========== 属性 ==========
    Q_PROPERTY(QVariantList cylinderStates READ cylinderStates
               NOTIFY cylinderStatesChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage
               NOTIFY statusMessageChanged)
    Q_PROPERTY(bool isConnected READ isConnected
               NOTIFY isConnectedChanged)
    Q_PROPERTY(int connectedCylinderCount READ connectedCylinderCount
               NOTIFY connectedCylinderCountChanged)
    
public:
    explicit CylinderTestViewModel(QObject* parent = nullptr);
    ~CylinderTestViewModel() override;
    
    // ========== 属性访问器 ==========
    QVariantList cylinderStates() const { return m_cylinderStates; }
    QString statusMessage() const { return m_statusMessage; }
    bool isConnected() const { return m_isConnected; }
    int connectedCylinderCount() const { return m_connectedCylinderCount; }
    
    // ========== 依赖注入 ==========
    void setCylinderService(CylinderService* cylinderService);
    void setEventBus(IEventBus* eventBus);
    
public slots:
    // ========== 油缸控制 ==========
    /**
     * @brief 伸出油缸
     * @param cylinderId 油缸ID (1-6)
     */
    Q_INVOKABLE void extendCylinder(int cylinderId);
    
    /**
     * @brief 缩回油缸
     * @param cylinderId 油缸ID (1-6)
     */
    Q_INVOKABLE void retractCylinder(int cylinderId);
    
    /**
     * @brief 停止油缸
     * @param cylinderId 油缸ID (1-6)
     */
    Q_INVOKABLE void stopCylinder(int cylinderId);
    
    /**
     * @brief 停止所有油缸
     */
    Q_INVOKABLE void stopAllCylinders();
    
    // ========== 状态查询 ==========
    /**
     * @brief 获取油缸状态文本
     * @param cylinderId 油缸ID
     * @return 状态描述
     */
    Q_INVOKABLE QString getCylinderStateText(int cylinderId) const;
    
    /**
     * @brief 获取油缸位置
     * @param cylinderId 油缸ID
     * @return 位置值 (mm)
     */
    Q_INVOKABLE float getCylinderPosition(int cylinderId) const;
    
    /**
     * @brief 检查油缸是否有传感器
     * @param cylinderId 油缸ID
     * @return 是否有传感器
     */
    Q_INVOKABLE bool hasSensor(int cylinderId) const;
    
    /**
     * @brief 刷新所有油缸状态
     */
    Q_INVOKABLE void refreshAllStates();
    
    /**
     * @brief 获取所有油缸的ViewModel列表
     * @return 包含6个油缸状态对象的QVariantList
     */
    Q_INVOKABLE QVariantList getCylinderViewModels() const;
    
signals:
    void cylinderStatesChanged();
    void statusMessageChanged();
    void isConnectedChanged();
    void connectedCylinderCountChanged();
    void operationResult(bool success, const QString& message);
    
private:
    // 事件处理
    void handleCylinderStateChanged(const QVariantMap& data);
    void handleCylinderError(const QVariantMap& data);
    
    // 辅助方法
    void updateCylinderState(int cylinderId, quint8 state);
    void setStatusMessage(const QString& message);
    QString stateToString(quint8 state) const;
    void initializeCylinderStates();
    void subscribeToEvents();
    
    // 超时检测
    void checkConnectionTimeout();
    void updateLastFeedbackTime(quint8 cylinderId);
    
    // 依赖
    CylinderService* m_cylinderService;
    IEventBus* m_eventBus;
    
    // 数据
    QVariantList m_cylinderStates;  // 6个油缸的状态
    QString m_statusMessage;
    bool m_isConnected;
    int m_connectedCylinderCount;
    QSet<quint8> m_connectedCylinders;  // 跟踪已连接的油缸
    
    // 状态缓存（从事件中获取）
    QMap<quint8, quint8> m_cylinderStateCache;  // cylinderId -> state
    QMap<quint8, float> m_cylinderPositionCache;  // cylinderId -> position
    
    // 超时检测
    QTimer* m_connectionCheckTimer;  // 连接检测定时器
    QMap<quint8, qint64> m_lastFeedbackTime;  // 每个油缸的最后反馈时间（毫秒）
    static const int CONNECTION_TIMEOUT_MS = 3000;  // 3秒超时
};

} // namespace RCS

#endif // RCS_CYLINDER_TEST_VIEW_MODEL_H
