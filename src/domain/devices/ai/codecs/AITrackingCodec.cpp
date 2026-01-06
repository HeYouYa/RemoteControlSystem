#include "AITrackingCodec.h"
#include <QDebug>

namespace RCS {

// CRC16查找表（CRC-CCITT，与CameraCodec相同）
const quint16 AITrackingCodec::CRC16_TABLE[256] = {
    0x0000, 0x1021, 0x2042, 0x3063, 0x4084, 0x50A5, 0x60C6, 0x70E7,
    0x8108, 0x9129, 0xA14A, 0xB16B, 0xC18C, 0xD1AD, 0xE1CE, 0xF1EF,
    0x1231, 0x0210, 0x3273, 0x2252, 0x52B5, 0x4294, 0x72F7, 0x62D6,
    0x9339, 0x8318, 0xB37B, 0xA35A, 0xD3BD, 0xC39C, 0xF3FF, 0xE3DE,
    0x2462, 0x3443, 0x0420, 0x1401, 0x64E6, 0x74C7, 0x44A4, 0x5485,
    0xA56A, 0xB54B, 0x8528, 0x9509, 0xE5EE, 0xF5CF, 0xC5AC, 0xD58D,
    0x3653, 0x2672, 0x1611, 0x0630, 0x76D7, 0x66F6, 0x5695, 0x46B4,
    0xB75B, 0xA77A, 0x9719, 0x8738, 0xF7DF, 0xE7FE, 0xD79D, 0xC7BC,
    0x48C4, 0x58E5, 0x6886, 0x78A7, 0x0840, 0x1861, 0x2802, 0x3823,
    0xC9CC, 0xD9ED, 0xE98E, 0xF9AF, 0x8948, 0x9969, 0xA90A, 0xB92B,
    0x5AF5, 0x4AD4, 0x7AB7, 0x6A96, 0x1A71, 0x0A50, 0x3A33, 0x2A12,
    0xDBFD, 0xCBDC, 0xFBBF, 0xEB9E, 0x9B79, 0x8B58, 0xBB3B, 0xAB1A,
    0x6CA6, 0x7C87, 0x4CE4, 0x5CC5, 0x2C22, 0x3C03, 0x0C60, 0x1C41,
    0xEDAE, 0xFD8F, 0xCDEC, 0xDDCD, 0xAD2A, 0xBD0B, 0x8D68, 0x9D49,
    0x7E97, 0x6EB6, 0x5ED5, 0x4EF4, 0x3E13, 0x2E32, 0x1E51, 0x0E70,
    0xFF9F, 0xEFBE, 0xDFDD, 0xCFFC, 0xBF1B, 0xAF3A, 0x9F59, 0x8F78,
    0x9188, 0x81A9, 0xB1CA, 0xA1EB, 0xD10C, 0xC12D, 0xF14E, 0xE16F,
    0x1080, 0x00A1, 0x30C2, 0x20E3, 0x5004, 0x4025, 0x7046, 0x6067,
    0x83B9, 0x9398, 0xA3FB, 0xB3DA, 0xC33D, 0xD31C, 0xE37F, 0xF35E,
    0x02B1, 0x1290, 0x22F3, 0x32D2, 0x4235, 0x5214, 0x6277, 0x7256,
    0xB5EA, 0xA5CB, 0x95A8, 0x8589, 0xF56E, 0xE54F, 0xD52C, 0xC50D,
    0x34E2, 0x24C3, 0x14A0, 0x0481, 0x7466, 0x6447, 0x5424, 0x4405,
    0xA7DB, 0xB7FA, 0x8799, 0x97B8, 0xE75F, 0xF77E, 0xC71D, 0xD73C,
    0x26D3, 0x36F2, 0x0691, 0x16B0, 0x6657, 0x7676, 0x4615, 0x5634,
    0xD94C, 0xC96D, 0xF90E, 0xE92F, 0x99C8, 0x89E9, 0xB98A, 0xA9AB,
    0x5844, 0x4865, 0x7806, 0x6827, 0x18C0, 0x08E1, 0x3882, 0x28A3,
    0xCB7D, 0xDB5C, 0xEB3F, 0xFB1E, 0x8BF9, 0x9BD8, 0xABBB, 0xBB9A,
    0x4A75, 0x5A54, 0x6A37, 0x7A16, 0x0AF1, 0x1AD0, 0x2AB3, 0x3A92,
    0xFD2E, 0xED0F, 0xDD6C, 0xCD4D, 0xBDAA, 0xAD8B, 0x9DE8, 0x8DC9,
    0x7C26, 0x6C07, 0x5C64, 0x4C45, 0x3CA2, 0x2C83, 0x1CE0, 0x0CC1,
    0xEF1F, 0xFF3E, 0xCF5D, 0xDF7C, 0xAF9B, 0xBFBA, 0x8FD9, 0x9FF8,
    0x6E17, 0x7E36, 0x4E55, 0x5E74, 0x2E93, 0x3EB2, 0x0ED1, 0x1EF0
};

quint16 AITrackingCodec::calculateCRC16(const QByteArray& data)
{
    quint16 crc = 0;
    const char* ptr = data.constData();
    const size_t len = static_cast<size_t>(data.size());
    
    for (size_t i = 0; i < len; i++) {
        crc = (crc << 8) ^ CRC16_TABLE[((crc >> 8) ^ static_cast<quint8>(ptr[i]))];
    }
    
    return crc;
}

QByteArray AITrackingCodec::buildCommand(quint8 cmdId, const QByteArray& payload, 
                                         quint16 seq, quint8 ctrl)
{
    QByteArray packet;
    
    // STX (0x6655, 小端序发送: 0x55, 0x66)
    packet.append(static_cast<char>(0x55));
    packet.append(static_cast<char>(0x66));
    
    // CTRL
    packet.append(static_cast<char>(ctrl));
    
    // LEN (payload长度, 小端序)
    quint16 len = static_cast<quint16>(payload.size());
    packet.append(static_cast<char>(len & 0xFF));
    packet.append(static_cast<char>((len >> 8) & 0xFF));
    
    // SEQ (序列号, 小端序)
    packet.append(static_cast<char>(seq & 0xFF));
    packet.append(static_cast<char>((seq >> 8) & 0xFF));
    
    // CMD
    packet.append(static_cast<char>(cmdId));
    
    // DATA
    if (!payload.isEmpty()) {
        packet.append(payload);
    }
    
    // CRC16 (小端序, 覆盖从STX到DATA的所有字节)
    quint16 crc = calculateCRC16(packet);
    packet.append(static_cast<char>(crc & 0xFF));
    packet.append(static_cast<char>((crc >> 8) & 0xFF));
    
    return packet;
}

QByteArray AITrackingCodec::buildSetTrackingTargetCommand(const QRectF& bbox, bool enable, quint16 seq)
{
    QByteArray payload;
    
    // 协议格式: track_action(1B) | touch_lx(2B) | touch_ly(2B) | touch_rx(2B) | touch_ry(2B)
    // 左上角和右下角坐标
    quint16 touch_lx = static_cast<quint16>(bbox.x());
    quint16 touch_ly = static_cast<quint16>(bbox.y());
    quint16 touch_rx = static_cast<quint16>(bbox.x() + bbox.width());
    quint16 touch_ry = static_cast<quint16>(bbox.y() + bbox.height());
    
    // track_action (1B): 1=追踪目标, 0=取消追踪
    payload.append(static_cast<char>(enable ? 0x01 : 0x00));
    
    // touch_lx (2B, 小端序) - 左上角x
    payload.append(static_cast<char>(touch_lx & 0xFF));
    payload.append(static_cast<char>((touch_lx >> 8) & 0xFF));
    
    // touch_ly (2B, 小端序) - 左上角y
    payload.append(static_cast<char>(touch_ly & 0xFF));
    payload.append(static_cast<char>((touch_ly >> 8) & 0xFF));
    
    // touch_rx (2B, 小端序) - 右下角x
    payload.append(static_cast<char>(touch_rx & 0xFF));
    payload.append(static_cast<char>((touch_rx >> 8) & 0xFF));
    
    // touch_ry (2B, 小端序) - 右下角y
    payload.append(static_cast<char>(touch_ry & 0xFF));
    payload.append(static_cast<char>((touch_ry >> 8) & 0xFF));
    
    return buildCommand(CMD_AI_SET_TRACKING_TARGET, payload, seq);
}

QByteArray AITrackingCodec::buildSetAIModeCommand(bool enable, quint16 seq)
{
    QByteArray payload;
    
    // AI_mode (1B, 0:关闭 1:开启)
    payload.append(static_cast<char>(enable ? 0x01 : 0x00));
    
    return buildCommand(CMD_AI_SET_AI_MODE, payload, seq);
}

QByteArray AITrackingCodec::buildGetAIModeCommand(quint16 seq)
{
    // 无payload
    return buildCommand(CMD_AI_GET_AI_MODE, QByteArray(), seq);
}

QByteArray AITrackingCodec::buildGetTrackingStateCommand(quint16 seq)
{
    // 无payload
    return buildCommand(CMD_AI_GET_TRACKING_STATE, QByteArray(), seq);
}

QByteArray AITrackingCodec::buildGetStreamStatusCommand(quint16 seq)
{
    // 无payload
    return buildCommand(CMD_AI_GET_STREAM_STATUS, QByteArray(), seq);
}

QByteArray AITrackingCodec::buildSetCoordStreamCommand(bool enable, quint16 seq)
{
    QByteArray payload;
    
    // enable (1B)
    payload.append(static_cast<char>(enable ? 0x01 : 0x00));
    
    return buildCommand(CMD_AI_SET_STREAM_STATUS, payload, seq);
}

bool AITrackingCodec::parsePacket(const QByteArray& packet, quint8& cmdIdOut, QByteArray& payloadOut)
{
    // 最小长度检查: STX(2) + CTRL(1) + LEN(2) + SEQ(2) + CMD(1) + CRC(2) = 10
    if (packet.size() < 10) {
        qDebug() << "[AITrackingCodec] 数据包太短:" << packet.size() << "字节";
        return false;
    }
    
    // 验证STX
    if (static_cast<quint8>(packet[0]) != 0x55 || 
        static_cast<quint8>(packet[1]) != 0x66) {
        qDebug() << "[AITrackingCodec] STX验证失败: 0x" << QString::number(static_cast<quint8>(packet[0]), 16)
                 << QString::number(static_cast<quint8>(packet[1]), 16);
        return false;
    }
    
    // 验证CRC
    QByteArray withoutCrc = packet.left(packet.size() - 2);
    quint16 crcReceived = static_cast<quint8>(packet[packet.size() - 2]) | 
                         (static_cast<quint8>(packet[packet.size() - 1]) << 8);
    quint16 crcCalculated = calculateCRC16(withoutCrc);
    
    if (crcReceived != crcCalculated) {
        qDebug() << "[AITrackingCodec] CRC校验失败: 收到=0x" << QString::number(crcReceived, 16)
                 << "计算=0x" << QString::number(crcCalculated, 16)
                 << "原始数据:" << packet.toHex(' ');
        return false;
    }
    
    // 读取LEN (小端序)
    quint16 len = static_cast<quint8>(packet[3]) | 
                 (static_cast<quint8>(packet[4]) << 8);
    
    // 数据区起点: STX(2) + CTRL(1) + LEN(2) + SEQ(2) + CMD(1) = 8
    int dataStart = 8;
    
    // 长度验证: dataStart + len + CRC(2) 应该等于 packet.size()
    if (dataStart + len + 2 != packet.size()) {
        return false;
    }
    
    // 读取CMD ID (位置: STX(2) + CTRL(1) + LEN(2) + SEQ(2) = 7)
    cmdIdOut = static_cast<quint8>(packet[7]);
    
    // 提取payload
    payloadOut = packet.mid(dataStart, len);
    
    return true;
}

bool AITrackingCodec::parseTrackingCoordStream(const QByteArray& payload, AITrackingTargetInfo& targetOut)
{
    // 坐标流数据格式: pos_x(2B) | pos_y(2B) | width(2B) | height(2B) | target_id(1B) | track_status(1B)
    // 总长度: 10字节
    if (payload.size() < 10) {
        return false;
    }
    
    // pos_x (2B, 小端序)
    targetOut.pos_x = static_cast<quint8>(payload[0]) | 
                     (static_cast<quint8>(payload[1]) << 8);
    
    // pos_y (2B, 小端序)
    targetOut.pos_y = static_cast<quint8>(payload[2]) | 
                     (static_cast<quint8>(payload[3]) << 8);
    
    // width (2B, 小端序)
    targetOut.pos_width = static_cast<quint8>(payload[4]) | 
                         (static_cast<quint8>(payload[5]) << 8);
    
    // height (2B, 小端序)
    targetOut.pos_height = static_cast<quint8>(payload[6]) | 
                          (static_cast<quint8>(payload[7]) << 8);
    
    // target_id (1B) - 映射到AITargetType
    quint8 targetId = static_cast<quint8>(payload[8]);
    targetOut.targetType = static_cast<AITargetType>(targetId);
    
    // track_status (1B) - 映射到AITrackStatusCode
    quint8 trackStatus = static_cast<quint8>(payload[9]);
    targetOut.trackStatus = static_cast<AITrackStatusCode>(trackStatus);
    
    return true;
}

bool AITrackingCodec::parseGetAIModeResponse(const QByteArray& payload, quint8& statusOut)
{
    // 最少1个字节：AI_mode(1B)
    if (payload.size() < 1) {
        return false;
    }
    
    statusOut = static_cast<quint8>(payload[0]);
    return true;
}

bool AITrackingCodec::parseGetTrackingStateResponse(const QByteArray& payload, quint8& statusOut)
{
    // 最少1个字节：status(1B, 0:无目标 1:正在跟踪)
    if (payload.size() < 1) {
        return false;
    }
    
    statusOut = static_cast<quint8>(payload[0]);
    return true;
}

bool AITrackingCodec::parseGetStreamStatusResponse(const QByteArray& payload, quint8& statusOut)
{
    // 最少1个字节：status(1B)
    // 0: 关闭
    // 1: 正在输出坐标信息流
    // 2: AI 识别没有打开
    // 3: AI 追踪目标没有打开
    if (payload.size() < 1) {
        return false;
    }
    
    statusOut = static_cast<quint8>(payload[0]);
    return true;
}

QByteArray AITrackingCodec::buildCoordStreamPayload(const AITrackingTargetInfo& target)
{
    QByteArray payload;
    
    // pos_x (2B, 小端序)
    payload.append(static_cast<char>(target.pos_x & 0xFF));
    payload.append(static_cast<char>((target.pos_x >> 8) & 0xFF));
    
    // pos_y (2B, 小端序)
    payload.append(static_cast<char>(target.pos_y & 0xFF));
    payload.append(static_cast<char>((target.pos_y >> 8) & 0xFF));
    
    // width (2B, 小端序)
    payload.append(static_cast<char>(target.pos_width & 0xFF));
    payload.append(static_cast<char>((target.pos_width >> 8) & 0xFF));
    
    // height (2B, 小端序)
    payload.append(static_cast<char>(target.pos_height & 0xFF));
    payload.append(static_cast<char>((target.pos_height >> 8) & 0xFF));
    
    // target_id (1B)
    payload.append(static_cast<char>(static_cast<quint8>(target.targetType)));
    
    // track_status (1B)
    payload.append(static_cast<char>(static_cast<quint8>(target.trackStatus)));
    
    return payload;
}

} // namespace RCS
