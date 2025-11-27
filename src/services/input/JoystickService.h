#ifndef RCS_JOYSTICK_SERVICE_H
#define RCS_JOYSTICK_SERVICE_H

#include "../../common/base/BaseService.h"
#include "../../common/types/CoreTypes.h"
#include "../../infrastructure/input/JoystickHardware.h"
#include <QMap>
#include <QLoggingCategory>
#include <QDateTime>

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
    
    enum CylinderAction {
        Extend,                // 伸出
        Retract                // 缩回
    };
    
    TargetType targetType;    // 目标类型
    int targetId;             // 目标ID
    bool useFixed;            // 是否使用固定值（true=固定值模式，false=比例模式）
    CylinderAction action;    // 油缸动作（仅当 targetType=Cylinder 时有效）
    
    DeviceMapping() 
        : targetType(Motor), targetId(0), useFixed(true), action(Extend) {}
};

/**
 * @brief 手柄服务
 *
 * 管理手柄设备，处理输入事件，提供映射配置
 */
class JoystickService : public BaseService {
    Q_OBJECT
    
public:
    explicit JoystickService(QObject* parent = nullptr);
    ~JoystickService() override;
    
    // ========== 手柄管理 ==========
    QList<JoystickInfo> getAvailableJoysticks() const;
    bool isJoystickConnected(int joystickId) const;
    int getConnectedCount() const;
    
    // ========== 映射配置 ==========
    bool loadMappingConfig();
    
    /**
     * @brief 重新加载映射配置（用于 UI 保存配置后同步）
     * @note 当 DeviceConfigTestViewModel::saveConfig() 保存配置后，
     *       应该调用此方法重新加载，确保 Service 层与文件同步
     */
    bool reloadMappingConfig();
    
    /**
     * @brief 保存映射配置（不推荐直接调用）
     * @note 通常应该通过 DeviceConfigTestViewModel::saveConfig() 统一保存所有设备配置
     * @warning 直接调用可能导致与 UI 层数据不一致
     * @internal 仅用于特殊场景（独立工具、测试等），当前未实现
     */
    bool saveMappingConfig(const QString& filePath);
    bool setButtonMapping(int joystickId, int button, const DeviceMapping& mapping);
    bool setAxisMapping(int joystickId, int axis, const DeviceMapping& mapping);
    DeviceMapping getButtonMapping(int joystickId, int button) const;
    DeviceMapping getAxisMapping(int joystickId, int axis) const;
    void clearMappings();
    
    // ========== 轴值查询 ==========
    /**
     * @brief 获取指定轴的当前值
     * @param joystickId 手柄ID
     * @param axis 轴编号
     * @return 轴值（-1.0 ~ 1.0），如果轴不存在返回 0.0
     */
    double getAxisValue(int joystickId, int axis) const;
    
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
    
protected:
    // ========== BaseService 生命周期 ==========
    bool doInitialize() override;
    bool doStart() override;
    void doStop() override;
    void doShutdown() override;

private:
    // ========== 硬件层 ==========
    JoystickHardware* m_hardware;
    
    // ========== 映射缓存 ==========
    QMap<QString, DeviceMapping> m_buttonMappings;  // key: "js{id}_btn{button}"
    QMap<QString, DeviceMapping> m_axisMappings;    // key: "js{id}_axis{axis}"
    
    // ========== 轴值缓存 ==========
    QMap<QString, double> m_axisValues;             // key: "js{id}_axis{axis}" -> 当前轴值
    
    // ========== 死区阈值 ==========
    static constexpr double AXIS_DEADZONE = 0.1;    // 轴死区阈值（0.1 = 10%）
    
    // ========== 轴配置 ==========
    static constexpr int CONTROL_AXIS = 1;          // 控制轴编号（1=Y轴，前后推）
    static constexpr bool PUBLISH_AXIS_EVENTS = false;  // 是否发布轴事件（频繁事件，建议关闭）
    
    // ========== 状态 ==========
    bool m_triedLazyLoad = false;    // 首次交互时尝试从ConfigurationManager缓存懒加载映射

    // ========== 日志控制/节流 ==========
    bool m_verboseLogsEnabled = false;       // 运行期是否输出详细日志
    int m_axisLogMinIntervalMs = 120;        // 轴事件日志最小间隔
    int m_buttonLogMinIntervalMs = 50;       // 按钮事件日志最小间隔
    QDateTime m_lastAxisLogAt;
    QDateTime m_lastButtonLogAt;
};

} // namespace RCS

#endif // RCS_JOYSTICK_SERVICE_H

