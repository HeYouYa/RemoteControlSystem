#include "CameraCodec.h"
#include <QString>

namespace RCS {

// CRC16查找表（CRC-CCITT）
const quint16 CameraCodec::CRC16_TABLE[256] = {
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

quint16 CameraCodec::calculateCRC16(const QByteArray& data)
{
    quint16 crc = 0;
    const char* ptr = data.constData();
    const size_t len = static_cast<size_t>(data.size());
    
    for (size_t i = 0; i < len; i++) {
        crc = (crc << 8) ^ CRC16_TABLE[((crc >> 8) ^ static_cast<quint8>(ptr[i]))];
    }
    
    return crc;
}

QByteArray CameraCodec::buildCommand(quint8 cmdId, const QByteArray& payload, 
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

bool CameraCodec::parsePacket(const QByteArray& packet, quint8& cmdIdOut, QByteArray& payloadOut)
{
    // 最小长度检查: STX(2) + CTRL(1) + LEN(2) + SEQ(2) + CMD(1) + CRC(2) = 10
    if (packet.size() < 10) {
        return false;
    }
    
    // 验证STX
    if (static_cast<quint8>(packet[0]) != 0x55 || 
        static_cast<quint8>(packet[1]) != 0x66) {
        return false;
    }
    
    // 验证CRC
    QByteArray withoutCrc = packet.left(packet.size() - 2);
    quint16 crcReceived = static_cast<quint8>(packet[packet.size() - 2]) | 
                         (static_cast<quint8>(packet[packet.size() - 1]) << 8);
    quint16 crcCalculated = calculateCRC16(withoutCrc);
    
    if (crcReceived != crcCalculated) {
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

QByteArray CameraCodec::buildGimbalTurnPayload(qint16 panSpeed, qint16 tiltSpeed)
{
    QByteArray payload;
    
    // Pan速度和Tilt速度各占1字节（qint8: -127到127）
    // 将qint16限制到qint8范围
    qint8 pan8 = static_cast<qint8>(qBound(-127, static_cast<int>(panSpeed), 127));
    qint8 tilt8 = static_cast<qint8>(qBound(-127, static_cast<int>(tiltSpeed), 127));
    
    payload.append(static_cast<char>(pan8));
    payload.append(static_cast<char>(tilt8));
    
    return payload;
}

QByteArray CameraCodec::buildZoomPayload(qint16 zoomSpeed)
{
    QByteArray payload;
    
    // Zoom速度占1字节（qint8: -127到127）
    // V1版本使用的是 -1/0/1，但这里支持更大范围
    qint8 zoom8 = static_cast<qint8>(qBound(-127, static_cast<int>(zoomSpeed), 127));
    
    payload.append(static_cast<char>(zoom8));
    
    return payload;
}

QByteArray CameraCodec::buildSystemParamsPayload(int motionMode)
{
    QByteArray payload;
    
    // 运动模式占1字节: 0=锁定, 1=跟随, 2=FPV
    // 限制在有效范围内
    quint8 mode = static_cast<quint8>(qBound(0, motionMode, 2));
    
    // func_type: 3=锁定模式, 4=跟随模式, 5=FPV模式
    quint8 funcType = 3 + mode;
    
    payload.append(static_cast<char>(funcType));
    
    return payload;
}

QByteArray CameraCodec::buildVideoOutputModePayload(int outputMode)
{
    QByteArray payload;
    
    // outputMode: 0=HDMI, 1=CVBS, 2=关闭（仅网口）
    // func_type: 6=HDMI输出, 7=CVBS输出, 8=全部关闭
    quint8 funcType;
    switch (outputMode) {
        case 0:  // HDMI
            funcType = 6;
            break;
        case 1:  // CVBS
            funcType = 7;
            break;
        case 2:  // 关闭HDMI/CVBS，仅网口输出
        default:
            funcType = 8;
            break;
    }
    
    payload.append(static_cast<char>(funcType));
    
    return payload;
}

QByteArray CameraCodec::buildEncodingParamsPayload(const QString& codec, 
                                                    const QString& resolution, 
                                                    int frameRate)
{
    QByteArray payload;
    
    // codec: h264=0, h265=1
    quint8 codecByte = 0;
    if (codec.toLower() == "h265" || codec.toLower() == "hevc") {
        codecByte = 1;
    }
    
    // resolution: 1920x1080=0, 1280x720=1
    quint8 resByte = 0;
    if (resolution == "1280x720" || resolution == "720p") {
        resByte = 1;
    }
    
    // frameRate: 限制在1-30范围内
    quint8 fpsByte = static_cast<quint8>(qBound(1, frameRate, 30));
    
    payload.append(static_cast<char>(codecByte));
    payload.append(static_cast<char>(resByte));
    payload.append(static_cast<char>(fpsByte));
    
    return payload;
}

QByteArray CameraCodec::buildRebootPayload(bool rebootCamera, bool rebootGimbal)
{
    QByteArray payload;
    
    // rebootType: 0x01=相机, 0x02=云台, 0x03=全部
    quint8 rebootType = 0;
    if (rebootCamera && rebootGimbal) {
        rebootType = 0x03;  // 全部重启
    } else if (rebootCamera) {
        rebootType = 0x01;  // 仅重启相机
    } else if (rebootGimbal) {
        rebootType = 0x02;  // 仅重启云台
    }
    
    payload.append(static_cast<char>(rebootType));
    
    return payload;
}

QByteArray CameraCodec::buildSetGimbalAttitudePayload(float pitchDeg, float yawDeg, float /*rollDeg*/)
{
    QByteArray payload;
    
    // A8Mini 物理角度 → 原始协议角度转换
    // 物理定义：pitch ∈ [-25, 90]，-25=向下，0=水平，90=向上
    // 协议格式：需发送取反值，即 raw_pitch = -physical_pitch
    float rawPitch = -pitchDeg;
    float rawYaw = yawDeg;  // yaw 不需要转换
    
    // Convert degrees to 0.1°/LSB units (int16, little-endian)
    // 协议格式: Yaw(int16) + Pitch(int16)  【注意：yaw在前，pitch在后】
    // 角度精度为1位小数，eg：指定yaw 60.5度，则yaw字段需设置为605
    qint16 yawRaw = static_cast<qint16>(qRound(rawYaw * 10.0f));
    qint16 pitchRaw = static_cast<qint16>(qRound(rawPitch * 10.0f));
    
    // Yaw (little-endian) - 协议要求yaw在前
    payload.append(static_cast<char>(yawRaw & 0xFF));
    payload.append(static_cast<char>((yawRaw >> 8) & 0xFF));
    
    // Pitch (little-endian) - 协议要求pitch在后
    payload.append(static_cast<char>(pitchRaw & 0xFF));
    payload.append(static_cast<char>((pitchRaw >> 8) & 0xFF));
    
    // 注意：0x0E发送只需要 yaw + pitch (4字节)，协议不要求发送roll
    
    return payload;
}

bool CameraCodec::parseGimbalAttitudeAck(const QByteArray& payload, 
                                          float& pitchOut, float& yawOut, float& rollOut)
{
    // 使用完整版本解析，然后只返回角度
    GimbalAttitudeData data;
    if (!parseGimbalAttitudeFull(payload, data)) {
        return false;
    }
    
    pitchOut = data.pitch;
    yawOut = data.yaw;
    rollOut = data.roll;
    
    return true;
}

bool CameraCodec::parseGimbalAttitudeFull(const QByteArray& payload, GimbalAttitudeData& dataOut)
{
    // 0x0D (GET_GIMBAL_ATTITUDE) ACK 返回格式（12字节）:
    //   int16_t yaw           - 偏航角度
    //   int16_t pitch         - 俯仰角度
    //   int16_t roll          - 横滚角度
    //   int16_t yaw_velocity  - 陀螺仪偏航角速度
    //   int16_t pitch_velocity- 陀螺仪俯仰角速度
    //   int16_t roll_velocity - 陀螺仪横滚角速度
    //
    // 0x0E (SET_GIMBAL_ATTITUDE) ACK 返回格式（6字节）:
    //   int16_t yaw           - 当前偏航角度
    //   int16_t pitch         - 当前俯仰角度
    //   int16_t roll          - 当前横滚角度
    //
    // 注：返回的角度和角速度除以10后为实际值，精度为1位小数
    
    // 最小6字节（只有角度）
    if (payload.size() < 6) {
        return false;
    }
    
    // Parse Yaw (little-endian, signed)
    qint16 yawRaw = static_cast<quint8>(payload[0]) | 
                    (static_cast<qint8>(payload[1]) << 8);
    
    // Parse Pitch (little-endian, signed)
    qint16 pitchRaw = static_cast<quint8>(payload[2]) | 
                      (static_cast<qint8>(payload[3]) << 8);
    
    // Parse Roll (little-endian, signed)
    qint16 rollRaw = static_cast<quint8>(payload[4]) | 
                     (static_cast<qint8>(payload[5]) << 8);
    
    // Convert from 0.1°/LSB to degrees (除以10)
    float rawPitch = pitchRaw / 10.0f;
    float rawYaw = yawRaw / 10.0f;
    float rawRoll = rollRaw / 10.0f;
    
    // A8Mini 原始协议角度 → 物理角度转换
    // 相机反馈范围：pitch ∈ [-155到-180] ∪ [180到90]
    // 物理角度范围：pitch ∈ [-25, 90]，-25=向下，0=水平，90=向上
    if (rawPitch >= 0.0f) {
        dataOut.pitch = 180.0f - rawPitch;
    } else {
        dataOut.pitch = -180.0f - rawPitch;
    }
    
    dataOut.yaw = rawYaw;    // yaw 不需要转换
    dataOut.roll = rawRoll;  // roll 不需要转换
    
    // 解析角速度（如果有12字节完整数据）
    if (payload.size() >= 12) {
        // Parse Yaw Velocity (little-endian, signed)
        qint16 yawVelRaw = static_cast<quint8>(payload[6]) | 
                           (static_cast<qint8>(payload[7]) << 8);
        
        // Parse Pitch Velocity (little-endian, signed)
        qint16 pitchVelRaw = static_cast<quint8>(payload[8]) | 
                              (static_cast<qint8>(payload[9]) << 8);
        
        // Parse Roll Velocity (little-endian, signed)
        qint16 rollVelRaw = static_cast<quint8>(payload[10]) | 
                             (static_cast<qint8>(payload[11]) << 8);
        
        // Convert from 0.1°/s/LSB to °/s (除以10)
        dataOut.yawVelocity = yawVelRaw / 10.0f;
        dataOut.pitchVelocity = pitchVelRaw / 10.0f;
        dataOut.rollVelocity = rollVelRaw / 10.0f;
        dataOut.hasVelocity = true;
    } else {
        dataOut.yawVelocity = 0.0f;
        dataOut.pitchVelocity = 0.0f;
        dataOut.rollVelocity = 0.0f;
        dataOut.hasVelocity = false;
    }
    
    return true;
}

QByteArray CameraCodec::buildDataStreamPayload(DataStreamType dataType, DataStreamFreq freq)
{
    QByteArray payload;
    
    // 0x25 命令载荷格式:
    // byte[0]: data_type (1=姿态, 2=激光测距, 3=磁编码, 4=电机电压)
    // byte[1]: data_freq (0=关闭, 1=2Hz, 2=4Hz, 3=5Hz, 4=10Hz, 5=20Hz, 6=50Hz, 7=100Hz)
    payload.append(static_cast<char>(static_cast<quint8>(dataType)));
    payload.append(static_cast<char>(static_cast<quint8>(freq)));
    
    return payload;
}

QByteArray CameraCodec::buildAttitudeStreamPayload(DataStreamFreq freq)
{
    return buildDataStreamPayload(DataStreamType::Attitude, freq);
}

} // namespace RCS
