#ifndef RCS_TRAJECTORY_CODEC_H
#define RCS_TRAJECTORY_CODEC_H

#include <QByteArray>
#include <QtGlobal>
#include "../../../../infrastructure/serialport/MessageProtocol.h"

namespace RCS {

/**
 * @brief 轨迹协议编解码器
 * 
 * 负责将自动模式的轨迹执行意图编码为协议载荷（DataHeader + 数据体）。
 * 下位机已预设好各轨迹路径，上位机只需发送轨迹执行命令。
 * 
 * 数据单元格式：
 * DataHeader(3字节): data_type | device_id | data_size
 * Data(2字节): trajectory_select | is_init
 * 
 * 说明：
 * - 轨迹选择 = 机械臂执行该轨迹或复位
 * - 初始化 = 系统初始化
 */
class TrajectoryCodec
{
public:
    // ==================== 数据类型定义 ====================
    static constexpr quint8 DATATYPE_TRAJECTORY_CONTROL = 0x06;   // 轨迹控制
    static constexpr quint8 DATATYPE_TRAJECTORY_FEEDBACK = 0x05;  // 轨迹运行状态反馈
    
    // ==================== 轨迹选择定义 ====================
    enum class TrajectorySelect : quint8 {
        None  = 0x00,           // 未选择轨迹（用于初始化）
        Clip1 = 0x01,           // 卡扣1轨迹
        Clip2 = 0x02,           // 卡扣2轨迹
        Reset_Clip1_2 = 0x03,   // 卡扣1/2复位
        Clip3 = 0x04,           // 卡扣3轨迹
        Clip4 = 0x05,           // 卡扣4轨迹
        Reset_Clip3_4 = 0x06    // 卡扣3/4复位
    };
    
    // ==================== 执行状态反馈 ====================
    // 下位机执行完成后发送反馈
    enum class ExecutionStatus : quint8 {
        Unknown = 0x00,         // 未定义
        Completed = 0x01,       // 轨迹执行完成
        InitCompleted = 0x02    // 初始化完成
    };
    
    // ==================== 轨迹控制命令结构 ====================
    /**
     * @brief 轨迹控制命令载荷
     * 
     * 载荷格式（2字节）:
     * - trajectory_select: uint8_t 轨迹选择 (1-6)
     * - is_init: bool 是否初始化 (false=否, true=是)
     */
    struct TrajectoryControlPayload {
        quint8 trajectorySelect;    // 轨迹选择 (1-6)
        bool isInit;                // 是否初始化 (false=否, true=是)
    };
    
    // ==================== 编码方法 ====================
    
    /**
     * @brief 构建轨迹运行命令
     * @param trajectorySelect 轨迹选择 (Clip1-Clip4)
     * @return 数据单元 (轨迹=指定, 初始化=否)
     * 
     * 用于启动机械臂执行指定轨迹
     */
    static ProtocolDataUnit buildRunCommand(TrajectorySelect trajectorySelect);
    
    /**
     * @brief 构建轨迹复位命令
     * @param trajectorySelect 轨迹选择 (Clip1-Clip4)
     * @return 数据单元 (轨迹=复位代码, 初始化=否)
     * 
     * 用于机械臂沿指定轨迹逆向移动复位
     */
    static ProtocolDataUnit buildResetCommand(TrajectorySelect trajectorySelect);
    
    /**
     * @brief 构建初始化命令
     * @return 数据单元 (轨迹=None, 初始化=是)
     * 
     * 用于系统初始化
     */
    static ProtocolDataUnit buildInitCommand();
    
    /**
     * @brief 解析轨迹执行状态反馈
     * @param data 反馈数据
     * @return 执行状态
     */
    static ExecutionStatus parseStatusFeedback(const QByteArray& data);
    
private:
    /**
     * @brief 构建完整的数据单元
     * @param dataType 数据类型
     * @param payload 载荷数据
     * @return 完整的数据单元
     */
    static ProtocolDataUnit buildDataUnit(quint8 dataType, const QByteArray& payload);
    
    /**
     * @brief 构建轨迹控制载荷（内部方法）
     * @param trajectorySelect 轨迹选择
     * @param isInit 是否初始化
     * @return 数据单元
     */
    static ProtocolDataUnit buildControlPayload(
        TrajectorySelect trajectorySelect,
        bool isInit
    );
};

} // namespace RCS

#endif // RCS_TRAJECTORY_CODEC_H
