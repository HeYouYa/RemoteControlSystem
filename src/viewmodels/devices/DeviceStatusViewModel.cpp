#include "DeviceStatusViewModel.h"
#include "../../services/device/MotorService.h"
#include "../../services/device/CylinderService.h"
#include "../../services/device/CameraService.h"
#include "../../services/input/JoystickService.h"
#include <QDebug>
#include <QTimer>

namespace RCS {

DeviceStatusViewModel::DeviceStatusViewModel(QObject* parent)
    : BaseViewModel(parent)
{
    // 初始化连接状态缓存（默认全部未连接）
    for (int i = 1; i <= MOTOR_COUNT; ++i) {
        m_motorConnections[i] = false;
    }
    for (int i = 1; i <= CYLINDER_COUNT; ++i) {
        m_cylinderConnections[i] = false;
    }
    for (int i = 1; i <= CAMERA_COUNT; ++i) {
        m_cameraConnections[i] = false;
    }
    for (int i = 0; i < JOYSTICK_COUNT; ++i) {
        m_joystickConnections[i] = false;
    }
}

DeviceStatusViewModel::~DeviceStatusViewModel()
{
}

// ========== 依赖注入 ==========

void DeviceStatusViewModel::setMotorService(MotorService* service)
{
    m_motorService = service;
    qDebug() << "[DeviceStatusViewModel] MotorService 已注入";
}

void DeviceStatusViewModel::setCylinderService(CylinderService* service)
{
    m_cylinderService = service;
    qDebug() << "[DeviceStatusViewModel] CylinderService 已注入";
}

void DeviceStatusViewModel::setCameraService(CameraService* service)
{
    m_cameraService = service;
    qDebug() << "[DeviceStatusViewModel] CameraService 已注入";
}

void DeviceStatusViewModel::setJoystickService(JoystickService* service)
{
    m_joystickService = service;
    qDebug() << "[DeviceStatusViewModel] JoystickService 已注入";
}

// ========== 初始化 ==========

void DeviceStatusViewModel::initialize()
{
    // 调用基类初始化
    BaseViewModel::initialize();
    
    qDebug() << "[DeviceStatusViewModel] 开始初始化...";
    connectServiceSignals();
    
    // 主动查询当前手柄连接状态（因为手柄可能在 ViewModel 创建前已经连接）
    // 使用延迟调用确保 JoystickService 已完成设备扫描
    QTimer::singleShot(100, this, &DeviceStatusViewModel::syncJoystickStates);
    
    qDebug() << "[DeviceStatusViewModel] 初始化完成";
}

void DeviceStatusViewModel::cleanup()
{
    qDebug() << "[DeviceStatusViewModel] 开始清理...";
    
    // 断开电机服务信号
    if (m_motorService) {
        disconnect(m_motorService, &MotorService::motorStateChanged,
                   this, &DeviceStatusViewModel::onMotorStateChanged);
    }
    
    // 断开油缸服务信号
    if (m_cylinderService) {
        disconnect(m_cylinderService, &CylinderService::cylinderStateChanged,
                   this, &DeviceStatusViewModel::onCylinderStateChanged);
    }
    
    // 断开相机服务信号
    if (m_cameraService) {
        disconnect(m_cameraService, &CameraService::cameraStateChanged,
                   this, &DeviceStatusViewModel::onCameraStateChanged);
    }
    
    // 断开手柄服务信号
    if (m_joystickService) {
        disconnect(m_joystickService, &JoystickService::joystickConnected,
                   this, &DeviceStatusViewModel::onJoystickConnected);
        disconnect(m_joystickService, &JoystickService::joystickDisconnected,
                   this, &DeviceStatusViewModel::onJoystickDisconnected);
    }
    
    // 调用基类清理
    BaseViewModel::cleanup();
    
    qDebug() << "[DeviceStatusViewModel] 清理完成";
}

void DeviceStatusViewModel::syncJoystickStates()
{
    if (!m_joystickService) {
        qWarning() << "[DeviceStatusViewModel] JoystickService 未注入，无法同步手柄状态";
        return;
    }
    
    // 获取当前已连接的手柄列表
    QList<JoystickInfo> joysticks = m_joystickService->getAvailableJoysticks();
    qDebug() << "[DeviceStatusViewModel] 同步手柄状态，当前已连接:" << joysticks.size() << "个";
    
    for (const JoystickInfo& info : joysticks) {
        if (info.connected && info.id >= 0 && info.id < JOYSTICK_COUNT) {
            qDebug() << "[DeviceStatusViewModel] 手柄" << info.id << "已连接";
            m_joystickConnections[info.id] = true;
        }
    }
    
    // 发出信号通知 QML 更新
    emit connectedJoystickCountChanged();
    emit leftJoystickConnectedChanged();
    emit rightJoystickConnectedChanged();
    updateOverallStatus();
}

void DeviceStatusViewModel::connectServiceSignals()
{
    QStringList missingServices;
    
    // 连接电机服务信号
    if (m_motorService) {
        connect(m_motorService, &MotorService::motorStateChanged,
                this, &DeviceStatusViewModel::onMotorStateChanged);
        qDebug() << "[DeviceStatusViewModel] 已连接 MotorService 信号";
    } else {
        qWarning() << "[DeviceStatusViewModel] MotorService 未注入，电机状态监听不可用";
        missingServices << QStringLiteral("MotorService");
    }
    
    // 连接油缸服务信号
    if (m_cylinderService) {
        connect(m_cylinderService, &CylinderService::cylinderStateChanged,
                this, &DeviceStatusViewModel::onCylinderStateChanged);
        qDebug() << "[DeviceStatusViewModel] 已连接 CylinderService 信号";
    } else {
        qWarning() << "[DeviceStatusViewModel] CylinderService 未注入，油缸状态监听不可用";
        missingServices << QStringLiteral("CylinderService");
    }
    
    // 连接相机服务信号
    if (m_cameraService) {
        connect(m_cameraService, &CameraService::cameraStateChanged,
                this, &DeviceStatusViewModel::onCameraStateChanged);
        qDebug() << "[DeviceStatusViewModel] 已连接 CameraService 信号";
    } else {
        qWarning() << "[DeviceStatusViewModel] CameraService 未注入，相机状态监听不可用";
        missingServices << QStringLiteral("CameraService");
    }
    
    // 连接手柄服务信号
    if (m_joystickService) {
        connect(m_joystickService, &JoystickService::joystickConnected,
                this, &DeviceStatusViewModel::onJoystickConnected);
        connect(m_joystickService, &JoystickService::joystickDisconnected,
                this, &DeviceStatusViewModel::onJoystickDisconnected);
        qDebug() << "[DeviceStatusViewModel] 已连接 JoystickService 信号";
    } else {
        qWarning() << "[DeviceStatusViewModel] JoystickService 未注入，手柄状态监听不可用";
        missingServices << QStringLiteral("JoystickService");
    }
    
    // 使用基类错误处理机制报告缺失的服务
    if (!missingServices.isEmpty()) {
        setErrorMessage(QStringLiteral("部分服务未注入: %1").arg(missingServices.join(", ")));
    }
}

// ========== 属性访问器 ==========

int DeviceStatusViewModel::connectedMotorCount() const
{
    int count = 0;
    for (auto it = m_motorConnections.constBegin(); it != m_motorConnections.constEnd(); ++it) {
        if (it.value()) {
            ++count;
        }
    }
    return count;
}

int DeviceStatusViewModel::connectedCylinderCount() const
{
    int count = 0;
    for (auto it = m_cylinderConnections.constBegin(); it != m_cylinderConnections.constEnd(); ++it) {
        if (it.value()) {
            ++count;
        }
    }
    return count;
}

int DeviceStatusViewModel::connectedCameraCount() const
{
    int count = 0;
    for (auto it = m_cameraConnections.constBegin(); it != m_cameraConnections.constEnd(); ++it) {
        if (it.value()) {
            ++count;
        }
    }
    return count;
}

bool DeviceStatusViewModel::camera1Connected() const
{
    return m_cameraConnections.value(1, false);
}

bool DeviceStatusViewModel::camera2Connected() const
{
    return m_cameraConnections.value(2, false);
}

int DeviceStatusViewModel::connectedJoystickCount() const
{
    int count = 0;
    for (auto it = m_joystickConnections.constBegin(); it != m_joystickConnections.constEnd(); ++it) {
        if (it.value()) {
            ++count;
        }
    }
    return count;
}

bool DeviceStatusViewModel::leftJoystickConnected() const
{
    return isJoystickConnected(0);
}

bool DeviceStatusViewModel::rightJoystickConnected() const
{
    return isJoystickConnected(1);
}

bool DeviceStatusViewModel::allDevicesReady() const
{
    return connectedDeviceCount() == TOTAL_DEVICE_COUNT;
}

QString DeviceStatusViewModel::overallStatus() const
{
    return generateStatusText();
}

int DeviceStatusViewModel::totalDeviceCount() const
{
    return TOTAL_DEVICE_COUNT;
}

int DeviceStatusViewModel::connectedDeviceCount() const
{
    return connectedMotorCount() + connectedCylinderCount() + 
           connectedCameraCount() + connectedJoystickCount();
}

// ========== 单设备连接查询 ==========

bool DeviceStatusViewModel::isMotorConnected(int motorId) const
{
    return m_motorConnections.value(motorId, false);
}

bool DeviceStatusViewModel::isCylinderConnected(int cylinderId) const
{
    return m_cylinderConnections.value(cylinderId, false);
}

bool DeviceStatusViewModel::isCameraConnected(int cameraId) const
{
    return m_cameraConnections.value(cameraId, false);
}

bool DeviceStatusViewModel::isJoystickConnected(int joystickId) const
{
    return m_joystickConnections.value(joystickId, false);
}

// ========== Service 信号处理 ==========

void DeviceStatusViewModel::onMotorStateChanged(quint8 motorId, const MotorInfo& info)
{
    Q_UNUSED(info);
    
    // 从 MotorService 获取电机的真实连接状态
    bool connected = false;
    if (m_motorService) {
        MotorStatus status = m_motorService->getMotorStatus(motorId);
        connected = (status != MotorStatus::Disconnected);
    }
    
    // 检查是否有变化
    bool oldConnected = m_motorConnections.value(motorId, false);
    if (oldConnected != connected) {
        m_motorConnections[motorId] = connected;
        qDebug() << "[DeviceStatusViewModel] 电机连接状态变化: motorId=" << motorId
                 << "oldConnected=" << oldConnected << "newConnected=" << connected;
        emit motorConnectionChanged(motorId, connected);
        emit connectedMotorCountChanged();
        updateOverallStatus();
    }
}

void DeviceStatusViewModel::onCylinderStateChanged(quint8 cylinderId, quint8 state)
{
    // 根据 CylinderStateEnum 判断连接状态
    // ERROR (0xFF) 可能表示断开或错误，其他状态表示已连接
    CylinderStateEnum stateEnum = static_cast<CylinderStateEnum>(state);
    bool connected = (stateEnum != CylinderStateEnum::ERROR);
    
    // 检查是否有变化
    bool oldConnected = m_cylinderConnections.value(cylinderId, false);
    if (oldConnected != connected) {
        m_cylinderConnections[cylinderId] = connected;
        emit cylinderConnectionChanged(cylinderId, connected);
        emit connectedCylinderCountChanged();
        updateOverallStatus();
    }
}

void DeviceStatusViewModel::onCameraStateChanged(quint8 cameraId, const CameraInfo& state)
{
    // 根据 CameraInfo.connectionState 判断连接状态
    bool connected = (state.connectionState != CameraConnectionState::Offline);
    
    qDebug() << "[DeviceStatusViewModel] 收到相机状态变化: cameraId=" << cameraId
             << "connectionState=" << static_cast<int>(state.connectionState)
             << "connected=" << connected;
    
    // 检查是否有变化
    bool oldConnected = m_cameraConnections.value(cameraId, false);
    if (oldConnected != connected) {
        qDebug() << "[DeviceStatusViewModel] 相机连接状态变化: cameraId=" << cameraId
                 << "oldConnected=" << oldConnected << "newConnected=" << connected;
        m_cameraConnections[cameraId] = connected;
        emit cameraConnectionChanged(cameraId, connected);
        emit connectedCameraCountChanged();
        
        // 发出特定相机的连接状态变化信号
        if (cameraId == 1) {
            emit camera1ConnectedChanged();
        } else if (cameraId == 2) {
            emit camera2ConnectedChanged();
        }
        
        updateOverallStatus();
    }
}

void DeviceStatusViewModel::onJoystickConnected(int joystickId)
{
    qDebug() << "[DeviceStatusViewModel] 收到手柄连接信号: joystickId=" << joystickId;
    bool oldConnected = m_joystickConnections.value(joystickId, false);
    if (!oldConnected) {
        m_joystickConnections[joystickId] = true;
        emit joystickConnectionChanged(joystickId, true);
        emit connectedJoystickCountChanged();
        
        // 发出特定手柄的连接状态变化信号
        if (joystickId == 0) {
            emit leftJoystickConnectedChanged();
        } else if (joystickId == 1) {
            emit rightJoystickConnectedChanged();
        }
        
        updateOverallStatus();
    }
}

void DeviceStatusViewModel::onJoystickDisconnected(int joystickId)
{
    qDebug() << "[DeviceStatusViewModel] 收到手柄断开信号: joystickId=" << joystickId;
    bool oldConnected = m_joystickConnections.value(joystickId, false);
    if (oldConnected) {
        m_joystickConnections[joystickId] = false;
        emit joystickConnectionChanged(joystickId, false);
        emit connectedJoystickCountChanged();
        
        // 发出特定手柄的连接状态变化信号
        if (joystickId == 0) {
            emit leftJoystickConnectedChanged();
        } else if (joystickId == 1) {
            emit rightJoystickConnectedChanged();
        }
        
        updateOverallStatus();
    }
}

// ========== 内部方法 ==========

void DeviceStatusViewModel::updateOverallStatus()
{
    emit overallStatusChanged();
}

QString DeviceStatusViewModel::generateStatusText() const
{
    int connected = connectedDeviceCount();
    int total = TOTAL_DEVICE_COUNT;
    
    if (connected == total) {
        return QStringLiteral("全部就绪");
    } else if (connected == 0) {
        return QStringLiteral("全部离线");
    } else {
        return QStringLiteral("部分离线 (%1/%2)").arg(connected).arg(total);
    }
}

} // namespace RCS
