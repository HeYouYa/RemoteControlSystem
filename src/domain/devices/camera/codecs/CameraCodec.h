#ifndef RCS_CAMERA_CODEC_H
#define RCS_CAMERA_CODEC_H

#include <QByteArray>
#include <QtGlobal>

namespace RCS {

/**
 * @brief 相机PTZ协议编解码器
 * 
 * 协议格式（A8Mini云台相机）：
 * 帧结构: STX(0x6655,LE) | CTRL(1B) | LEN(2B,LE) | SEQ(2B,LE) | CMD(1B) | DATA | CRC16(2B,LE)
 * 
 * - STX: 起始标志 0x6655 (小端序发送: 0x55 0x66)
 * - CTRL: 控制字节 (默认0x01)
 * - LEN: 数据长度 (小端序, 仅DATA部分)
 * - SEQ: 序列号 (小端序)
 * - CMD: 命令ID
 * - DATA: 命令数据载荷
 * - CRC16: CRC校验 (小端序, 覆盖从STX到DATA的所有字节)
 */
class CameraCodec
{
public:
    // ==================== 命令ID定义 ====================
    
    static constexpr quint8 CMD_GET_FIRMWARE_VERSION = 0x01;   ///< 获取固件版本
    static constexpr quint8 CMD_GET_HARDWARE_ID = 0x02;        ///< 获取硬件ID
    static constexpr quint8 CMD_SET_MANUAL_ZOOM = 0x05;        ///< 手动变焦
    static constexpr quint8 CMD_SET_GIMBAL_TURN = 0x07;        ///< 云台转动
    static constexpr quint8 CMD_GET_SYSTEM_INFO = 0x0A;        ///< 获取系统信息
    static constexpr quint8 CMD_SET_SYSTEM_PARAMS = 0x0C;      ///< 设置系统参数
    static constexpr quint8 CMD_GET_GIMBAL_ATTITUDE = 0x0D;    ///< 获取云台姿态
    static constexpr quint8 CMD_SET_GIMBAL_ATTITUDE = 0x0E;    ///< 设置云台姿态
    static constexpr quint8 CMD_SET_ABSOLUTE_ZOOM = 0x0F;      ///< 绝对变焦
    static constexpr quint8 CMD_GET_ZOOM_MAX = 0x16;           ///< 获取最大变焦
    static constexpr quint8 CMD_GET_ZOOM = 0x18;               ///< 获取当前变焦
    static constexpr quint8 CMD_GET_GIMBAL_MODE = 0x19;        ///< 获取云台模式
    static constexpr quint8 CMD_GET_ENCODING_PARAMS = 0x20;    ///< 获取编码参数
    static constexpr quint8 CMD_SET_ENCODING_PARAMS = 0x21;    ///< 设置编码参数
    static constexpr quint8 CMD_SET_DATA_STREAM = 0x25;        ///< 设置数据流推送频率
    static constexpr quint8 CMD_SET_UTC_TIME = 0x30;           ///< 设置UTC时间
    static constexpr quint8 CMD_SET_REBOOT = 0x80;             ///< 重启设备
    
    // ==================== 数据流类型定义 (0x25) ====================
    enum class DataStreamType : quint8 {
        Attitude = 1,       ///< 姿态数据 (yaw/pitch/roll)
        LaserRange = 2,     ///< 激光测距数据
        MagEncoder = 3,     ///< 磁编码角度数据
        MotorVoltage = 4    ///< 电机电压数据
    };
    
    // ==================== 数据流频率定义 (0x25) ====================
    enum class DataStreamFreq : quint8 {
        Off = 0,            ///< 关闭发送
        Hz2 = 1,            ///< 2Hz
        Hz4 = 2,            ///< 4Hz
        Hz5 = 3,            ///< 5Hz
        Hz10 = 4,           ///< 10Hz
        Hz20 = 5,           ///< 20Hz
        Hz50 = 6,           ///< 50Hz
        Hz100 = 7           ///< 100Hz
    };
    
    // ==================== 云台姿态数据结构（含角速度）====================
    /**
     * @brief 完整的云台姿态数据（0x0D响应）
     * 
     * 包含角度和角速度信息，用于更精确的跟踪控制
     */
    struct GimbalAttitudeData {
        // 姿态角度（物理角度，单位：度）
        float yaw = 0.0f;           ///< 偏航角度
        float pitch = 0.0f;         ///< 俯仰角度
        float roll = 0.0f;          ///< 横滚角度
        
        // 陀螺仪角速度（单位：°/s，除以10后的实际值）
        float yawVelocity = 0.0f;   ///< 偏航角速度
        float pitchVelocity = 0.0f; ///< 俯仰角速度
        float rollVelocity = 0.0f;  ///< 横滚角速度
        
        // 是否包含速度数据（0x0E响应只有6字节角度，无速度）
        bool hasVelocity = false;
    };
    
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
    
    /**
     * @brief 解析响应帧
     * @param packet 接收到的数据包
     * @param cmdIdOut 输出：命令ID
     * @param payloadOut 输出：数据载荷（不含头和CRC）
     * @return 解析是否成功（验证STX和CRC）
     */
    static bool parsePacket(const QByteArray& packet, quint8& cmdIdOut, QByteArray& payloadOut);
    
    /**
     * @brief 构造云台转动命令载荷
     * @param panSpeed 水平转速 (-100到100, 负值左转，正值右转)
     * @param tiltSpeed 垂直转速 (-100到100, 负值下转，正值上转)
     * @return 云台转动命令的DATA部分
     */
    static QByteArray buildGimbalTurnPayload(qint16 panSpeed, qint16 tiltSpeed);
    
