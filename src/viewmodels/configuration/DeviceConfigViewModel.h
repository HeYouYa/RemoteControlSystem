#ifndef RCS_DEVICE_CONFIG_VIEWMODEL_H
#define RCS_DEVICE_CONFIG_VIEWMODEL_H

#include "../base/BaseViewModel.h"
#include <QVariantList>
#include <QVariantMap>

namespace RCS {

// 前向声明
class ConfigurationManager;
class IEventBus;

/**
 * @brief 设备配置 ViewModel
 * 
 * 统一管理所有设备配置的读取、修改和热加载功能，
 * 为操作界面、参数设置界面和其他 ViewModel 提供配置访问接口。
 * 
 * 功能：
 * - 配置读取：电机、油缸、手柄、相机配置
 * - 配置修改：带验证的配置更新
 * - 配置保存：保存到文件并发布热加载事件
 * - 配置重载：从文件重新加载配置
 */
class DeviceConfigViewModel : public BaseViewModel
{
    Q_OBJECT
    
    // ========== 配置列表属性 ==========
    Q_PROPERTY(QVariantList motorConfigs READ motorConfigs NOTIFY motorConfigsChanged)
    Q_PROPERTY(QVariantList cylinderConfigs READ cylinderConfigs NOTIFY cylinderConfigsChanged)
    Q_PROPERTY(QVariantList joystickConfigs READ joystickConfigs NOTIFY joystickConfigsChanged)
    Q_PROPERTY(QVariantList cameraConfigs READ cameraConfigs NOTIFY cameraConfigsChanged)
    
    // ========== 路径配置属性 ==========
    Q_PROPERTY(QVariantMap pathConfig READ pathConfig NOTIFY pathConfigChanged)
    
    // ========== 设备数量属性 ==========
    Q_PROPERTY(int motorCount READ motorCount NOTIFY motorCountChanged)
    Q_PROPERTY(int cylinderCount READ cylinderCount NOTIFY cylinderCountChanged)
    
    // ========== 状态属性 ==========
    Q_PROPERTY(bool hasUnsavedChanges READ hasUnsavedChanges NOTIFY hasUnsavedChangesChanged)
    
public:
    explicit DeviceConfigViewModel(QObject* parent = nullptr);
    ~DeviceConfigViewModel() override;
    
    // ========== 依赖注入 ==========
    
    /**
     * @brief 设置配置管理器
     * @param manager ConfigurationManager 实例
     */
    void setConfigurationManager(ConfigurationManager* manager);
    
    /**
     * @brief 设置事件总线
     * @param bus IEventBus 实例
     */
    void setEventBus(IEventBus* bus);

    // ========== 重写基类方法 ==========
    
    /**
     * @brief 初始化 ViewModel
     * 
     * 从 ConfigurationManager 加载配置
     */
    void initialize() override;
    
    /**
     * @brief 清理 ViewModel 资源
     */
    void cleanup() override;
    
    // ========== 配置读取 ==========
    
    /**
     * @brief 获取指定电机的配置
     * @param motorId 电机ID (1-6)
     * @return 电机配置对象
     */
    Q_INVOKABLE QVariantMap getMotorConfig(int motorId) const;
    
    /**
     * @brief 获取指定油缸的配置
     * @param cylinderId 油缸ID (1-6)
     * @return 油缸配置对象
     */
    Q_INVOKABLE QVariantMap getCylinderConfig(int cylinderId) const;
    
    /**
     * @brief 获取指定手柄的配置
     * @param joystickId 手柄ID (0=左手柄, 1=右手柄)
     * @return 手柄配置对象
     */
    Q_INVOKABLE QVariantMap getJoystickConfig(int joystickId) const;
    
    /**
     * @brief 获取指定相机的配置
     * @param cameraId 相机ID (1, 2)
     * @return 相机配置对象
     */
    Q_INVOKABLE QVariantMap getCameraConfig(int cameraId) const;
    
    // ========== 路径配置读取 ==========
    
    /**
     * @brief 获取路径配置
     * @return 路径配置对象（包含model、recording、logs路径）
     */
    Q_INVOKABLE QVariantMap getPathConfig() const;
    
