#ifndef RCS_CAMERA_RESPONSE_PARSER_H
#define RCS_CAMERA_RESPONSE_PARSER_H

#include <QByteArray>
#include <QString>
#include <QVector>

namespace RCS {

/**
 * @brief 解析出的单个数据包
 */
struct ParsedPacket {
    quint8 cmdId = 0;
    QByteArray payload;
    bool valid = false;
};

/**
 * @brief 相机UDP响应解析结果
 * 
 * 包含解析后的各种设备信息和状态数据
 */
struct CameraResponseData {
    // 命令类型
    quint8 cmdId = 0;
    bool valid = false;
    
    // === 固件版本 (CMD 0x01) ===
    QString cameraFirmwareVer;
    QString gimbalFirmwareVer;
    
    // === 硬件ID (CMD 0x02) ===
    QString hardwareId;
    
    // === 系统信息 (CMD 0x03) ===
    int motionMode = -1;
    QString mountingDirection;
    
    // === 编码参数 (CMD 0x21) ===
    int videoFrameRate = -1;
    
    // === 变倍信息 (CMD 0x16, 0x18) ===
    float zoomMax = -1.0f;
    float currentZoom = -1.0f;
    
    // === 云台姿态 (CMD 0x0D, 0x0E, 0x25主动推送) ===
    float pitch = 0.0f;
    float yaw = 0.0f;
    float roll = 0.0f;
    bool hasAttitude = false;
    
    // ⭐ 新增：角速度数据（仅0x0D完整响应包含）
    float pitchVelocity = 0.0f;  ///< 俯仰角速度 (°/s)
    float yawVelocity = 0.0f;    ///< 偏航角速度 (°/s)
    float rollVelocity = 0.0f;   ///< 横滚角速度 (°/s)
    bool hasVelocity = false;    ///< 是否包含角速度数据
    
    // === 数据流设置响应 (CMD 0x25) ===
    int dataStreamType = -1;  // 1=姿态, 2=激光, 3=磁编码, 4=电机电压
};

/**
 * @brief 相机UDP响应解析器
 * 
 * 无状态的工具类，负责解析相机返回的各种UDP响应包。
 * 将解析逻辑与业务逻辑分离，提高代码可测试性和可维护性。
 * 
 * 支持的命令类型：
 * - 0x01: 固件版本
 * - 0x02: 硬件ID
 * - 0x03: 系统信息
 * - 0x0D: 云台姿态查询响应 / 主动推送姿态数据
 * - 0x0E: 云台姿态设置响应
 * - 0x16: 最大变倍
 * - 0x18: 当前变倍
 * - 0x21: 编码参数
 * - 0x25: 数据流设置响应
 */
class CameraResponseParser {
public:
    /**
     * @brief 解析UDP数据流（支持粘包）
     * @param data 原始UDP数据
     * @return 解析出的数据包列表
     * 
     * 支持一次接收多个数据包（粘包），会循环查找 STX (0x55 0x66) 
     * 并提取所有完整的数据包
     */
    static QVector<ParsedPacket> parsePacketStream(const QByteArray& data);
    
    /**
     * @brief 解析UDP响应包
     * @param cmdId 命令ID
     * @param payload 数据载荷
     * @return 解析结果
     */
    static CameraResponseData parse(quint8 cmdId, const QByteArray& payload);
    
    // === 各命令类型的专用解析方法 ===
    
    /**
     * @brief 解析固件版本响应 (CMD 0x01)
     * @param payload 数据载荷 (至少8字节)
     * @param cameraVer 输出：相机固件版本
     * @param gimbalVer 输出：云台固件版本
     * @return 解析成功返回true
     */
    static bool parseFirmwareVersion(const QByteArray& payload, 
                                     QString& cameraVer, QString& gimbalVer);
    
    /**
     * @brief 解析硬件ID响应 (CMD 0x02)
     * @param payload 数据载荷 (至少10字节)
     * @param hardwareId 输出：硬件ID (包含设备类型前缀)
     * @return 解析成功返回true
     */
    static bool parseHardwareId(const QByteArray& payload, QString& hardwareId);
    
    /**
     * @brief 解析系统信息响应 (CMD 0x03)
     * @param payload 数据载荷 (至少6字节)
     * @param motionMode 输出：运动模式
     * @param mountingDirection 输出：安装方向
     * @return 解析成功返回true
     */
    static bool parseSystemInfo(const QByteArray& payload, 
                               int& motionMode, QString& mountingDirection);
    
    /**
     * @brief 解析编码参数响应 (CMD 0x21)
     * @param payload 数据载荷 (至少9字节)
     * @param frameRate 输出：帧率
     * @return 解析成功返回true
     */
    static bool parseEncodingParams(const QByteArray& payload, int& frameRate);
    
    /**
     * @brief 解析最大变倍响应 (CMD 0x16)
     * @param payload 数据载荷 (至少2字节)
     * @param zoomMax 输出：最大变倍
     * @return 解析成功返回true
     */
    static bool parseZoomMax(const QByteArray& payload, float& zoomMax);
    
    /**
     * @brief 解析当前变倍响应 (CMD 0x18)
     * @param payload 数据载荷 (至少2字节)
     * @param currentZoom 输出：当前变倍
     * @return 解析成功返回true
     */
    static bool parseCurrentZoom(const QByteArray& payload, float& currentZoom);
    
    /**
     * @brief 解析云台姿态响应 (CMD 0x0D/0x0E)
     * @param payload 数据载荷 (4或6字节)
     * @param pitch 输出：俯仰角(度)
     * @param yaw 输出：偏航角(度)
     * @param roll 输出：横滚角(度)
     * @return 解析成功返回true
     */
    static bool parseGimbalAttitude(const QByteArray& payload,
                                   float& pitch, float& yaw, float& roll);
    
private:
    /**
     * @brief 获取硬件ID对应的设备类型名称
     * @param productCode 产品代码 (2字节)
     * @return 设备类型名称
     */
    static QString getDeviceTypeName(const QString& productCode);
};

} // namespace RCS

#endif // RCS_CAMERA_RESPONSE_PARSER_H
