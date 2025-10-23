/**
 * @file protocol_debug_tool.cpp
 * @brief V1/V2 协议联调测试工具
 * 
 * 功能：
 * 1. 监听串口，显示接收到的原始数据帧
 * 2. 解析协议帧，验证 CRC16
 * 3. 发送测试帧到设备
 * 4. 记录通信日志用于回归测试
 */

#include <QCoreApplication>
#include <QSerialPort>
#include <QSerialPortInfo>
#include <QDebug>
#include <QTimer>
#include <QFile>
#include <QTextStream>
#include <QDateTime>
#include <QUuid>
#include "../src/infrastructure/serialport/MessageProtocol.h"
#include "../src/common/types/CoreTypes.h"

using namespace RCS;

class ProtocolDebugTool : public QObject
{
    Q_OBJECT

public:
    explicit ProtocolDebugTool(QObject* parent = nullptr)
        : QObject(parent)
        , m_serialPort(new QSerialPort(this))
        , m_protocol(new MessageProtocol(this))
    {
        // 连接信号
        connect(m_serialPort, &QSerialPort::readyRead, 
                this, &ProtocolDebugTool::onDataReceived);
        connect(m_serialPort, &QSerialPort::errorOccurred,
                this, &ProtocolDebugTool::onSerialError);
        
        connect(m_protocol, &MessageProtocol::messageDecoded,
                this, &ProtocolDebugTool::onMessageDecoded);
        connect(m_protocol, &MessageProtocol::protocolError,
                this, &ProtocolDebugTool::onProtocolError);
        
        // 打开日志文件
        QString logFileName = QString("protocol_log_%1.txt")
            .arg(QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss"));
        m_logFile.setFileName(logFileName);
        if (m_logFile.open(QIODevice::WriteOnly | QIODevice::Text)) {
            m_logStream.setDevice(&m_logFile);
            qDebug() << "日志文件已创建:" << logFileName;
        }
    }
    
    ~ProtocolDebugTool()
    {
        if (m_serialPort->isOpen()) {
            m_serialPort->close();
        }
        if (m_logFile.isOpen()) {
            m_logFile.close();
        }
    }
    
    void listPorts()
    {
        qDebug() << "\n========== 可用串口列表 ==========";
        const auto ports = QSerialPortInfo::availablePorts();
        for (const auto& port : ports) {
            qDebug() << "端口:" << port.portName()
                     << "描述:" << port.description()
                     << "制造商:" << port.manufacturer();
        }
        qDebug() << "====================================\n";
    }
    
    bool openPort(const QString& portName, qint32 baudRate = 115200)
    {
        m_serialPort->setPortName(portName);
        m_serialPort->setBaudRate(baudRate);
        m_serialPort->setDataBits(QSerialPort::Data8);
        m_serialPort->setParity(QSerialPort::NoParity);
        m_serialPort->setStopBits(QSerialPort::OneStop);
        m_serialPort->setFlowControl(QSerialPort::NoFlowControl);
        
        if (m_serialPort->open(QIODevice::ReadWrite)) {
            qDebug() << "[成功] 串口已打开:" << portName << "@" << baudRate;
            logEvent(QString("串口已打开: %1 @ %2").arg(portName).arg(baudRate));
            return true;
        } else {
            qDebug() << "[失败] 无法打开串口:" << m_serialPort->errorString();
            return false;
        }
    }
    
    void sendTestFrame()
    {
        qDebug() << "\n[发送] 发送测试帧...";
        
        // 创建测试数据单元
        QList<ProtocolDataUnit> units;
        
        // 电机测试命令
        QByteArray motorCmd;
        motorCmd.append(static_cast<char>(0x01));  // 命令：启动
        motorCmd.append(static_cast<char>(0x64));  // 速度：100
        units.append(ProtocolDataUnit(0x01, 0x01, motorCmd));
        
        // 打包为载荷
        QByteArray payload = MessageProtocol::packDataUnits(units);
        
        // 创建通信消息
        CommunicationMessage message;
        message.type = MessageType::Command;
        message.payload = payload;
        message.messageId = QUuid::createUuid().toString();
        
        // 编码为协议帧
        QByteArray frameData = m_protocol->encodeMessage(message);
        
        // 发送
        qint64 written = m_serialPort->write(frameData);
        m_serialPort->flush();
        
        qDebug() << "  载荷:" << payload.toHex(' ');
        qDebug() << "  完整帧:" << frameData.toHex(' ');
        qDebug() << "  已发送:" << written << "字节";
        
        logEvent("发送测试帧");
        logData("TX", frameData);
    }
    
    void sendRawFrame(const QByteArray& hexString)
    {
        QByteArray frameData = QByteArray::fromHex(hexString);
        qDebug() << "\n[发送] 发送原始帧:" << frameData.toHex(' ');
        
        qint64 written = m_serialPort->write(frameData);
        m_serialPort->flush();
        
        qDebug() << "  已发送:" << written << "字节";
        
        logEvent("发送原始帧");
        logData("TX", frameData);
    }
    
    void analyzeFrame(const QByteArray& hexString)
    {
        QByteArray frameData = QByteArray::fromHex(hexString);
        qDebug() << "\n========== 帧分析 ==========";
        qDebug() << "原始数据:" << frameData.toHex(' ');
        qDebug() << "数据长度:" << frameData.size() << "字节";
        
        if (frameData.size() < 6) {
            qDebug() << "[错误] 数据太短，至少需要 6 字节";
            return;
        }
        
        // 帧头
        quint8 byte0 = static_cast<quint8>(frameData[0]);
        quint8 byte1 = static_cast<quint8>(frameData[1]);
        qDebug() << "\n帧头: " << QString("%1 %2").arg(byte0, 2, 16, QChar('0')).arg(byte1, 2, 16, QChar('0')).toUpper();
        if (byte0 == 0x55 && byte1 == 0xAA) {
            qDebug() << "  ✓ V1 格式 (55 AA)";
        } else if (byte0 == 0xAA && byte1 == 0x55) {
            qDebug() << "  ✗ 错误格式 (AA 55) - 字节序颠倒";
        } else {
            qDebug() << "  ✗ 未知格式";
        }
        
        // 长度（小端序）
        quint16 payloadLen = static_cast<quint8>(frameData[2]) | 
                             (static_cast<quint8>(frameData[3]) << 8);
        qDebug() << "\n载荷长度: " << payloadLen << "字节 (小端序:" 
                 << QString("%1 %2").arg(frameData[2], 2, 16, QChar('0'))
                                     .arg(frameData[3], 2, 16, QChar('0')).toUpper() << ")";
        
        // 检查完整性
        int expectedSize = 6 + payloadLen;
        if (frameData.size() < expectedSize) {
            qDebug() << "[错误] 帧不完整，需要" << expectedSize << "字节，实际" << frameData.size() << "字节";
            return;
        }
        
        // 载荷
        QByteArray payload = frameData.mid(4, payloadLen);
        qDebug() << "\n载荷数据:" << payload.toHex(' ');
        
        // CRC16
        quint16 crcRecv = static_cast<quint8>(frameData[4 + payloadLen]) | 
                          (static_cast<quint8>(frameData[4 + payloadLen + 1]) << 8);
        qDebug() << "\n接收CRC16:" << QString::number(crcRecv, 16).toUpper()
                 << "(小端序:" << QString("%1 %2").arg(frameData[4 + payloadLen], 2, 16, QChar('0'))
                                                  .arg(frameData[4 + payloadLen + 1], 2, 16, QChar('0')).toUpper() << ")";
        
        // 计算CRC16
        QByteArray crcData = frameData.left(4 + payloadLen);
        quint16 crcCalc = MessageProtocol::calculateCrc16(crcData);
        qDebug() << "计算CRC16:" << QString::number(crcCalc, 16).toUpper();
        
        if (crcRecv == crcCalc) {
            qDebug() << "  ✓ CRC16 验证通过";
        } else {
            qDebug() << "  ✗ CRC16 验证失败";
        }
        
        // 解析数据单元
        if (crcRecv == crcCalc) {
            qDebug() << "\n数据单元解析:";
            auto units = MessageProtocol::parseDataUnits(payload);
            for (int i = 0; i < units.size(); ++i) {
                qDebug() << "  单元" << i << ":";
                qDebug() << "    数据类型:" << units[i].dataType;
                qDebug() << "    设备ID:" << units[i].deviceId;
                qDebug() << "    数据内容:" << units[i].data.toHex(' ');
            }
        }
        
        qDebug() << "============================\n";
    }

private slots:
    void onDataReceived()
    {
        QByteArray data = m_serialPort->readAll();
        
        qDebug() << "\n[接收] 收到数据:" << data.size() << "字节";
        qDebug() << "  原始数据:" << data.toHex(' ');
        
        logEvent(QString("接收数据: %1 字节").arg(data.size()));
        logData("RX", data);
        
        // 交给协议处理器
        m_protocol->processRawData(data);
    }
    
    void onMessageDecoded(const CommunicationMessage& message)
    {
        qDebug() << "\n[解码成功]";
        qDebug() << "  消息ID:" << message.messageId;
        qDebug() << "  载荷长度:" << message.payload.size();
        qDebug() << "  载荷数据:" << message.payload.toHex(' ');
        
        // 解析数据单元
        auto units = MessageProtocol::parseDataUnits(message.payload);
        if (!units.isEmpty()) {
            qDebug() << "  数据单元数量:" << units.size();
            for (int i = 0; i < units.size(); ++i) {
                qDebug() << "    单元" << i << "- 类型:" << units[i].dataType
                         << "设备ID:" << units[i].deviceId
                         << "数据:" << units[i].data.toHex(' ');
            }
        }
        
        logEvent("消息解码成功");
    }
    
    void onProtocolError(const QString& error)
    {
        qDebug() << "\n[协议错误]" << error;
        logEvent(QString("协议错误: %1").arg(error));
    }
    
    void onSerialError(QSerialPort::SerialPortError error)
    {
        if (error != QSerialPort::NoError) {
            qDebug() << "\n[串口错误]" << m_serialPort->errorString();
            logEvent(QString("串口错误: %1").arg(m_serialPort->errorString()));
        }
    }

private:
    void logEvent(const QString& event)
    {
        if (m_logStream.device()) {
            m_logStream << QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss.zzz")
                       << " | " << event << "\n";
            m_logStream.flush();
        }
    }
    
    void logData(const QString& direction, const QByteArray& data)
    {
        if (m_logStream.device()) {
            m_logStream << "  " << direction << ": " << data.toHex(' ').toUpper() << "\n";
            m_logStream.flush();
        }
    }

private:
    QSerialPort* m_serialPort;
    MessageProtocol* m_protocol;
    QFile m_logFile;
    QTextStream m_logStream;
};

// 交互式命令处理
void printHelp()
{
    qDebug() << "\n========== 命令列表 ==========";
    qDebug() << "list       - 列出可用串口";
    qDebug() << "open PORT  - 打开串口 (例: open ttyUSB0)";
    qDebug() << "send       - 发送测试帧";
    qDebug() << "raw HEX    - 发送原始帧 (例: raw 55aa030001020352ae)";
    qDebug() << "analyze HEX- 分析帧数据 (例: analyze 55aa030001020352ae)";
    qDebug() << "help       - 显示帮助";
    qDebug() << "quit       - 退出程序";
    qDebug() << "================================\n";
}

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    
    qDebug() << "\n╔════════════════════════════════════════╗";
    qDebug() << "║  V1/V2 协议联调测试工具               ║";
    qDebug() << "║  Protocol Debug & Test Tool            ║";
    qDebug() << "╚════════════════════════════════════════╝\n";
    
