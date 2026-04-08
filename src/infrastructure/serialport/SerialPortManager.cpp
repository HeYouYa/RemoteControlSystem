#include "SerialPortManager.h"
#include <QDebug>
#include <QThread>
#include <QFileInfo>

Q_LOGGING_CATEGORY(serialPortManager, "RCS.SerialPortManager")

namespace RCS {

SerialPortManager::SerialPortManager(QObject* parent)
    : QObject(parent)
{
    qCDebug(serialPortManager) << "创建串口管理器";
}

SerialPortManager::~SerialPortManager()
{
    closePort();
    qCDebug(serialPortManager) << "销毁串口管理器";
}

void SerialPortManager::initialize()
{
    qCDebug(serialPortManager) << "初始化串口管理器（在工作线程中）";
    
    // 确保对象从创建到使用都在同一线程，避免跨线程信号槽问题
    if (!m_serialPort) {
        m_serialPort = new QSerialPort(this);
        
        // 在同一线程中连接信号，确保线程安全
        connect(m_serialPort, &QSerialPort::readyRead,
                this, &SerialPortManager::onReadyRead);
        connect(m_serialPort, QOverload<QSerialPort::SerialPortError>::of(&QSerialPort::errorOccurred),
                this, &SerialPortManager::onErrorOccurred);
        
        qCDebug(serialPortManager) << "QSerialPort对象已在工作线程中创建";
    }
}

QList<QSerialPortInfo> SerialPortManager::getAvailablePorts()
{
    // 简单防抖：1秒内多次调用直接复用上次结果，避免UI频繁刷新造成卡顿
    static QDateTime s_lastScanAt;
    static QList<QSerialPortInfo> s_lastResult;
    if (s_lastScanAt.isValid() && s_lastScanAt.msecsTo(QDateTime::currentDateTime()) < 1000) {
        return s_lastResult;
    }

    auto allPorts = QSerialPortInfo::availablePorts();
    QList<QSerialPortInfo> validPorts;
    
    qCDebug(serialPortManager) << "扫描到" << allPorts.size() << "个串口设备";
    
    for (const auto& port : allPorts) {
        QString portName = port.portName();
        QString description = port.description();
        QString manufacturer = port.manufacturer();
        
        // 过滤规则：只保留真正的物理串口
        bool isValid = false;
        
        // 1. 优先：USB转串口设备 (ttyUSB*, ttyACM*)
        if (portName.startsWith("ttyUSB") || portName.startsWith("ttyACM") || portName.startsWith("pts")) {
            isValid = true;
        }
        // 2. 有描述信息或制造商信息的设备（排除空描述的虚拟端口）
        else if (!description.isEmpty() || !manufacturer.isEmpty()) {
            isValid = true;
        }
        // 3. 明确排除：ttyS* (传统PC串口，通常是虚拟的)
        else if (portName.startsWith("ttyS")) {
            isValid = false;
        }
        
        if (isValid) {
            validPorts.append(port);
        }
    }
    
    qCDebug(serialPortManager) << "过滤后发现" << validPorts.size() << "个有效串口";
    
    s_lastScanAt = QDateTime::currentDateTime();
    s_lastResult = validPorts;
    return s_lastResult;
}

bool SerialPortManager::openPort(const SerialPortConfig& config)
{
    bool success = false;
    
    {
        QMutexLocker locker(&m_mutex);
        
        // 确保已初始化
        if (!m_serialPort) {
            qCWarning(serialPortManager) << "串口管理器未初始化，请先调用initialize()";
            return false;
        }
        
        if (m_serialPort->isOpen()) {
            qCWarning(serialPortManager) << "串口已经打开:" << m_serialPort->portName();
            return false;
        }
        
        // 设置串口参数
        m_serialPort->setPortName(config.portName);
        m_serialPort->setBaudRate(config.baudRate);
        m_serialPort->setDataBits(config.dataBits);
        m_serialPort->setParity(config.parity);
        m_serialPort->setStopBits(config.stopBits);
        m_serialPort->setFlowControl(config.flowControl);
        qDebug() << "[SerialPortManager] 参数设置完成";
        
        // 尝试打开串口
        if (!m_serialPort->open(QIODevice::ReadWrite)) {
            m_lastError = QString("无法打开串口 %1: %2")
                          .arg(config.portName)
                          .arg(m_serialPort->errorString());
            qCWarning(serialPortManager) << m_lastError;
            qDebug() << "[SerialPortManager] 打开失败";
            return false;
        }
        qDebug() << "[SerialPortManager] 串口打开成功！";
        
        // 保存配置
        m_config = config;
        
        success = true;
    } // mutex 锁在这里释放

    // 在锁释放后发射信号，避免死锁
    if (success) {
        emit portStatusChanged(true);
    }
    
    return success;
}

void SerialPortManager::openPortAsync(const SerialPortConfig& config)
{
    bool success = false;
    QString errorMessage;
    
    {
        QMutexLocker locker(&m_mutex);
        
        // 确保已初始化
        if (!m_serialPort) {
            errorMessage = "串口管理器未初始化，请先调用initialize()";
            qCWarning(serialPortManager) << errorMessage;
            emit portOpened(false, errorMessage);
            return;
        }
        
        // 如果串口已经打开，先关闭它（支持重连场景）
        if (m_serialPort->isOpen()) {
            qCInfo(serialPortManager) << "串口已打开，先关闭以便重连:" << m_serialPort->portName();
            m_serialPort->close();
        }
        
        // 检查设备文件是否存在（热插拔支持）
        QFileInfo deviceFile(config.portName);
        if (!deviceFile.exists()) {
            errorMessage = QString("串口设备不存在: %1").arg(config.portName);
            qCWarning(serialPortManager) << "❌" << errorMessage;
            // 不在锁内发射信号
        } else {
            // 设置串口参数
            m_serialPort->setPortName(config.portName);
            m_serialPort->setBaudRate(config.baudRate);
            m_serialPort->setDataBits(config.dataBits);
            m_serialPort->setParity(config.parity);
            m_serialPort->setStopBits(config.stopBits);
            m_serialPort->setFlowControl(config.flowControl);
            qCDebug(serialPortManager) << "串口参数设置完成";
            
            // 尝试打开串口
            qCInfo(serialPortManager) << "尝试打开串口:" << config.portName;
            if (!m_serialPort->open(QIODevice::ReadWrite)) {
                errorMessage = QString("无法打开串口 %1: %2")
                              .arg(config.portName)
                              .arg(m_serialPort->errorString());
                m_lastError = errorMessage;
                qCCritical(serialPortManager) << "❌" << errorMessage;
            } else {
                qCInfo(serialPortManager) << "✓ 串口打开成功:" << config.portName;
                
                // 保存配置
                m_config = config;
                
                success = true;
            }
        }
    } // mutex 锁在这里释放
    
    // 在锁释放后发射信号，避免死锁
    if (success) {
        emit portStatusChanged(true);
        emit portOpened(true, QString());
    } else {
        emit portOpened(false, errorMessage);
    }
}

void SerialPortManager::closePort()
{
    bool wasClosed = false;
    
    {
        QMutexLocker locker(&m_mutex);
        
        if (m_serialPort && m_serialPort->isOpen()) {
            QString portName = m_serialPort->portName();
            m_serialPort->close();
            
            qCDebug(serialPortManager) << "串口关闭:" << portName;
            wasClosed = true;
        }
    } // mutex 锁在这里释放
    
    // 在锁释放后发射信号，避免死锁
    if (wasClosed) {
        emit portStatusChanged(false);
    }
}

bool SerialPortManager::isOpen() const
{
    QMutexLocker locker(&m_mutex);
    return m_serialPort && m_serialPort->isOpen();
}

qint64 SerialPortManager::writeData(const QByteArray& data)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_serialPort || !m_serialPort->isOpen()) {
        m_lastError = "串口未打开";
        return -1;
    }
    
    qint64 bytesWritten = m_serialPort->write(data);
    if (bytesWritten == -1) {
        m_lastError = QString("写入数据失败: %1").arg(m_serialPort->errorString());
        qCWarning(serialPortManager) << m_lastError;
    } else {
        qCDebug(serialPortManager) << "写入数据:" << bytesWritten << "字节";
    }
    
    return bytesWritten;
}

