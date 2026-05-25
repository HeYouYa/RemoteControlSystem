#pragma once

#include <QFile>
#include <QObject>
#include <QByteArray>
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
    static const quint8 FRAME_HEADER_FIRST = 0xAA;   // 帧头第一字节（0xAA）- 与V1一致
    static const quint8 FRAME_HEADER_SECOND = 0x55;  // 帧头第二字节（0x55）- 与V1一致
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
     * @brief 清空接收缓冲区
     */
    void clearReceiveBuffer();
    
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
    /**
     * @brief 计算CRC16（静态工具方法，Modbus多项式0xA001）
     * @param data 待计算数据
     * @return CRC16校验码
     */
    static quint16 calculateCrc16(const QByteArray& data);

    /**
     * @brief 启用/禁用缓冲区分析日志记录
     * @param enable 是否启用（默认false，仅测试时启用）
     * @param filePath 日志文件路径，为空则使用默认路径 log/buffer_analysis.csv
     */
    void setBufferAnalysisEnabled(bool enable, const QString& filePath = QString());

    /**
     * @brief 获取缓冲区分析日志记录是否启用
     */
    bool isBufferAnalysisEnabled() const { return m_enableBufferAnalysis; }

signals:
    /**
     * @brief 消息解码完成信号（原始消息）
     * @param message 解码的消息
     */
    void messageDecoded(const CommunicationMessage& message);
    
    /**
     * @brief 电机数据单元解码完成信号
     * @param connectionId 连接ID
     * @param units 电机数据单元列表
     */
    void motorDataUnitsDecoded(const QString& connectionId, const QList<ProtocolDataUnit>& units);
    
    /**
     * @brief 油缸数据单元解码完成信号
     * @param connectionId 连接ID
     * @param units 油缸数据单元列表
     */
    void cylinderDataUnitsDecoded(const QString& connectionId, const QList<ProtocolDataUnit>& units);
    
    /**
     * @brief 轨迹反馈数据解码完成信号
     * @param status 执行状态 (0x01=Completed, 0x02=InitCompleted)
     */
    void trajectoryFeedbackReceived(quint8 status);

    /**
     * @brief 协议错误信号
     * @param error 错误信息
     */
    void protocolError(const QString& error);
    
    /**
     * @brief 请求发送数据信号
     * @param data 编码后的协议帧数据
     *
     * 此信号由 onSendMessage 槽函数发出，
     * 连接到 SerialPortManager::writeData 进行实际发送
     */
    void sendDataRequested(const QByteArray& data);
    
    /**
     * @brief 消息发送完成信号
     * @param messageId 消息ID
     * @param payload 原始载荷
     * @param success 是否成功
     */
    void messageSendCompleted(const QString& messageId, const QByteArray& payload, bool success);

public slots:
    /**
     * @brief 处理接收到的原始数据（槽函数）
     * @param data 原始数据
     *
     * 此槽函数由 SerialPortManager::dataReceived 信号触发，
     * 在工作线程中执行协议解析
     */
    void onRawDataReceived(const QByteArray& data);
    
    /**
     * @brief 处理发送消息请求（槽函数）
     * @param message 待发送的消息
     *
     * 此槽函数由 SerialConnectionInstance::sendMessageRequested 信号触发，
     * 在工作线程中执行协议编码
     */
    void onSendMessage(const CommunicationMessage& message);

private:
    // 接收缓冲区
    QByteArray m_receiveBuffer;
    
    // 线程安全
    mutable QMutex m_mutex;
    
    // 日志限频（防止日志风暴）
    QDateTime m_lastNoHeaderLog;        // 上次"未找到帧头"日志时间
    QDateTime m_lastBufferOverflowLog;  // 上次"缓冲区溢出"日志时间
    QDateTime m_lastBufferWarningLog;   // 上次"缓冲区警告"日志时间
    
    // 连续错误检测（成员变量，跨调用累积）
    int m_consecutiveErrors = 0;        // 连续错误计数
    static const int MAX_CONSECUTIVE_ERRORS = 5;  // 最大连续错误次数

    // 缓冲区分析日志（用于通信可靠性测试）
    bool m_enableBufferAnalysis = false;
    QString m_bufferAnalysisFilePath;
    QFile* m_bufferAnalysisFile = nullptr;
    QTextStream* m_bufferAnalysisStream = nullptr;
    qint64 m_bufferAnalysisBaseTime = 0;

    // 辅助方法
    void writeBufferAnalysisLog(const QString& eventType, int bufferSize, int extractedCount);
    QList<CommunicationMessage> extractFramesFromBufferInternal();  
    bool findFrameInBuffer(int& startPos, int& frameSize);
    QByteArray messageToJson(const CommunicationMessage& message);
    CommunicationMessage jsonToMessage(const QByteArray& jsonData);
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

// 注册Qt元类型（用于跨线程信号槽）
Q_DECLARE_METATYPE(RCS::ProtocolDataUnit)
Q_DECLARE_METATYPE(QList<RCS::ProtocolDataUnit>)
