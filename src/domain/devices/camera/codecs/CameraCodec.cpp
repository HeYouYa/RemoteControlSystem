#include "CameraCodec.h"
#include <QDebug>

namespace RCS {

QByteArray CameraCodec::buildCommand(quint8 cmdId, const QByteArray& payload, quint16 seq, quint8 ctrl)
{
    QByteArray pkt;
    
    // STX (0x6655, 小端发送顺序：0x55, 0x66)
    pkt.append(char(STX_FIRST));
    pkt.append(char(STX_SECOND));
    
    // CTRL
    pkt.append(char(ctrl));
    
    // LEN (payload 长度, Little Endian)
    quint16 len = static_cast<quint16>(payload.size());
    pkt.append(char(len & 0xFF));
    pkt.append(char((len >> 8) & 0xFF));
    
    // SEQ (序列号, Little Endian)
    pkt.append(char(seq & 0xFF));
    pkt.append(char((seq >> 8) & 0xFF));
    
    // CMD (命令ID)
    pkt.append(char(cmdId));
    
    // DATA (载荷数据)
    if (!payload.isEmpty()) {
        pkt.append(payload);
    }
    
    // CRC16 (Little Endian)，覆盖从 STX 到 DATA 的所有字节
    quint16 crc = calculateCRC16(pkt);
    pkt.append(char(crc & 0xFF));
    pkt.append(char((crc >> 8) & 0xFF));
    
    return pkt;
}

bool CameraCodec::parsePacket(const QByteArray& packet, quint8& cmdIdOut, QByteArray& payloadOut)
{
    // 最小长度：STX(2)+CTRL(1)+LEN(2)+SEQ(2)+CMD(1)+CRC(2) = 10
    if (packet.size() < MIN_PACKET_SIZE) {
        qWarning() << "[CameraCodec] 数据包太短:" << packet.size() << "字节，最小需要" << MIN_PACKET_SIZE;
        return false;
    }
    
    // 验证帧头
    if (static_cast<quint8>(packet[0]) != STX_FIRST || 
        static_cast<quint8>(packet[1]) != STX_SECOND) {
        qWarning() << "[CameraCodec] 帧头错误:" 
                   << QString::number(static_cast<quint8>(packet[0]), 16)
                   << QString::number(static_cast<quint8>(packet[1]), 16);
        return false;
    }
    
    // 验证 CRC
    QByteArray withoutCrc = packet.left(packet.size() - 2);
    quint16 crcRecv = static_cast<quint8>(packet[packet.size()-2]) | 
                     (static_cast<quint8>(packet[packet.size()-1]) << 8);
    quint16 crcCalc = calculateCRC16(withoutCrc);
    
    if (crcRecv != crcCalc) {
        qWarning() << "[CameraCodec] CRC校验失败，接收:" 
                   << QString("0x%1").arg(crcRecv, 4, 16, QChar('0'))
                   << "计算:" 
                   << QString("0x%1").arg(crcCalc, 4, 16, QChar('0'));
        return false;
    }
    
    // 读取 LEN（Little Endian）
    quint16 len = static_cast<quint8>(packet[3]) | 
                 (static_cast<quint8>(packet[4]) << 8);
    
    // 数据区起点：STX(2) + CTRL(1) + LEN(2) + SEQ(2) + CMD(1) = 8
    int dataStart = 8;
    
    // 验证数据长度
    if (dataStart + len + 2 != packet.size()) {
        qWarning() << "[CameraCodec] 数据长度不匹配，声明:" << len 
                   << "实际:" << (packet.size() - dataStart - 2);
        return false;
    }
    
    // 提取 CMD ID
    cmdIdOut = static_cast<quint8>(packet[7]);
    
    // 提取载荷数据
    if (len > 0) {
        payloadOut = packet.mid(dataStart, len);
    } else {
        payloadOut.clear();
    }
    
    return true;
}

quint16 CameraCodec::calculateCRC16(const QByteArray& data)
{
    // CRC16-CCITT 算法（多项式0x1021，初始值0x0000）
    // 这是V1相机协议使用的CRC算法
    quint16 crc = 0x0000;
    
    for (int i = 0; i < data.size(); i++) {
        quint8 byte = static_cast<quint8>(data[i]);
        crc ^= (static_cast<quint16>(byte) << 8);
        
        for (int j = 0; j < 8; j++) {
            if (crc & 0x8000) {
                crc = (crc << 1) ^ 0x1021;
            } else {
                crc <<= 1;
            }
        }
    }
    
    return crc & 0xFFFF;
}

// ==================== 常用命令构造 ====================

QByteArray CameraCodec::buildTakePhotoCommand(quint16 seq)
{
    return buildCommand(static_cast<quint8>(CameraCmdId::TakePhoto), QByteArray(), seq);
}

QByteArray CameraCodec::buildStartRecordingCommand(quint16 seq)
{
    return buildCommand(static_cast<quint8>(CameraCmdId::StartRecording), QByteArray(), seq);
}

QByteArray CameraCodec::buildStopRecordingCommand(quint16 seq)
{
    return buildCommand(static_cast<quint8>(CameraCmdId::StopRecording), QByteArray(), seq);
}

QByteArray CameraCodec::buildStartStreamCommand(quint16 seq)
{
    return buildCommand(static_cast<quint8>(CameraCmdId::StartStream), QByteArray(), seq);
}

QByteArray CameraCodec::buildStopStreamCommand(quint16 seq)
{
    return buildCommand(static_cast<quint8>(CameraCmdId::StopStream), QByteArray(), seq);
}

QByteArray CameraCodec::buildGetStatusCommand(quint16 seq)
{
    return buildCommand(static_cast<quint8>(CameraCmdId::GetStatus), QByteArray(), seq);
}

QByteArray CameraCodec::buildResetCommand(quint16 seq)
{
    return buildCommand(static_cast<quint8>(CameraCmdId::Reset), QByteArray(), seq);
}

} // namespace RCS




