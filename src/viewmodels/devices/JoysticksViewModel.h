#ifndef RCS_JOYSTICKS_VIEWMODEL_H
#define RCS_JOYSTICKS_VIEWMODEL_H

#include "../base/BaseMultiDeviceViewModel.h"
#include <QLoggingCategory>

Q_DECLARE_LOGGING_CATEGORY(joysticksViewModel)

namespace RCS {

// 前向声明
class JoystickService;
struct DeviceMapping;

/**
 * @brief 多手柄管理 ViewModel
 * 
 * 继承 BaseMultiDeviceViewModel，管理 2 个手柄的状态、按键事件和映射配置
 * 
 * 功能：
 * - 状态查询（单个/全部）
 * - 按键事件转发
 * - 映射配置
 * - 左右手柄自动分配
 */
class JoysticksViewModel : public BaseMultiDeviceViewModel
{
    Q_OBJECT
    
    // 左右手柄ID (自动分配)
    Q_PROPERTY(int leftJoystickId READ leftJoystickId NOTIFY joystickAssignmentsChanged)
    Q_PROPERTY(int rightJoystickId READ rightJoystickId NOTIFY joystickAssignmentsChanged)
    
    // ========== 手柄映射设置属性 ==========
    
    /**
     * @brief 手柄控制启用开关
     */
    Q_PROPERTY(bool joystickEnabled READ joystickEnabled WRITE setJoystickEnabled NOTIFY joystickEnabledChanged)
    
    /**
     * @brief 当前选中的手柄索引 (0=左手柄, 1=右手柄)
     */
    Q_PROPERTY(int selectedJoystick READ selectedJoystick WRITE setSelectedJoystick NOTIFY selectedJoystickChanged)
    
    /**
     * @brief 可控制的设备列表（用于下拉框）
     * 返回: ["电机1", "电机2", ..., "电机6", "油缸1", ..., "油缸6"]
     */
    Q_PROPERTY(QStringList controlDevices READ controlDevices CONSTANT)
    
    /**
     * @brief 当前选中手柄的按钮映射列表
     */
    Q_PROPERTY(QVariantList currentButtonMappings READ currentButtonMappings NOTIFY currentButtonMappingsChanged)
    
    /**
     * @brief 当前选中手柄的死区值 (0.0-0.5)
     */
    Q_PROPERTY(double currentDeadzone READ currentDeadzone WRITE setCurrentDeadzone NOTIFY currentDeadzoneChanged)
    
    /**
     * @brief 当前选中手柄的长按时间 (100-2000ms)
     */
    Q_PROPERTY(int currentLongPressTime READ currentLongPressTime WRITE setCurrentLongPressTime NOTIFY currentLongPressTimeChanged)
    
    /**
     * @brief 当前选中手柄是否需要长按才触发控制
     */
    Q_PROPERTY(bool currentRequireLongPress READ currentRequireLongPress WRITE setCurrentRequireLongPress NOTIFY currentRequireLongPressChanged)
    
public:
    explicit JoysticksViewModel(QObject* parent = nullptr);
    ~JoysticksViewModel() override;
    
    // ========== 常量 ==========
    static constexpr int JOYSTICK_COUNT = 2;
    
    // ========== 依赖注入 ==========
    void setJoystickService(JoystickService* service);
    
    // ========== 重写基类方法 ==========
    void initialize() override;
    void cleanup() override;
    void refreshDevices() override;
    
    // ========== 状态查询 ==========
    
    /**
     * @brief 获取指定手柄的状态 (兼容旧API)
     */
    Q_INVOKABLE QVariantMap getJoystickState(int joystickId) const;
    
    /**
     * @brief 获取所有手柄状态列表 (兼容旧API)
     */
    QVariantList joystickStates() const { return deviceStates(); }
    
    /**
     * @brief 获取单个按钮的映射配置（用于 C++ 控制逻辑）
     * @param joystickId 手柄ID (0=左, 1=右)
     * @param button 按钮编号
     * @return 设备映射配置结构体，未映射按钮返回默认 DeviceMapping（targetId = 0）
     * @note 与 getButtonMappingsForJoystick 不同，此方法返回原生结构体而非 QVariantList
     *       用于 ManualModeViewModel 获取按钮映射进行控制路由
     */
    DeviceMapping getButtonMapping(int joystickId, int button) const;
    
