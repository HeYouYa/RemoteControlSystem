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

std::optional<SensorValue> CylinderCodec::parseSensorRaw(const QByteArray& data)
{
    // 验证数据长度
    if (data.size() != SENSOR_DATA_SIZE) {
        qWarning() << "[CylinderCodec] 传感器数据长度错误，期望:" << SENSOR_DATA_SIZE 
                   << "实际:" << data.size();
        return std::nullopt;
    }
    
    // 解析SensorValue结构
    SensorValue sensor;
    std::memcpy(&sensor, data.constData(), sizeof(SensorValue));
    
    return sensor;
}

std::optional<CylinderSensorData> CylinderCodec::parseSensorData(const QByteArray& data)
{
    // 先解析原始数据
    auto rawResult = parseSensorRaw(data);
    if (!rawResult.has_value()) {
        return std::nullopt;
    }
    
    const SensorValue& raw = rawResult.value();
    
    // 转换为业务层结构
    CylinderSensorData sensorData;
    
    // 接近开关（油缸2、3）- 非0表示触发
    sensorData.cylinder2ProximityTriggered = (raw.jjFlag1 != 0);
    sensorData.cylinder3ProximityTriggered = (raw.jjFlag2 != 0);
    
    // 距离传感器（油缸5、6）
    sensorData.cylinder5Distance = raw.mfsFlag1;
    sensorData.cylinder6Distance = raw.mfsFlag2;
    
    // 位移传感器ADC值（油缸4、5、6）
    sensorData.cylinder4Position = raw.adcPosition[0];
    sensorData.cylinder5Position = raw.adcPosition[1];
    sensorData.cylinder6Position = raw.adcPosition[2];
    
    // 预留字段
    sensorData.cxFlag1 = raw.cxFlag1;
    sensorData.cxFlag2 = raw.cxFlag2;
    sensorData.dsFlag = raw.dsFlag;
    
//    qDebug() << "[CylinderCodec] 传感器数据解析成功:"
//             << "接近开关[油缸2]=" << sensorData.cylinder2ProximityTriggered
//             << "接近开关[油缸3]=" << sensorData.cylinder3ProximityTriggered
//             << "距离[油缸5]=" << sensorData.cylinder5Distance
//             << "距离[油缸6]=" << sensorData.cylinder6Distance
//             << "位移ADC[油缸4]=" << sensorData.cylinder4Position
//             << "位移ADC[油缸5]=" << sensorData.cylinder5Position
//             << "位移ADC[油缸6]=" << sensorData.cylinder6Position;
    
    return sensorData;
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




