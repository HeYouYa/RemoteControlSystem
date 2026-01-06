#include "JoystickHardware.h"
#include <QDebug>
#include <QTimer>
#include <QFile>
#include <QFileInfo>
#include <QSocketNotifier>
#include <QRegExp>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <sys/ioctl.h>

Q_LOGGING_CATEGORY(joystickHardware, "RCS.JoystickHardware")

namespace RCS {

/**
 * @brief 构造函数
 * @param parent 父对象指针
 * @details 初始化手柄硬件抽象层，设置初始状态并启动延迟扫描。
 * - 延迟扫描：使用 QTimer::singleShot 推迟到事件循环后执行，避免启动期阻塞。
 * - 热插拔：后续通过定时器每 1 秒轮询设备列表，做增删差异化处理。
 */
JoystickHardware::JoystickHardware(QObject *parent)
    : QObject(parent)
    , m_connectedCount(0)
    , m_hotplugTimer(nullptr)
{
    // 初始化手柄状态
    // 初始化状态（CoreTypes中的JoystickState使用不同结构）
    m_state.id = "";
    m_state.isConnected = false;

    m_leftUsbPort << "3-2" << "1-2";
    m_rightUsbPort << "3-3" << "1-3";
    qCDebug(joystickHardware) << "[手柄] 硬件组件初始化";
    
    // 注意：不在构造函数中自动扫描，由 Service 层在配置加载完成后调用 scanJoysticks()
    // 这样可以确保 USB 端口配置在扫描前已经设置好
}

/**
 * @brief 析构函数
 * @details 清理所有资源，包括定时器、文件描述符和通知器。
 * 顺序要点：先停定时器→回收长按定时器→断开设备→清空映射，避免悬挂回调。
 */
JoystickHardware::~JoystickHardware()
{
    qCDebug(joystickHardware) << "[手柄] 硬件组件析构开始";
    
    // 停止热插拔扫描
    if (m_hotplugTimer) {
        m_hotplugTimer->stop();
        m_hotplugTimer->deleteLater();
        m_hotplugTimer = nullptr;
    }
    
    // 清理按钮状态的定时器资源
    for (auto &states : m_buttonPressStates) {
        for (auto &state : states) {
            if (state.timer) {
                state.timer->stop();
                state.timer->deleteLater();
            }
        }
        states.clear();
    }
    m_buttonPressStates.clear();

    // 清理直接连接的手柄（先拷贝键，避免遍历中修改容器）
    {
        QList<int> ids = m_joystickFds.keys();
        for (int id : ids) {
            disconnectDirectJoystick(id);
        }
    }
    m_joystickFds.clear();
    m_joystickPaths.clear();
    m_joystickSerials.clear();
    
    qCDebug(joystickHardware) << "[手柄] 硬件组件析构结束";
}

/**
 * @brief 扫描手柄设备
 * @details 触发重新扫描所有可用的手柄设备，内部走直接读取流程。
 */
void JoystickHardware::scanJoysticks()
{
    qCDebug(joystickHardware) << "[手柄] 扫描手柄设备";
    scanDirectJoysticks();
}

/**
 * @brief 获取手柄状态
 * @return JoystickState 当前状态快照（加锁读取）。
 */
JoystickState JoystickHardware::getJoystickState() const
{
    QMutexLocker locker(&m_mutex);
    return m_state;
}

/**
 * @brief 检查是否有手柄连接
 * @return true 有手柄连接；false 无连接。
 */
bool JoystickHardware::isConnected() const
{
    QMutexLocker locker(&m_mutex);
    return !m_joystickFds.isEmpty();
}

/**
 * @brief 获取已连接的手柄数量
 * @return 数量（加锁读取 m_joystickFds.size()）。
 */
int JoystickHardware::getConnectedCount() const
{
    QMutexLocker locker(&m_mutex);
    return m_joystickFds.size();
}

/**
 * @brief 获取指定手柄的序列号
 * @param joystickId 手柄ID
 * @return 序列号；未找到返回空字符串。
 * @details 优先读缓存 m_joystickSerials，否则根据设备路径调用 getJoystickSerialFromPath 解析。
 */
QString JoystickHardware::getJoystickSerial(int joystickId) const
{
    QMutexLocker locker(&m_mutex);
    
    // 检查直接连接的手柄
    if (m_joystickFds.contains(joystickId)) {
        // 这是直接连接的手柄
        if (m_joystickSerials.contains(joystickId)) {
            QString serial = m_joystickSerials[joystickId];
            // [JOYSTICK] cached serial
            return serial;
        }
        
        // 如果没有缓存的序列号，尝试获取
        QString devicePath = m_joystickPaths.value(joystickId);
        if (!devicePath.isEmpty()) {
            QString serial = getJoystickSerialFromPath(devicePath);
            return serial;
        }
    }
    
    return QString();
}

/**
 * @brief 检查按钮长按超时
 * @param index 手柄ID
 * @param button 按钮编号
 * @details 当按钮按下达到配置的长按时间后：
 * - requireLongPress=true：发送按下信号(1)，表示长按触发
 * - requireLongPress=false：发送长按状态信号(2)，表示持续按住
 * 内部会将 longPressed 置位，避免重复触发。
 */
void JoystickHardware::checkButtonPressTimeout(int index, int button)
{
    QMutexLocker locker(&m_mutex);
    
    if (m_buttonPressStates.contains(index) &&
            m_buttonPressStates[index].contains(button)) {
        
        ButtonPressState &state = m_buttonPressStates[index][button];
        
        if (!state.longPressed) {
            state.longPressed = true;
            
            // 检查是否需要长按才触发
            bool requireLongPress = false;
            if (m_hardwareParams.contains(index)) {
                requireLongPress = m_hardwareParams[index].requireLongPress;
            }
            
            if (requireLongPress) {
                // 需要长按模式：长按后发送按下信号(1)
                emit joystickButtonChanged(index, button, 1);
            } else {
                // 普通模式：发送长按状态信号(2)
                emit joystickButtonChanged(index, button, 2);
            }
        }
    }
}

/**
 * @brief 检查按钮状态变化
 * @param js 手柄ID
 * @param button 按钮编号
 * @param pressed 是否按下
 * @details 管理按钮的按下、释放与长按：
 * - 按下：创建单次定时器，使用配置的长按时间后进入长按（2），并缓存状态。
 * - 释放：停止并销毁对应定时器，清理缓存。
 */
void JoystickHardware::checkButtonState(int js, int button, bool pressed)
{
    QMutexLocker locker(&m_mutex);
    
    if (pressed) {
        // 按钮按下：记录时间，启动长按检测
        if (!m_buttonPressStates.contains(js)) {
            m_buttonPressStates[js] = QMap<int, ButtonPressState>();
        }
        
        if (!m_buttonPressStates[js].contains(button)) {
            ButtonPressState state;
            state.pressTime = QDateTime::currentDateTime();
            state.longPressed = false;
            
            // 获取配置的长按时间，默认1000ms
            int longPressTime = 1000;
            if (m_hardwareParams.contains(js)) {
                longPressTime = m_hardwareParams[js].longPressTime;
            }
            
            // 创建定时器检测长按
            state.timer = new QTimer(this);
            state.timer->setSingleShot(true);
            connect(state.timer, &QTimer::timeout, this, [this, js, button]() {
                checkButtonPressTimeout(js, button);
            });
            state.timer->start(longPressTime); // 使用配置的长按时间
            
            m_buttonPressStates[js][button] = state;
        }
    } else {
        // 按钮释放：清理状态和定时器
        if (m_buttonPressStates.contains(js) && m_buttonPressStates[js].contains(button)) {
            ButtonPressState &state = m_buttonPressStates[js][button];
            if (state.timer) {
                state.timer->stop();
                state.timer->deleteLater();
            }
            m_buttonPressStates[js].remove(button);
        }
    }
}

/**
 * @brief 扫描并连接直接读取的手柄设备
 * @details 扫描 /dev/input/jsX（0..9），过滤真实手柄后，
 *          通过 USB 端口映射确定左右路径，分别绑定固定 ID：左=0，右=1；
 *          最后更新连接数量并打印摘要。
 */
void JoystickHardware::scanDirectJoysticks()
{
    qCDebug(joystickHardware) << "[手柄] 开始扫描手柄";
    
    // 扫描所有可用的手柄设备
    QStringList availableDevices;
    for (int i = 0; i < 10; ++i) {
        QString devicePath = QString("/dev/input/js%1").arg(i);
        QFile deviceFile(devicePath);
        if (deviceFile.exists()) {
            availableDevices.append(devicePath);
            // [手柄] 发现设备
        }
    }
    
    // 使用USB端口映射来确定左右手柄
    QMap<QString, QString> deviceToUsbPort = getUsbPortMapping(availableDevices);

    // 根据USB端口映射连接手柄
    // 左手柄：固定ID=0
    if (deviceToUsbPort.contains("left")) {
        QString leftDevicePath = deviceToUsbPort["left"];
        int leftDeviceId = 0;  // 左手柄固定ID为0
        connectDirectJoystick(leftDevicePath, leftDeviceId);
    } else {
        qCDebug(joystickHardware) << "[手柄] 未找到左手柄";
    }
    
    // 右手柄：固定ID=1
    if (deviceToUsbPort.contains("right")) {
        QString rightDevicePath = deviceToUsbPort["right"];
        int rightDeviceId = 1;  // 右手柄固定ID为1
        connectDirectJoystick(rightDevicePath, rightDeviceId);
    } else {
        qCDebug(joystickHardware) << "[手柄] 未找到右手柄";
    }
    
    // 更新连接数量
    {
        QMutexLocker locker(&m_mutex);
        m_connectedCount = m_joystickFds.size();
        qCDebug(joystickHardware) << "[手柄] 扫描完成，已连接数量=" << m_connectedCount;
    }
    qCDebug(joystickHardware) << "[手柄] 扫描结束";
}

/**
 * @brief 连接指定路径的手柄设备
 * @param devicePath 设备路径（如 /dev/input/js0）
 * @param deviceId 分配的手柄 ID（左=0，右=1）
 * @details 打开设备文件→查询名称/按钮轴数量→缓存句柄与路径→
 *          尝试解析序列号→创建 QSocketNotifier 监听数据→发出连接信号。
 */
void JoystickHardware::connectDirectJoystick(const QString& devicePath, int deviceId)
{
    {
        QMutexLocker locker(&m_mutex);
        if (m_joystickFds.contains(deviceId)) {
            // 已经连接，无需重复
            return;
        }
    }
    
    // 打开手柄设备
    int fd = open(devicePath.toLocal8Bit().constData(), O_RDONLY | O_NONBLOCK);
    if (fd < 0) {
        qCDebug(joystickHardware) << "[手柄] 打开手柄失败:" << devicePath << " 错误:" << strerror(errno);
        return;
    }
    
    // 获取手柄信息
    char name[256];
    if (ioctl(fd, JSIOCGNAME(sizeof(name)), name) >= 0) {
        qCDebug(joystickHardware) << "[手柄] 连接手柄 id=" << deviceId << " 路径=" << devicePath << " 名称=" << name;
    } else {
        qCDebug(joystickHardware) << "[手柄] 获取名称失败:" << devicePath << " 错误:" << strerror(errno);
    }
    
    // 获取按钮和轴的数量 - 添加错误检查
    int numButtons = 0, numAxes = 0;
    if (ioctl(fd, JSIOCGBUTTONS, &numButtons) < 0 || numButtons <= 0 || numButtons >= 1000) {
        qCDebug(joystickHardware) << "[手柄] 按钮数量异常，回退为8 错误:" << strerror(errno);
        numButtons = 8;
    } else {
        // [手柄] 按钮数量
    }
    if (ioctl(fd, JSIOCGAXES, &numAxes) < 0 || numAxes <= 0 || numAxes >= 1000) {
        qCDebug(joystickHardware) << "[手柄] 轴数量异常，回退为4 错误:" << strerror(errno);
        numAxes = 4;
    } else {
        // [手柄] 轴数量
    }
    
    // 保存设备信息（加锁）
    {
        QMutexLocker locker(&m_mutex);
        m_joystickFds[deviceId] = fd;
        m_joystickPaths[deviceId] = devicePath;
    }
    
    // 获取序列号（无需持锁）
    QString serial = getJoystickSerialFromPath(devicePath);
    if (!serial.isEmpty()) {
        QMutexLocker locker(&m_mutex);
        m_joystickSerials[deviceId] = serial;
        qCDebug(joystickHardware) << "[手柄] 序列号 id=" << deviceId << " 序列=" << serial;
    }
    
    // 创建通知器监听数据（加锁保存指针）
    QSocketNotifier *notifier = new QSocketNotifier(fd, QSocketNotifier::Read, this);
    connect(notifier, &QSocketNotifier::activated, this, [this, deviceId]() {
        onJoystickData(deviceId);
    });
    {
        QMutexLocker locker(&m_mutex);
        m_joystickNotifiers[deviceId] = notifier;
    }
    
    // 发出信号（确保不持锁）
    emit joystickConnected(deviceId);
}

/**
 * @brief 断开指定ID的手柄设备
 * @param deviceId 手柄ID
 * @details 安全移除映射、关闭 fd、删除 notifier，并发出断开信号。
 */
void JoystickHardware::disconnectDirectJoystick(int deviceId)
{
    int fdToClose = -1;
    QSocketNotifier* notifierToDelete = nullptr;
    {
        QMutexLocker locker(&m_mutex);
        if (!m_joystickFds.contains(deviceId)) return;
        fdToClose = m_joystickFds[deviceId];
        if (m_joystickNotifiers.contains(deviceId)) {
            notifierToDelete = m_joystickNotifiers[deviceId];
            m_joystickNotifiers.remove(deviceId);
        }
        m_joystickFds.remove(deviceId);
        m_joystickPaths.remove(deviceId);
        m_joystickSerials.remove(deviceId);
    }

    if (notifierToDelete) {
        notifierToDelete->setEnabled(false);
        QObject::disconnect(notifierToDelete, nullptr, this, nullptr);
        notifierToDelete->deleteLater();
    }
    if (fdToClose >= 0) close(fdToClose);

    emit joystickDisconnected(deviceId);
}

/**
 * @brief 处理手柄数据读取
 * @param deviceId 手柄设备ID
 * @details 循环读取 js_event：
 * - 成功：分发到 processJoystickEvent；
 * - EAGAIN：无可读数据→跳出；
 * - ENODEV/EIO/EBADF：设备失效→断开；
 * - 其他：短读/错误→跳出。
 */
void JoystickHardware::onJoystickData(int deviceId)
{
    if (!m_joystickFds.contains(deviceId)) {
        return;
    }

    int fd = m_joystickFds[deviceId];
    struct js_event event;

    while (true) {
        ssize_t n = read(fd, &event, sizeof(event));
        if (n == sizeof(event)) {
            processJoystickEvent(deviceId, event);
            continue;
        }
        if (n < 0) {
            if (errno == EAGAIN) {
                break; // 无可读数据
            }
            if (errno == ENODEV || errno == EIO || errno == EBADF) {
                qCDebug(joystickHardware) << "[JOYSTICK] Device invalid, disconnect id=" << deviceId << " errno=" << errno;
                disconnectDirectJoystick(deviceId);
                break;
            }
            // 其他错误，退出读取循环
            break;
        }
        // n == 0 或者短读，退出
        break;
    }
}

/**
 * @brief 处理手柄事件数据
 * @param deviceId 手柄ID
 * @param event 手柄事件结构体
 * @details 区分按钮/轴事件：
 * - 按钮：根据 requireLongPress 配置决定何时发送按下信号
 *   - requireLongPress=false：按下立即发送(1)，释放发送(0)
 *   - requireLongPress=true：长按后才发送(1)，释放发送(0)
 * - 轴：规范化到 [-1,1] 浮点并发出 joystickAxisChanged。
 */
void JoystickHardware::processJoystickEvent(int deviceId, const struct js_event& event)
{
    switch (event.type) {
    case JS_EVENT_BUTTON:
    {
        bool pressed = event.value != 0;
        int button = event.number;

        // 调试日志：记录所有按钮事件
        qCDebug(joystickHardware) << QString("[手柄] 按钮事件: js%1 btn%2 %3")
            .arg(deviceId).arg(button).arg(pressed ? "按下" : "释放");

        // 检查是否需要长按才触发
        bool requireLongPress = false;
        {
            QMutexLocker locker(&m_mutex);
            if (m_hardwareParams.contains(deviceId)) {
                requireLongPress = m_hardwareParams[deviceId].requireLongPress;
            }
        }
        
        checkButtonState(deviceId, button, pressed);
        
        if (pressed) {
            if (!requireLongPress) {
                // 不需要长按：按下立即发送信号
                emit joystickButtonChanged(deviceId, button, 1);
            }
            // 需要长按：等待 checkButtonPressTimeout 发送信号
        } else {
            // 释放：始终发送释放信号
            qCInfo(joystickHardware) << QString("[手柄] 发送释放信号: js%1 btn%2")
                .arg(deviceId).arg(button);
            emit joystickButtonChanged(deviceId, button, 0);
        }
    }
        break;
    case JS_EVENT_AXIS:
    {
        int axis = event.number;
        double value = event.value / 32767.0; // 转换为-1.0到1.0范围

        // 应用死区过滤
        double deadzone = 0.1; // 默认值
        {
            QMutexLocker locker(&m_mutex);
            if (m_hardwareParams.contains(deviceId)) {
                deadzone = m_hardwareParams[deviceId].deadzone;
            }
        }
        if (std::abs(value) < deadzone) {
            value = 0.0;
        }

        if (axis != 2) {
            emit joystickAxisChanged(deviceId, axis, value);
        }
    }
        break;
    default:
        break;
    }
}

/**
 * @brief 根据设备路径获取手柄序列号
 * @param devicePath 设备路径
 * @return 序列号字符串（未匹配返回原路径作为兜底）。
 * @details 当前实现为硬编码映射：/dev/input/js0→右；/dev/input/js1→左；
 *          若将来替换为真实查询，可在此处接入 udev 或 sysfs。
 */
QString JoystickHardware::getJoystickSerialFromPath(const QString& devicePath) const
{
    // 根据设备路径返回对应的序列号
    if (devicePath == "/dev/input/js0") {
        return "7E7CA7D41837";  // 右手柄序列号
    } else if (devicePath == "/dev/input/js1") {
        return "7E7CA5871837";  // 左手柄序列号
    }
    return devicePath;  // 默认返回设备路径
}

/**
 * @brief 获取USB端口映射，识别左右手柄
 * @param devicePaths 可用设备路径列表
 * @return 映射：{"left": 左手柄路径, "right": 右手柄路径}
 * @details 策略：
 * - 先过滤出真正的手柄设备（名包含 Joystick/CGDK）。
 * - 再用 sysfs 解析 USB 端口（如 3-2/3-3）映射左右。
 * - 失败时用顺序兜底（前为左、后为右）。
 */
QMap<QString, QString> JoystickHardware::getUsbPortMapping(const QStringList& devicePaths)
{
    QMap<QString, QString> mapping;
    
    // 检查设备是否为手柄设备
    auto isJoystickDevice = [&](const QString& devPath) -> bool {
        int fd = open(devPath.toLocal8Bit().constData(), O_RDONLY | O_NONBLOCK);
        if (fd < 0) return false;
        char name[256] = {0};
        bool ok = false;
        if (ioctl(fd, JSIOCGNAME(sizeof(name)), name) >= 0) {
            QString devName = QString::fromLocal8Bit(name);
            // 名称过滤（可按需调整关键词）
            if (devName.contains("Joystick", Qt::CaseInsensitive) || devName.contains("CGDK", Qt::CaseInsensitive)) {
                ok = true;
            }
        }
        close(fd);
        return ok;
    };
    
    // 遍历设备路径，获取USB端口映射
    for (const QString& devicePath : devicePaths) {
        if (!isJoystickDevice(devicePath)) {
            continue;
        }
        QString usbPort = getUsbPortFromDevice(devicePath);
        if (!usbPort.isEmpty()) {
            // 支持多端口匹配：只要在配置的端口列表中即可
            if (m_leftUsbPort.contains(usbPort)) {
                mapping["left"] = devicePath;
            } else if (m_rightUsbPort.contains(usbPort)) {
                mapping["right"] = devicePath;
            }
        }
    }
    
    // 备选方案：如果无法通过USB端口识别，使用设备顺序
    if (mapping.isEmpty() && devicePaths.size() >= 2) {
        mapping["left"] = devicePaths[1];
        mapping["right"] = devicePaths[0];
    }
    
    return mapping;
}

/**
 * @brief 从设备路径获取USB端口信息
 * @param devicePath 设备路径
 * @return USB 端口标识（如 "3-2"）；失败返回空。
 * @details 通过 /sys/class/input/jsX/device 的规范路径解析，正则提取 usbN/X-Y 段。
 */
QString JoystickHardware::getUsbPortFromDevice(const QString& devicePath)
{
    // 优先通过/sys/class/input/jsX/device 解析，避免阻塞
    QRegExp jsRx("/dev/input/js(\\d+)");
    if (jsRx.indexIn(devicePath) != -1) {
        QString jsIndex = jsRx.cap(1);
        QString sysPath = QString("/sys/class/input/js%1/device").arg(jsIndex);
        QFileInfo info(sysPath);
        QString canonical = info.canonicalFilePath();
        if (!canonical.isEmpty()) {
            // 典型路径包含 .../usb3/3-2/3-2:1.0/... 或 .../usb3/3-3/...
            QRegExp usbPortRx("/usb[0-9]+/([0-9]+-[0-9]+)");
            if (usbPortRx.indexIn(canonical) != -1) {
                return usbPortRx.cap(1);
            }
        }
    }
    
    // 兜底：返回空，调用方会用备选方案
    return QString();
}

/**
 * @brief 启动热插拔扫描
 * @details 启用 1s 周期定时器，回调 onHotplugTimeout() 做差异化处理。
 */
void JoystickHardware::startHotplugScanning()
{
    if (!m_hotplugTimer) {
        m_hotplugTimer = new QTimer(this);
        connect(m_hotplugTimer, &QTimer::timeout, this, &JoystickHardware::onHotplugTimeout);
    }
    m_hotplugTimer->start(1000);
    qCDebug(joystickHardware) << "[手柄] 启动热插拔扫描";
}

/**
 * @brief 停止热插拔扫描
 * @details 仅停止不销毁定时器，析构中统一释放。
 */
void JoystickHardware::stopHotplugScanning()
{
    if (m_hotplugTimer) {
        m_hotplugTimer->stop();
        qCDebug(joystickHardware) << "[手柄] 停止热插拔扫描";
    }
}

/**
 * @brief 手动刷新手柄连接
 * @details 清理所有现有连接（逐个断开）后，立即重新扫描并建立连接。
 */
void JoystickHardware::refreshJoystickConnections()
{
    qCDebug(joystickHardware) << "[手柄] 手动刷新手柄连接";
    
    // 清理所有现有连接（先拷贝键，避免遍历中修改容器）
    {
        QList<int> ids = m_joystickFds.keys();
        for (int id : ids) {
            disconnectDirectJoystick(id);
        }
    }
    
    // 重新扫描并连接设备
    scanDirectJoysticks();
    
    qCDebug(joystickHardware) << "[手柄] 手动刷新完成";
}

/**
 * @brief 热插拔扫描超时处理
 * @details 读取当前可用设备→基于 USB 映射得出期望左右→
 *          若期望与现状不同则断开/连接对应 ID，并更新连接数量。
 *          通过 m_hotplugBusy 防抖，避免重入。
 */
void JoystickHardware::onHotplugTimeout()
{
    if (m_hotplugBusy) {
        return;
    }
    m_hotplugBusy = true;
    
    // 扫描当前可用的设备
    QStringList currentDevices;
    for (int i = 0; i < 10; ++i) {
        QString dev = QString("/dev/input/js%1").arg(i);
        if (QFile::exists(dev)) currentDevices.append(dev);
    }

    // 基于USB口映射计算期望的左右手柄路径
    QMap<QString, QString> desired = getUsbPortMapping(currentDevices);
    QString desiredLeft = desired.value("left");
    QString desiredRight = desired.value("right");

    // 读取当前路径（加锁）
    QString currentLeft, currentRight;
    {
        QMutexLocker locker(&m_mutex);
        currentLeft = m_joystickPaths.value(0);
        currentRight = m_joystickPaths.value(1);
    }

    // 处理左手柄ID=0
    if (desiredLeft != currentLeft) {
        if (!currentLeft.isEmpty()) {
            disconnectDirectJoystick(0);
        }
        if (!desiredLeft.isEmpty()) {
            connectDirectJoystick(desiredLeft, 0);
        }
    }

    // 处理右手柄ID=1
    if (desiredRight != currentRight) {
        if (!currentRight.isEmpty()) {
            disconnectDirectJoystick(1);
        }
        if (!desiredRight.isEmpty()) {
            connectDirectJoystick(desiredRight, 1);
        }
    }

    // 更新连接数量
    {
        QMutexLocker locker(&m_mutex);
        m_connectedCount = m_joystickFds.size();
    }
    
    m_hotplugBusy = false;
}

// ========== 参数配置 ==========

void JoystickHardware::setHardwareParams(int joystickId, const JoystickHardwareParams& params)
{
    QMutexLocker locker(&m_mutex);
    m_hardwareParams[joystickId] = params;
    
    // 注意：此方法不再设置 m_leftUsbPort/m_rightUsbPort
    // USB 端口应该通过 setHardwareParamsBySide() 设置
    
    qCDebug(joystickHardware) << "[手柄] 设置硬件参数 id=" << joystickId 
                              << " 长按时间=" << params.longPressTime << "ms"
                              << " 死区=" << params.deadzone;
}

void JoystickHardware::setHardwareParamsBySide(const QString& side, const JoystickHardwareParams& params)
{
    QMutexLocker locker(&m_mutex);
    
    // 根据 side ("left"/"right") 设置对应的 USB 端口
    if (!params.usbPort.isEmpty()) {
        if (side == "left") {
            m_leftUsbPort = params.usbPort;
            qCDebug(joystickHardware) << "[手柄] 设置左手柄 USB端口=" << params.usbPort;
        } else if (side == "right") {
            m_rightUsbPort = params.usbPort;
            qCDebug(joystickHardware) << "[手柄] 设置右手柄 USB端口=" << params.usbPort;
        }
    }
}

} // namespace RCS
