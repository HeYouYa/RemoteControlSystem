#ifndef RCS_CAMERAS_VIEWMODEL_H
#define RCS_CAMERAS_VIEWMODEL_H

#include "../base/BaseMultiDeviceViewModel.h"
#include "../../common/types/CoreTypes.h"
#include <QQuickImageProvider>
#include <QImage>
#include <QMutex>
#include <QMap>
#include <QRectF>

class QQmlApplicationEngine;

namespace RCS {

// 前向声明
class CameraService;

/**
 * @brief 相机图像提供器
 * 
 * 为 QML 提供相机视频帧的 ImageProvider
 * 每个相机对应一个 ImageProvider 实例
 */
class CameraImageProvider : public QQuickImageProvider
{
public:
    explicit CameraImageProvider();
    ~CameraImageProvider() override = default;
    
    /**
     * @brief 请求图像（QML 调用）
     * @param id 图像ID（如 "frame"）
     * @param size 返回的图像尺寸
     * @param requestedSize 请求的尺寸
     * @return 当前视频帧
     */
    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;
    
    /**
     * @brief 更新视频帧
     * @param frame 新的视频帧
     */
    void updateFrame(const QImage& frame);
    
    /**
     * @brief 获取当前帧
     * @return 当前视频帧的副本
     */
    QImage currentFrame() const;
    
private:
    QImage m_currentFrame;      ///< 当前视频帧
    mutable QMutex m_mutex;     ///< 线程安全互斥锁
};


/**
 * @brief 多相机管理 ViewModel
 * 
 * 继承 BaseMultiDeviceViewModel，管理 2 个相机的状态和控制
 * 提供统一的多相机管理接口：
 * - 状态查询（单个/全部）
 * - 视频流控制（启动/停止/暂停/恢复）
 * - PTZ 云台控制
 * - 录制控制
 * - 视频帧更新
 * 
 * 与 DeviceStatusViewModel 的职责划分：
 * - DeviceStatusViewModel: 聚合连接状态和计数
 * - CamerasViewModel: 详细状态和控制
 */
class CamerasViewModel : public BaseMultiDeviceViewModel
{
    Q_OBJECT
    
    // ========== 兼容旧属性 ==========
    Q_PROPERTY(QVariantList cameraStates READ cameraStates NOTIFY cameraStatesChanged)
    
    // ========== AI跟踪属性 ==========
    Q_PROPERTY(bool isSelectionMode READ isSelectionMode NOTIFY selectionModeChanged)
    
    // 当前活动相机的跟踪属性 (Requirements: 7.1, 7.2, 7.3, 7.4)
    Q_PROPERTY(bool isTracking READ isTracking NOTIFY trackingStatusChanged)
    Q_PROPERTY(QString trackingStatus READ trackingStatus NOTIFY trackingStatusChanged)
    Q_PROPERTY(QRectF trackingBox READ trackingBox NOTIFY trackingBoxChanged)
    Q_PROPERTY(qreal trackingConfidence READ trackingConfidence NOTIFY trackingConfidenceChanged)
    
public:
    explicit CamerasViewModel(QObject* parent = nullptr);
    ~CamerasViewModel() override;
    
    // ========== 常量 ==========
    static constexpr int CAMERA_COUNT = 2;
    
    // ========== 依赖注入 ==========
    
    /**
     * @brief 设置相机服务
     * @param service 相机服务实例
     */
    void setCameraService(CameraService* service);

    // ========== 重写基类方法 ==========
    
    /**
     * @brief 初始化 ViewModel（特殊：需要 QML 引擎注册 ImageProvider）
     * @param engine QML 引擎（用于注册 ImageProvider）
     */
    void initialize(QQmlApplicationEngine* engine = nullptr);
    
    void cleanup() override;
    void refreshDevices() override;
    
    // ========== 兼容旧 API ==========

    /**
     * @brief 获取指定相机的状态 (兼容旧API)
     * @param cameraId 相机ID (1-2)
     * @return 相机状态对象，无效ID返回空 QVariantMap
     */
    Q_INVOKABLE QVariantMap getCameraState(int cameraId) const;
    
    /**
     * @brief 获取所有相机状态列表 (兼容旧API)
     * @return 包含 2 个相机状态的 QVariantList
     */
    QVariantList cameraStates() const { return deviceStates(); }
    
    // ========== 视频流控制 ==========
    
    /**
     * @brief 启动视频流
     * @param cameraId 相机ID (1-2)
     */
    Q_INVOKABLE void startVideoStream(int cameraId);
    
    /**
     * @brief 停止视频流
     * @param cameraId 相机ID (1-2)
     */
    Q_INVOKABLE void stopVideoStream(int cameraId);
    
    /**
     * @brief 暂停视频流
     * @param cameraId 相机ID (1-2)
     */
    Q_INVOKABLE void pauseVideoStream(int cameraId);
    
