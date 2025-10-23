#pragma once

#include <QObject>
#include <QSerialPort>
#include <QSerialPortInfo>
#include <QTimer>
#include <QMutex>
#include <QLoggingCategory>
#include "common/types/CoreTypes.h"

Q_DECLARE_LOGGING_CATEGORY(serialPortManager)

namespace RCS {

/**
 * @brief 串口配置
 */
struct SerialPortConfig {
    QString portName;                           // 端口名称
    QSerialPort::BaudRate baudRate = QSerialPort::Baud115200;  // 波特率
    QSerialPort::DataBits dataBits = QSerialPort::Data8;      // 数据位
    QSerialPort::Parity parity = QSerialPort::NoParity;      // 校验位
    QSerialPort::StopBits stopBits = QSerialPort::OneStop;   // 停止位
    QSerialPort::FlowControl flowControl = QSerialPort::NoFlowControl;  // 流控制
    int readTimeout = 1000;                     // 读超时(ms)
    int writeTimeout = 1000;                    // 写超时(ms)
    
    SerialPortConfig() = default;
    SerialPortConfig(const QString& port, QSerialPort::BaudRate baud = QSerialPort::Baud9600)
        : portName(port), baudRate(baud) {}
};

/**
 * @brief 串口统计信息
 */
struct SerialPortStatistics {
    int bytesRead = 0;                          // 读取字节数
    int bytesWritten = 0;                       // 写入字节数
    int readOperations = 0;                     // 读操作次数
    int writeOperations = 0;                    // 写操作次数
    int errorCount = 0;                         // 错误次数
    QDateTime lastActivity;                     // 最后活动时间
    QDateTime openTime;                         // 打开时间
    
    SerialPortStatistics() = default;
};

/**
 * @brief 串口管理器
 * 
 * 提供串口的底层操作和管理功能
 */
class SerialPortManager : public QObject
{
    Q_OBJECT

public:
    explicit SerialPortManager(QObject* parent = nullptr);
    ~SerialPortManager() override;

    /**
     * @brief 获取可用串口列表
     * @return 串口信息列表
     */
    static QList<QSerialPortInfo> getAvailablePorts();

    /**
     * @brief 打开串口
     * @param config 串口配置
     * @return 是否成功
     */
    bool openPort(const SerialPortConfig& config);

    /**
     * @brief 关闭串口
     */
    void closePort();

    /**
     * @brief 检查串口是否打开
     * @return 是否打开
     */
    bool isOpen() const;

    /**
     * @brief 写入数据
     * @param data 要写入的数据
     * @return 实际写入的字节数，-1表示失败
     */
    qint64 writeData(const QByteArray& data);

    /**
     * @brief 读取数据
     * @param maxSize 最大读取字节数
     * @return 读取的数据
     */
    QByteArray readData(qint64 maxSize = -1);

    /**
     * @brief 读取所有可用数据
     * @return 读取的数据
     */
    QByteArray readAll();

    /**
     * @brief 检查是否有数据可读
     * @return 可读字节数
     */
    qint64 bytesAvailable() const;

    /**
     * @brief 等待数据可读
     * @param msecs 等待时间(ms)
     * @return 是否有数据可读
     */
    bool waitForReadyRead(int msecs = 3000);

    /**
     * @brief 等待数据写入完成
     * @param msecs 等待时间(ms)
     * @return 是否写入完成
     */
    bool waitForBytesWritten(int msecs = 3000);

    /**
     * @brief 清空输入缓冲区
     */
    void clearInputBuffer();

    /**
     * @brief 清空输出缓冲区
     */
    void clearOutputBuffer();

    /**
     * @brief 获取当前配置
     * @return 串口配置
     */
    SerialPortConfig getCurrentConfig() const { return m_config; }

    /**
     * @brief 获取统计信息
     * @return 统计信息
     */
    SerialPortStatistics getStatistics() const;

    /**
     * @brief 重置统计信息
     */
    void resetStatistics();

    /**
     * @brief 获取最后的错误信息
     * @return 错误信息
     */
    QString getLastError() const { return m_lastError; }

signals:
    /**
     * @brief 数据接收信号
     */
    void dataReceived();

    /**
     * @brief 错误发生信号
     * @param error 错误类型
     */
    void errorOccurred(QSerialPort::SerialPortError error);

    /**
     * @brief 串口状态变化信号
     * @param isOpen 是否打开
     */
    void portStatusChanged(bool isOpen);

private slots:
    void onReadyRead();
    void onErrorOccurred(QSerialPort::SerialPortError error);

private:
    QSerialPort* m_serialPort = nullptr;
    SerialPortConfig m_config;
    SerialPortStatistics m_statistics;
    QString m_lastError;
    mutable QMutex m_mutex;

    void updateStatistics(bool isRead, qint64 bytes);
    QString errorToString(QSerialPort::SerialPortError error) const;
};

} // namespace RCS
