#include "CylinderCodec.h"
#include <QDebug>
#include <cstring>

namespace RCS {

QByteArray CylinderCodec::encodeControl(quint8 deviceId, quint8 controlMode, qint16 value)
{
    // 构建CylinderInfo结构（复用作为控制命令）
    CylinderInfo cmd;
    cmd.status = controlMode;
    
    // 注意：V1协议中position使用大端序
    // 将小端转大端：交换高低字节
    quint16 valueUnsigned = static_cast<quint16>(value);
    quint16 valueBE = ((valueUnsigned & 0xFF) << 8) | ((valueUnsigned >> 8) & 0xFF);
    cmd.position = valueBE;
    
    // 构建载荷数据
    QByteArray payload;
    payload.append(reinterpret_cast<const char*>(&cmd), sizeof(CylinderInfo));
    
    return payload;
}

QByteArray CylinderCodec::encodeStop(quint8 deviceId)
{
    // 停止命令：仅返回空载荷
    // DataHeader会由buildDataUnit或上层添加
    return QByteArray();
}

std::optional<CylinderInfo> CylinderCodec::parseFeedback(const QByteArray& data)
{
    // 验证数据长度
    if (data.size() != static_cast<int>(sizeof(CylinderInfo))) {
        // qWarning() << "[CylinderCodec] 反馈数据长度错误，期望:" << sizeof(CylinderInfo) 
        //            << "实际:" << data.size();
        return std::nullopt;
    }
    
    // 解析CylinderInfo结构
    CylinderInfo info;
    std::memcpy(&info, data.constData(), sizeof(CylinderInfo));
    
    // 注意：如果协议字段使用特定字节序，这里需要转换
    // V1的CylinderInfo使用原始内存布局，无需额外转换
    
    return info;
}

ProtocolDataUnit CylinderCodec::buildDataUnit(quint8 deviceId, quint8 dataType, const QByteArray& payload)
{
    ProtocolDataUnit unit;
    unit.dataType = dataType;
    unit.deviceId = deviceId;
    unit.data = payload;
    
    return unit;
}

// ==================== 便捷方法 ====================

ProtocolDataUnit CylinderCodec::buildExtendCommand(quint8 deviceId)
{
    QByteArray payload = encodeControl(
        deviceId, 
        static_cast<quint8>(CylinderControlType::EXTEND), 
        0
    );
    
    return buildDataUnit(deviceId, DATATYPE_CONTROL_CYLINDER, payload);
}

ProtocolDataUnit CylinderCodec::buildRetractCommand(quint8 deviceId)
{
    QByteArray payload = encodeControl(
        deviceId, 
        static_cast<quint8>(CylinderControlType::RETRACT), 
        0
    );
    
    return buildDataUnit(deviceId, DATATYPE_CONTROL_CYLINDER, payload);
}

ProtocolDataUnit CylinderCodec::buildStopCommand(quint8 deviceId)
{
    QByteArray payload = encodeControl(
        deviceId, 
        static_cast<quint8>(CylinderControlType::STOP), 
        0
    );
    
    return buildDataUnit(deviceId, DATATYPE_CONTROL_CYLINDER, payload);
}

} // namespace RCS