    ProtocolDebugTool tool;
    
    printHelp();
    
    // 如果命令行提供了端口名，自动打开
    if (argc >= 2) {
        QString portName = argv[1];
        qint32 baudRate = (argc >= 3) ? QString(argv[2]).toInt() : 115200;
        tool.openPort(portName, baudRate);
    } else {
        tool.listPorts();
    }
    
    // 设置标准输入读取
    QTextStream input(stdin);
    QTimer* commandTimer = new QTimer(&app);
    QObject::connect(commandTimer, &QTimer::timeout, [&]() {
        if (input.atEnd()) return;
        
        QString line = input.readLine().trimmed();
        if (line.isEmpty()) return;
        
        QStringList parts = line.split(' ', QString::SkipEmptyParts);
        if (parts.isEmpty()) return;
        
        QString cmd = parts[0].toLower();
        
        if (cmd == "quit" || cmd == "exit" || cmd == "q") {
            qDebug() << "\n程序退出";
            app.quit();
        }
        else if (cmd == "help" || cmd == "h") {
            printHelp();
        }
        else if (cmd == "list" || cmd == "ls") {
            tool.listPorts();
        }
        else if (cmd == "open" && parts.size() >= 2) {
            QString portName = parts[1];
            qint32 baudRate = (parts.size() >= 3) ? parts[2].toInt() : 115200;
            tool.openPort(portName, baudRate);
        }
        else if (cmd == "send") {
            tool.sendTestFrame();
        }
        else if (cmd == "raw" && parts.size() >= 2) {
            tool.sendRawFrame(parts[1].toUtf8());
        }
        else if (cmd == "analyze" && parts.size() >= 2) {
            tool.analyzeFrame(parts[1].toUtf8());
        }
        else {
            qDebug() << "[错误] 未知命令:" << cmd << "（输入 help 查看帮助）";
        }
        
        qDebug() << "\n> ";
    });
    commandTimer->start(100);
    
    qDebug() << "> ";
    
    return app.exec();
}

#include "protocol_debug_tool.moc"

