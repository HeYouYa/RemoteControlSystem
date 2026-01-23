#include "ThreeDViewModel.h"
#include "../../services/device/MotorService.h"
#include <QDebug>
#include <QTimer>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QCoreApplication>

namespace RCS {

ThreeDViewModel::ThreeDViewModel(QObject *parent)
    : QObject(parent)
    , m_sceneAdapter(new ThreeDSceneAdapter(this))
    , m_assimpLoader(new AssimpModelLoader(this))
    , m_autoUpdate(true)
{
    setStatus("未初始化");
    
    // 连接适配器信号
    connect(m_sceneAdapter, &ThreeDSceneAdapter::statusChanged,
            this, [this]() {
        setStatus(m_sceneAdapter->status());
    });
    
    // 连接 Assimp 加载器信号
    connect(m_assimpLoader, &AssimpModelLoader::modelLoaded,
            this, [this](bool success, const QString &message) {
        if (success) {
            m_useAssimp = true;
            setStatus(QString("Assimp: %1").arg(message));
            qDebug() << "[ThreeDViewModel] Assimp 模型加载成功:" << message;
        } else {
            qWarning() << "[ThreeDViewModel] Assimp 模型加载失败:" << message;
        }
    });

    // 刷新定时器（3D侧节流/合并）：默认30FPS（33ms）
    // 说明：
    // - 串口反馈可能很快（100Hz），但3D渲染不需要那么快
    // - 30FPS已经足够流畅，且能降低CPU占用
    // - MotorService层已有100ms最小发布间隔（10Hz），所以这里30FPS足够
    m_flushTimer.setInterval(33);
    m_flushTimer.setTimerType(Qt::PreciseTimer);
    connect(&m_flushTimer, &QTimer::timeout, this, &ThreeDViewModel::onFlushTimer);
}

ThreeDViewModel::~ThreeDViewModel()
{
    stopMonitoring();
}

void ThreeDViewModel::setStatus(const QString &status)
{
    if (m_status != status) {
        m_status = status;
        emit statusChanged();
    }
}

void ThreeDViewModel::setAutoUpdate(bool enabled)
{
    if (m_autoUpdate != enabled) {
        m_autoUpdate = enabled;
        emit autoUpdateChanged();
        
        if (enabled) {
            startMonitoring();
            startFlushTimer();
        } else {
            stopMonitoring();
            stopFlushTimer();
        }
    }
}

void ThreeDViewModel::setMotorService(MotorService* motorService)
{
    if (!motorService) {
        qWarning() << "[ThreeDViewModel] setMotorService: motorService is null, operating in manual-only mode";
    }
    m_motorService = motorService;
}



void ThreeDViewModel::initialize()
{
    setStatus("正在初始化3D视图...");
    
    // 暂不加载映射配置，避免卡顿
    // 用户需要时可以手动调用 loadMapping()
    qDebug() << "[ThreeDViewModel] 初始化3D视图（暂不加载映射配置，避免卡顿）";
    
    // 如果启用自动更新，开始监听
    if (m_autoUpdate) {
        startMonitoring();
        startFlushTimer();
    }
    
    setStatus("初始化完成（仅加载模型，未加载映射）");
    emit initialized();
}

void ThreeDViewModel::startMonitoring()
{
    subscribeToEvents();
    setStatus("正在监听设备状态...");
    qDebug() << "[ThreeDViewModel] 开始监听设备状态";
}

void ThreeDViewModel::stopMonitoring()
{
    unsubscribeFromEvents();
    qDebug() << "[ThreeDViewModel] 停止监听设备状态";
}

void ThreeDViewModel::subscribeToEvents()
{
    // 连接 MotorService::motorStateChanged 信号
    if (m_motorService) {
        connect(m_motorService, &MotorService::motorStateChanged,
                this, &ThreeDViewModel::onMotorStateChanged);
        qDebug() << "[ThreeDViewModel] 已连接 MotorService::motorStateChanged 信号";
    } else {
        qWarning() << "[ThreeDViewModel] subscribeToEvents: MotorService is null, motor updates disabled";
    }
}

void ThreeDViewModel::unsubscribeFromEvents()
{
    // 断开 MotorService::motorStateChanged 信号
    if (m_motorService) {
        disconnect(m_motorService, &MotorService::motorStateChanged,
                   this, &ThreeDViewModel::onMotorStateChanged);
        qDebug() << "[ThreeDViewModel] 已断开 MotorService::motorStateChanged 信号";
    }
}

void ThreeDViewModel::onStateChanged(const QString &key, const QVariant &value)
{
    if (!m_autoUpdate) return;
    
    // 解析StateStore的key，例如 "devices.motors.1.position"
    QStringList parts = key.split('.');
    if (parts.size() < 3) return;
    
    if (parts[1] == "motors") {
        int motorId = parts[2].toInt();
        QVariantMap motorState = value.toMap();
        if (motorState.contains("position")) {
            m_sceneAdapter->updateMotorPosition(motorId, motorState["position"].toDouble());
        }
    }
}

void ThreeDViewModel::manualUpdateMotor(int motorId, double position)
{
    m_sceneAdapter->updateMotorPosition(motorId, position);
}

bool ThreeDViewModel::loadMapping(const QString &path)
{
    if (!m_sceneAdapter) return false;
    bool ok = m_sceneAdapter->loadMappingConfig(path);
    if (ok) {
        setStatus(QString("映射配置已加载: %1").arg(path));
        qDebug() << "[ThreeDViewModel] 映射配置加载成功";
        
        // 同步当前电机状态到 3D 模型
        syncAllFromState();
    } else {
        setStatus(QString("映射加载失败: %1").arg(path));
    }
    return ok;
}

void ThreeDViewModel::syncAllFromState()
{
    if (!m_sceneAdapter && !m_useAssimp) return;
    
    // 从 MotorService 获取所有电机状态
    if (m_motorService) {
        QList<quint8> motorIds = m_motorService->getAllMotorIds();
        for (quint8 motorId : motorIds) {
            MotorInfo info = m_motorService->getMotorState(motorId);
            m_pendingMotorPositions[motorId] = info.position;
        }
        qDebug() << "[ThreeDViewModel] syncAllFromState: 同步了" << motorIds.size() << "个电机状态";
    } else {
        qWarning() << "[ThreeDViewModel] syncAllFromState: MotorService is null, skipping motor sync";
    }
    
    // 立即刷新一次，随后交给定时器节流
    flushPending();
    qDebug() << "[ThreeDViewModel] 已完成电机状态同步到3D场景";
}

void ThreeDViewModel::onFlushTimer()
{
    flushPending();
}

void ThreeDViewModel::onMotorStateChanged(quint8 motorId, const MotorInfo& info)
{
    if (!m_autoUpdate) return;
    
    // 从 MotorInfo 提取 position（单位：度）存入 pending queue
    m_pendingMotorPositions[motorId] = info.position;
}

void ThreeDViewModel::startFlushTimer()
{
    if (!m_flushTimer.isActive()) {
        m_flushTimer.start();
    }
}

void ThreeDViewModel::stopFlushTimer()
{
    if (m_flushTimer.isActive()) {
        m_flushTimer.stop();
    }
}

void ThreeDViewModel::flushPending()
{
    // 如果使用 Assimp 加载器，用 Assimp 的方法更新
    if (m_useAssimp && m_assimpLoader) {
        // 使用 Assimp 加载器更新电机位置
        if (!m_pendingMotorPositions.isEmpty()) {
            for (auto it = m_pendingMotorPositions.begin(); it != m_pendingMotorPositions.end(); ++it) {
                int motorId = it.key();
                double position = it.value();
                
                // 死区检查：如果位置变化小于死区阈值，跳过更新
                double lastApplied = m_lastAppliedPositions.value(motorId, position);
                double positionDelta = qAbs(position - lastApplied);
                if (positionDelta < POSITION_DEADBAND) {
                    // 变化太小，跳过更新
                    continue;
                }
                
                // 从配置映射中获取节点信息
                if (m_motorNodeMappings.contains(motorId)) {
                    const auto &mapping = m_motorNodeMappings[motorId];
                    double value = position * mapping.scale + mapping.offset;
                    
                    qDebug() << "[ThreeDViewModel] 更新电机" << motorId 
                             << "节点:" << mapping.nodeName 
                             << "值:" << value;
                    
                    // 根据 transform_type 决定调用旋转还是平移
                    if (mapping.transformType == "translation") {
                        m_assimpLoader->setNodeTranslation(mapping.nodeName, mapping.axis, value);
                    } else {
                        // 默认是 rotation，传递旋转中心偏移量
                        m_assimpLoader->setNodeRotation(mapping.nodeName, mapping.axis, value, mapping.pivotOffset);
                    }
                    
                    // 应用高亮（提示用户该部件在运动）
                    qDebug() << "[ThreeDViewModel] 调用setNodeHighlighted:" << mapping.nodeName;
                    m_assimpLoader->setNodeHighlighted(mapping.nodeName, true);
                    
                    // 保存节点名称，用于后续移除高亮
                    m_motorNodeNames[motorId] = mapping.nodeName;
                    
                    // 重置/启动高亮移除定时器
                    if (!m_highlightTimers.contains(motorId)) {
                        QTimer *timer = new QTimer(this);
                        timer->setSingleShot(true);
                        timer->setInterval(HIGHLIGHT_DURATION_MS);
                        connect(timer, &QTimer::timeout, this, [this, motorId]() {
                            if (m_motorNodeNames.contains(motorId)) {
                                m_assimpLoader->setNodeHighlighted(m_motorNodeNames[motorId], false);
                            }
                        });
                        m_highlightTimers[motorId] = timer;
                    } else {
                        // 停止现有的定时器，避免在连续更新时闪烁
                        m_highlightTimers[motorId]->stop();
                    }
                    m_highlightTimers[motorId]->start();  // 重新启动定时器
                    
                    // 记录已应用的位置
                    m_lastAppliedPositions[motorId] = position;
                }
            }
            m_pendingMotorPositions.clear();
        }
        return;
    }
    
    // 否则使用原有的 SceneAdapter（仅电机）
    if (!m_sceneAdapter) return;
    if (!m_pendingMotorPositions.isEmpty()) {
        for (auto it = m_pendingMotorPositions.begin(); it != m_pendingMotorPositions.end(); ++it) {
            int motorId = it.key();
            double position = it.value();
            
            // 死区检查：如果位置变化小于死区阈值，跳过更新
            double lastApplied = m_lastAppliedPositions.value(motorId, position);
            double positionDelta = qAbs(position - lastApplied);
            if (positionDelta < POSITION_DEADBAND) {
                // 变化太小，跳过更新
                continue;
            }
            
            m_sceneAdapter->updateMotorPosition(motorId, position);
            m_lastAppliedPositions[motorId] = position;
        }
        m_pendingMotorPositions.clear();
    }
}

bool ThreeDViewModel::loadMotorNodeMappings(const QString &configPath)
{
    // 尝试多个路径
    QStringList pathsToTry = {
        configPath,
        QCoreApplication::applicationDirPath() + "/" + configPath,
        QCoreApplication::applicationDirPath() + "/../../../" + configPath,  // build/debug/bin -> 项目根目录
        QCoreApplication::applicationDirPath() + "/../../" + configPath,
        QString("/home/vip/Qt_project/RemoteControlSystem_V2/") + configPath  // 绝对路径备选
    };
    
    QFile file;
    QString usedPath;
    for (const QString &path : pathsToTry) {
        file.setFileName(path);
        if (file.exists()) {
            usedPath = path;
            break;
        }
    }
    
    if (usedPath.isEmpty() || !file.open(QIODevice::ReadOnly)) {
        qWarning() << "[ThreeDViewModel] 无法打开配置文件:" << configPath << "尝试过的路径:" << pathsToTry;
        return false;
    }
    
    qDebug() << "[ThreeDViewModel] 成功打开配置文件:" << usedPath;
    
    QJsonParseError parseError;
    QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parseError);
    file.close();
    
