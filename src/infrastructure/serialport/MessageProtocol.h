#pragma once

#include <QObject>
#include <QByteArray>
#include <QTimer>
#include <QQueue>
#include <QMutex>
#include <QLoggingCategory>
#include "../../common/types/CoreTypes.h"

Q_DECLARE_LOGGING_CATEGORY(messageProtocol)

namespace RCS {

/**
 * @brief 数据单元结构（解析载荷中的设备数据）
 * 
 * 数据单元格式：data_type(1) | device_id(1) | data_size(1) | data(bytes)
 * - data_type: 数据类型标记（电机/油缸/相机等）
 * - device_id: 设备ID（0-255）
 * - data_size: 本数据单元总长度（包含3字节头）
 * - data: 实际数据内容
 */
struct ProtocolDataUnit {
    quint8 dataType;        // 数据类型
    quint8 deviceId;        // 设备ID
    QByteArray data;        // 数据内容（不含3字节头）
    
    ProtocolDataUnit() = default;
    ProtocolDataUnit(quint8 type, quint8 id, const QByteArray& payload)
        : dataType(type), deviceId(id), data(payload) {}
};

/**
 * @brief 协议帧结构（V1标准）
 * 
 * 帧格式：55 AA | LEN(2, LE) | PAYLOAD | CRC16(2, LE)
 * - 55 AA: 帧头（固定，0x55在前，0xAA在后）
 * - LEN: 载荷长度（2字节，小端序 Little Endian）
 * - PAYLOAD: 载荷数据（可包含多个数据单元）
 * - CRC16: 校验码（2字节，小端序，Modbus多项式0xA001）
 * 
 * CRC16计算范围：55 AA + LEN + PAYLOAD
 * 
 * 注意：V1协议实际使用小端序（LE），与常见的大端序（BE）不同！
 */
struct ProtocolFrame {
    static const quint8 FRAME_HEADER_FIRST = 0xAA;   // 帧头第一字节
    static const quint8 FRAME_HEADER_SECOND = 0x55;  // 帧头第二字节
    static const int MIN_FRAME_SIZE = 6;             // 最小帧长度（2帧头+2长度+2CRC）
    static const int MAX_FRAME_SIZE = 2048;          // 最大帧长度
    
    quint16 dataLength;                            // 载荷长度 (2字节,大端序)
    QByteArray payload;                            // 载荷数据
    quint16 crc16;                                 // CRC16校验码 (2字节,大端序)
    
    ProtocolFrame() : dataLength(0), crc16(0) {}
    ProtocolFrame(const QByteArray& data);
    
    // 序列化为字节数组
    QByteArray serialize() const;
    
    // 从字节数组反序列化
    static ProtocolFrame deserialize(const QByteArray& data, bool* ok = nullptr);
    
    // 计算CRC16（Modbus多项式0xA001）
    quint16 calculateCrc16() const;
    
    // 验证帧的完整性
    bool isValid() const;
};

/**
 * @brief 消息协议处理器
 * 
 * 负责消息的编码、解码、分帧和重组
 */
class MessageProtocol : public QObject
{
    Q_OBJECT

public:
    explicit MessageProtocol(QObject* parent = nullptr);
    ~MessageProtocol() override;

    /**
     * @brief 编码消息为协议帧
     * @param message 通信消息
     * @return 协议帧字节数组
     */
    QByteArray encodeMessage(const CommunicationMessage& message);

    /**
     * @brief 解码协议帧为消息
     * @param frameData 协议帧数据
     * @param message 输出的消息
     * @return 是否解码成功
     */
    bool decodeMessage(const QByteArray& frameData, CommunicationMessage& message);

    /**
     * @brief 处理接收到的原始数据
     * @param rawData 原始数据
     */
    void processRawData(const QByteArray& rawData);

    /**
     * @brief 获取待发送的帧队列
     * @return 帧队列
     */
    QQueue<QByteArray> getPendingFrames();

    /**
     * @brief 清空接收缓冲区
     */
    void clearReceiveBuffer();

    /**
     * @brief 获取统计信息
     * @return 统计信息
     */
    QVariantMap getStatistics() const;

    /**
     * @brief 重置统计信息
     */
    void resetStatistics();
    
    /**
     * @brief 解析载荷中的数据单元列表
     * @param payload 载荷数据
     * @return 数据单元列表
     */
    static QList<ProtocolDataUnit> parseDataUnits(const QByteArray& payload);
    
    /**
     * @brief 将数据单元列表打包为载荷
     * @param units 数据单元列表
     * @return 载荷数据
     */
    static QByteArray packDataUnits(const QList<ProtocolDataUnit>& units);
    
    /**
     * @brief 计算CRC16（静态工具方法，Modbus多项式0xA001）
     * @param data 待计算数据
     * @return CRC16校验码
     */
    static quint16 calculateCrc16(const QByteArray& data);

signals:
    /**
     * @brief 消息解码完成信号
     * @param message 解码的消息
     */
    void messageDecoded(const CommunicationMessage& message);

    /**
     * @brief 协议错误信号
     * @param error 错误信息
     */
    void protocolError(const QString& error);

private:
    // 接收缓冲区
    QByteArray m_receiveBuffer;
    
    // 发送队列
    QQueue<QByteArray> m_sendQueue;
    
    // 线程安全
    mutable QMutex m_mutex;
    
    // 统计信息
    struct Statistics {
        int framesEncoded = 0;      // 编码帧数
        int framesDecoded = 0;      // 解码帧数
        int bytesProcessed = 0;     // 处理字节数
        int protocolErrors = 0;     // 协议错误数
        int checksumErrors = 0;     // 校验错误数
        QDateTime lastActivity;     // 最后活动时间
    } m_stats;
    
    // 辅助方法
    void extractFramesFromBuffer();
    bool findFrameInBuffer(int& startPos, int& frameSize);
    QByteArray messageToJson(const CommunicationMessage& message);
    CommunicationMessage jsonToMessage(const QByteArray& jsonData);
    void updateStatistics(const QString& operation);
};

/**
 * @brief 消息类型定义
 */
namespace MessageTypes {
    const quint8 COMMAND = 0x01;        // 命令消息
    const quint8 RESPONSE = 0x02;       // 响应消息
    const quint8 EVENT = 0x03;          // 事件消息
    const quint8 DATA = 0x04;           // 数据消息
    const quint8 HEARTBEAT = 0x05;      // 心跳消息
    const quint8 ERROR = 0x06;          // 错误消息
}

} // namespace RCS