    /**
     * @brief 恢复视频流
     * @param cameraId 相机ID (1-2)
     */
    Q_INVOKABLE void resumeVideoStream(int cameraId);
    
    // ========== PTZ 云台控制 ==========
    
    /**
     * @brief 控制云台
     * @param cameraId 相机ID (1-2)
     * @param pan 水平转速 (-100 到 100)
     * @param tilt 垂直转速 (-100 到 100)
     * @param zoom 缩放速度 (-100 到 100)
     */
    Q_INVOKABLE void controlPTZ(int cameraId, int pan, int tilt, int zoom);
    
    /**
     * @brief 停止云台运动
     * @param cameraId 相机ID (1-2)
     */
    Q_INVOKABLE void stopPTZ(int cameraId);
    
    /**
     * @brief 重置云台位置
     * @param cameraId 相机ID (1-2)
     */
    Q_INVOKABLE void resetPTZ(int cameraId);
    
    // ========== 录制控制 ==========
    
    /**
     * @brief 开始录制
     * @param cameraId 相机ID (1-2)
     */
    Q_INVOKABLE void startRecording(int cameraId);
    
    /**
     * @brief 停止录制
     * @param cameraId 相机ID (1-2)
     */
    Q_INVOKABLE void stopRecording(int cameraId);
    
    // ========== 变焦控制 ==========
    
    /**
     * @brief 放大变焦
     * @param cameraId 相机ID (1-2)
     * Requirements: 4.6
     */
    Q_INVOKABLE void zoomIn(int cameraId);
    
    /**
     * @brief 缩小变焦
     * @param cameraId 相机ID (1-2)
     * Requirements: 4.7
     */
    Q_INVOKABLE void zoomOut(int cameraId);
    
    /**
     * @brief 停止变焦
     * @param cameraId 相机ID (1-2)
     * Requirements: 4.8
     */
    Q_INVOKABLE void zoomStop(int cameraId);
    
    // ========== 设备控制 ==========
    
    /**
     * @brief 重启相机
     * @param cameraId 相机ID (1-2)
     * Requirements: 5.5
     */
    Q_INVOKABLE void rebootCamera(int cameraId);
    
    /**
     * @brief 重启云台
     * @param cameraId 相机ID (1-2)
     * Requirements: 5.6
     */
    Q_INVOKABLE void rebootGimbal(int cameraId);
    
    /**
     * @brief 刷新设备信息
     * @param cameraId 相机ID (1-2)
     * Requirements: 6.2
     */
    Q_INVOKABLE void refreshDeviceInfo(int cameraId);
    
    // ========== AI跟踪控制 ==========
    
    /**
     * @brief 启动AI跟踪
     * @param cameraId 相机ID (1-2)
     * @param x 框选区域左上角X坐标
     * @param y 框选区域左上角Y坐标
     * @param width 框选区域宽度
     * @param height 框选区域高度
     * @return 是否成功启动
     */
    Q_INVOKABLE bool startTracking(int cameraId, qreal x, qreal y, qreal width, qreal height);
    
    /**
     * @brief 停止AI跟踪
     * @param cameraId 相机ID (1-2)
     * @return 是否成功停止
     */
    Q_INVOKABLE bool stopTracking(int cameraId);
    
    /**
     * @brief 进入框选模式
     * @param cameraId 相机ID
     */
    Q_INVOKABLE void enterSelectionMode(int cameraId);
    
    /**
     * @brief 退出框选模式
     * @param cameraId 相机ID
     */
    Q_INVOKABLE void exitSelectionMode(int cameraId);
    
    /**
     * @brief 检查是否在框选模式
     */
    bool isSelectionMode() const;
    
    /**
     * @brief 获取跟踪状态
     * @param cameraId 相机ID
     * @return 跟踪状态字符串 (idle/selecting/tracking/lost)
     */
    Q_INVOKABLE QString getTrackingState(int cameraId) const;
    
    /**
     * @brief 获取跟踪框坐标
     * @param cameraId 相机ID
     * @return 跟踪框 {x, y, width, height}
     */
    Q_INVOKABLE QVariantMap getTrackingBox(int cameraId) const;
    
    // ========== 当前活动相机跟踪属性访问器 (Requirements: 7.1, 7.2, 7.3, 7.4) ==========
    
    /**
     * @brief 检查当前活动相机是否正在跟踪
     * @return true 如果正在跟踪
     */
    bool isTracking() const;
    
    /**
     * @brief 获取当前活动相机的跟踪状态
     * @return 跟踪状态字符串 (idle/tracking/lost)
     */
    QString trackingStatus() const;
    
    /**
     * @brief 获取当前活动相机的跟踪框
     * @return 跟踪框矩形
     */
    QRectF trackingBox() const;
    
