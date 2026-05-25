#include "MessageProtocol.h"
#include "../../domain/devices/motor/codecs/MotorCodec.h"
#include "../../domain/devices/cylinder/codecs/CylinderCodec.h"
#include "../../domain/devices/trajectory/codecs/TrajectoryCodec.h"
#include <QLoggingCategory>
#include <QUuid>
#include <QDataStream>
#include <QFile>
#include <QTextStream>
#include <QDir>
#include <QDateTime>

Q_LOGGING_CATEGORY(messageProtocol, "RCS.MessageProtocol")

namespace RCS {

// ============ ProtocolFrame 实现 ============

ProtocolFrame::ProtocolFrame(const QByteArray& data)
    : payload(data)
{
    dataLength = static_cast<quint16>(payload.size());
    crc16 = calculateCrc16();
}

QByteArray ProtocolFrame::serialize() const
{
    QByteArray result;
    result.reserve(MIN_FRAME_SIZE + payload.size());
    
    // 帧头 AA 55（与V1协议一致）
    result.append(static_cast<char>(FRAME_HEADER_FIRST));   // 0xAA
    result.append(static_cast<char>(FRAME_HEADER_SECOND));  // 0x55
    
    // 数据长度（大端序：高字节在前，低字节在后）- 与V1一致
    result.append(static_cast<char>((dataLength >> 8) & 0xFF));  // 高字节
    result.append(static_cast<char>(dataLength & 0xFF));         // 低字节
    
    // 载荷数据
    result.append(payload);
    
    // CRC16（大端序：高字节在前，低字节在后）- 与V1一致
    quint16 crcValue = calculateCrc16();
    result.append(static_cast<char>((crcValue >> 8) & 0xFF));  // 高字节
    result.append(static_cast<char>(crcValue & 0xFF));         // 低字节
  
    return result;
}

ProtocolFrame ProtocolFrame::deserialize(const QByteArray& bytes, bool* ok)
{
    ProtocolFrame frame;
    
    // 检查最小长度
    if (bytes.size() < MIN_FRAME_SIZE) {
        if (ok) *ok = false;
        return frame;
    }
    
    // 检查帧头（0x55 0xAA）- 下位机发送的帧头
    if (static_cast<quint8>(bytes[0]) != 0x55 ||
        static_cast<quint8>(bytes[1]) != 0xAA) {
        if (ok) *ok = false;
        return frame;
    }
    
    // 读取数据长度（小端序：低字节在前）- 下位机使用小端序
    frame.dataLength = static_cast<quint8>(bytes[2]) | 
                       (static_cast<quint8>(bytes[3]) << 8);
    
    // 检查完整帧长度
    int expectedSize = MIN_FRAME_SIZE + frame.dataLength;
    if (bytes.size() < expectedSize) {
        if (ok) *ok = false;
        return frame;
    }
    
    // 提取载荷
    frame.payload = bytes.mid(4, frame.dataLength);
    
    // 读取CRC16（小端序：低字节在前）- 下位机使用小端序
    frame.crc16 = static_cast<quint8>(bytes[4 + frame.dataLength]) | 
                  (static_cast<quint8>(bytes[4 + frame.dataLength + 1]) << 8);
    
    // 直接用原始帧数据计算CRC（与V1保持一致）
    // CRC计算范围：帧头 + 长度 + 载荷（不含CRC本身）
    QByteArray crcData = bytes.left(expectedSize - 2);
    quint16 crc_calc = MessageProtocol::calculateCrc16(crcData);
    
    if (frame.crc16 != crc_calc) {
        // 限频日志：每10秒最多输出一次CRC详细信息
        static QDateTime lastCrcDetailLog;
        QDateTime now = QDateTime::currentDateTime();
        if (!lastCrcDetailLog.isValid() || lastCrcDetailLog.msecsTo(now) > 10000) {
            qCWarning(messageProtocol) << "CRC不匹配: 接收=" << QString("0x%1").arg(frame.crc16, 4, 16, QChar('0')).toUpper()
                                       << "计算=" << QString("0x%1").arg(crc_calc, 4, 16, QChar('0')).toUpper()
                                       << "CRC计算数据长度=" << crcData.size();
            // 打印帧头部（前10字节）和尾部（最后10字节）
            qCWarning(messageProtocol) << "帧头部(HEX):" << bytes.left(10).toHex(' ').toUpper();
            qCWarning(messageProtocol) << "帧尾部(HEX):" << bytes.right(10).toHex(' ').toUpper();
            lastCrcDetailLog = now;
        }
        if (ok) *ok = false;
        return frame;
    }
    
    if (ok) *ok = true;
    return frame;
}

quint16 ProtocolFrame::calculateCrc16() const
{
    // 构建CRC计算数据：AA 55 + LEN(BE) + PAYLOAD（与V1协议一致）
    QByteArray crcData;
    crcData.reserve(4 + payload.size());
    
    crcData.append(static_cast<char>(FRAME_HEADER_FIRST));   // 0xAA
    crcData.append(static_cast<char>(FRAME_HEADER_SECOND));  // 0x55

    // 大端序：高字节在前，低字节在后
    crcData.append(static_cast<char>((dataLength >> 8) & 0xFF));  // 高字节
    crcData.append(static_cast<char>(dataLength & 0xFF));         // 低字节
    crcData.append(payload);
    
    return MessageProtocol::calculateCrc16(crcData);
}

bool ProtocolFrame::isValid() const
{
    // 检查数据长度一致性
    if (dataLength != static_cast<quint16>(payload.size())) {
        return false;
    }
    
    // 检查CRC16（Modbus CRC16）
    return crc16 == calculateCrc16();
}

// ============ MessageProtocol 实现 ============

MessageProtocol::MessageProtocol(QObject* parent)
    : QObject(parent)
{
    qCDebug(messageProtocol) << "创建消息协议处理器";
}

MessageProtocol::~MessageProtocol()
{
    if (m_bufferAnalysisFile) {
        if (m_bufferAnalysisFile->isOpen()) {
            m_bufferAnalysisFile->close();
        }
        delete m_bufferAnalysisFile;
    }
    if (m_bufferAnalysisStream) {
        delete m_bufferAnalysisStream;
    }
    qCDebug(messageProtocol) << "销毁消息协议处理器";
}

void MessageProtocol::setBufferAnalysisEnabled(bool enable, const QString& filePath)
{
    QMutexLocker locker(&m_mutex);

    if (enable && !m_enableBufferAnalysis) {
        // 启用缓冲区分析记录
        if (m_bufferAnalysisFile) {
            if (m_bufferAnalysisFile->isOpen()) {
                m_bufferAnalysisFile->close();
            }
            delete m_bufferAnalysisFile;
        }
        if (m_bufferAnalysisStream) {
            delete m_bufferAnalysisStream;
        }

        m_bufferAnalysisFilePath = filePath.isEmpty() ? "log/buffer_analysis.csv" : filePath;
        QDir().mkpath(QFileInfo(m_bufferAnalysisFilePath).absolutePath());

        m_bufferAnalysisFile = new QFile(m_bufferAnalysisFilePath);
        if (!m_bufferAnalysisFile->open(QIODevice::WriteOnly | QIODevice::Text)) {
            qWarning() << "[MessageProtocol] 无法打开缓冲区分析文件:" << m_bufferAnalysisFilePath;
            delete m_bufferAnalysisFile;
            m_bufferAnalysisFile = nullptr;
            return;
        }

        m_bufferAnalysisStream = new QTextStream(m_bufferAnalysisFile);
        m_bufferAnalysisStream->setCodec("UTF-8");
        *m_bufferAnalysisStream << "TimeOffset_ms,Buffer_Size,Event_Type,Extracted_Count\n";
        m_bufferAnalysisStream->flush();

        m_bufferAnalysisBaseTime = QDateTime::currentMSecsSinceEpoch();
        m_enableBufferAnalysis = true;
        qInfo() << "[MessageProtocol] 缓冲区分析已启用，文件:" << m_bufferAnalysisFilePath;

    } else if (!enable && m_enableBufferAnalysis) {
        // 禁用并关闭
        if (m_bufferAnalysisStream) {
            m_bufferAnalysisStream->flush();
        }
        if (m_bufferAnalysisFile) {
            m_bufferAnalysisFile->close();
        }
        m_enableBufferAnalysis = false;
        qInfo() << "[MessageProtocol] 缓冲区分析已禁用";
    }
}

QByteArray MessageProtocol::encodeMessage(const CommunicationMessage& message)
{
    // 创建协议帧（直接使用payload作为载荷）
    ProtocolFrame frame(message.payload);
    
    // 序列化
    QByteArray encoded = frame.serialize();
    
    return encoded;
}

void MessageProtocol::onSendMessage(const CommunicationMessage& message)
{
    // 在工作线程中执行编码
    QByteArray frameData = encodeMessage(message);
    
    qCDebug(messageProtocol) << "编码后帧大小:" << frameData.size() << "字节, 内容:" << frameData.toHex();
    
    if (frameData.isEmpty()) {
        qCWarning(messageProtocol) << "消息编码失败:" << message.messageId;
        emit protocolError(QString("消息编码失败: %1").arg(message.messageId));
        emit messageSendCompleted(message.messageId, message.payload, false);
        return;
    }
    
    // 发射信号，请求串口管理器发送数据
    emit sendDataRequested(frameData);
    
    // 注意：这里假设发送成功，因为 writeData 是同步的
    // 如果需要更精确的错误处理，可以将 writeData 改为返回信号
    emit messageSendCompleted(message.messageId, message.payload, true);
}

void MessageProtocol::onRawDataReceived(const QByteArray& data)
{
    if (data.isEmpty()) {
        return;
    }
    
    QList<CommunicationMessage> messages;  // 收集解析出的消息
    
    {
        QMutexLocker locker(&m_mutex);  // 锁的作用域
        
        // 简化版本：直接追加数据，与V1保持一致
        m_receiveBuffer.append(data);
        
        // 防止缓冲区无限增长
        if (m_receiveBuffer.size() > 8192) {
            qCWarning(messageProtocol) << "缓冲区过大，清空";
            m_receiveBuffer.clear();
            return;
        }

        // 解析帧并收集消息（在锁内）
        messages = extractFramesFromBufferInternal();
        
    } // ✅ 锁在这里释放
    
    // ✅ 在锁外发射所有信号，避免死锁
    for (const auto& message : messages) {
        // 1. 发射原始消息信号（保留兼容性）
        emit messageDecoded(message);
        
        // 2. 解析数据单元并按设备类型分类
        QList<ProtocolDataUnit> units = parseDataUnits(message.payload);
        
        if (!units.isEmpty()) {
            // 按设备类型分类
            QList<ProtocolDataUnit> motorUnits;
            QList<ProtocolDataUnit> cylinderUnits;
            
            for (const auto& unit : units) {
                // 根据 dataType 分类（使用 Codec 中定义的常量）
                if (unit.dataType == MotorCodec::DATATYPE_MOTOR_FEEDBACK) {
                    // 电机反馈数据 (0x01)
                    motorUnits.append(unit);
                } else if (unit.dataType == CylinderCodec::DATATYPE_CYLINDER_FEEDBACK) {
                    // 油缸反馈数据 (0x02)
                    cylinderUnits.append(unit);
                } else if (unit.dataType == TrajectoryCodec::DATATYPE_TRAJECTORY_FEEDBACK) {
                    // 轨迹执行反馈数据 (0x05)
                    // 解析状态码并发射信号
                    if (!unit.data.isEmpty()) {
                        quint8 status = static_cast<quint8>(unit.data[0]);
                        qCInfo(messageProtocol) << "收到轨迹执行反馈, status:" << Qt::hex << status;
                        emit trajectoryFeedbackReceived(status);
                    }
                }
            }
            
            // 3. 发射分类后的信号
            if (!motorUnits.isEmpty()) {
                emit motorDataUnitsDecoded(QString(), motorUnits);
            }
            if (!cylinderUnits.isEmpty()) {
                emit cylinderDataUnitsDecoded(QString(), cylinderUnits);
            }
        }
    }
}

void MessageProtocol::writeBufferAnalysisLog(const QString& eventType, int bufferSize, int extractedCount)
{
    if (!m_enableBufferAnalysis || !m_bufferAnalysisStream) return;

    *m_bufferAnalysisStream << (QDateTime::currentMSecsSinceEpoch() - m_bufferAnalysisBaseTime)
                            << "," << bufferSize << "," << eventType << "," << extractedCount << "\n";
    m_bufferAnalysisStream->flush();
}

QList<CommunicationMessage> MessageProtocol::extractFramesFromBufferInternal()
{
    QList<CommunicationMessage> messages;  // 收集解析出的消息

    while (m_receiveBuffer.size() >= ProtocolFrame::MIN_FRAME_SIZE) {
        
        // 查找帧头 55 AA（下位机发送的帧头：0x55 在前，0xAA 在后）
        int headerIndex = -1;
        for (int i = 0; i <= m_receiveBuffer.size() - 2; ++i) {
            if (static_cast<quint8>(m_receiveBuffer[i]) == 0x55 &&
                static_cast<quint8>(m_receiveBuffer[i + 1]) == 0xAA) {
                headerIndex = i;
                break;
            }
        }
        
        if (headerIndex < 0) {
            // 没有找到帧头，清空缓冲区（但保留最后一个字节，可能是0x55）
            int discardSize = m_receiveBuffer.size() > 1 ? m_receiveBuffer.size() - 1 : m_receiveBuffer.size();
            
            // 限频日志已移除，减少debug输出
            
            m_receiveBuffer.remove(0, discardSize);
            break;
        }
        
        if (headerIndex > 0) {
            // 丢弃帧头之前的数据
            m_receiveBuffer.remove(0, headerIndex);
        }
        
        // 检查是否有足够的数据来读取帧长度
        if (m_receiveBuffer.size() < 4) {
            break;
        }
        
        // 读取载荷长度（小端序：低字节在前）- 下位机使用小端序
        quint16 payloadLength = static_cast<quint8>(m_receiveBuffer[2]) |
                                (static_cast<quint8>(m_receiveBuffer[3]) << 8);
        
        // ✅ 检查载荷长度是否为0（异常情况）
        if (payloadLength == 0) {
            qCWarning(messageProtocol) << "载荷长度为0，丢弃此帧头";
            m_receiveBuffer.remove(0, 2);
            m_consecutiveErrors++;
            
            // ✅ 连续错误过多，清空缓冲区
            if (m_consecutiveErrors >= MAX_CONSECUTIVE_ERRORS) {
                qCWarning(messageProtocol) << "连续" << MAX_CONSECUTIVE_ERRORS << "次错误，清空缓冲区";
                m_receiveBuffer.clear();
                m_consecutiveErrors = 0;  // 重置计数
                break;
            }
            continue;
        }
        
        // 完整帧大小 = 2(帧头) + 2(长度) + 载荷长度 + 2(CRC)
        int frameSize = ProtocolFrame::MIN_FRAME_SIZE + payloadLength;
        
        // 检查帧长度是否合理
        if (frameSize > ProtocolFrame::MAX_FRAME_SIZE) {
            qCWarning(messageProtocol) << "帧长度异常:" << frameSize << "字节，丢弃帧头，继续搜索";
            m_receiveBuffer.remove(0, 2);  // 丢弃这个假的帧头
            m_consecutiveErrors++;
            
            // 连续错误过多，清空缓冲区
            if (m_consecutiveErrors >= MAX_CONSECUTIVE_ERRORS) {
                qCWarning(messageProtocol) << "连续" << MAX_CONSECUTIVE_ERRORS << "次错误，清空缓冲区";
                m_receiveBuffer.clear();
                m_consecutiveErrors = 0;  // 重置计数
                break;
            }
            continue;
        }
        
        // 检查是否接收到完整的帧
        if (m_receiveBuffer.size() < frameSize) {
            writeBufferAnalysisLog("Split", m_receiveBuffer.size(), 0);
            break;
        }

        // 粘包监控
        if (m_receiveBuffer.size() > frameSize) {
            writeBufferAnalysisLog("Stick", m_receiveBuffer.size(), 0);
        }

        
        // 提取一帧数据进行校验（不立即从缓冲区移除）
        QByteArray frameData = m_receiveBuffer.left(frameSize);
        
        // 反序列化帧（包含CRC校验）
        QDateTime now = QDateTime::currentDateTime();
        bool ok = false;
        ProtocolFrame frame = ProtocolFrame::deserialize(frameData, &ok);
        
        if (!ok) {
            // CRC校验失败，只移除帧头第一个字节，继续搜索
            m_receiveBuffer.remove(0, 1);
            
            // 限频日志：每5秒最多输出一次
            static QDateTime lastCrcErrorLog;
            if (!lastCrcErrorLog.isValid() || lastCrcErrorLog.msecsTo(now) > 5000) {
                qCWarning(messageProtocol) << "帧解析失败（CRC校验失败），丢弃1字节继续搜索";
                qCWarning(messageProtocol) << "原始帧数据(HEX):" << frameData.left(60).toHex(' ').toUpper()
                                          << (frameData.size() > 60 ? "..." : "");
                lastCrcErrorLog = now;
            }
            
            m_consecutiveErrors++;
            
            // 连续错误过多，清空缓冲区
            if (m_consecutiveErrors >= MAX_CONSECUTIVE_ERRORS) {
                qCWarning(messageProtocol) << "连续" << MAX_CONSECUTIVE_ERRORS << "次CRC错误，清空缓冲区";
                m_receiveBuffer.clear();
                m_consecutiveErrors = 0;
                break;
            }
            
            continue;  // 继续搜索下一个帧头
        }
        
        // CRC校验通过，移除已处理的完整帧
        m_receiveBuffer.remove(0, frameSize);

        writeBufferAnalysisLog("Extracted", m_receiveBuffer.size(), 1);

        // ✅ 成功解析一帧，重置连续错误计数
        m_consecutiveErrors = 0;
        
        // 创建通信消息
        CommunicationMessage message;
        message.messageId = QUuid::createUuid().toString();
        message.type = MessageType::Command;  // V1协议不区分类型，统一为Command
        message.payload = frame.payload;
        message.timestamp = QDateTime::currentDateTime();

        // 收集消息而不是立即发射信号
        messages.append(message);
    }
    
    return messages;  
}

void MessageProtocol::clearReceiveBuffer()
{
    QMutexLocker locker(&m_mutex);
    
    int discarded = m_receiveBuffer.size();
    m_receiveBuffer.clear();
    

}

// ============ CRC16 和数据单元处理 ============

quint16 MessageProtocol::calculateCrc16(const QByteArray& data)
{
    // Modbus CRC16 算法（多项式 0xA001)
    quint16 crc = 0xFFFF;
    
    for (int i = 0; i < data.size(); ++i) {
        crc ^= static_cast<quint8>(data[i]);
        
        for (int j = 0; j < 8; ++j) {
            bool lsb = (crc & 0x0001) != 0;
            crc >>= 1;
            if (lsb) {
                crc ^= 0xA001;
            }
        }
    }
    
    return crc;
}

QList<ProtocolDataUnit> MessageProtocol::parseDataUnits(const QByteArray& payload)
{
    QList<ProtocolDataUnit> units;
    
    int offset = 0;
    while (offset + 3 <= payload.size()) {
        // 读取数据单元头：data_type(1) | device_id(1) | data_size(1)
        quint8 dataType = static_cast<quint8>(payload[offset]);
        quint8 deviceId = static_cast<quint8>(payload[offset + 1]);
        quint8 dataSize = static_cast<quint8>(payload[offset + 2]);
        
        // 检查数据单元长度是否合理
        if (dataSize < 3) {
            qCWarning(messageProtocol) << "数据单元长度异常:" << dataSize 
                                      << "（必须 >= 3），停止解析";
            break;
        }
        
        if (offset + dataSize > payload.size()) {
            qCWarning(messageProtocol) << "数据单元超出载荷边界，停止解析";
            break;
        }
        
        // 提取数据内容（去掉3字节头）
        QByteArray data = payload.mid(offset + 3, dataSize - 3);
        
        // 创建数据单元
        ProtocolDataUnit unit(dataType, deviceId, data);
        units.append(unit);
        
        // 移动到下一个数据单元
        offset += dataSize;
    }
    
    return units;
}

QByteArray MessageProtocol::packDataUnits(const QList<ProtocolDataUnit>& units)
{
    QByteArray payload;
    
    for (const auto& unit : units) {
        // 计算数据单元总长度（3字节头 + 数据内容）
        quint8 dataSize = static_cast<quint8>(3 + unit.data.size());
        
        // 打包：data_type(1) | device_id(1) | data_size(1) | data
        payload.append(static_cast<char>(unit.dataType));
        payload.append(static_cast<char>(unit.deviceId));
        payload.append(static_cast<char>(dataSize));
        payload.append(unit.data);
        

    }
    
    return payload;
}

} // namespace RCS
