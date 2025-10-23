#include "MotorCodec.h"
#include <QDebug>
#include <cstring>

namespace RCS {

QByteArray MotorCodec::encodeControl(quint8 deviceId, quint8 controlMode, qint16 value)
{
    // 构建MotorControlCommand结构
    MotorControlCommand cmd;
    cmd.control_mode = controlMode;
    
    // 注意：V1协议中control_value使用大端序
    // 将小端转大端：交换高低字节
    quint16 valueUnsigned = static_cast<quint16>(value);
    quint16 valueBE = ((valueUnsigned & 0xFF) << 8) | ((valueUnsigned >> 8) & 0xFF);
    cmd.control_value = static_cast<qint16>(valueBE);
    
    cmd.status_bits = 0x01;  // 默认状态位
    
    // 构建载荷数据
    QByteArray payload;
    payload.append(reinterpret_cast<const char*>(&cmd), sizeof(MotorControlCommand));
    
    return payload;
}

QByteArray MotorCodec::encodeStop(quint8 deviceId)
{
    // 停止命令：仅返回空载荷
    // DataHeader会由buildDataUnit或上层添加
    return QByteArray();
}

std::optional<MotorInfo> MotorCodec::parseFeedback(const QByteArray& data)
{
    // 验证数据长度
    if (data.size() != static_cast<int>(sizeof(MotorInfo))) {
        qWarning() << "[MotorCodec] 反馈数据长度错误，期望:" << sizeof(MotorInfo) 
                   << "实际:" << data.size();
        return std::nullopt;
    }
    
    // 解析MotorInfo结构
    MotorInfo info;
    std::memcpy(&info, data.constData(), sizeof(MotorInfo));
    
    // 注意：如果协议字段使用特定字节序，这里需要转换
    // V1的MotorInfo使用原始内存布局，无需额外转换
    
    return info;
}

ProtocolDataUnit MotorCodec::buildDataUnit(quint8 deviceId, quint8 dataType, const QByteArray& payload)
{
    ProtocolDataUnit unit;
    unit.dataType = dataType;
    unit.deviceId = deviceId;
    unit.data = payload;
    
    return unit;
}

// ==================== 便捷方法 ====================

ProtocolDataUnit MotorCodec::buildSpeedControlCommand(quint8 deviceId, qint16 speed)
{
    QByteArray payload = encodeControl(
        deviceId, 
        static_cast<quint8>(MotorControlType::Speed), 
        speed
    );
    
    return buildDataUnit(deviceId, DATATYPE_CONTROL_MOTOR, payload);
}

ProtocolDataUnit MotorCodec::buildPositionControlCommand(quint8 deviceId, qint16 position)
{
    QByteArray payload = encodeControl(
        deviceId, 
        static_cast<quint8>(MotorControlType::Position), 
        position
    );
    
    return buildDataUnit(deviceId, DATATYPE_CONTROL_MOTOR, payload);
}

ProtocolDataUnit MotorCodec::buildTorqueControlCommand(quint8 deviceId, qint16 torque)
{
    QByteArray payload = encodeControl(
        deviceId, 
        static_cast<quint8>(MotorControlType::Torque), 
        torque
    );
    
    return buildDataUnit(deviceId, DATATYPE_CONTROL_MOTOR, payload);
}

ProtocolDataUnit MotorCodec::buildStopCommand(quint8 deviceId)
{
    QByteArray payload = encodeStop(deviceId);
    
    return buildDataUnit(deviceId, DATATYPE_STOP_MOTOR, payload);
}

} // namespace RCS

