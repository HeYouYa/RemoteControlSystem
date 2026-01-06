/**
 * AI跟踪模块UDP协议测试程序
 * 用途：独立测试AI跟踪模块的UDP通信和协议命令
 * 日期：2026年1月5日
 */

#include <QCoreApplication>
#include <QUdpSocket>
#include <QTimer>
#include <QDebug>
#include <QByteArray>
#include "../src/domain/devices/ai/codecs/AITrackingCodec.h"
#include "../src/common/types/AITrackingTypes.h"

class AITrackingProtocolTester : public QObject {
    Q_OBJECT

public:
    explicit AITrackingProtocolTester(QObject* parent = nullptr)
        : QObject(parent)
        , m_socket(new QUdpSocket(this))
        , m_codec(new AITrackingCodec(this))
        , m_seqNumber(0)
    {
        connect(m_socket, &QUdpSocket::readyRead, this, &AITrackingProtocolTester::onReadyRead);
        connect(m_socket, &QUdpSocket::errorOccurred, this, &AITrackingProtocolTester::onSocketError);
    }

    void startTest() {
        qInfo() << "==========================================";
        qInfo() << "AI跟踪模块UDP协议测试";
        qInfo() << "目标:" << m_aiIp << ":" << m_aiPort;
        qInfo() << "==========================================";
        qInfo() << "";

        // 绑定本地端口（用于接收响应）
        if (!m_socket->bind(QHostAddress::AnyIPv4, 0)) {
            qCritical() << "无法绑定UDP socket:" << m_socket->errorString();
            QCoreApplication::exit(1);
            return;
        }

        qInfo() << "本地绑定端口:" << m_socket->localPort();
        qInfo() << "";

        // 开始测试序列
        QTimer::singleShot(500, this, &AITrackingProtocolTester::testStep1_GetAIMode);
    }

private slots:
    // 步骤1: 查询AI模式状态
    void testStep1_GetAIMode() {
        qInfo() << "[测试1] 查询AI模式状态 (0x03)";
        QByteArray cmd = m_codec->buildGetAIModeCommand(m_seqNumber++);
        sendCommand(cmd);
        
        // 等待2秒后进行下一步
        QTimer::singleShot(2000, this, &AITrackingProtocolTester::testStep2_SetAIModeOn);
    }

    // 步骤2: 打开AI模式
    void testStep2_SetAIModeOn() {
        qInfo() << "";
        qInfo() << "[测试2] 打开AI模式 (0x04)";
        QByteArray cmd = m_codec->buildSetAIModeCommand(true, m_seqNumber++);
        sendCommand(cmd);
        
        QTimer::singleShot(2000, this, &AITrackingProtocolTester::testStep3_GetTrackingState);
    }

    // 步骤3: 查询跟踪状态
    void testStep3_GetTrackingState() {
        qInfo() << "";
        qInfo() << "[测试3] 查询跟踪状态 (0x05)";
        QByteArray cmd = m_codec->buildGetTrackingStateCommand(m_seqNumber++);
        sendCommand(cmd);
        
        QTimer::singleShot(2000, this, &AITrackingProtocolTester::testStep4_GetStreamStatus);
    }

    // 步骤4: 查询坐标流状态
    void testStep4_GetStreamStatus() {
        qInfo() << "";
        qInfo() << "[测试4] 查询坐标流状态 (0x08)";
        QByteArray cmd = m_codec->buildGetStreamStatusCommand(m_seqNumber++);
        sendCommand(cmd);
        
        QTimer::singleShot(2000, this, &AITrackingProtocolTester::testStep5_EnableCoordStream);
    }

    // 步骤5: 启用坐标流
    void testStep5_EnableCoordStream() {
        qInfo() << "";
        qInfo() << "[测试5] 启用坐标流 (0x09)";
        QByteArray cmd = m_codec->buildSetCoordStreamCommand(true, m_seqNumber++);
        sendCommand(cmd);
        
        QTimer::singleShot(2000, this, &AITrackingProtocolTester::testStep6_SetTrackingTarget);
    }

    // 步骤6: 设置跟踪目标
    void testStep6_SetTrackingTarget() {
        qInfo() << "";
        qInfo() << "[测试6] 设置跟踪目标 (0x06)";
        qInfo() << "  目标: 中心(640,360) 大小(100x80) - AI坐标系(1280x720)";
        
        // 构造目标框（AI坐标系）
        QRectF targetBbox(640 - 50, 360 - 40, 100, 80);  // 中心点(640,360), 宽高(100,80)
        QByteArray cmd = m_codec->buildSetTrackingTargetCommand(targetBbox, true, m_seqNumber++);
        sendCommand(cmd);
        
        qInfo() << "";
        qInfo() << "[等待] 开始接收坐标流数据 (0x0A)...";
        qInfo() << "       按Ctrl+C停止测试";
        
        // 持续监听坐标流，不再设置定时器
    }