    if (parseError.error != QJsonParseError::NoError) {
        qWarning() << "[ThreeDViewModel] JSON解析错误:" << parseError.errorString();
        return false;
    }
    
    QJsonObject root = doc.object();
    QJsonObject motors = root["motors"].toObject();
    
    m_motorNodeMappings.clear();
    
    for (auto it = motors.begin(); it != motors.end(); ++it) {
        int motorId = it.key().toInt();
        QJsonObject motorConfig = it.value().toObject();
        
        MotorNodeMapping mapping;
        mapping.nodeName = motorConfig["node_name"].toString();
        mapping.transformType = motorConfig["transform_type"].toString("rotation");
        mapping.axis = motorConfig["axis"].toString("z");
        mapping.scale = motorConfig["scale"].toDouble(1.0);
        mapping.offset = motorConfig["offset"].toDouble(0.0);
        
        // 读取旋转中心偏移量（可选，单位：米）
        // 格式: [x, y, z] 或 {"x": ..., "y": ..., "z": ...}
        mapping.pivotOffset = QVector3D(0, 0, 0);
        if (motorConfig.contains("pivot_offset")) {
            QJsonValue pivotOffsetValue = motorConfig["pivot_offset"];
            if (pivotOffsetValue.isArray()) {
                QJsonArray arr = pivotOffsetValue.toArray();
                if (arr.size() >= 3) {
                    mapping.pivotOffset = QVector3D(
                        arr[0].toDouble(),
                        arr[1].toDouble(),
                        arr[2].toDouble()
                    );
                }
            } else if (pivotOffsetValue.isObject()) {
                QJsonObject obj = pivotOffsetValue.toObject();
                mapping.pivotOffset = QVector3D(
                    obj["x"].toDouble(0.0),
                    obj["y"].toDouble(0.0),
                    obj["z"].toDouble(0.0)
                );
            }
        }
        
        m_motorNodeMappings[motorId] = mapping;
        qDebug() << "[ThreeDViewModel] 加载电机映射:" << motorId 
                 << "->" << mapping.nodeName << "轴:" << mapping.axis;
    }
    
