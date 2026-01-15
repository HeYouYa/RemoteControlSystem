#ifndef RCS_CAMERA_COMMAND_CONTROLLER_H
#define RCS_CAMERA_COMMAND_CONTROLLER_H

#include <QObject>
#include <QString>
#include <QByteArray>
#include <functional>

namespace RCS {

class CommunicationService;
class LogManager;

/**
 * @brief 相机命令控制器
 * 
 * 负责构建和发送相机/云台相关的UDP命令：
 * - 设备参数设置（编码参数、运动模式、视频输出模式）
 * - 设备控制（重启相机/云台）
 * - 设备信息请求（固件版本、硬件ID、变焦值等）
 * 
 * 设计原则：
 * - 统一命令构建和发送逻辑
 * - 自动管理序列号
 * - 简化 CameraService 的代码量
 */
class CameraCommandController : public QObject
{
    Q_OBJECT

public:
    /**
     * @brief 构造函数
     * @param commService 通信服务（用于发送UDP）
     * @param connectionId UDP连接ID
     * @param parent 父对象
     */
    explicit CameraCommandController(CommunicationService* commService,
                                     const QString& connectionId,
                                     QObject* parent = nullptr);
    ~CameraCommandController();

    // ==================== 依赖注入 ====================
    void setLogManager(LogManager* manager) { m_logManager = manager; }
    void setConnectionId(const QString& id) { m_connectionId = id; }
    QString connectionId() const { return m_connectionId; }

    // ==================== 设备参数设置 ====================
    
    /**
     * @brief 设置云台运动模式
     * @param mode 0=锁定, 1=跟随, 2=FPV
     * @return 发送成功返回true
     */
    bool setMotionMode(int mode);
    
    /**
     * @brief 设置视频编码参数
     * @param codec 编码类型 "h264" 或 "h265"
     * @param resolution 分辨率 "1920x1080" 或 "1280x720"
     * @param frameRate 帧率 1-30
     * @return 发送成功返回true
     */
    bool setEncodingParams(const QString& codec, const QString& resolution, int frameRate);
    
    /**
     * @brief 设置视频输出模式
     * @param mode 0=HDMI, 1=CVBS, 2=关闭(仅网口)
     * @return 发送成功返回true
     */
    bool setVideoOutputMode(int mode);

    // ==================== 设备控制 ====================
    
    /**
     * @brief 重启相机
     * @return 发送成功返回true
     */
    bool rebootCamera();
    
    /**
     * @brief 重启云台
     * @return 发送成功返回true
     */
    bool rebootGimbal();
    
    /**
     * @brief 重启相机和云台
     * @return 发送成功返回true
     */
    bool rebootAll();

    // ==================== 设备信息请求 ====================
    
    /**
     * @brief 请求固件版本
     */
    bool requestFirmwareVersion();
    
    /**
     * @brief 请求硬件ID
     */
    bool requestHardwareId();
    
    /**
     * @brief 请求系统信息
     */
    bool requestSystemInfo();
    
    /**
     * @brief 请求最大变焦值
     */
    bool requestMaxZoom();
    
    /**
     * @brief 请求当前变焦值
     */
    bool requestCurrentZoom();
    
    /**
     * @brief 请求云台姿态
     */
    bool requestGimbalAttitude();
    
    /**
     * @brief 设置姿态数据流推送频率 (0x25)
     * @param freq 频率 (0=关闭, 1=2Hz, 2=4Hz, 3=5Hz, 4=10Hz, 5=20Hz, 6=50Hz, 7=100Hz)
     * @return 发送成功返回true
     * 
     * 说明：设置后云台会按指定频率主动推送姿态数据，无需轮询0x0D
     * 推荐在相机连接成功后调用，设置为10Hz或20Hz
     */
    bool setAttitudeStreamFreq(int freq);
    
    /**
     * @brief 启用姿态数据流 (便捷方法，默认20Hz)
     */
    bool enableAttitudeStream();
    
    /**
     * @brief 禁用姿态数据流
     */
    bool disableAttitudeStream();
    
    /**
     * @brief 批量请求所有设备信息
     */
    void requestAllDeviceInfo();

signals:
    /**
     * @brief 命令发送成功
     * @param cmdId 命令ID
     */
    void commandSent(quint8 cmdId);
    
    /**
     * @brief 命令发送失败
     * @param cmdId 命令ID
     * @param error 错误信息
     */
    void commandFailed(quint8 cmdId, const QString& error);

private:
    /**
     * @brief 发送命令（内部方法）
     * @param cmdId 命令ID
     * @param payload 载荷数据
     * @return 发送成功返回true
     */
    bool sendCommand(quint8 cmdId, const QByteArray& payload = QByteArray());

    CommunicationService* m_commService;
    QString m_connectionId;
    quint16 m_sequenceNumber = 0;
    LogManager* m_logManager = nullptr;
};

} // namespace RCS

#endif // RCS_CAMERA_COMMAND_CONTROLLER_H
