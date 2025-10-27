#ifndef RCS_JOYSTICK_SERVICE_H
#define RCS_JOYSTICK_SERVICE_H

#include <QObject>
#include <QMap>
#include <QLoggingCategory>
#include "../../common/types/CoreTypes.h"
#include "../../core/event/EventBus.h"
#include "../../core/state/StateStore.h"
#include "../../application/config/ConfigurationManager.h"
#include "../log/LogService.h"
#include "../device/MotorService.h"
#include "../../infrastructure/input/JoystickHardware.h"

Q_DECLARE_LOGGING_CATEGORY(joystickService)

namespace RCS {

/**
 * @brief 手柄设备信息
 */
struct JoystickInfo {
    int id;                    // 手柄ID（0=左，1=右）
    QString name;              // 手柄名称
    QString serial;            // 序列号
    bool connected;            // 是否连接
    int buttonCount;           // 按钮数量
    int axisCount;             // 轴数量
};

/**
 * @brief 设备映射配置
 */
struct DeviceMapping {
    enum TargetType {
        Motor,                 // 电机
        Cylinder              // 油缸
    };
    
    TargetType targetType;    // 目标类型
    int targetId;             // 目标ID
    double scale;             // 缩放系数
    bool invert;              // 是否反转
};

/**
 * @brief 手柄服务
 * 
 * 管理手柄设备，处理输入事件，提供映射配置
 */
class JoystickService : public QObject {
    Q_OBJECT
    
public:
    explicit JoystickService(QObject* parent = nullptr);
    ~JoystickService();
    
    // ========== 初始化 ==========
    bool initialize();
    void shutdown();
    
    // ========== 依赖注入 ==========
    void setEventBus(IEventBus* eventBus);
    void setStateStore(IStateStore* stateStore);
    void setConfigurationManager(ConfigurationManager* configManager);
    void setLogService(LogService* logService);
    void setMotorService(MotorService* motorService);
    
    // ========== 手柄管理 ==========
    QList<JoystickInfo> getAvailableJoysticks() const;
    bool isJoystickConnected(int joystickId) const;
    int getConnectedCount() const;
    
    // ========== 映射配置 ==========
    bool loadMappingConfig(const QString& filePath);
    bool saveMappingConfig(const QString& filePath);
    bool setButtonMapping(int joystickId, int button, const DeviceMapping& mapping);
    bool setAxisMapping(int joystickId, int axis, const DeviceMapping& mapping);
    DeviceMapping getButtonMapping(int joystickId, int button) const;
    DeviceMapping getAxisMapping(int joystickId, int axis) const;
    void clearMappings();
    
signals:
    // ========== 信号 ==========
    void joystickConnected(int joystickId);
    void joystickDisconnected(int joystickId);
    void buttonPressed(int joystickId, int button);
    void buttonReleased(int joystickId, int button);
    void buttonLongPressed(int joystickId, int button);
    void axisChanged(int joystickId, int axis, double value);
    
private slots:
    // ========== JoystickHardware信号回调 ==========
    void onJoystickConnected(int joystickId);
    void onJoystickDisconnected(int joystickId);
    void onButtonChanged(int joystickId, int button, int state);
    void onAxisChanged(int joystickId, int axis, double value);
    
private:
    // ========== 路由处理 ==========
    void routeButtonEvent(int joystickId, int button, int state);
    void routeAxisEvent(int joystickId, int axis, double value);
    void routeToMotor(const DeviceMapping& mapping, double value);
    qint16 calculateControlValue(const DeviceMapping& mapping, double inputValue);
    
    // ========== 依赖 ==========
    IEventBus* m_eventBus;
    IStateStore* m_stateStore;
    ConfigurationManager* m_configManager;
    LogService* m_logService;
    MotorService* m_motorService;
    
    // ========== 硬件层 ==========
    JoystickHardware* m_hardware;
    
    // ========== 映射缓存 ==========
    QMap<QString, DeviceMapping> m_buttonMappings;  // key: "js{id}_btn{button}"
    QMap<QString, DeviceMapping> m_axisMappings;    // key: "js{id}_axis{axis}"
    
    // ========== 状态 ==========
    bool m_initialized;
};

} // namespace RCS

#endif // RCS_JOYSTICK_SERVICE_H

