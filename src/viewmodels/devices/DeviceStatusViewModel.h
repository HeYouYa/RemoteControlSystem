#ifndef RCS_DEVICE_STATUS_VIEWMODEL_H
#define RCS_DEVICE_STATUS_VIEWMODEL_H

#include <QObject>
#include <QMap>
#include "../../common/types/CoreTypes.h"
#include "../base/BaseViewModel.h"

namespace RCS {

// 前向声明
class MotorService;
class CylinderService;
class CameraService;
class JoystickService;

/**
 * @brief 设备状态视图模型
 * 
 * 聚合所有设备（电机、油缸、相机、手柄）的连接状态，
 * 为 QML 界面提供统一的设备在线状态查询接口。
 * 
 * 继承 BaseViewModel 以获得通用功能：
 * - 错误处理机制 (errorMessage, setError)
 * - 加载状态管理 (isLoading)
 * - 初始化/清理流程 (initialize, cleanup)
 * 
 * 注意：设备的详细参数和控制功能由各自的 ViewModel 负责
 */
class DeviceStatusViewModel : public BaseViewModel
{
    Q_OBJECT
    
    // ========== 电机连接状态 ==========
    Q_PROPERTY(int connectedMotorCount READ connectedMotorCount 
               NOTIFY connectedMotorCountChanged)
    
    // ========== 油缸连接状态 ==========
    Q_PROPERTY(int connectedCylinderCount READ connectedCylinderCount 
               NOTIFY connectedCylinderCountChanged)
    
    // ========== 相机连接状态 ==========
    Q_PROPERTY(int connectedCameraCount READ connectedCameraCount 
               NOTIFY connectedCameraCountChanged)
    Q_PROPERTY(bool camera1Connected READ camera1Connected 
               NOTIFY camera1ConnectedChanged)
    Q_PROPERTY(bool camera2Connected READ camera2Connected 
               NOTIFY camera2ConnectedChanged)
    
    // ========== 手柄连接状态 ==========
    Q_PROPERTY(int connectedJoystickCount READ connectedJoystickCount 
               NOTIFY connectedJoystickCountChanged)
    Q_PROPERTY(bool leftJoystickConnected READ leftJoystickConnected 
               NOTIFY leftJoystickConnectedChanged)
    Q_PROPERTY(bool rightJoystickConnected READ rightJoystickConnected 
               NOTIFY rightJoystickConnectedChanged)
    
    // ========== 整体状态 ==========
    Q_PROPERTY(bool allDevicesReady READ allDevicesReady 
               NOTIFY overallStatusChanged)
    Q_PROPERTY(QString overallStatus READ overallStatus 
               NOTIFY overallStatusChanged)
    Q_PROPERTY(int totalDeviceCount READ totalDeviceCount CONSTANT)
    Q_PROPERTY(int connectedDeviceCount READ connectedDeviceCount 
               NOTIFY overallStatusChanged)

public:
    explicit DeviceStatusViewModel(QObject* parent = nullptr);
    ~DeviceStatusViewModel();
    
    // ========== 自动依赖注入（ServiceContainer 自动调用）==========
    void setMotorService(MotorService* service);
    void setCylinderService(CylinderService* service);
    void setCameraService(CameraService* service);
    void setJoystickService(JoystickService* service);
    
    // ========== 重写基类方法 ==========
    void initialize() override;
    void cleanup() override;
    
    // ========== 单设备连接查询 ==========
    Q_INVOKABLE bool isMotorConnected(int motorId) const;
    Q_INVOKABLE bool isCylinderConnected(int cylinderId) const;
    Q_INVOKABLE bool isCameraConnected(int cameraId) const;
    Q_INVOKABLE bool isJoystickConnected(int joystickId) const;
    
    // ========== 属性访问器 ==========
    int connectedMotorCount() const;
    int connectedCylinderCount() const;
    int connectedCameraCount() const;
    bool camera1Connected() const;
    bool camera2Connected() const;
    int connectedJoystickCount() const;
    bool leftJoystickConnected() const;
    bool rightJoystickConnected() const;
    bool allDevicesReady() const;
    QString overallStatus() const;
    int totalDeviceCount() const;
    int connectedDeviceCount() const;

signals:
    // ========== 连接状态变化信号 ==========
    void motorConnectionChanged(int motorId, bool connected);
    void cylinderConnectionChanged(int cylinderId, bool connected);
    void cameraConnectionChanged(int cameraId, bool connected);
    void joystickConnectionChanged(int joystickId, bool connected);
    
    // ========== 计数变化信号 ==========
    void connectedMotorCountChanged();
    void connectedCylinderCountChanged();
    void connectedCameraCountChanged();
    void camera1ConnectedChanged();
    void camera2ConnectedChanged();
    void connectedJoystickCountChanged();
    void leftJoystickConnectedChanged();
    void rightJoystickConnectedChanged();
    
    // ========== 整体状态信号 ==========
    void overallStatusChanged();

private slots:
    // ========== Service 信号处理 ==========
    void onMotorStateChanged(quint8 motorId, const MotorInfo& info);
    void onCylinderStateChanged(quint8 cylinderId, quint8 state);
    void onCameraStateChanged(quint8 cameraId, const CameraInfo& state);
    void onJoystickConnected(int joystickId);
    void onJoystickDisconnected(int joystickId);

private:
    void connectServiceSignals();
    void syncJoystickStates();
    void updateOverallStatus();
    QString generateStatusText() const;
    
    // ========== 依赖（通过自动注入设置）==========
    MotorService* m_motorService = nullptr;
    CylinderService* m_cylinderService = nullptr;
    CameraService* m_cameraService = nullptr;
    JoystickService* m_joystickService = nullptr;
    
    // ========== 连接状态缓存 ==========
    QMap<int, bool> m_motorConnections;      // motorId -> connected
    QMap<int, bool> m_cylinderConnections;   // cylinderId -> connected
    QMap<int, bool> m_cameraConnections;     // cameraId -> connected
    QMap<int, bool> m_joystickConnections;   // joystickId -> connected
    
    // ========== 常量 ==========
    static constexpr int MOTOR_COUNT = 6;
    static constexpr int CYLINDER_COUNT = 6;
    static constexpr int CAMERA_COUNT = 2;
    static constexpr int JOYSTICK_COUNT = 2;
    static constexpr int TOTAL_DEVICE_COUNT = 16;
};

} // namespace RCS

#endif // RCS_DEVICE_STATUS_VIEWMODEL_H
