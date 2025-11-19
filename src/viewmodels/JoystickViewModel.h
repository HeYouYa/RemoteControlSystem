#ifndef RCS_JOYSTICK_VIEWMODEL_H
#define RCS_JOYSTICK_VIEWMODEL_H

#include <QObject>
#include <QVariantList>
#include <QVariantMap>
#include <QLoggingCategory>

Q_DECLARE_LOGGING_CATEGORY(joystickViewModel)

namespace RCS {

class JoystickService;
class IEventBus;
class IStateStore;

/**
 * @brief 手柄测试ViewModel
 * 
 * 提供手柄状态显示和映射配置功能
 */
class JoystickViewModel : public QObject {
    Q_OBJECT
    
    Q_PROPERTY(QVariantList joysticks READ joysticks NOTIFY joysticksChanged)
    Q_PROPERTY(int connectedCount READ connectedCount NOTIFY connectedCountChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusMessageChanged)
    
public:
    explicit JoystickViewModel(QObject* parent = nullptr);
    ~JoystickViewModel();
    
    // ========== 自动依赖注入 ==========
    void setJoystickService(JoystickService* service);
    void setEventBus(IEventBus* eventBus);
    void setStateStore(IStateStore* stateStore);
    
    // ========== 属性访问器 ==========
    QVariantList joysticks() const { return m_joysticks; }
    int connectedCount() const { return m_connectedCount; }
    QString statusMessage() const { return m_statusMessage; }
    
    // ========== QML调用方法 ==========
    Q_INVOKABLE void refreshJoysticks();
    Q_INVOKABLE void setButtonMapping(int joystickId, int button, const QString& target, int targetId);
    Q_INVOKABLE void setAxisMapping(int joystickId, int axis, const QString& target, int targetId);
    Q_INVOKABLE void clearMappings();
    Q_INVOKABLE void saveMappings();
    Q_INVOKABLE QVariantList getButtonMappingSnapshot(int joystickId) const;
    
signals:
    void joysticksChanged();
    void connectedCountChanged();
    void statusMessageChanged();
    void buttonPressed(int joystickId, int button);
    void buttonReleased(int joystickId, int button);
    void axisChanged(int joystickId, int axis, double value);
    
private slots:
    void onJoystickConnected(int joystickId);
    void onJoystickDisconnected(int joystickId);
    void onButtonPressed(int joystickId, int button);
    void onButtonReleased(int joystickId, int button);
    void onButtonLongPressed(int joystickId, int button);
    void onAxisChanged(int joystickId, int axis, double value);
    
private:
    void updateJoystickList();
    void setStatusMessage(const QString& message);
    
    // ========== 依赖 ==========
    JoystickService* m_joystickService;
    IEventBus* m_eventBus;
    IStateStore* m_stateStore;
    
    // ========== UI状态 ==========
    QVariantList m_joysticks;
    int m_connectedCount;
    QString m_statusMessage;
};

} // namespace RCS

#endif // RCS_JOYSTICK_VIEWMODEL_H