    /**
     * @brief 获取指定轴的当前值
     * @param joystickId 手柄ID (0=左, 1=右)
     * @param axis 轴编号
     * @return 轴值（-1.0 ~ 1.0），如果轴不存在返回 0.0
     * @note 用于 ManualModeViewModel 在按钮按下时读取当前轴值
     */
    double getAxisValue(int joystickId, int axis) const;
    
    /**
     * @brief 获取左手柄ID
     */
    int leftJoystickId() const { return m_leftJoystickId; }
    
    /**
     * @brief 获取右手柄ID
     */
    int rightJoystickId() const { return m_rightJoystickId; }
    
    // ========== 手柄映射设置访问器 ==========
    
    /**
     * @brief 获取手柄控制启用状态
     */
    bool joystickEnabled() const { return m_joystickEnabled; }
    
    /**
     * @brief 设置手柄控制启用状态
     */
    Q_INVOKABLE void setJoystickEnabled(bool enabled);
    
    /**
     * @brief 获取当前选中的手柄索引
     */
    int selectedJoystick() const { return m_selectedJoystick; }
    
    /**
     * @brief 设置当前选中的手柄索引
     */
    void setSelectedJoystick(int index);
    
    /**
     * @brief 获取可控制的设备列表
     */
    QStringList controlDevices() const;
    
    /**
     * @brief 获取当前选中手柄的按钮映射列表
     */
    QVariantList currentButtonMappings() const;
    
    // ========== 手柄参数访问器 ==========
    
    /**
     * @brief 获取当前选中手柄的死区值
     */
    double currentDeadzone() const;
    
    /**
     * @brief 设置当前选中手柄的死区值
     * @param value 死区值 (0.0-0.5)
     */
    Q_INVOKABLE void setCurrentDeadzone(double value);
    
    /**
     * @brief 获取当前选中手柄的长按时间
     */
    int currentLongPressTime() const;
    
    /**
     * @brief 设置当前选中手柄的长按时间
     * @param value 长按时间 (100-2000ms)
     */
    Q_INVOKABLE void setCurrentLongPressTime(int value);
    
    /**
     * @brief 获取当前选中手柄是否需要长按
     */
    bool currentRequireLongPress() const;
    
    /**
     * @brief 设置当前选中手柄是否需要长按
     * @param value 是否需要长按
     */
    Q_INVOKABLE void setCurrentRequireLongPress(bool value);
    
    // ========== 手柄参数获取/设置方法 ==========
    
    /**
     * @brief 获取指定手柄的死区值
     * @param joystickId 手柄ID ("left" 或 "right")
     * @return 死区值 (0.0-0.5)
     */
    Q_INVOKABLE double getDeadzone(const QString& joystickId) const;
    
    /**
     * @brief 获取指定手柄的长按时间
     * @param joystickId 手柄ID ("left" 或 "right")
     * @return 长按时间 (100-2000ms)
     */
    Q_INVOKABLE int getLongPressTime(const QString& joystickId) const;
    
    /**
     * @brief 获取指定手柄是否需要长按
     * @param joystickId 手柄ID ("left" 或 "right")
     * @return 是否需要长按
     */
    Q_INVOKABLE bool getRequireLongPress(const QString& joystickId) const;
    
    /**
     * @brief 设置指定手柄的死区值
     * @param joystickId 手柄ID ("left" 或 "right")
     * @param value 死区值 (0.0-0.5)
     * @return 设置是否成功
     */
    Q_INVOKABLE bool setDeadzone(const QString& joystickId, double value);
    
    /**
     * @brief 设置指定手柄的长按时间
     * @param joystickId 手柄ID ("left" 或 "right")
     * @param value 长按时间 (100-2000ms)
     * @return 设置是否成功
     */
    Q_INVOKABLE bool setLongPressTime(const QString& joystickId, int value);
    
    /**
     * @brief 设置指定手柄是否需要长按
     * @param joystickId 手柄ID ("left" 或 "right")
     * @param value 是否需要长按
     * @return 设置是否成功
     */
    Q_INVOKABLE bool setRequireLongPress(const QString& joystickId, bool value);
    
