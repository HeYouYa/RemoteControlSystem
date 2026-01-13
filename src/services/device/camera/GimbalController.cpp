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
    
    qCInfo(gimbalController) << "[GimbalController::moveTo]"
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
    qCInfo(gimbalController) << "[GimbalController::moveWithSpeed]"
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
    
    // 4. 查询当前云台姿态（带超时重试机制）
    float current_pitch_raw = 0.0f;
    float current_yaw_raw = 0.0f;
    bool attitudeReceived = waitForAttitude(current_pitch_raw, current_yaw_raw, 500, 3);
    
    if (!attitudeReceived) {
        // 如果获取姿态失败，使用缓存值并记录警告
        qCWarning(gimbalController) << "  ⚠️ 获取云台姿态超时，使用缓存值";
        current_pitch_raw = m_currentAttitude.y();
        current_yaw_raw = m_currentAttitude.x();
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
    // 计算实际能移动的偏移量（考虑限位后）
    result.actualDeltaPitch = target_pitch - current_pitch_raw;
    result.actualDeltaYaw = target_yaw - current_yaw_raw;
    qCInfo(gimbalController) << "========== 最终发送值 ==========";
    qCInfo(gimbalController) << "  目标姿态: pitch=" << target_pitch << "° yaw=" << target_yaw << "°";
    qCInfo(gimbalController) << "  实际偏移量: delta_pitch=" << result.actualDeltaPitch << "° delta_yaw=" << result.actualDeltaYaw << "°";
    qCInfo(gimbalController) << "  ⚠️ 即将发送给相机，请观察云台实际移动方向是否正确！";
    // 6. 发送云台姿态控制命令
    if (!moveTo(target_pitch, target_yaw)) {
        result.errorMessage = "云台控制命令发送失败";
        qCWarning(gimbalController) << "  ❌" << result.errorMessage;
        return result;
    }
    
    // 7. 等待云台移动到位（使用非阻塞等待，避免UI冻结）
    if (waitForCompletion) {
        // 根据移动角度估算等待时间（1°约120ms，更保守）
        int estimated_time_ms = static_cast<int>(totalOffset * 120);
        int wait_time_ms = qMin(estimated_time_ms, 6000);  // 最多等6秒
        wait_time_ms += 300;  // 额外稳定延时
        
        qCInfo(gimbalController) << "  ⏳ 等待云台移动到位（" << wait_time_ms << "ms）...";
        
        // 使用非阻塞等待，每50ms处理一次事件循环
        QElapsedTimer waitTimer;
        waitTimer.start();
        while (waitTimer.elapsed() < wait_time_ms) {
            QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
            QThread::msleep(20);  // 小延时避免CPU占用过高
        }
    }
    
    // 8. 主动循环查询移动后的最终姿态（验证是否到位）
    qCInfo(gimbalController) << "========== 查询移动后姿态 ==========";
    const int hard_timeout_ms = 8000;           // 最多查询8秒
    const int query_interval_ms = 200;          // 每次查询间隔
    const float pitch_tol_deg = 1.5f;           // 俯仰容差
    const float yaw_tol_deg = 1.0f;             // 偏航容差
    QElapsedTimer pollTimer; pollTimer.start();
    int queries = 0;
    bool reached = false;
    while (pollTimer.elapsed() < hard_timeout_ms) {
        float final_pitch_raw = 0.0f;
        float final_yaw_raw = 0.0f;
        bool ok = waitForAttitude(final_pitch_raw, final_yaw_raw, 1000, 5);
        if (!ok) {
            qCWarning(gimbalController) << "  ⚠️ 姿态查询失败，继续重试";
            QCoreApplication::processEvents(QEventLoop::AllEvents, query_interval_ms);
            QThread::msleep(10);
            continue;
        }
        ++queries;
        float pitch_error = qAbs(final_pitch_raw - target_pitch);
        float yaw_error = qAbs(final_yaw_raw - target_yaw);
        qCInfo(gimbalController) << "  ⏱️ 查询#" << queries
                                 << " 移动后姿态: pitch=" << final_pitch_raw << "° yaw=" << final_yaw_raw << "°"
                                 << " 误差: pitch=" << pitch_error << "° yaw=" << yaw_error << "°";
        if (pitch_error <= pitch_tol_deg && yaw_error <= yaw_tol_deg) {
            reached = true;
            qCInfo(gimbalController) << "  ✅ 云台已到达预期位置 (误差在容差内)";
            break;
        }
        QCoreApplication::processEvents(QEventLoop::AllEvents, query_interval_ms);
        QThread::msleep(20);
    }
    if (!reached) {
        qCWarning(gimbalController) << "  ⚠️ 超时未达到预期位置，后续由AI/用户校验";
    }
    
    // 9. 根据实际移动量反向更新跟踪框坐标
    QPointF actualAngleOffset(result.actualDeltaYaw, result.actualDeltaPitch);
    QPointF pixelShift = CoordinateTransform::angleToPixel(actualAngleOffset, screenSize, fovDegrees);
    
    qCDebug(gimbalController) << "  反向计算跟踪框偏移:" << pixelShift;
    
    // 更新跟踪框位置（整体平移）
    result.adjustedBbox = bbox;
    result.adjustedBbox.moveLeft(bbox.x() - pixelShift.x());
    result.adjustedBbox.moveTop(bbox.y() - pixelShift.y());
    
    // 确保跟踪框仍在画面内
    if (result.adjustedBbox.left() < 0) result.adjustedBbox.moveLeft(0);
    if (result.adjustedBbox.top() < 0) result.adjustedBbox.moveTop(0);
    if (result.adjustedBbox.right() > screenSize.width())
        result.adjustedBbox.moveRight(screenSize.width());
    if (result.adjustedBbox.bottom() > screenSize.height())
        result.adjustedBbox.moveBottom(screenSize.height());
    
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
    
    qCDebug(gimbalController) << "[GimbalController::updateAttitude]"
                              << "pitch=" << pitch << "° yaw=" << yaw << "°";
    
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

bool GimbalController::waitForAttitude(float& pitch, float& yaw, int timeoutMs, int maxRetries)
{
    qCDebug(gimbalController) << "[GimbalController::waitForAttitude] 开始查询，超时:" 
                              << timeoutMs << "ms，最大重试:" << maxRetries;
    
    qint64 queryStartTime = QDateTime::currentMSecsSinceEpoch();
    
    for (int retry = 0; retry < maxRetries; ++retry) {
        // 记录本次查询前的时间戳
        qint64 beforeQuery = QDateTime::currentMSecsSinceEpoch();
        
        // 发送姿态查询命令
        requestAttitude();
        
        // 等待响应，使用非阻塞方式
        QElapsedTimer waitTimer;
        waitTimer.start();
        
        while (waitTimer.elapsed() < timeoutMs) {
            // 处理事件循环，让响应有机会被处理
            QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
            
            // 检查是否收到了新的姿态更新
            if (m_attitudeUpdateTime > beforeQuery) {
                // 收到新响应
                pitch = m_currentAttitude.y();
                yaw = m_currentAttitude.x();
                
                qCDebug(gimbalController) << "  ✅ 收到姿态响应（重试" << retry << "）:"
                                          << "pitch=" << pitch << "° yaw=" << yaw << "°"
                                          << "耗时:" << (QDateTime::currentMSecsSinceEpoch() - queryStartTime) << "ms";
                return true;
            }
            
            QThread::msleep(10);  // 小延时避免CPU占用过高
        }
        
        qCDebug(gimbalController) << "  ⏱️ 第" << (retry + 1) << "次查询超时，重试...";
    }
    
    qCWarning(gimbalController) << "  ❌ 姿态查询失败，已重试" << maxRetries << "次";
    return false;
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

    // 先获取当前姿态作为参考yaw
    float curPitch = 0.0f, curYaw = 0.0f;
    if (!waitForAttitude(curPitch, curYaw, 1000, 5)) {
        qCWarning(gimbalController) << "  ⚠️ 无法获取当前姿态，使用缓存 yaw";
        curPitch = m_currentAttitude.y();
        curYaw = m_currentAttitude.x();
    }
    qCInfo(gimbalController) << "  当前姿态(raw): pitch=" << curPitch << "° yaw=" << curYaw << "°";

    QVector<float> testPitches;
    // 测试范围：物理角度 -25° → 90°（步长 5°）
    // 现在使用物理角度，CameraCodec 会自动转换为 raw
    for (float p = -25.0f; p <= 90.0f; p += 5.0f) {
        testPitches.append(p);
    }
    qCInfo(gimbalController) << "  测试范围（物理角度）: -25° → +90°，步长 5°，共" << testPitches.size() << "个测试点";

    int idx = 0;
    for (float p : testPitches) {
        float pitchToSend = p;
        float yawToSend = curYaw; // 保持yaw不变

        qCInfo(gimbalController) << "  ▶️ 测试#" << (++idx) << " 发送（物理）: pitch=" << pitchToSend << "° yaw=" << yawToSend << "°";
        // 诊断场景绕过限位，直接发送原始0x0E（CameraCodec会做physical→raw转换）
        if (!sendRawAttitude(pitchToSend, yawToSend)) {
            qCWarning(gimbalController) << "    ❌ 发送失败，跳过";
            continue;
        }

        // 等待云台响应（增加到 1000ms 以确保云台完成动作）
        QElapsedTimer t; t.start();
        while (t.elapsed() < 1000) {
            QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
            QThread::msleep(10);
        }

        float fbPitch = 0.0f, fbYaw = 0.0f;
        bool ok = waitForAttitude(fbPitch, fbYaw, 1000, 5);
        // 现在 fbPitch 已经是物理角度（CameraCodec 已转换）
        if (ok) {
            qCInfo(gimbalController) << "    ✅ 反馈（物理）: pitch=" << fbPitch << "° yaw=" << fbYaw << "°";
        } else {
            qCWarning(gimbalController) << "    ⚠️ 未能获取反馈";
        }

        // 小间隔避免过快
        QThread::msleep(200);
    }

    qCInfo(gimbalController) << "[GimbalController::runPitchSweepDiagnostics] 扫测完成";
}

} // namespace RCS
