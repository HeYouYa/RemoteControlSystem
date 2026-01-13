#pragma once

#include "GimbalLimits.h"
#include "../../../common/types/CoreTypes.h"
#include <QObject>
#include <QString>
#include <QRectF>
#include <QPointF>
#include <QSize>
#include <QDateTime>
#include <memory>

namespace RCS {

// 前向声明
class CommunicationService;

/**
 * @brief 云台控制器
 * 
 * 负责所有与云台控制相关的功能，包括：
 * - 姿态控制（绝对角度、相对速度）
 * - 变焦控制
 * - 目标居中
 * - 坐标转换
 * 
 * 设计目标：
 * - 单一职责：只管理云台控制
 * - 可测试性：易于mock通信层
 * - 可扩展性：支持不同型号云台
 */
class GimbalController : public QObject
{
    Q_OBJECT
    
public:
    /**
     * @brief 目标居中结果
     */
    struct CenterTargetResult {
        bool success;              ///< 是否成功
        QRectF adjustedBbox;       ///< 调整后的跟踪框
        float actualDeltaPitch;    ///< 实际移动的pitch
        float actualDeltaYaw;      ///< 实际移动的yaw
        QString errorMessage;      ///< 错误信息
    };
    
    /**
     * @brief 构造函数
     * @param commService 通信服务
     * @param connectionId UDP连接ID
     * @param limits 云台限位
     * @param fov 相机视场角
     * @param parent 父对象
     */
    explicit GimbalController(CommunicationService* commService,
                             const QString& connectionId,
                             const GimbalLimits& limits,
                             const CameraFOV& fov,
                             QObject* parent = nullptr);
    
    ~GimbalController();
    
    // ==================== 姿态控制 ====================
    
    /**
     * @brief 设置云台绝对姿态
     * @param pitch Pitch角度（度）
     * @param yaw Yaw角度（度）
     * @return 成功返回true
     */
    bool moveTo(float pitch, float yaw);
    
    /**
     * @brief 相对移动云台
     * @param deltaPitch Pitch偏移量（度）
     * @param deltaYaw Yaw偏移量（度）
     * @return 成功返回true
     */
    bool moveBy(float deltaPitch, float deltaYaw);
    
    /**
     * @brief 速度控制云台
     * @param panSpeed 水平速度（-100~100）
     * @param tiltSpeed 垂直速度（-100~100）
     * @return 成功返回true
     */
    bool moveWithSpeed(float panSpeed, float tiltSpeed);
    
    /**
     * @brief 停止云台运动
     */
    bool stop();
    
    // ==================== 变焦控制 ====================
    
    /**
     * @brief 变焦控制
     * @param direction 方向（1=放大, -1=缩小, 0=停止）
     * @return 成功返回true
     */
    bool zoom(int direction);
    
    // ==================== 目标居中 ====================
    
    /**
     * @brief 将目标移动到画面中心
     * @param bbox 目标边界框（画面坐标）
     * @param screenSize 画面尺寸
     * @param waitForCompletion 是否等待移动完成
     * @return 居中结果
     */
    CenterTargetResult centerTarget(const QRectF& bbox,
                                   const QSize& screenSize,
                                   bool waitForCompletion = true);
    
    // ==================== 状态查询 ====================
    
    /**
     * @brief 请求云台姿态
     */
    void requestAttitude();
    
    /**
     * @brief 获取当前姿态（缓存值）
     * @return (pitch, yaw)
     */
    QPointF getCurrentAttitude() const { return m_currentAttitude; }
    
    /**
     * @brief 更新当前姿态（由外部响应处理器调用）
     */
    void updateAttitude(float pitch, float yaw);
    
    // ==================== 配置 ====================
    
    /**
     * @brief 设置云台限位
     */
    void setLimits(const GimbalLimits& limits) { m_limits = limits; }
    
    /**
     * @brief 获取云台限位
     */
    GimbalLimits getLimits() const { return m_limits; }
    
    /**
     * @brief 设置相机视场角
     */
    void setFOV(const CameraFOV& fov) { m_fov = fov; }
    
    /**
     * @brief 获取相机视场角
     */
    CameraFOV getFOV() const { return m_fov; }
    
    /**
     * @brief 设置目标居中阈值（度）
     */
    void setCenterThreshold(float threshold) { m_centerThreshold = threshold; }
    
signals:
    /**
     * @brief 姿态更新信号
     */
    void attitudeUpdated(float pitch, float yaw);
    
private:
    /**
     * @brief 应用物理角度限位约束
     */
    void applyLimits(float& pitch, float& yaw);

    // 诊断专用：绕过限位直接发送物理 pitch/yaw（0x0E）
    bool sendRawAttitude(float pitch, float yaw);
    
    /**
     * @brief 发送PTZ命令
     */
    bool sendCommand(const QByteArray& command);
    
    /**
     * @brief 等待云台姿态响应（带超时重试）
     * @param pitch 输出：Pitch角度
     * @param yaw 输出：Yaw角度
     * @param timeoutMs 单次查询超时时间（ms）
     * @param maxRetries 最大重试次数
     * @return 成功获取返回true
     */
    bool waitForAttitude(float& pitch, float& yaw, int timeoutMs = 500, int maxRetries = 3);

    // 诊断：在启动后执行一组原始Pitch扫测并记录反馈，用于验证映射
    void runPitchSweepDiagnostics();
    
    // 成员变量
    CommunicationService* m_commService;
    QString m_connectionId;
    GimbalLimits m_limits;
    CameraFOV m_fov;
    QPointF m_currentAttitude;    ///< 当前姿态 (pitch, yaw)
    quint16 m_sequenceNumber;     ///< 命令序列号
    float m_centerThreshold;      ///< 居中阈值（度）
    qint64 m_attitudeUpdateTime;  ///< 姿态更新时间戳（ms）
};

} // namespace RCS