    /**
     * @brief 获取串口配置
     * @return 串口配置对象（包含portname、baudrate、databit、stopbit、checkbit）
     */
    Q_INVOKABLE QVariantMap getSerialPortConfig() const;
    
    /**
     * @brief 设置串口配置
     * @param config 串口配置对象
     * @return 设置是否成功
     */
    Q_INVOKABLE bool setSerialPortConfig(const QVariantMap& config);
    
    // ========== 配置列表访问器 ==========
    
    /**
     * @brief 获取所有电机配置列表
     * @return 电机配置列表
     */
    QVariantList motorConfigs() const;
    
    /**
     * @brief 获取所有油缸配置列表
     * @return 油缸配置列表
     */
    QVariantList cylinderConfigs() const;
    
    /**
     * @brief 获取所有手柄配置列表
     * @return 手柄配置列表
     */
    QVariantList joystickConfigs() const;
    
    /**
     * @brief 获取所有相机配置列表
     * @return 相机配置列表
     */
    QVariantList cameraConfigs() const;
    
    /**
     * @brief 获取路径配置
     * @return 路径配置对象
     */
    QVariantMap pathConfig() const;
    
    /**
     * @brief 获取电机数量
     * @return 电机数量
     */
    int motorCount() const;
    
    /**
     * @brief 获取油缸数量
     * @return 油缸数量
     */
    int cylinderCount() const;

    // ========== 配置修改 ==========
    
    /**
     * @brief 设置电机配置
     * @param motorId 电机ID (1-6)
     * @param config 电机配置对象
     * @return 设置是否成功（验证通过）
     */
    Q_INVOKABLE bool setMotorConfig(int motorId, const QVariantMap& config);
    
    /**
     * @brief 设置油缸配置
     * @param cylinderId 油缸ID (1-6)
     * @param config 油缸配置对象
     * @return 设置是否成功（验证通过）
     */
    Q_INVOKABLE bool setCylinderConfig(int cylinderId, const QVariantMap& config);
    
    /**
     * @brief 设置手柄配置
     * @param joystickId 手柄ID (0=左手柄, 1=右手柄)
     * @param config 手柄配置对象
     * @return 设置是否成功（验证通过）
     */
    Q_INVOKABLE bool setJoystickConfig(int joystickId, const QVariantMap& config);
    
    /**
     * @brief 设置相机配置
     * @param cameraId 相机ID (1, 2)
     * @param config 相机配置对象
     * @return 设置是否成功（验证通过）
     */
    Q_INVOKABLE bool setCameraConfig(int cameraId, const QVariantMap& config);
    
    /**
     * @brief 设置路径配置
     * @param config 路径配置对象（包含model、recording、logs路径）
     * @return 设置是否成功
     */
    Q_INVOKABLE bool setPathConfig(const QVariantMap& config);
    
    // ========== 电机增删操作 ==========
    
    /**
     * @brief 添加新电机
     * @param name 电机名称（可选，默认自动生成）
     * @return 新电机的ID字符串（如"motor7"），失败返回空字符串
     */
    Q_INVOKABLE QString addMotor(const QString& name = "");
    
    /**
     * @brief 删除指定电机
     * @param motorId 电机ID字符串（如"motor1"）
     * @return 删除是否成功
     */
    Q_INVOKABLE bool removeMotor(const QString& motorId);
    
    /**
     * @brief 获取所有电机ID列表
     * @return 电机ID字符串列表
     */
    Q_INVOKABLE QStringList getMotorIds() const;
    
    // ========== 油缸增删操作 ==========
    
    /**
     * @brief 添加新油缸
     * @param name 油缸名称（可选，默认自动生成）
     * @return 新油缸的ID字符串（如"cylinder7"），失败返回空字符串
     */
    Q_INVOKABLE QString addCylinder(const QString& name = "");
    
    /**
     * @brief 删除指定油缸
     * @param cylinderId 油缸ID字符串（如"cylinder1"）
     * @return 删除是否成功
     */
    Q_INVOKABLE bool removeCylinder(const QString& cylinderId);
    
    /**
     * @brief 获取所有油缸ID列表
     * @return 油缸ID字符串列表
     */
    Q_INVOKABLE QStringList getCylinderIds() const;
    
    // ========== 配置保存 ==========
    