    // 接收UDP数据
    void onReadyRead() {
        while (m_socket->hasPendingDatagrams()) {
            QByteArray datagram;
            datagram.resize(m_socket->pendingDatagramSize());
            
            QHostAddress sender;
            quint16 senderPort;
            m_socket->readDatagram(datagram.data(), datagram.size(), &sender, &senderPort);
            
            qDebug() << "收到数据" << datagram.size() << "字节，来自" << sender.toString() << ":" << senderPort;
            qDebug() << "  原始数据:" << datagram.toHex(' ');
            
            parseResponse(datagram);
        }
    }

    // 解析响应
    void parseResponse(const QByteArray& data) {
        quint8 cmdId = 0;
        QByteArray payload;
        
        if (!m_codec->parsePacket(data, cmdId, payload)) {
            qWarning() << "  解析失败: CRC错误或帧格式不正确";
            return;
        }
        
        qInfo() << "  解析成功: CMD=0x" << Qt::hex << cmdId << Qt::dec;
        
        switch (cmdId) {
        case AITrackingCodec::CMD_AI_GET_AI_MODE: {
            quint8 status = 0;
            if (m_codec->parseGetAIModeResponse(payload, status)) {
                qInfo() << "  AI模式:" << (status ? "已开启" : "已关闭");
            }
            break;
        }
        
        case AITrackingCodec::CMD_AI_SET_AI_MODE: {
            quint8 status = 0;
            if (m_codec->parseGetAIModeResponse(payload, status)) {
                qInfo() << "  设置AI模式成功:" << (status ? "已开启" : "已关闭");
            }
            break;
        }
        
        case AITrackingCodec::CMD_AI_GET_TRACKING_STATE: {
            quint8 status = 0;
            if (m_codec->parseGetTrackingStateResponse(payload, status)) {
                qInfo() << "  跟踪状态:" << (status ? "正在跟踪" : "无目标");
            }
            break;
        }
        
        case AITrackingCodec::CMD_AI_GET_STREAM_STATUS: {
            quint8 status = 0;
            if (m_codec->parseGetStreamStatusResponse(payload, status)) {
                QString statusStr;
                switch (status) {
                case 0: statusStr = "关闭"; break;
                case 1: statusStr = "正在输出"; break;
                case 2: statusStr = "AI模式未开启"; break;
                case 3: statusStr = "跟踪目标未设置"; break;
                default: statusStr = QString("未知(%1)").arg(status); break;
                }
                qInfo() << "  坐标流状态:" << statusStr;
            }
            break;
        }
        
        case AITrackingCodec::CMD_AI_SET_STREAM_STATUS: {
            quint8 status = 0;
            if (m_codec->parseGetStreamStatusResponse(payload, status)) {
                qInfo() << "  设置坐标流成功:" << (status ? "已启用" : "已关闭");
            }
            break;
        }
        
        case AITrackingCodec::CMD_AI_COORD_STREAM: {
            AITrackingTargetInfo target;
            if (m_codec->parseTrackingCoordStream(payload, target)) {
                qInfo() << "  【坐标流】位置:(" << target.pos_x << "," << target.pos_y << ")"
                        << " 大小:(" << target.pos_width << "x" << target.pos_height << ")"
                        << " 类型:" << static_cast<int>(target.targetType)
                        << " 状态:" << static_cast<int>(target.trackStatus);
                
                // 转换到视频坐标（假设1920x1080）
                QRectF videoRect = target.toVideoRect(1920, 1080);
                qInfo() << "  转换到视频坐标(1920x1080):"
                        << " x:" << videoRect.x()
                        << " y:" << videoRect.y()
                        << " w:" << videoRect.width()
                        << " h:" << videoRect.height();
            }
            break;
        }
        
        case AITrackingCodec::CMD_AI_SET_TRACKING_TARGET: {
            qInfo() << "  设置跟踪目标成功";
            break;
        }
        
        default:
            qInfo() << "  未知命令ID:" << cmdId;
            qInfo() << "  Payload:" << payload.toHex(' ');
            break;
        }
    }

    // 发送命令
    void sendCommand(const QByteArray& cmd) {
        qint64 sent = m_socket->writeDatagram(cmd, QHostAddress(m_aiIp), m_aiPort);
        if (sent == cmd.size()) {
            qDebug() << "发送成功:" << cmd.size() << "字节";
            qDebug() << "  数据:" << cmd.toHex(' ');
        } else {
            qWarning() << "发送失败:" << m_socket->errorString();
        }
    }

    // Socket错误处理
    void onSocketError(QAbstractSocket::SocketError error) {
        qWarning() << "Socket错误:" << error << m_socket->errorString();
    }

private:
    QUdpSocket* m_socket;
    AITrackingCodec* m_codec;
    quint16 m_seqNumber;
    
    const QString m_aiIp = "192.168.144.60";
    const quint16 m_aiPort = 37260;
};

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    
    AITrackingProtocolTester tester;
    tester.startTest();
    
    return app.exec();
}

#include "ai_tracking_protocol_test.moc"
