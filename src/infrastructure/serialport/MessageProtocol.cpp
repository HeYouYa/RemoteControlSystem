#include "MessageProtocol.h"
#include <QLoggingCategory>
#include <QUuid>
#include <QDataStream>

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
    
    // 帧头 55 AA（0x55在前，0xAA在后）
    result.append(static_cast<char>(FRAME_HEADER_FIRST));
    result.append(static_cast<char>(FRAME_HEADER_SECOND));
    
    // 数据长度（小端序：低字节在前，高字节在后）
    result.append(static_cast<char>(dataLength & 0xFF));
    result.append(static_cast<char>((dataLength >> 8) & 0xFF));
    
    // 载荷数据
    result.append(payload);
    
    // CRC16（小端序：低字节在前，高字节在后）
    quint16 crcValue = calculateCrc16();
    result.append(static_cast<char>(crcValue & 0xFF));
    result.append(static_cast<char>((crcValue >> 8) & 0xFF));
    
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
    
    // 检查帧头（0x55 0xAA）
    if (static_cast<quint8>(bytes[0]) != FRAME_HEADER_FIRST ||
        static_cast<quint8>(bytes[1]) != FRAME_HEADER_SECOND) {
        if (ok) *ok = false;
        return frame;
    }
    
    // 读取数据长度（小端序：低字节在前）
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
    
    // 读取CRC16（小端序：低字节在前）
    frame.crc16 = static_cast<quint8>(bytes[4 + frame.dataLength]) | 
                  (static_cast<quint8>(bytes[4 + frame.dataLength + 1]) << 8);
    
    // 验证帧
    if (!frame.isValid()) {
        if (ok) *ok = false;
        return frame;
    }
    
    if (ok) *ok = true;
    return frame;
}

quint16 ProtocolFrame::calculateCrc16() const
{
    // 构建CRC计算数据：55 AA + LEN(LE) + PAYLOAD
    QByteArray crcData;
    crcData.reserve(4 + payload.size());
    
    crcData.append(static_cast<char>(FRAME_HEADER_FIRST));
    crcData.append(static_cast<char>(FRAME_HEADER_SECOND));
    crcData.append(static_cast<char>(dataLength & 0xFF));         // 小端序：低字节在前
    crcData.append(static_cast<char>((dataLength >> 8) & 0xFF));  // 小端序：高字节在后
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
    m_stats.lastActivity = QDateTime::currentDateTime();
}

MessageProtocol::~MessageProtocol()
{
    qCDebug(messageProtocol) << "销毁消息协议处理器";
}

QByteArray MessageProtocol::encodeMessage(const CommunicationMessage& message)
{
    // 创建协议帧（直接使用payload作为载荷）
    ProtocolFrame frame(message.payload);
    
    // 序列化
    QByteArray encoded = frame.serialize();
    
    // 更新统计
    QMutexLocker locker(&m_mutex);
    m_stats.framesEncoded++;
    m_stats.bytesProcessed += encoded.size();
    m_stats.lastActivity = QDateTime::currentDateTime();
    
    qCDebug(messageProtocol) << "消息已编码:" 
                            << "载荷长度=" << message.payload.size()
                            << "帧长度=" << encoded.size()
                            << "CRC16=" << QString::number(frame.crc16, 16).toUpper();
    
    return encoded;
}

void MessageProtocol::processRawData(const QByteArray& data)
{
    if (data.isEmpty()) {
        return;
    }
    
    QMutexLocker locker(&m_mutex);
    
    // 将数据添加到接收缓冲区
    m_receiveBuffer.append(data);
    m_stats.bytesProcessed += data.size();
    m_stats.lastActivity = QDateTime::currentDateTime();
    
    qCDebug(messageProtocol) << "接收原始数据:" << data.size() << "字节"
                            << "缓冲区总大小:" << m_receiveBuffer.size()
                            << "HEX:" << data.toHex(' ').toUpper();
    
    // 尝试从缓冲区解析完整的帧
    extractFramesFromBuffer();
}

