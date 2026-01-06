#include "TrajectoryCodec.h"
#include <QDebug>

namespace RCS {

// ==================== 内部辅助方法 ====================

ProtocolDataUnit TrajectoryCodec::buildControlPayload(
    TrajectorySelect trajectorySelect,
    bool isInit)
{
    // 构建载荷：轨迹选择 | 是否初始化
    // 默认值都是 0x00
    QByteArray payload;
    payload.append(static_cast<char>(static_cast<quint8>(trajectorySelect)));  // uint8_t 轨迹选择
    payload.append(static_cast<char>(isInit ? 0x01 : 0x00));                    // bool 初始化 (0x00=否, 0x01=是)
    
    return buildDataUnit(DATATYPE_TRAJECTORY_CONTROL, payload);
}

// ==================== 公开编码方法 ====================

ProtocolDataUnit TrajectoryCodec::buildRunCommand(TrajectorySelect trajectorySelect)
{
    // 轨迹运行：轨迹=指定, 初始化=否(false)
    return buildControlPayload(trajectorySelect, false);
}

ProtocolDataUnit TrajectoryCodec::buildResetCommand(TrajectorySelect trajectorySelect)
{
    // 轨迹复位：根据轨迹选择对应的复位指令
    TrajectorySelect resetSelect = TrajectorySelect::None;
    
    if (trajectorySelect == TrajectorySelect::Clip1 || trajectorySelect == TrajectorySelect::Clip2) {
        resetSelect = TrajectorySelect::Reset_Clip1_2;
    } else if (trajectorySelect == TrajectorySelect::Clip3 || trajectorySelect == TrajectorySelect::Clip4) {
        resetSelect = TrajectorySelect::Reset_Clip3_4;
    } else {
        qWarning() << "TrajectoryCodec: Invalid trajectory for reset:" << static_cast<int>(trajectorySelect);
        return buildControlPayload(TrajectorySelect::None, false);
    }

    return buildControlPayload(resetSelect, false);
}

ProtocolDataUnit TrajectoryCodec::buildInitCommand()
{
    // 初始化：轨迹=无(None), 初始化=是(true)
    return buildControlPayload(TrajectorySelect::None, true);
}

TrajectoryCodec::ExecutionStatus TrajectoryCodec::parseStatusFeedback(const QByteArray& data)
{
    // 下位机在轨迹执行完成后发送反馈
    // 反馈格式：1字节状态 (0x01=轨迹完成, 0x02=初始化完成)
    if (data.isEmpty()) {
        qWarning() << "TrajectoryCodec: Empty feedback data";
        return ExecutionStatus::Unknown;
    }
    
    quint8 statusByte = static_cast<quint8>(data.at(0));
    
    switch (statusByte) {
        case 0x01:
            return ExecutionStatus::Completed;
        case 0x02:
            return ExecutionStatus::InitCompleted;
        default:
            qWarning() << "TrajectoryCodec: Unknown status byte:" << statusByte;
            return ExecutionStatus::Unknown;
    }
}

ProtocolDataUnit TrajectoryCodec::buildDataUnit(quint8 dataType, const QByteArray& payload)
{
    ProtocolDataUnit unit;
    unit.dataType = dataType;
    unit.deviceId = 0x00;  // 轨迹控制不针对特定设备，使用0
    unit.data = payload;
    
    qDebug() << "TrajectoryCodec: Built data unit - dataType:" << Qt::hex << dataType
             << "payload size:" << payload.size()
             << "payload:" << payload.toHex();
    
    return unit;
}

} // namespace RCS