    // ========== 映射配置方法 ==========
    Q_INVOKABLE void setButtonMapping(int joystickId, int button, const QString& target, int targetId);
    Q_INVOKABLE QVariantList getButtonMappings(int joystickId) const;
    Q_INVOKABLE void clearMappings();
    Q_INVOKABLE void saveMappings();
    
    /**
     * @brief 获取指定手柄的按钮映射列表（用于设置界面左右手柄并排显示）
     * @param joystickIndex 手柄索引 (0=左手柄, 1=右手柄)
     * @return 按钮映射列表
     */
    Q_INVOKABLE QVariantList getButtonMappingsForJoystick(int joystickIndex) const;
    
    /**
     * @brief 更新指定手柄的按钮映射（用于设置界面）
     * @param joystickIndex 手柄索引 (0=左手柄, 1=右手柄)
     * @param buttonIndex 按钮索引
     * @param field 字段名 ("targetId", "controlAxis", "action", "useFixed")
     * @param value 新值
     * @return 是否成功
     */
    Q_INVOKABLE bool updateButtonMappingForJoystick(int joystickIndex, int buttonIndex, const QString& field, const QVariant& value);
    
    /**
     * @brief 更新按钮映射（简化版，用于设置界面）
     * @param buttonId 按钮编号
     * @param deviceType 设备类型 ("motor" 或 "cylinder")
     * @param deviceId 设备ID (1-6)
     * @param useFixed 是否使用固定值
     */
    Q_INVOKABLE void updateButtonMapping(int buttonId, const QString& deviceType, int deviceId, bool useFixed);
    
    /**
     * @brief 更新按钮映射（扩展版，支持control_axis和action）
     * @param joystickId 手柄ID ("left" 或 "right")
     * @param buttonId 按钮编号
     * @param target 控制对象 ("motor_1"-"motor_6", "cylinder_1"-"cylinder_6", "all")
     * @param controlAxis 控制轴 (-1=无/按下即发送, 0=X轴, 1=Y轴)
     * @param action 动作 ("forward", "reverse", "extend", "retract", "stop")
     * @param useFixed 是否使用固定值
     * @return 设置是否成功
     */
    Q_INVOKABLE bool updateButtonMapping(const QString& joystickId, int buttonId, 
                                          const QString& target, int controlAxis, 
                                          const QString& action, bool useFixed);
    
    // ========== 兼容旧API ==========
    Q_INVOKABLE void refreshJoysticks() { refreshDevices(); }
    
signals:
    // 兼容旧信号名
    void joystickStatesChanged();
    void joystickStateChanged(int joystickId);
    void joystickAssignmentsChanged();
    
    // 手柄映射设置信号
    void joystickEnabledChanged();
    void selectedJoystickChanged();
    void currentButtonMappingsChanged();
    
    // 手柄参数信号
    void currentDeadzoneChanged();
    void currentLongPressTimeChanged();
    void currentRequireLongPressChanged();
    
    // 按键事件信号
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
    
protected:
    QVariantMap createDefaultDeviceState(int deviceId) const override;
    
private:
    void updateJoystickList();
    void updateJoystickAssignments();
    void loadJoystickParamsFromService();
    
    // ========== 服务依赖 ==========
    JoystickService* m_joystickService;
    
    // ========== 手柄分配 ==========
    int m_leftJoystickId;
    int m_rightJoystickId;
    
    // ========== 手柄映射设置状态 ==========
    bool m_joystickEnabled = true;      ///< 手柄控制启用状态
    int m_selectedJoystick = 0;         ///< 当前选中的手柄索引 (0=左, 1=右)
    
    // ========== 手柄参数缓存 ==========
    // 左手柄参数
    double m_leftDeadzone = 0.1;        ///< 左手柄死区值
    int m_leftLongPressTime = 500;      ///< 左手柄长按时间(ms)
    bool m_leftRequireLongPress = false; ///< 左手柄是否需要长按
    
    // 右手柄参数
    double m_rightDeadzone = 0.1;       ///< 右手柄死区值
    int m_rightLongPressTime = 500;     ///< 右手柄长按时间(ms)
    bool m_rightRequireLongPress = false; ///< 右手柄是否需要长按
};

} // namespace RCS

#endif // RCS_JOYSTICKS_VIEWMODEL_H