    qDebug() << "[ThreeDViewModel] 已加载" << m_motorNodeMappings.size() << "个电机映射";
    return true;
}

bool ThreeDViewModel::loadModelWithAssimp(const QString &modelPath, Qt3DCore::QEntity *parentEntity)
{
    if (!m_assimpLoader) {
        qWarning() << "[ThreeDViewModel] AssimpModelLoader 未初始化";
        return false;
    }
    
    qDebug() << "[ThreeDViewModel] 使用 Assimp 加载模型:" << modelPath;
    bool success = m_assimpLoader->loadModel(modelPath, parentEntity);
    
    if (success) {
        // 模型加载成功后，自动加载电机-节点映射配置
        loadMotorNodeMappings("config/3d_mapping.json");
    }
    
    return success;
}

void ThreeDViewModel::setNodeRotation(const QString &nodeName, const QString &axis, float angle)
{
    if (m_useAssimp && m_assimpLoader) {
        // 查找该节点对应的电机映射配置，获取pivotOffset
        QVector3D pivotOffset(0, 0, 0);
        
        // 遍历映射配置，找到对应的节点
        for (auto it = m_motorNodeMappings.begin(); it != m_motorNodeMappings.end(); ++it) {
            if (it.value().nodeName == nodeName) {
                pivotOffset = it.value().pivotOffset;
                break;
            }
        }
        
        m_assimpLoader->setNodeRotation(nodeName, axis, angle, pivotOffset);
        
        // 应用高亮（提示用户该部件在运动）
        m_assimpLoader->setNodeHighlighted(nodeName, true);
        
        // 停止现有的定时器（如果存在），避免在连续拖拽时闪烁
        if (m_nodeHighlightTimers.contains(nodeName)) {
            m_nodeHighlightTimers[nodeName]->stop();
        } else {
            // 创建新的定时器
            QTimer *timer = new QTimer(this);
            timer->setSingleShot(true);
            timer->setInterval(HIGHLIGHT_DURATION_MS);
            connect(timer, &QTimer::timeout, this, [this, nodeName]() {
                if (m_assimpLoader) {
                    m_assimpLoader->setNodeHighlighted(nodeName, false);
                }
            });
            m_nodeHighlightTimers[nodeName] = timer;
        }
        // 重新启动定时器（延迟500ms后移除高亮）
        m_nodeHighlightTimers[nodeName]->start();
    }
}

