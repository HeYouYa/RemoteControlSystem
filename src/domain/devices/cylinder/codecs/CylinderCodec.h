#ifndef RCS_CYLINDER_CODEC_H
#define RCS_CYLINDER_CODEC_H

#include <QByteArray>
#include <QtGlobal>
#include <optional>
#include "../../../../common/types/CoreTypes.h"
#include "../../../../infrastructure/serialport/MessageProtocol.h"

namespace RCS {

/**
 * @brief 油缸协议编解码器
 * 
 * 负责将业务控制意图编码为协议载荷（DataHeader + 数据体），
 * 以及解析油缸反馈数据。
 * 
 * 数据单元格式：
 * DataHeader(3字节): data_type | device_id | data_size
 * Data: 根据命令类型而定
 */
class CylinderCodec
{
public:
    // 数据类型定义（与V1协议兼容）
    static constexpr quint8 DATATYPE_CONTROL_CYLINDER = 0x04;  // 控制油缸（V1协议）
    static constexpr quint8 DATATYPE_STOP_CYLINDER = 0x05;     // 停止油缸
    static constexpr quint8 DATATYPE_CYLINDER_FEEDBACK = 0x03; // 油缸反馈（V1协议）
    static constexpr quint8 DATATYPE_SENSOR_FEEDBACK = 0x06;   // 传感器反馈数据类型（根据实际协议调整）
    
    // 传感器数据大小
    static constexpr int SENSOR_DATA_SIZE = 10;  // SensorValue结构体大小（不含DataHeader）
    
    /**
     * @brief 编码油缸控制命令
     * @param deviceId 设备ID
     * @param controlMode 控制模式（伸出/缩回）
     * @param value 控制值（可选，如速度或位置）
     * @return 编码后的数据单元（含DataHeader）
     */
    static QByteArray encodeControl(quint8 deviceId, quint8 controlMode, qint16 value = 0);
    
    /**
     * @brief 编码油缸停止命令
     * @param deviceId 设备ID
     * @return 编码后的数据单元（仅DataHeader，无附加数据）
     */
    static QByteArray encodeStop(quint8 deviceId);
    
    /**
     * @brief 解析油缸反馈数据为CylinderInfo
     * @param data 反馈数据（3字节）
     * @return 成功返回CylinderInfo，失败返回std::nullopt
     */
    static std::optional<CylinderInfo> parseFeedback(const QByteArray& data);
    
    /**
     * @brief 解析传感器原始数据为SensorValue
     * @param data 传感器数据（10字节，不含DataHeader）
     * @return 成功返回SensorValue，失败返回std::nullopt
     */
    static std::optional<SensorValue> parseSensorRaw(const QByteArray& data);
    
    /**
     * @brief 解析传感器数据为业务层结构
     * @param data 传感器数据（10字节，不含DataHeader）
     * @return 成功返回CylinderSensorData，失败返回std::nullopt
     */
    static std::optional<CylinderSensorData> parseSensorData(const QByteArray& data);
    
    /**
     * @brief 构建完整的数据单元（含DataHeader）
     * @param deviceId 设备ID
     * @param dataType 数据类型
     * @param payload 载荷数据
     * @return 完整的数据单元
     */
    static ProtocolDataUnit buildDataUnit(quint8 deviceId, quint8 dataType, const QByteArray& payload);
    
    // ==================== 便捷方法 ====================
    
    /**
     * @brief 构建伸出命令
     * @param deviceId 设备ID
     * @return 数据单元
     */
    static ProtocolDataUnit buildExtendCommand(quint8 deviceId);
    
    /**
     * @brief 构建缩回命令
     * @param deviceId 设备ID
     * @return 数据单元
     */
    static ProtocolDataUnit buildRetractCommand(quint8 deviceId);
    
    /**
     * @brief 构建停止命令
     * @param deviceId 设备ID
     * @return 数据单元
     */
    static ProtocolDataUnit buildStopCommand(quint8 deviceId);
};

} // namespace RCS

#endif // RCS_CYLINDER_CODEC_H