void MessageProtocol::extractFramesFromBuffer()
{
    while (m_receiveBuffer.size() >= ProtocolFrame::MIN_FRAME_SIZE) {
        // 查找帧头 55 AA（0x55 在前，0xAA 在后）
        int headerIndex = -1;
        for (int i = 0; i <= m_receiveBuffer.size() - 2; ++i) {
            if (static_cast<quint8>(m_receiveBuffer[i]) == ProtocolFrame::FRAME_HEADER_FIRST &&
                static_cast<quint8>(m_receiveBuffer[i + 1]) == ProtocolFrame::FRAME_HEADER_SECOND) {
                headerIndex = i;
                break;
            }
        }
        
        if (headerIndex < 0) {
            // 没有找到帧头，清空缓冲区
            qCWarning(messageProtocol) << "未找到帧头 55 AA，丢弃" << m_receiveBuffer.size() << "字节";
            m_receiveBuffer.clear();
            break;
        }
        
        if (headerIndex > 0) {
            // 丢弃帧头之前的数据
            qCWarning(messageProtocol) << "丢弃帧头前的" << headerIndex << "字节";
            m_receiveBuffer.remove(0, headerIndex);
        }
        
        // 检查是否有足够的数据来读取帧长度
        if (m_receiveBuffer.size() < 4) {
            break;
        }
        
        // 读取载荷长度（小端序：低字节在前）
        quint16 payloadLength = static_cast<quint8>(m_receiveBuffer[2]) | 
                                (static_cast<quint8>(m_receiveBuffer[3]) << 8);
        
        // 完整帧大小 = 2(帧头) + 2(长度) + 载荷长度 + 2(CRC)
        int frameSize = ProtocolFrame::MIN_FRAME_SIZE + payloadLength;
        
        // 检查帧长度是否合理
        if (frameSize > ProtocolFrame::MAX_FRAME_SIZE) {
            qCWarning(messageProtocol) << "帧长度异常:" << frameSize << "字节，丢弃帧头，继续搜索";
            m_receiveBuffer.remove(0, 2);  // 丢弃这个假的帧头
            m_stats.protocolErrors++;
            continue;
        }
        
        // 检查是否接收到完整的帧
        if (m_receiveBuffer.size() < frameSize) {
            qCDebug(messageProtocol) << "帧未完整接收，需要" << frameSize 
                                    << "字节，当前" << m_receiveBuffer.size() << "字节";
            break;
        }
        
        // 提取一帧数据
        QByteArray frameData = m_receiveBuffer.left(frameSize);
        m_receiveBuffer.remove(0, frameSize);
        
        // 反序列化帧
        bool ok = false;
        ProtocolFrame frame = ProtocolFrame::deserialize(frameData, &ok);
        
        if (!ok) {
            qCWarning(messageProtocol) << "帧解析失败（CRC校验失败），丢弃" << frameSize << "字节";
            qCWarning(messageProtocol) << "原始帧数据(HEX):" << frameData.toHex(' ').toUpper();
            m_stats.checksumErrors++;
            m_stats.protocolErrors++;
            emit protocolError("帧CRC校验失败");
            continue;
        }
        
        // 创建通信消息
        CommunicationMessage message;
        message.messageId = QUuid::createUuid().toString();
        message.type = MessageType::Command;  // V1协议不区分类型，统一为Command
        message.payload = frame.payload;
        message.timestamp = QDateTime::currentDateTime();
        
        m_stats.framesDecoded++;
        
        qCDebug(messageProtocol) << "消息已解码:" 
                                << "载荷长度=" << frame.payload.size()
                                << "CRC16=" << QString::number(frame.crc16, 16).toUpper();
        
        // 发射信号
        emit messageDecoded(message);
    }
}

void MessageProtocol::resetStatistics()
{
    QMutexLocker locker(&m_mutex);
    
    m_stats.framesEncoded = 0;
    m_stats.framesDecoded = 0;
    m_stats.bytesProcessed = 0;
    m_stats.protocolErrors = 0;
    m_stats.checksumErrors = 0;
    m_stats.lastActivity = QDateTime::currentDateTime();
    
    qCDebug(messageProtocol) << "统计信息已重置";
}

void MessageProtocol::clearReceiveBuffer()
{
    QMutexLocker locker(&m_mutex);
    
    int discarded = m_receiveBuffer.size();
    m_receiveBuffer.clear();
    
    if (discarded > 0) {
        qCDebug(messageProtocol) << "接收缓冲区已清理，丢弃" << discarded << "字节";
    }
}

QVariantMap MessageProtocol::getStatistics() const
{
    QMutexLocker locker(&m_mutex);
    
    QVariantMap stats;
    stats["framesEncoded"] = m_stats.framesEncoded;
    stats["framesDecoded"] = m_stats.framesDecoded;
    stats["bytesProcessed"] = m_stats.bytesProcessed;
    stats["protocolErrors"] = m_stats.protocolErrors;
    stats["checksumErrors"] = m_stats.checksumErrors;
    stats["bufferSize"] = m_receiveBuffer.size();
    stats["lastActivity"] = m_stats.lastActivity;
    
    return stats;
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
        
        qCDebug(messageProtocol) << "解析数据单元:" 
                                << "类型=" << dataType 
                                << "设备ID=" << deviceId 
                                << "数据长度=" << data.size();
        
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
        
        qCDebug(messageProtocol) << "打包数据单元:" 
                                << "类型=" << unit.dataType 
                                << "设备ID=" << unit.deviceId 
                                << "数据长度=" << unit.data.size()
                                << "单元总长=" << dataSize;
    }
    
    return payload;
}

} // namespace RCS