QByteArray SerialPortManager::readData(qint64 maxSize)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_serialPort || !m_serialPort->isOpen()) {
        m_lastError = "串口未打开";
        return QByteArray();
    }
    
    QByteArray data = m_serialPort->read(maxSize);
    return data;
}

QByteArray SerialPortManager::readAll()
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_serialPort || !m_serialPort->isOpen()) {
        m_lastError = "串口未打开";
        return QByteArray();
    }
    
    QByteArray data = m_serialPort->readAll();
    return data;
}

qint64 SerialPortManager::bytesAvailable() const
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_serialPort || !m_serialPort->isOpen()) {
        return 0;
    }
    
    return m_serialPort->bytesAvailable();
}

bool SerialPortManager::waitForReadyRead(int msecs)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_serialPort || !m_serialPort->isOpen()) {
        m_lastError = "串口未打开";
        return false;
    }
    
    return m_serialPort->waitForReadyRead(msecs);
}

bool SerialPortManager::waitForBytesWritten(int msecs)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_serialPort || !m_serialPort->isOpen()) {
        m_lastError = "串口未打开";
        return false;
    }
    
    return m_serialPort->waitForBytesWritten(msecs);
}

void SerialPortManager::clearInputBuffer()
{
    QMutexLocker locker(&m_mutex);
    
    if (m_serialPort && m_serialPort->isOpen()) {
        m_serialPort->clear(QSerialPort::Input);
        qCDebug(serialPortManager) << "清空输入缓冲区";
    }
}

