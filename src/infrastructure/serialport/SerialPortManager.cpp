#include "SerialPortManager.h"
#include <QDebug>
#include <QThread>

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

QList<QSerialPortInfo> SerialPortManager::getAvailablePorts()
{
    auto ports = QSerialPortInfo::availablePorts();
    qCDebug(serialPortManager) << "发现" << ports.size() << "个可用串口";
    
    for (const auto& port : ports) {
        qCDebug(serialPortManager) << "串口:" << port.portName() 
                                   << "描述:" << port.description()
                                   << "制造商:" << port.manufacturer();
    }
    
    return ports;
}

bool SerialPortManager::openPort(const SerialPortConfig& config)
{
    qDebug() << "[SerialPortManager] openPort 开始";
    bool success = false;
    
    {
        qDebug() << "[SerialPortManager] 尝试获取 mutex...";
        QMutexLocker locker(&m_mutex);
        qDebug() << "[SerialPortManager] mutex 已获取";
        
        if (m_serialPort && m_serialPort->isOpen()) {
            qCWarning(serialPortManager) << "串口已经打开:" << m_serialPort->portName();
            return false;
        }
        
        // 创建串口对象
        if (!m_serialPort) {
            qDebug() << "[SerialPortManager] 创建 QSerialPort 对象...";
            m_serialPort = new QSerialPort(this);
            qDebug() << "[SerialPortManager] 连接信号...";
            connect(m_serialPort, &QSerialPort::readyRead, this, &SerialPortManager::onReadyRead);
            connect(m_serialPort, QOverload<QSerialPort::SerialPortError>::of(&QSerialPort::errorOccurred),
                    this, &SerialPortManager::onErrorOccurred);
            qDebug() << "[SerialPortManager] 信号连接完成";
        }
        
        // 设置串口参数
        qDebug() << "[SerialPortManager] 设置串口参数...";
        m_serialPort->setPortName(config.portName);
        m_serialPort->setBaudRate(config.baudRate);
        m_serialPort->setDataBits(config.dataBits);
        m_serialPort->setParity(config.parity);
        m_serialPort->setStopBits(config.stopBits);
        m_serialPort->setFlowControl(config.flowControl);
        qDebug() << "[SerialPortManager] 参数设置完成";
        
        // 尝试打开串口
        qDebug() << "[SerialPortManager] 调用 m_serialPort->open()...";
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
        
        // 重置统计信息
        m_statistics = SerialPortStatistics();
        m_statistics.openTime = QDateTime::currentDateTime();
        m_statistics.lastActivity = m_statistics.openTime;
        
        qCDebug(serialPortManager) << "串口打开成功:" << config.portName
                                   << "波特率:" << config.baudRate;
        
        success = true;
        qDebug() << "[SerialPortManager] 准备释放 mutex...";
    } // mutex 锁在这里释放
    
    qDebug() << "[SerialPortManager] mutex 已释放，准备发射信号...";
    
    // 在锁释放后发射信号，避免死锁
    if (success) {
        qDebug() << "[SerialPortManager] 发射 portStatusChanged(true)...";
        emit portStatusChanged(true);
        qDebug() << "[SerialPortManager] portStatusChanged 信号已发射";
    }
    
    qDebug() << "[SerialPortManager] openPort 完成，返回:" << success;
    return success;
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
        updateStatistics(false, bytesWritten);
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
    if (!data.isEmpty()) {
        updateStatistics(true, data.size());
        qCDebug(serialPortManager) << "读取数据:" << data.size() << "字节";
    }
    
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
    if (!data.isEmpty()) {
        updateStatistics(true, data.size());
        qCDebug(serialPortManager) << "读取所有数据:" << data.size() << "字节";
    }
    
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

SerialPortStatistics SerialPortManager::getStatistics() const
{
    QMutexLocker locker(&m_mutex);
    return m_statistics;
}

void SerialPortManager::resetStatistics()
{
    QMutexLocker locker(&m_mutex);
    
    m_statistics = SerialPortStatistics();
    m_statistics.openTime = QDateTime::currentDateTime();
    m_statistics.lastActivity = m_statistics.openTime;
    
    qCDebug(serialPortManager) << "重置统计信息";
}

void SerialPortManager::onReadyRead()
{
    qint64 available = bytesAvailable();
    qCDebug(serialPortManager) << "数据就绪，可读字节数:" << available;
    
    // 在没有持有锁的情况下发射信号
    emit dataReceived();
}

void SerialPortManager::onErrorOccurred(QSerialPort::SerialPortError error)
{
    if (error == QSerialPort::NoError) {
        return;
    }
    
    QString errorMsg;
    {
        QMutexLocker locker(&m_mutex);
        m_statistics.errorCount++;
        m_lastError = errorToString(error);
        errorMsg = m_lastError;
    } // mutex 锁在这里释放
    
    qCWarning(serialPortManager) << "串口错误:" << errorMsg;
    
    // 在锁释放后发射信号，避免死锁
    emit errorOccurred(error);
}

void SerialPortManager::updateStatistics(bool isRead, qint64 bytes)
{
    m_statistics.lastActivity = QDateTime::currentDateTime();
    
    if (isRead) {
        m_statistics.bytesRead += bytes;
        m_statistics.readOperations++;
    } else {
        m_statistics.bytesWritten += bytes;
        m_statistics.writeOperations++;
    }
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
