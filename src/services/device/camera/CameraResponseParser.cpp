#include "CameraResponseParser.h"
#include "../../../domain/devices/camera/codecs/CameraCodec.h"

namespace RCS {

// ==================== 粘包解析 ====================

QVector<ParsedPacket> CameraResponseParser::parsePacketStream(const QByteArray& data)
{
    QVector<ParsedPacket> packets;
    
    int offset = 0;
    while (offset < data.size()) {
        // 查找下一个STX (0x55 0x66)
        int stxPos = -1;
        for (int i = offset; i < data.size() - 1; ++i) {
            if (static_cast<quint8>(data[i]) == 0x55 && 
                static_cast<quint8>(data[i + 1]) == 0x66) {
                stxPos = i;
                break;
            }
        }
        
        if (stxPos < 0) {
            break;
        }
        
        // 从STX位置开始解析
        QByteArray remaining = data.mid(stxPos);
        
        // 检查是否有足够的数据来读取长度字段
        if (remaining.size() < 10) {
            break;
        }
        
        // 读取LEN字段 (位置3-4, 小端序)
        quint16 payloadLen = static_cast<quint8>(remaining[3]) | 
                            (static_cast<quint8>(remaining[4]) << 8);
        
        // 计算完整包长度: 头部(8) + payload + CRC(2)
        int packetLen = 8 + payloadLen + 2;
        
        if (remaining.size() < packetLen) {
            break;
        }
        
        // 提取单个数据包
        QByteArray packet = remaining.left(packetLen);
        
        // 解析这个数据包
        ParsedPacket parsed;
        if (CameraCodec::parsePacket(packet, parsed.cmdId, parsed.payload)) {
            parsed.valid = true;
            packets.append(parsed);
        }
        
        // 移动到下一个包
        offset = stxPos + packetLen;
    }
    
    return packets;
}

// ==================== 响应数据解析 ====================

CameraResponseData CameraResponseParser::parse(quint8 cmdId, const QByteArray& payload)
{
    CameraResponseData result;
    result.cmdId = cmdId;
    
    switch (cmdId) {
        case CameraCodec::CMD_GET_FIRMWARE_VERSION:
            result.valid = parseFirmwareVersion(payload, 
                result.cameraFirmwareVer, result.gimbalFirmwareVer);
            break;
            
        case CameraCodec::CMD_GET_HARDWARE_ID:
            result.valid = parseHardwareId(payload, result.hardwareId);
            break;
            
        case CameraCodec::CMD_GET_SYSTEM_INFO:
            result.valid = parseSystemInfo(payload, 
                result.motionMode, result.mountingDirection);
            break;
            
        case CameraCodec::CMD_GET_ENCODING_PARAMS:
            result.valid = parseEncodingParams(payload, result.videoFrameRate);
            break;
            
        case CameraCodec::CMD_GET_ZOOM_MAX:
            result.valid = parseZoomMax(payload, result.zoomMax);
            break;
            
        case CameraCodec::CMD_GET_ZOOM:
            result.valid = parseCurrentZoom(payload, result.currentZoom);
            break;
            
        case CameraCodec::CMD_GET_GIMBAL_ATTITUDE:
        case CameraCodec::CMD_SET_GIMBAL_ATTITUDE: {
            // ⭐ 使用完整解析（含角速度）
            CameraCodec::GimbalAttitudeData attitudeData;
            if (CameraCodec::parseGimbalAttitudeFull(payload, attitudeData)) {
                result.pitch = attitudeData.pitch;
                result.yaw = attitudeData.yaw;
                result.roll = attitudeData.roll;
                result.hasAttitude = true;
                
                // 如果有角速度数据
                if (attitudeData.hasVelocity) {
                    result.pitchVelocity = attitudeData.pitchVelocity;
                    result.yawVelocity = attitudeData.yawVelocity;
                    result.rollVelocity = attitudeData.rollVelocity;
                    result.hasVelocity = true;
                }
                result.valid = true;
            } else {
                // 回退到旧方法
                result.valid = parseGimbalAttitude(payload, 
                    result.pitch, result.yaw, result.roll);
                result.hasAttitude = result.valid;
            }
            break;
        }
            
        case CameraCodec::CMD_SET_DATA_STREAM:
            // 0x25 ACK: 1字节 data_type
            if (payload.size() >= 1) {
                result.dataStreamType = static_cast<quint8>(payload[0]);
                result.valid = true;
            }
            break;
            
        default:
            result.valid = false;
            break;
    }
    
    return result;
}

bool CameraResponseParser::parseFirmwareVersion(const QByteArray& payload,
                                                QString& cameraVer, QString& gimbalVer)
{
    if (payload.size() < 8) {
        return false;
    }
    
    // 相机固件版本: byte[0-2] = patch.minor.major
    cameraVer = QString("v%1.%2.%3")
        .arg(static_cast<quint8>(payload[2]))
        .arg(static_cast<quint8>(payload[1]))
        .arg(static_cast<quint8>(payload[0]));
    
    // 云台固件版本: byte[4-6] = patch.minor.major
    gimbalVer = QString("v%1.%2.%3")
        .arg(static_cast<quint8>(payload[6]))
        .arg(static_cast<quint8>(payload[5]))
        .arg(static_cast<quint8>(payload[4]));
    
    return true;
}

bool CameraResponseParser::parseHardwareId(const QByteArray& payload, QString& hardwareId)
{
    if (payload.size() < 10) {
        return false;
    }
    
    QString rawId = QString::fromLatin1(payload.constData(), 10);
    QString productCode = rawId.left(2);
    QString deviceType = getDeviceTypeName(productCode);
    
    hardwareId = deviceType + rawId;
    return true;
}

bool CameraResponseParser::parseSystemInfo(const QByteArray& payload,
                                          int& motionMode, QString& mountingDirection)
{
    if (payload.size() < 6) {
        return false;
    }
    
    motionMode = static_cast<quint8>(payload[4]);
    quint8 mountingDir = static_cast<quint8>(payload[5]);
    
    switch (mountingDir) {
        case 0x01: mountingDirection = "正常"; break;
        case 0x02: mountingDirection = "倒立"; break;
        default: mountingDirection = "未知"; break;
    }
    
    return true;
}

bool CameraResponseParser::parseEncodingParams(const QByteArray& payload, int& frameRate)
{
    if (payload.size() < 9) {
        return false;
    }
    
    frameRate = static_cast<quint8>(payload[8]);
    return true;
}

bool CameraResponseParser::parseZoomMax(const QByteArray& payload, float& zoomMax)
{
    if (payload.size() < 2) {
        return false;
    }
    
    quint8 zoomMaxInt = static_cast<quint8>(payload[0]);
    quint8 zoomMaxFloat = static_cast<quint8>(payload[1]);
    zoomMax = zoomMaxInt + zoomMaxFloat / 10.0f;
    
    return true;
}

bool CameraResponseParser::parseCurrentZoom(const QByteArray& payload, float& currentZoom)
{
    if (payload.size() < 2) {
        return false;
    }
    
    quint8 zoomCurInt = static_cast<quint8>(payload[0]);
    quint8 zoomCurFloat = static_cast<quint8>(payload[1]);
    
    // 修正小数部分超过9的情况
    if (zoomCurFloat > 9) {
        zoomCurFloat = zoomCurFloat % 10;
    }
    
    currentZoom = zoomCurInt + zoomCurFloat / 10.0f;
    return true;
}

bool CameraResponseParser::parseGimbalAttitude(const QByteArray& payload,
                                              float& pitch, float& yaw, float& roll)
{
    // 0x0D ACK: 12字节 (yaw, pitch, roll, yaw_vel, pitch_vel, roll_vel)
    // 0x0E ACK: 6字节 (yaw, pitch, roll)
    // 优先尝试使用CameraCodec的解析方法（只取前6字节姿态角度）
    if (payload.size() >= 6) {
        if (CameraCodec::parseGimbalAttitudeAck(payload, pitch, yaw, roll)) {
            return true;
        }
    }
    
    // 兼容旧格式（4字节）
    if (payload.size() >= 4) {
        qint16 pan = static_cast<quint8>(payload[0]) |
                    (static_cast<quint8>(payload[1]) << 8);
        qint16 tilt = static_cast<quint8>(payload[2]) |
                     (static_cast<quint8>(payload[3]) << 8);
        
        yaw = static_cast<float>(pan) / 10.0f;
        pitch = static_cast<float>(tilt) / 10.0f;
        roll = 0.0f;
        
        return true;
    }
    
    return false;
}

QString CameraResponseParser::getDeviceTypeName(const QString& productCode)
{
    if (productCode == "6B") return "ZR10 ";
    if (productCode == "73") return "A8 mini ";
    if (productCode == "75") return "A2 mini ";
    if (productCode == "78") return "ZR30 ";
    if (productCode == "7A") return "四光 ";
    return "";
}

} // namespace RCS
