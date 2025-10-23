#ifndef RCS_CAMERA_CODEC_H
#define RCS_CAMERA_CODEC_H

#include <QByteArray>
#include <QtGlobal>
#include <optional>
#include "../../../../common/types/CoreTypes.h"

namespace RCS {

/**
 * @brief 相机协议编解码器
 * 
 * 负责构造相机命令数据包与验证/解析响应。
 * 
 * 相机协议帧结构:
 * STX(0x6655, 小端序发送为 0x55 0x66) | CTRL(1B) | LEN(2B, LE) | 
 * SEQ(2B, LE) | CMD(1B) | DATA | CRC16(2B, LE)
 * 
 * 注意：相机使用独立的CRC16-CCITT算法（多项式0x1021，初始值0x0000）
 */
class CameraCodec
{
public:
    /**
     * @brief 构造相机命令帧
     * @param cmdId 命令ID
     * @param payload 命令载荷数据
     * @param seq 序列号
     * @param ctrl 控制字节 (默认0x01)
     * @return 完整的命令帧（包含STX、长度、序列号、CRC）
     */
    static QByteArray buildCommand(quint8 cmdId, 
                                   const QByteArray& payload = QByteArray(), 
                                   quint16 seq = 0, 
                                   quint8 ctrl = 0x01);
    
    /**
     * @brief 解析相机响应帧
     * @param packet 接收到的完整数据包
     * @param cmdIdOut 输出：命令ID
     * @param payloadOut 输出：载荷数据
     * @return true 解析成功，false 失败（CRC错误或格式错误）
     */
    static bool parsePacket(const QByteArray& packet, 
                           quint8& cmdIdOut, 
                           QByteArray& payloadOut);
    
    /**
     * @brief 计算CRC16-CCITT校验值
     * @param data 待计算的数据
     * @return CRC16校验值
     */
    static quint16 calculateCRC16(const QByteArray& data);
    
    // ==================== 常用命令构造 ====================
    
    /**
     * @brief 构造拍照命令
     * @param seq 序列号
     * @return 拍照命令帧
     */
    static QByteArray buildTakePhotoCommand(quint16 seq = 0);
    
    /**
     * @brief 构造开始录像命令
     * @param seq 序列号
     * @return 开始录像命令帧
     */
    static QByteArray buildStartRecordingCommand(quint16 seq = 0);
    
    /**
     * @brief 构造停止录像命令
     * @param seq 序列号
     * @return 停止录像命令帧
     */
    static QByteArray buildStopRecordingCommand(quint16 seq = 0);
    
    /**
     * @brief 构造开始视频流命令
     * @param seq 序列号
     * @return 开始视频流命令帧
     */
    static QByteArray buildStartStreamCommand(quint16 seq = 0);
    
    /**
     * @brief 构造停止视频流命令
     * @param seq 序列号
     * @return 停止视频流命令帧
     */
    static QByteArray buildStopStreamCommand(quint16 seq = 0);
    
    /**
     * @brief 构造获取状态命令
     * @param seq 序列号
     * @return 获取状态命令帧
     */
    static QByteArray buildGetStatusCommand(quint16 seq = 0);
    
    /**
     * @brief 构造重置相机命令
     * @param seq 序列号
     * @return 重置命令帧
     */
    static QByteArray buildResetCommand(quint16 seq = 0);
    
private:
    // 协议常量
    static constexpr quint8 STX_FIRST = 0x55;   // 帧头第一字节
    static constexpr quint8 STX_SECOND = 0x66;  // 帧头第二字节
    static constexpr int MIN_PACKET_SIZE = 10;  // 最小包长度
};

} // namespace RCS

#endif // RCS_CAMERA_CODEC_H

