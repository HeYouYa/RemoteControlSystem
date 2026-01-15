#include "GimbalController.h"
#include "CoordinateTransform.h"
#include "../../communication/CommunicationService.h"
#include "../../../domain/devices/camera/codecs/CameraCodec.h"
#include <QThread>
#include <QDebug>
#include <QLoggingCategory>
#include <QCoreApplication>
#include <QElapsedTimer>

Q_LOGGING_CATEGORY(gimbalController, "RCS.GimbalController")

namespace RCS {

GimbalController::GimbalController(CommunicationService* commService,
                                 const QString& connectionId,
                                 const GimbalLimits& limits,
                                 const CameraFOV& fov,
                                 QObject* parent)
    : QObject(parent)
    , m_commService(commService)
    , m_connectionId(connectionId)
    , m_limits(limits)
    , m_fov(fov)
    , m_currentAttitude(0.0f, 0.0f)
    , m_sequenceNumber(0)
    , m_centerThreshold(5.0f)
    , m_attitudeUpdateTime(0)
{
    qCInfo(gimbalController) << "[GimbalController] 初始化"
                             << "连接ID:" << connectionId
                             << "俯仰限位: [" << limits.pitch_min_raw << "," << limits.pitch_max_raw << "]"
                             << "偏航限位: [" << limits.yaw_min_raw << "," << limits.yaw_max_raw << "]"
                             << "FOV:" << fov.horizontal_deg << "°x" << fov.vertical_deg << "°";

    // 如设置环境变量 RCS_PITCH_SWEEP，则在启动后延时触发一次扫测诊断
    if (qEnvironmentVariableIsSet("RCS_PITCH_SWEEP")) {
        qCInfo(gimbalController) << "[GimbalController] 诊断模式：RCS_PITCH_SWEEP 已启用";
        QTimer::singleShot(2000, this, [this]() {
            this->runPitchSweepDiagnostics();
        });
    }
}

GimbalController::~GimbalController()
{
    qCInfo(gimbalController) << "[GimbalController] 析构";
}

// ==================== 姿态控制 ====================

bool GimbalController::moveTo(float pitch, float yaw)
{
    // 应用限位
    applyLimits(pitch, yaw);

    // 高频调用，使用qCDebug避免性能影响
    qCDebug(gimbalController) << "[GimbalController::moveTo]"
                              << "pitch=" << pitch << "°"
                              << "yaw=" << yaw << "°";

    // 构建命令
    QByteArray payload = CameraCodec::buildSetGimbalAttitudePayload(pitch, yaw);
    QByteArray command = CameraCodec::buildCommand(
        CameraCodec::CMD_SET_GIMBAL_ATTITUDE,
        payload,
        m_sequenceNumber++
    );

    return sendCommand(command);
}

bool GimbalController::moveBy(float deltaPitch, float deltaYaw)
{
    float targetPitch = m_currentAttitude.y() + deltaPitch;
    float targetYaw = m_currentAttitude.x() + deltaYaw;
    
    return moveTo(targetPitch, targetYaw);
}

bool GimbalController::moveWithSpeed(float panSpeed, float tiltSpeed)
{
    // 高频调用，使用qCDebug避免性能影响
    qCDebug(gimbalController) << "[GimbalController::moveWithSpeed]"
                              << "panSpeed=" << panSpeed
                              << "tiltSpeed=" << tiltSpeed;

    // 限制速度范围
    qint16 panSpeed16 = static_cast<qint16>(qBound(-100.0f, panSpeed, 100.0f));
    qint16 tiltSpeed16 = static_cast<qint16>(qBound(-100.0f, tiltSpeed, 100.0f));

    // 构建命令
    QByteArray payload = CameraCodec::buildGimbalTurnPayload(panSpeed16, tiltSpeed16);
    QByteArray command = CameraCodec::buildCommand(
        CameraCodec::CMD_SET_GIMBAL_TURN,
        payload,
        m_sequenceNumber++
    );

    return sendCommand(command);
}

bool GimbalController::stop()
{
    qCInfo(gimbalController) << "[GimbalController::stop] 停止云台运动";
    return moveWithSpeed(0, 0);
}

// ==================== 变焦控制 ====================

bool GimbalController::zoom(int direction)
{
    qint8 zoomDir = 0;
    if (direction > 0) {
        zoomDir = 1;  // 放大
    } else if (direction < 0) {
        zoomDir = -1;  // 缩小
    }
    
    qCInfo(gimbalController) << "[GimbalController::zoom] direction=" << zoomDir;
    
    QByteArray payload = CameraCodec::buildZoomPayload(zoomDir);
    QByteArray command = CameraCodec::buildCommand(
        CameraCodec::CMD_SET_MANUAL_ZOOM,
        payload,
        m_sequenceNumber++
    );
    
    return sendCommand(command);
}

// ==================== 目标居中 ====================

GimbalController::CenterTargetResult GimbalController::centerTarget(
    const QRectF& bbox,
    const QSize& screenSize,
    bool waitForCompletion)
{
    CenterTargetResult result;
    result.success = false;
    result.adjustedBbox = bbox;
    result.actualDeltaPitch = 0.0f;
    result.actualDeltaYaw = 0.0f;
    
    qCInfo(gimbalController) << "[GimbalController::centerTarget]"
                             << "bbox:" << bbox
                             << "screenSize:" << screenSize;
    
    // 1. 计算目标中心相对画面中心的像素偏移
    QPointF bboxCenter = CoordinateTransform::rectCenter(bbox);
    QPointF screenCenter(screenSize.width() / 2.0f, screenSize.height() / 2.0f);
    QPointF pixelOffset = bboxCenter - screenCenter;
    
    qCInfo(gimbalController) << "========== 坐标转换详细日志 ==========";
    qCInfo(gimbalController) << "  画面坐标系: Y向下为正 (Qt标准坐标系)";
    qCInfo(gimbalController) << "  bboxCenter.x =" << bboxCenter.x() << "bboxCenter.y =" << bboxCenter.y();
    qCInfo(gimbalController) << "  screenCenter.x =" << screenCenter.x() << "screenCenter.y =" << screenCenter.y();
    qCInfo(gimbalController) << "  pixelOffset.x =" << pixelOffset.x() 
                             << (pixelOffset.x() < 0 ? "(目标在左侧)" : "(目标在右侧)");
    qCInfo(gimbalController) << "  pixelOffset.y =" << pixelOffset.y() 
                             << (pixelOffset.y() < 0 ? "(目标在上方)" : "(目标在下方)");
    
    // 2. 转换为角度偏移
    QPointF fovDegrees(m_fov.horizontal_deg, m_fov.vertical_deg);
    QPointF angleOffset = CoordinateTransform::pixelToAngle(pixelOffset, screenSize, fovDegrees);
    
    float delta_yaw = angleOffset.x();
    float delta_pitch = angleOffset.y(); 
    
    // 3. 检查是否需要居中（偏移小于阈值则跳过）
    float totalOffset = qSqrt(delta_yaw * delta_yaw + delta_pitch * delta_pitch);
    
    if (totalOffset < m_centerThreshold) {
        qCInfo(gimbalController) << "  ✅ 目标已接近中心，跳过居中"
                                 << "(偏移" << totalOffset << "° < 阈值" << m_centerThreshold << "°)";
        result.success = true;
        return result;
    }
    
    // 4. 直接使用缓存的实时姿态（由0x25姿态流持续更新）
    float current_pitch_raw = m_currentAttitude.y();
    float current_yaw_raw = m_currentAttitude.x();
    
    // 检查姿态数据是否有效（是否收到过姿态更新）
    if (m_attitudeUpdateTime == 0) {
        qCWarning(gimbalController) << "  ⚠️ 尚未收到姿态数据，使用默认值(0,0)";
    } else {
        qint64 ageMs = QDateTime::currentMSecsSinceEpoch() - m_attitudeUpdateTime;
        if (ageMs > 3000) {
            qCWarning(gimbalController) << "  ⚠️ 姿态数据较旧(" << ageMs << "ms)，可能不准确";
        }
    }
    
    // 5. 直接在物理角度空间计算目标姿态
    qCInfo(gimbalController) << "========== 目标姿态计算 ==========";
    qCInfo(gimbalController) << "  计算方式: target = current + delta";
    qCInfo(gimbalController) << "  current_pitch =" << current_pitch_raw << "°";
    qCInfo(gimbalController) << "  delta_pitch =" << delta_pitch << "°";
    float target_pitch = current_pitch_raw + delta_pitch;
    float target_yaw = current_yaw_raw + delta_yaw;
    qCInfo(gimbalController) << "  target_pitch (限位前) =" << target_pitch << "°";
    qCInfo(gimbalController) << "  current_yaw =" << current_yaw_raw << "°";
    qCInfo(gimbalController) << "  delta_yaw =" << delta_yaw << "°";
    qCInfo(gimbalController) << "  target_yaw (限位前) =" << target_yaw << "°";
    // 应用物理角度限位
    float target_pitch_before_clamp = target_pitch;
    float target_yaw_before_clamp = target_yaw;
    target_pitch = qBound(m_limits.pitch_min_raw, target_pitch, m_limits.pitch_max_raw);
    target_yaw = qBound(m_limits.yaw_min_raw, target_yaw, m_limits.yaw_max_raw);
    if (target_pitch != target_pitch_before_clamp || target_yaw != target_yaw_before_clamp) {
        qCWarning(gimbalController) << "  ⚠️ 限位约束生效:";
        qCWarning(gimbalController) << "     pitch: " << target_pitch_before_clamp << "° → " << target_pitch << "°";
        qCWarning(gimbalController) << "     yaw: " << target_yaw_before_clamp << "° → " << target_yaw << "°";
    }
    
    // 计算期望的偏移量（用于日志，实际偏移量在等待后根据姿态反馈计算）
    float expectedDeltaPitch = target_pitch - current_pitch_raw;
    float expectedDeltaYaw = target_yaw - current_yaw_raw;
    
    qCInfo(gimbalController) << "========== 最终发送值 ==========";
    qCInfo(gimbalController) << "  目标姿态: pitch=" << target_pitch << "° yaw=" << target_yaw << "°";
    qCInfo(gimbalController) << "  期望偏移量: delta_pitch=" << expectedDeltaPitch << "° delta_yaw=" << expectedDeltaYaw << "°";
    // 6. 发送云台姿态控制命令
    if (!moveTo(target_pitch, target_yaw)) {
        result.errorMessage = "云台控制命令发送失败";
        qCWarning(gimbalController) << "  ❌" << result.errorMessage;
        return result;
    }
    
    // 7. 等待云台移动到位（使用非阻塞等待，避免UI冻结）
    float final_pitch = current_pitch_raw;
    float final_yaw = current_yaw_raw;
    
    if (waitForCompletion) {
        // 根据移动角度估算等待时间（1°约120ms，更保守）
        int estimated_time_ms = static_cast<int>(totalOffset * 120);
        int wait_time_ms = qMin(estimated_time_ms, 3000);  // 最多等3秒
        wait_time_ms += 200;  // 额外稳定延时
        
        qCInfo(gimbalController) << "  ⏳ 等待云台移动到位（" << wait_time_ms << "ms）...";
        
        // 使用非阻塞等待，同时监控实时姿态反馈
        const float pitch_tol_deg = 1.5f;  // 俯仰容差
        const float yaw_tol_deg = 1.0f;    // 偏航容差
        QElapsedTimer waitTimer;
        waitTimer.start();
        
        while (waitTimer.elapsed() < wait_time_ms) {
            QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
            
            // 检查实时姿态是否已到达目标位置
            float current_pitch = m_currentAttitude.y();
            float current_yaw = m_currentAttitude.x();
            float pitch_error = qAbs(current_pitch - target_pitch);
            float yaw_error = qAbs(current_yaw - target_yaw);
            
            if (pitch_error <= pitch_tol_deg && yaw_error <= yaw_tol_deg) {
                qCInfo(gimbalController) << "  ✅ 云台已到达目标位置"
                                         << "pitch=" << current_pitch << "° yaw=" << current_yaw << "°"
                                         << "耗时:" << waitTimer.elapsed() << "ms";
                break;
            }
            
            QThread::msleep(20);
        }
        
        // 获取云台实际到达的姿态
        final_pitch = m_currentAttitude.y();
        final_yaw = m_currentAttitude.x();
        qCInfo(gimbalController) << "  最终姿态: pitch=" << final_pitch << "° yaw=" << final_yaw << "°";
    }
    
    // 8. 使用云台实际移动量来计算跟踪框的新位置（而非期望值）
    result.actualDeltaPitch = final_pitch - current_pitch_raw;
    result.actualDeltaYaw = final_yaw - current_yaw_raw;
    
    qCInfo(gimbalController) << "  实际移动量（基于姿态反馈）: delta_pitch=" << result.actualDeltaPitch 
                             << "° delta_yaw=" << result.actualDeltaYaw << "°";
    
    QPointF actualAngleOffset(result.actualDeltaYaw, result.actualDeltaPitch);
    QPointF pixelShift = CoordinateTransform::angleToPixel(actualAngleOffset, screenSize, fovDegrees);
    
    qCInfo(gimbalController) << "  反向计算跟踪框偏移:" << pixelShift;
    
    // 更新跟踪框位置（整体平移，保持尺寸不变）
    result.adjustedBbox = bbox;
    result.adjustedBbox.translate(-pixelShift.x(), -pixelShift.y());
    
    // 确保跟踪框仍在画面内（使用translate保持尺寸不变）
    if (result.adjustedBbox.left() < 0) {
        result.adjustedBbox.translate(-result.adjustedBbox.left(), 0);
    }
    if (result.adjustedBbox.top() < 0) {
        result.adjustedBbox.translate(0, -result.adjustedBbox.top());
    }
    if (result.adjustedBbox.right() > screenSize.width()) {
        result.adjustedBbox.translate(screenSize.width() - result.adjustedBbox.right(), 0);
    }
    if (result.adjustedBbox.bottom() > screenSize.height()) {
        result.adjustedBbox.translate(0, screenSize.height() - result.adjustedBbox.bottom());
    }
    
    qCInfo(gimbalController) << "  ✅ 目标居中完成"
                             << "原始bbox:" << bbox
                             << "→ 调整后:" << result.adjustedBbox;
    
    result.success = true;
    return result;
}

// ==================== 状态查询 ====================

void GimbalController::requestAttitude()
{
    qCDebug(gimbalController) << "[GimbalController::requestAttitude] 查询云台姿态";
    
    QByteArray command = CameraCodec::buildCommand(
        CameraCodec::CMD_GET_GIMBAL_ATTITUDE,
        QByteArray(),
        m_sequenceNumber++
    );
    
    sendCommand(command);
}

void GimbalController::updateAttitude(float pitch, float yaw)
{
    m_currentAttitude = QPointF(yaw, pitch);
    m_attitudeUpdateTime = QDateTime::currentMSecsSinceEpoch();
    
    emit attitudeUpdated(pitch, yaw);
}

// ==================== 私有方法 ====================

void GimbalController::applyLimits(float& pitch, float& yaw)
{
    float original_pitch = pitch;
    float original_yaw = yaw;
    
    // 直接在物理角度空间应用限位
    pitch = qBound(m_limits.pitch_min_raw, pitch, m_limits.pitch_max_raw);
    yaw = qBound(m_limits.yaw_min_raw, yaw, m_limits.yaw_max_raw);
    if (pitch != original_pitch || yaw != original_yaw) {
        qCDebug(gimbalController) << "  应用限位约束:"
                                  << "pitch" << original_pitch << "→" << pitch
                                  << "yaw" << original_yaw << "→" << yaw;
    }
}

bool GimbalController::sendRawAttitude(float pitch, float yaw)
{
    // 诊断模式：完全绕过限位检查，直接发送原始值以测试硬件响应
    // 用于测试云台真实的物理限位和行为
    
    QByteArray payload = CameraCodec::buildSetGimbalAttitudePayload(pitch, yaw);
    QByteArray command = CameraCodec::buildCommand(
        CameraCodec::CMD_SET_GIMBAL_ATTITUDE,
        payload,
        m_sequenceNumber++
    );
    return sendCommand(command);
}

bool GimbalController::sendCommand(const QByteArray& command)
{
    if (!m_commService) {
        qCCritical(gimbalController) << "[GimbalController] CommunicationService为空";
        return false;
    }
    
    if (m_connectionId.isEmpty()) {
        qCCritical(gimbalController) << "[GimbalController] 连接ID为空";
        return false;
    }
    
    CommunicationMessage message;
    message.messageId = QString("gimbal_%1").arg(QDateTime::currentMSecsSinceEpoch());
    message.type = MessageType::Command;
    message.priority = MessagePriority::Normal;
    message.payload = command;
    message.timestamp = QDateTime::currentDateTime();
    
    bool success = m_commService->sendMessage(m_connectionId, message);
    
    if (!success) {
        qCWarning(gimbalController) << "[GimbalController] 命令发送失败";
    }
    
    return success;
}

// ==================== 诊断方法 ====================

void GimbalController::runPitchSweepDiagnostics()
{
    qCInfo(gimbalController) << "[GimbalController::runPitchSweepDiagnostics] 开始原始Pitch扫测";

    // 检查是否只在特定连接上运行诊断（默认仅 UDP_CAM01）
    QString targetConnection = qEnvironmentVariable("RCS_PITCH_SWEEP_CONNECTION", "UDP_CAM01");
    if (m_connectionId != targetConnection) {
        qCInfo(gimbalController) << "  跳过诊断（目标连接：" << targetConnection << "，当前：" << m_connectionId << "）";
        return;
    }

    // 使用实时姿态作为参考yaw
    float curPitch = m_currentAttitude.y();
    float curYaw = m_currentAttitude.x();
    qCInfo(gimbalController) << "  当前姿态: pitch=" << curPitch << "° yaw=" << curYaw << "°";

    QVector<float> testPitches;
    // 测试范围：物理角度 -25° → 90°（步长 5°）
    for (float p = -25.0f; p <= 90.0f; p += 5.0f) {
        testPitches.append(p);
    }
    qCInfo(gimbalController) << "  测试范围（物理角度）: -25° → +90°，步长 5°，共" << testPitches.size() << "个测试点";

    int idx = 0;
    for (float p : testPitches) {
        float pitchToSend = p;
        float yawToSend = curYaw; // 保持yaw不变

        qCInfo(gimbalController) << "  ▶️ 测试#" << (++idx) << " 发送: pitch=" << pitchToSend << "° yaw=" << yawToSend << "°";
        
        if (!sendRawAttitude(pitchToSend, yawToSend)) {
            qCWarning(gimbalController) << "    ❌ 发送失败，跳过";
            continue;
        }

        // 等待云台响应并监控实时姿态反馈
        QElapsedTimer t; t.start();
        while (t.elapsed() < 1500) {
            QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
            QThread::msleep(10);
        }

        // 读取实时姿态反馈
        float fbPitch = m_currentAttitude.y();
        float fbYaw = m_currentAttitude.x();
        qCInfo(gimbalController) << "    ✅ 反馈: pitch=" << fbPitch << "° yaw=" << fbYaw << "°";

        // 小间隔避免过快
        QThread::msleep(200);
    }

    qCInfo(gimbalController) << "[GimbalController::runPitchSweepDiagnostics] 扫测完成";
}

} // namespace RCS