    /**
     * @brief 保存配置到文件
     * 
     * 保存成功后会发布 CONFIG_RELOADED 事件，通知各服务更新配置
     * @return 保存是否成功
     */
    Q_INVOKABLE bool saveConfig();
    
    /**
     * @brief 重新加载配置
     * 
     * 从 ConfigurationManager 重新加载配置，放弃未保存的修改
     */
    Q_INVOKABLE void reloadConfig();
    
    /**
     * @brief 放弃未保存的修改
     * 
     * 恢复到上次保存的配置状态
     */
    Q_INVOKABLE void discardChanges();
    
    // ========== 状态查询 ==========
    
    /**
     * @brief 检查是否有未保存的修改
     * @return 如果有未保存的修改返回 true
     */
    bool hasUnsavedChanges() const;

signals:
    // ========== 配置列表变化信号 ==========
    void motorConfigsChanged();
    void cylinderConfigsChanged();
    void joystickConfigsChanged();
    void cameraConfigsChanged();
    void pathConfigChanged();
    
    // ========== 单个配置变化信号 ==========
    void motorConfigChanged(int motorId);
    void cylinderConfigChanged(int cylinderId);
    void joystickConfigChanged(int joystickId);
    void cameraConfigChanged(int cameraId);
    
    // ========== 设备增删信号 ==========
    void motorAdded(const QString& motorId);
    void motorRemoved(const QString& motorId);
    void cylinderAdded(const QString& cylinderId);
    void cylinderRemoved(const QString& cylinderId);
    void motorCountChanged();
    void cylinderCountChanged();
    
    // ========== 状态信号 ==========
    void hasUnsavedChangesChanged();
    void configSaved();
    void configReloaded();
    
private:
    // ========== 配置验证 ==========
    
    /**
     * @brief 验证电机配置
     * @param config 电机配置
     * @param errorMsg 错误消息输出
     * @return 验证是否通过
     */
    bool validateMotorConfig(const QVariantMap& config, QString& errorMsg) const;
    
    /**
     * @brief 验证油缸配置
     * @param config 油缸配置
     * @param errorMsg 错误消息输出
     * @return 验证是否通过
     */
    bool validateCylinderConfig(const QVariantMap& config, QString& errorMsg) const;
    
    /**
     * @brief 验证手柄配置
     * @param config 手柄配置
     * @param errorMsg 错误消息输出
     * @return 验证是否通过
     */
    bool validateJoystickConfig(const QVariantMap& config, QString& errorMsg) const;
    
    /**
     * @brief 验证相机配置
     * @param config 相机配置
     * @param errorMsg 错误消息输出
     * @return 验证是否通过
     */
    bool validateCameraConfig(const QVariantMap& config, QString& errorMsg) const;
    
    // ========== 内部方法 ==========
    
    /**
     * @brief 从 ConfigurationManager 加载配置
     */
    void loadConfigFromManager();
    
    /**
     * @brief 设置未保存修改标记
     * @param hasChanges 是否有未保存的修改
     */
    void setHasUnsavedChanges(bool hasChanges);
    
    /**
     * @brief 发布配置重载事件
     */
    void publishConfigReloadedEvent();
    
    /**
     * @brief 查找下一个可用的电机device_id
     * @return 下一个可用的device_id (1-255)，如果没有可用的返回-1
     */
    int findNextAvailableMotorDeviceId() const;
    
    /**
     * @brief 查找下一个可用的油缸device_id
     * @return 下一个可用的device_id (1-255)，如果没有可用的返回-1
     */
    int findNextAvailableCylinderDeviceId() const;
    
    // ========== 依赖对象 ==========
    ConfigurationManager* m_configManager = nullptr;
    IEventBus* m_eventBus = nullptr;
    
    // ========== 配置缓存 ==========
    QVariantList m_motorConfigs;
    QVariantList m_cylinderConfigs;
    QVariantList m_joystickConfigs;
    QVariantList m_cameraConfigs;
    QVariantMap m_pathConfig;
    
    // ========== 状态 ==========
    bool m_hasUnsavedChanges = false;
    
    // ========== 常量 ==========
    static const int MAX_MOTORS = 12;
    static const int MAX_CYLINDERS = 12;
};

} // namespace RCS

#endif // RCS_DEVICE_CONFIG_VIEWMODEL_H
