#ifndef RCS_MOTOR_CODEC_H
#define RCS_MOTOR_CODEC_H

#include <QByteArray>
#include <QtGlobal>
#include <optional>
#include "../../../../common/types/CoreTypes.h"
#include "../../../../infrastructure/serialport/MessageProtocol.h"

namespace RCS {

/**
 * @brief 电机协议编解码器
 * 
 * 负责将业务控制意图编码为协议载荷（DataHeader + 数据体），
 * 以及解析电机反馈数据。
 * 
 * 数据单元格式：
 * DataHeader(3字节): data_type | device_id | data_size
 * Data: 根据命令类型而定
 */
class MotorCodec
{
public:
    // 数据类型定义（与V1协议兼容）
    static constexpr quint8 DATATYPE_CONTROL_MOTOR = 0x02;  // 控制电机
    static constexpr quint8 DATATYPE_STOP_MOTOR = 0x09;     // 停止电机
    static constexpr quint8 DATATYPE_MOTOR_FEEDBACK = 0x01; // 电机反馈
    
    /**
     * @brief 编码电机控制命令
     * @param deviceId 设备ID (1-6)
     * @param controlMode 控制模式（速度/位置/力矩）
     * @param value 控制值
     * @return 编码后的数据单元（含DataHeader）
     */
    static QByteArray encodeControl(quint8 deviceId, quint8 controlMode, qint16 value);
    
    /**
     * @brief 编码电机停止命令
     * @param deviceId 设备ID (1-6)
     * @return 编码后的数据单元（仅DataHeader，无附加数据）
     */
    static QByteArray encodeStop(quint8 deviceId);
    
    /**
     * @brief 解析电机反馈数据为MotorInfo
     * @param data 反馈数据（14字节）
     * @return 成功返回MotorInfo，失败返回std::nullopt
     */
    static std::optional<MotorInfo> parseFeedback(const QByteArray& data);
    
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
     * @brief 构建速度控制命令
     * @param deviceId 设备ID
     * @param speed 速度值（RPM）
     * @return 数据单元
     */
    static ProtocolDataUnit buildSpeedControlCommand(quint8 deviceId, qint16 speed);
    
    /**
     * @brief 构建位置控制命令
     * @param deviceId 设备ID
     * @param position 位置值（度）
     * @return 数据单元
     */
    static ProtocolDataUnit buildPositionControlCommand(quint8 deviceId, qint16 position);
    
    /**
     * @brief 构建力矩控制命令
     * @param deviceId 设备ID
     * @param torque 力矩值（0.1N·m）
     * @return 数据单元
     */
    static ProtocolDataUnit buildTorqueControlCommand(quint8 deviceId, qint16 torque);
    
    /**
     * @brief 构建停止命令
     * @param deviceId 设备ID
     * @return 数据单元
     */
    static ProtocolDataUnit buildStopCommand(quint8 deviceId);
};

} // namespace RCS

#endif // RCS_MOTOR_CODEC_H

