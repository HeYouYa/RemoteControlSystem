#ifndef RCS_AI_TRACKING_CODEC_H
#define RCS_AI_TRACKING_CODEC_H

#include <QByteArray>
#include <QRectF>
#include <QtGlobal>
#include "../../../../common/types/AITrackingTypes.h"

namespace RCS {

/**
 * @brief AI跟踪协议编解码器
 * 
 * 协议格式（思翼AI跟踪模块II）：
 * 帧结构: STX(0x6655,LE) | CTRL(1B) | LEN(2B,LE) | SEQ(2B,LE) | CMD(1B) | DATA | CRC16(2B,LE)
 * 
 * - STX: 起始标志 0x6655 (小端序发送: 0x55 0x66)
 * - CTRL: 控制字节 (默认0x01)
 * - LEN: 数据长度 (小端序, 仅DATA部分)
 * - SEQ: 序列号 (小端序)
 * - CMD: 命令ID
 * - DATA: 命令数据载荷
 * - CRC16: CRC校验 (小端序, 覆盖从STX到DATA的所有字节)
 * 
 * 与CameraCodec使用相同的协议格式和CRC16算法
 */
class AITrackingCodec
{
public:
    // ==================== 命令ID定义 ====================
    
    /// TCP心跳包
    static constexpr quint8 CMD_AI_TCP_HEARTBEAT = 0x00;
    /// 请求固件版本号
    static constexpr quint8 CMD_AI_GET_FIRMWARE_VERSION = 0x01;
    /// 请求 AI 识别状态
    static constexpr quint8 CMD_AI_GET_AI_MODE = 0x03;
    /// 设置 AI 识别状态（开启/关闭 AI 模式）
    static constexpr quint8 CMD_AI_SET_AI_MODE = 0x04;
    /// 请求 AI 跟踪状态
    static constexpr quint8 CMD_AI_GET_TRACKING_STATE = 0x05;
    /// 设置跟踪目标命令
    static constexpr quint8 CMD_AI_SET_TRACKING_TARGET = 0x06;
    /// 获取坐标流状态
    static constexpr quint8 CMD_AI_GET_STREAM_STATUS = 0x08;
    /// 设置坐标流状态命令
    static constexpr quint8 CMD_AI_SET_STREAM_STATUS = 0x09;
    /// 跟踪坐标流数据
    static constexpr quint8 CMD_AI_COORD_STREAM = 0x0A;
    
    // ==================== 命令构建方法 ====================
    
    /**
     * @brief 构建设置跟踪目标命令
     * @param bbox 目标边界框（AI模块坐标系，1280x720）
     * @param enable true启动跟踪，false停止跟踪
     * @param seq 序列号
     * @return 完整的命令帧
     * 
     * DATA格式: center_x(2B,LE) | center_y(2B,LE) | width(2B,LE) | height(2B,LE) | enable(1B)
     */
    static QByteArray buildSetTrackingTargetCommand(const QRectF& bbox, bool enable, quint16 seq);
    
    /**
     * @brief 构建设置 AI 模式命令（打开/关闭 AI 识别）
     * @param enable true打开AI模式，false关闭AI模式
     * @param seq 序列号
     * @return 完整的命令帧
     * 
     * DATA格式: enable(1B, 0:关闭 1:开启)
     */
    static QByteArray buildSetAIModeCommand(bool enable, quint16 seq);
    
    /**
     * @brief 构建查询 AI 模式状态命令
     * @param seq 序列号
     * @return 完整的命令帧
     * 
     * ACK DATA格式: status(1B, 0:关闭 1:开启)
     */
    static QByteArray buildGetAIModeCommand(quint16 seq);
    
    /**
     * @brief 构建查询跟踪状态命令
     * @param seq 序列号
     * @return 完整的命令帧
     * 
     * ACK DATA格式: status(1B, 0:无目标 1:正在跟踪)
     */
    static QByteArray buildGetTrackingStateCommand(quint16 seq);
    
    /**
     * @brief 构建查询坐标流状态命令
     * @param seq 序列号
     * @return 完整的命令帧
     * 
     * ACK DATA格式: status(1B, 0:关闭 1:输出中 2:AI识别未开启 3:跟踪目标未开启)
     */
    static QByteArray buildGetStreamStatusCommand(quint16 seq);
    
    /**
     * @brief 构建设置坐标流状态命令
     * @param enable true启用坐标流，false禁用坐标流
     * @param seq 序列号
     * @return 完整的命令帧
     * 
     * DATA格式: enable(1B)
     */
    static QByteArray buildSetCoordStreamCommand(bool enable, quint16 seq);
    
    // ==================== 响应解析方法 ====================
    
    /**
     * @brief 解析 AI 模式状态响应
     * @param payload 数据载荷
     * @param statusOut 输出：AI模式状态（0:关闭 1:开启）
     * @return 解析是否成功
     */
    static bool parseGetAIModeResponse(const QByteArray& payload, quint8& statusOut);
    
    /**
     * @brief 解析跟踪状态响应
     * @param payload 数据载荷
     * @param statusOut 输出：跟踪状态（0:无目标 1:正在跟踪）
     * @return 解析是否成功
     */
    static bool parseGetTrackingStateResponse(const QByteArray& payload, quint8& statusOut);
    
    /**
     * @brief 解析坐标流状态响应
     * @param payload 数据载荷
     * @param statusOut 输出：坐标流状态（0:关闭 1:输出中 2:AI识别未开启 3:跟踪目标未开启）
     * @return 解析是否成功
     */
    static bool parseGetStreamStatusResponse(const QByteArray& payload, quint8& statusOut);
    
    /**
     * @brief 解析数据包
     * @param packet 接收到的数据包
     * @param cmdIdOut 输出：命令ID
     * @param payloadOut 输出：数据载荷（不含头和CRC）
     * @return 解析是否成功（验证STX和CRC）
     */
    static bool parsePacket(const QByteArray& packet, quint8& cmdIdOut, QByteArray& payloadOut);
    
    /**
     * @brief 解析跟踪坐标流数据
     * @param payload 数据载荷（不含帧头和CRC）
     * @param targetOut 输出：跟踪目标信息
     * @return 解析是否成功
     * 
     * DATA格式: pos_x(2B,LE) | pos_y(2B,LE) | width(2B,LE) | height(2B,LE) | target_id(1B) | track_status(1B)
     */
    static bool parseTrackingCoordStream(const QByteArray& payload, AITrackingTargetInfo& targetOut);
    
    // ==================== 辅助方法 ====================
    
    /**
     * @brief 构建坐标流载荷（用于测试）
     * @param target 跟踪目标信息
     * @return 坐标流数据载荷
     */
    static QByteArray buildCoordStreamPayload(const AITrackingTargetInfo& target);
    
    /**
     * @brief 构造命令帧
     * @param cmdId 命令ID
     * @param payload 数据载荷
     * @param seq 序列号
     * @param ctrl 控制字节（默认0x01）
     * @return 完整的命令帧（含头、CRC）
     */
    static QByteArray buildCommand(quint8 cmdId, const QByteArray& payload, 
                                   quint16 seq, quint8 ctrl = 0x01);

private:
    /**
     * @brief 计算CRC16校验码
     * @param data 待校验数据
     * @return CRC16值
     */
    static quint16 calculateCRC16(const QByteArray& data);
    
    /// CRC16查找表（与CameraCodec相同）
    static const quint16 CRC16_TABLE[256];
};

} // namespace RCS

#endif // RCS_AI_TRACKING_CODEC_H