    /**
     * @brief 获取当前活动相机的跟踪置信度
     * @return 置信度 (0.0-1.0)
     */
    qreal trackingConfidence() const;
    
    /**
     * @brief 设置当前活动相机ID
     * @param cameraId 相机ID (1-2)
     */
    Q_INVOKABLE void setActiveCameraId(int cameraId);
    
signals:
    // 兼容旧信号
    void cameraStatesChanged();
    void cameraStateChanged(int cameraId);
    
    /**
     * @brief 视频帧更新信号
     * @param cameraId 相机ID
     */
    void videoFrameUpdated(int cameraId);
    
    // ========== AI跟踪信号 ==========
    
    /**
     * @brief 跟踪目标更新信号
     * @param cameraId 相机ID
     * @param box 跟踪框 {x, y, width, height, confidence}
     */
    void trackingUpdated(int cameraId, QVariantMap box);
    
    /**
     * @brief 跟踪丢失信号
     * @param cameraId 相机ID
     */
    void trackingLost(int cameraId);
    
    /**
     * @brief 框选模式变化信号
     */
    void selectionModeChanged();
    
    /**
     * @brief 跟踪状态变化信号
     * @param cameraId 相机ID
     * @param state 新状态 (idle/selecting/tracking/lost)
     */
    void trackingStateChanged(int cameraId, QString state);
    
    // ========== 当前活动相机跟踪属性变化信号 (Requirements: 7.1, 7.2, 7.3, 7.4) ==========
    
    /**
     * @brief 跟踪状态变化信号（当前活动相机）
     */
    void trackingStatusChanged();
    
    /**
     * @brief 跟踪框变化信号（当前活动相机）
     */
    void trackingBoxChanged();
    
    /**
     * @brief 跟踪置信度变化信号（当前活动相机）
     */
    void trackingConfidenceChanged();
    
protected:
    /**
     * @brief 创建默认相机状态
     * @param deviceId 设备ID (0-1)
     * @return 默认状态 QVariantMap
     */
    QVariantMap createDefaultDeviceState(int deviceId) const override;
    
private slots:
    /**
     * @brief 处理相机状态变化
     * @param cameraId 相机ID
     * @param info 相机状态信息
     */
    void onCameraStateChanged(quint8 cameraId, const CameraInfo& info);
    
    /**
     * @brief 处理视频帧接收
     * @param cameraId 相机ID
     * @param frame 视频帧
     */
    void onVideoFrameReceived(quint8 cameraId, const QImage& frame);
    
    /**
     * @brief 处理跟踪目标更新
     * @param cameraId 相机ID
     * @param target 跟踪目标信息
     */
    void onTrackingUpdated(quint8 cameraId, const TrackingTarget& target);
    
    /**
     * @brief 处理跟踪丢失
     * @param cameraId 相机ID
     */
    void onTrackingLost(quint8 cameraId);
    
private:
    /**
     * @brief 验证相机ID是否有效
     * @param cameraId 相机ID (1-2)
     * @return true 如果 ID 在 1-2 范围内
     */
    bool isValidCameraId(int cameraId) const;
    
    /**
     * @brief 将相机ID转换为设备索引
     * @param cameraId 相机ID (1-2)
     * @return 设备索引 (0-1)
     */
    int cameraIdToDeviceIndex(int cameraId) const;
    
    /**
     * @brief 将设备索引转换为相机ID
     * @param deviceIndex 设备索引 (0-1)
     * @return 相机ID (1-2)
     */
    int deviceIndexToCameraId(int deviceIndex) const;
    
    /**
     * @brief 将连接状态枚举转换为字符串
     * @param state 连接状态枚举值
     * @return 状态字符串
     */
    QString connectionStateToString(CameraConnectionState state) const;
    
    /**
     * @brief 将视频状态枚举转换为字符串
     * @param state 视频状态枚举值
     * @return 状态字符串
     */
    QString videoStateToString(VideoState state) const;
    
    // ========== 服务依赖 ==========
    CameraService* m_cameraService;
    
    // ========== ImageProvider ==========
    QMap<int, CameraImageProvider*> m_imageProviders;  ///< cameraId -> provider
    QQmlApplicationEngine* m_engine;  ///< QML 引擎引用
    
    // ========== AI跟踪状态 ==========
    QMap<int, QString> m_trackingStates;    ///< cameraId -> state (idle/selecting/tracking/lost)
    QMap<int, QVariantMap> m_trackingBoxes; ///< cameraId -> box {x, y, width, height, confidence}
    int m_selectionModeCameraId = -1;       ///< 当前框选模式的相机ID，-1表示无
    int m_activeCameraId = 1;               ///< 当前活动相机ID (用于属性绑定)
};

} // namespace RCS

#endif // RCS_CAMERAS_VIEWMODEL_H