    /**
     * @brief 构造变焦命令载荷
     * @param zoomSpeed 变焦速度 (-100到100, 负值缩小，正值放大)
     * @return 变焦命令的DATA部分
     */
    static QByteArray buildZoomPayload(qint16 zoomSpeed);
    
    /**
     * @brief 构造系统参数载荷（运动模式）
     * @param motionMode 运动模式 (0=锁定, 1=跟随, 2=FPV)
     * @return 系统参数命令的DATA部分
     */
    static QByteArray buildSystemParamsPayload(int motionMode);
    
    /**
     * @brief 构造视频输出设置载荷（CMD 0x0C, func_type=6/7/8）
     * @param outputMode 视频输出模式 (0=HDMI, 1=CVBS, 2=关闭HDMI/CVBS仅网口输出)
     * @return 视频输出设置命令的DATA部分
     * 
     * 说明：
     * - func_type=6: 设置HDMI视频输出（重启生效）
     * - func_type=7: 设置CVBS视频输出（重启生效）
     * - func_type=8: HDMI/CVBS全部关闭，仅网口输出（重启生效）
     * 
     * 当使用AI跟踪模块时，需要设置为模式2（关闭HDMI/CVBS），
     * 让相机视频只通过网口输出给AI模块
     */
    static QByteArray buildVideoOutputModePayload(int outputMode);
    
    /**
     * @brief 构造编码参数载荷
     * @param codec 编码类型 ("h264" 或 "h265")
     * @param resolution 分辨率 ("1920x1080" 或 "1280x720")
     * @param frameRate 帧率 (1-30)
     * @return 编码参数命令的DATA部分
     */
    static QByteArray buildEncodingParamsPayload(const QString& codec, 
                                                  const QString& resolution, 
                                                  int frameRate);
    
    /**
     * @brief 构造重启命令载荷
     * @param rebootCamera 是否重启相机
     * @param rebootGimbal 是否重启云台
     * @return 重启命令的DATA部分 (0x01=相机, 0x02=云台, 0x03=全部)
     */
    static QByteArray buildRebootPayload(bool rebootCamera, bool rebootGimbal);
    
    /**
     * @brief 构造云台姿态设置命令载荷 (0x0E)
     * @param pitchDeg Pitch角度 (度)
     * @param yawDeg Yaw角度 (度)
     * @param rollDeg Roll角度 (度，通常为0)
     * @return 命令载荷
     * 
     * 协议格式：Pitch(int16) + Yaw(int16) + Roll(int16)，单位0.1°/LSB，小端序
     * Requirements: 3.2
     */
    static QByteArray buildSetGimbalAttitudePayload(float pitchDeg, float yawDeg, float rollDeg = 0.0f);
    
    /**
     * @brief 解析云台姿态ACK (0x0E/0x0D响应) - 简化版本（只返回角度）
     * @param payload ACK载荷
     * @param pitchOut 输出Pitch角度 (度)
     * @param yawOut 输出Yaw角度 (度)
     * @param rollOut 输出Roll角度 (度)
     * @return 解析是否成功
     * Requirements: 3.2
     */
    static bool parseGimbalAttitudeAck(const QByteArray& payload, 
                                        float& pitchOut, float& yawOut, float& rollOut);
    
    /**
     * @brief 解析云台姿态ACK (0x0D响应) - 完整版本（含角速度）
     * @param payload ACK载荷（12字节完整数据）
     * @param dataOut 输出完整姿态数据（含角度和角速度）
     * @return 解析是否成功
     * 
     * 数据格式（0x0D响应，12字节）:
     *   int16_t yaw           - 偏航角度 (÷10=实际度数)
     *   int16_t pitch         - 俯仰角度 (÷10=实际度数)
     *   int16_t roll          - 横滚角度 (÷10=实际度数)
     *   int16_t yaw_velocity  - 陀螺仪偏航角速度 (÷10=实际°/s)
     *   int16_t pitch_velocity- 陀螺仪俯仰角速度 (÷10=实际°/s)
     *   int16_t roll_velocity - 陀螺仪横滚角速度 (÷10=实际°/s)
     */
    static bool parseGimbalAttitudeFull(const QByteArray& payload, GimbalAttitudeData& dataOut);
    
    /**
     * @brief 构造数据流设置命令载荷 (0x25)
     * @param dataType 数据类型 (1=姿态, 2=激光测距, 3=磁编码, 4=电机电压)
     * @param freq 输出频率 (0=关闭, 1=2Hz, 2=4Hz, 3=5Hz, 4=10Hz, 5=20Hz, 6=50Hz, 7=100Hz)
     * @return 命令载荷
     * 
     * 说明：设置后云台会按指定频率主动推送数据，无需轮询
     * 姿态数据推送格式与0x0D响应相同
     */
    static QByteArray buildDataStreamPayload(DataStreamType dataType, DataStreamFreq freq);
    
    /**
     * @brief 便捷方法：设置姿态数据推送频率
     * @param freq 频率枚举
     * @return 命令载荷
     */
    static QByteArray buildAttitudeStreamPayload(DataStreamFreq freq);
    
private:
    /**
     * @brief 计算CRC16校验码
     * @param data 待校验数据
     * @return CRC16值
     */
    static quint16 calculateCRC16(const QByteArray& data);
    
    // CRC16查找表
    static const quint16 CRC16_TABLE[256];
};

} // namespace RCS

#endif // RCS_CAMERA_CODEC_H