void ThreeDViewModel::setNodeTranslation(const QString &nodeName, const QString &axis, float offset)
{
    if (m_useAssimp && m_assimpLoader) {
        m_assimpLoader->setNodeTranslation(nodeName, axis, offset);
        
        // 应用高亮（提示用户该部件在运动）
        m_assimpLoader->setNodeHighlighted(nodeName, true);
        
        // 停止现有的定时器（如果存在），避免在连续拖拽时闪烁
        if (m_nodeHighlightTimers.contains(nodeName)) {
            m_nodeHighlightTimers[nodeName]->stop();
        } else {
            // 创建新的定时器
            QTimer *timer = new QTimer(this);
            timer->setSingleShot(true);
            timer->setInterval(HIGHLIGHT_DURATION_MS);
            connect(timer, &QTimer::timeout, this, [this, nodeName]() {
                if (m_assimpLoader) {
                    m_assimpLoader->setNodeHighlighted(nodeName, false);
                }
            });
            m_nodeHighlightTimers[nodeName] = timer;
        }
        // 重新启动定时器（延迟500ms后移除高亮）
        m_nodeHighlightTimers[nodeName]->start();
    }
}

QString ThreeDViewModel::getMotorNodeName(int motorId) const
{
    if (m_motorNodeMappings.contains(motorId)) {
        return m_motorNodeMappings[motorId].nodeName;
    }
    return QString();
}

QString ThreeDViewModel::getMotorAxis(int motorId) const
{
    if (m_motorNodeMappings.contains(motorId)) {
        return m_motorNodeMappings[motorId].axis;
    }
    return QString("z"); // 默认值
}

QString ThreeDViewModel::getMotorTransformType(int motorId) const
{
    if (m_motorNodeMappings.contains(motorId)) {
        return m_motorNodeMappings[motorId].transformType;
    }
    return QString("rotation"); // 默认值
}

bool ThreeDViewModel::hasMotorMapping(int motorId) const
{
    return m_motorNodeMappings.contains(motorId);
}

} // namespace RCS
