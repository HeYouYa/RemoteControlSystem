#ifndef RCS_JOYSTICK_HARDWARE_H
#define RCS_JOYSTICK_HARDWARE_H

#include <QObject>
#include <QTimer>
#include <QMutex>
#include <QDateTime>
#include <QMap>
#include <QSocketNotifier>
#include <QLoggingCategory>
#include <linux/joystick.h>
#include "../../common/types/CoreTypes.h"

Q_DECLARE_LOGGING_CATEGORY(joystickHardware)

namespace RCS {

// 按钮按下状态：用于检测长按
struct ButtonPressState {
    QDateTime pressTime;      // 记录按钮被按下的时间
    QTimer *timer;            // 与按钮关联的定时器，用于检测长按
    bool longPressed = false; // 标记按钮是否已经被长时间按下
};

/**
 * @brief 手柄硬件参数配置
 */
struct JoystickHardwareParams {
    int longPressTime = 1000;         // 长按检测时间 (ms)
    bool requireLongPress = false;    // 是否需要长按才触发（true=长按才发信号，false=按下即发信号）
    double deadzone = 0.1;            // 轴死区值 (0.0-0.5)，小于此值的轴输入视为0
    QString usbPort;                  // USB端口标识 (如 "3-2", "3-3")
};

/**
 * @brief 手柄硬件抽象层
 * 
 * 直接读取/dev/input/jsX设备文件，通过USB端口识别左右手柄
 */
class JoystickHardware : public QObject
{
    Q_OBJECT

public:
    // ========== 构造与销毁 ==========
    // 构造
    explicit JoystickHardware(QObject *parent = nullptr);
    // 析构
    ~JoystickHardware();

    // ========== 公共API ==========
    // 扫描并连接手柄设备
    void scanJoysticks();
    // 获取手柄状态
    JoystickState getJoystickState() const;
    // 是否有手柄连接
    bool isConnected() const;
    // 已连接手柄数量
    int getConnectedCount() const;
    // 获取指定手柄序列号
    QString getJoystickSerial(int joystickId) const;
    
    // ========== 参数配置 ==========
    /**
     * @brief 设置手柄硬件参数
     * @param joystickId 手柄ID (0=左, 1=右)
     * @param params 硬件参数
     */
    void setHardwareParams(int joystickId, const JoystickHardwareParams& params);
    
    /**
     * @brief 设置手柄硬件参数（按左右标识）
     * @param side 手柄标识 ("left" 或 "right")
     * @param params 硬件参数
     */
    void setHardwareParamsBySide(const QString& side, const JoystickHardwareParams& params);
    
    /**
     * @brief 启动热插拔扫描
     * @details 启用 1s 周期定时器，定期检测设备变化
     */
    void startHotplugScanning();
    
    /**
     * @brief 停止热插拔扫描
     */
    void stopHotplugScanning();


signals:
    // ========== 信号 ==========
    // 按钮变化（0释放/1按下/2长按）
    void joystickButtonChanged(int js, int button, int buttonState);
    // 轴变化（-1.0~1.0）
    void joystickAxisChanged(int js, int axis, double value);
    // 手柄连接/断开
    void joystickConnected(int index);
    void joystickDisconnected(int index);

private slots:
    // ========== 槽函数 ==========
    // 读取手柄数据
    void onJoystickData(int deviceId);
    // 检查按钮长按超时
    void checkButtonPressTimeout(int index, int button);
    // 热插拔扫描定时回调
    void onHotplugTimeout();

private:
    // ========== 成员 ==========
    mutable QMutex m_mutex;
    QMap<int, QMap<int, ButtonPressState>> m_buttonPressStates;
    JoystickState m_state;
    int m_connectedCount;
    // 直接读取相关
    QMap<int, int> m_joystickFds;
    QMap<int, QSocketNotifier*> m_joystickNotifiers;
    QMap<int, QString> m_joystickPaths;
    QMap<int, QString> m_joystickSerials;
    // 热插拔扫描
    QTimer* m_hotplugTimer;
    bool m_hotplugBusy = false;
    // 硬件参数配置
    QMap<int, JoystickHardwareParams> m_hardwareParams;  // key: joystickId
    QString m_leftUsbPort = "3-2";   // 左手柄USB端口（可配置）
    QString m_rightUsbPort = "3-3";  // 右手柄USB端口（可配置）

    // ========== 内部方法 ==========
    // 管理按钮状态与长按
    void checkButtonState(int js, int button, bool pressed);
    // 扫描并连接直接读取手柄
    void scanDirectJoysticks();
    // 连接/断开指定路径手柄
    void connectDirectJoystick(const QString& devicePath, int deviceId);
    void disconnectDirectJoystick(int deviceId);
    // 处理手柄事件
    void processJoystickEvent(int deviceId, const struct js_event& event);
    // 序列号/USB端口辅助
    QString getJoystickSerialFromPath(const QString& devicePath) const;
    QMap<QString, QString> getUsbPortMapping(const QStringList& devicePaths);
    QString getUsbPortFromDevice(const QString& devicePath);
    // 热插拔扫描控制（已移至 public）
    void refreshJoystickConnections();
};

} // namespace RCS

#endif // RCS_JOYSTICK_HARDWARE_H 