void SerialPortManager::clearOutputBuffer()
{
    QMutexLocker locker(&m_mutex);
    
    if (m_serialPort && m_serialPort->isOpen()) {
        m_serialPort->clear(QSerialPort::Output);
        qCDebug(serialPortManager) << "清空输出缓冲区";
    }
}

void SerialPortManager::onReadyRead()
{
    // 读取所有可用数据
    QByteArray data = readAll();
    
    if (data.isEmpty()) {
        return;
    }
    
    // 直接传递数据，Qt 会自动复制到接收线程
    emit dataReceived(data);
}

void SerialPortManager::onErrorOccurred(QSerialPort::SerialPortError error)
{
    if (error == QSerialPort::NoError) {
        return;
    }
    
    QString errorMsg;
    {
        QMutexLocker locker(&m_mutex);
        m_lastError = errorToString(error);
        errorMsg = m_lastError;
    } // mutex 锁在这里释放
    
    qCWarning(serialPortManager) << "串口错误:" << errorMsg;
    
    // 在锁释放后发射信号，避免死锁
    emit errorOccurred(error);
}

QString SerialPortManager::errorToString(QSerialPort::SerialPortError error) const
{
    switch (error) {
    case QSerialPort::NoError:
        return "无错误";
    case QSerialPort::DeviceNotFoundError:
        return "设备未找到";
    case QSerialPort::PermissionError:
        return "权限错误";
    case QSerialPort::OpenError:
        return "打开错误";
    case QSerialPort::ParityError:
        return "校验错误";
    case QSerialPort::FramingError:
        return "帧错误";
    case QSerialPort::BreakConditionError:
        return "中断条件错误";
    case QSerialPort::WriteError:
        return "写入错误";
    case QSerialPort::ReadError:
        return "读取错误";
    case QSerialPort::ResourceError:
        return "资源错误";
    case QSerialPort::UnsupportedOperationError:
        return "不支持的操作";
    case QSerialPort::TimeoutError:
        return "超时错误";
    case QSerialPort::NotOpenError:
        return "串口未打开";
    default:
        return QString("未知错误 (%1)").arg(static_cast<int>(error));
    }
}

} // namespace RCS
