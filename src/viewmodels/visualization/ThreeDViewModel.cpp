#include "ThreeDViewModel.h"
#include "../../services/device/MotorService.h"
#include <QDebug>
#include <QTimer>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QCoreApplication>
#include <QDateTime>
#include <QStandardPaths>
#include <QDir>

namespace RCS {

ThreeDViewModel::ThreeDViewModel(QObject *parent)
    : QObject(parent)
    , m_sceneAdapter(new ThreeDSceneAdapter(this))
    , m_assimpLoader(new AssimpModelLoader(this))
    , m_autoUpdate(true)
    , m_dataLogger(new ThreeDDataLogger(this))
    , m_frameCount(0)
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
    
    // 初始化FPS计时器
    m_fpsTimer.start();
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
    
    // 设置数据记录回调到MotorService
    if (motorService && m_dataLogger) {
        motorService->setDataLoggingCallback([this](quint8 motorId, const MotorInfo& info, 
                                                     const QDateTime& receiveTime, 
                                                     const QDateTime& emitTime) {
            if (m_dataLogger) {
                m_dataLogger->logMotorDataReceived(motorId, info, receiveTime);
                m_dataLogger->logSignalEmitted(motorId, emitTime);
            }
        });
    }
}



void ThreeDViewModel::initialize()
{
    setStatus("正在初始化3D视图...");
    
    // 暂不加载映射配置，避免卡顿
    // 用户需要时可以手动调用 loadMapping()
    
    // 默认启用数据记录（用于论文实验）
    if (m_dataLogger) {
        // 使用项目根目录下的experiment/3D_experiment/data文件夹
        QString projectRoot = QCoreApplication::applicationDirPath();
        // 从bin目录回到项目根目录（build/debug/bin -> 项目根目录）
        QDir projectDir(projectRoot);
        projectDir.cdUp(); // bin -> debug
        projectDir.cdUp(); // debug -> build
        projectDir.cdUp(); // build -> 项目根目录
        
        QString experimentDir = projectDir.absolutePath() + "/experiment/threed_visualization";
        QDir().mkpath(experimentDir + "/data");  // 确保目录存在
        
        QString defaultPath = experimentDir + "/data/3d_experiment_data_" + 
                              QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss") + ".csv";
        m_dataLogger->setDataLoggingEnabled(true, defaultPath);
        qInfo() << "[ThreeDViewModel] 数据记录已自动启用，文件:" << defaultPath;
    }
    
    // 如果启用自动更新，开始监听
    if (m_autoUpdate) {
        startMonitoring();
        startFlushTimer();
    } else {
        qWarning() << "[ThreeDViewModel] autoUpdate=false，不会自动更新";
    }
    
    setStatus("初始化完成（仅加载模型，未加载映射）");
    emit initialized();
}

void ThreeDViewModel::startMonitoring()
{
    subscribeToEvents();
    setStatus("正在监听设备状态...");
}

void ThreeDViewModel::stopMonitoring()
{
    unsubscribeFromEvents();
}

void ThreeDViewModel::subscribeToEvents()
{
    // 连接 MotorService::motorStateChanged 信号
        if (m_motorService) {
            connect(m_motorService, &MotorService::motorStateChanged,
                    this, &ThreeDViewModel::onMotorStateChanged);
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
    } else {
        qWarning() << "[ThreeDViewModel] syncAllFromState: MotorService is null, skipping motor sync";
    }
    
    // 立即刷新一次，随后交给定时器节流
    flushPending();
}

void ThreeDViewModel::onFlushTimer()
{
    // 计算FPS（每秒计算一次）
    m_frameCount++;
    if (m_fpsTimer.elapsed() >= 1000) {
        double fps = (m_frameCount * 1000.0) / m_fpsTimer.elapsed();
        if (m_dataLogger) {
            m_dataLogger->logFPS(fps);
        }
        m_frameCount = 0;
        m_fpsTimer.restart();
    }
    
    flushPending();
}

void ThreeDViewModel::onMotorStateChanged(quint8 motorId, const MotorInfo& info)
{
    if (!m_autoUpdate) return;
    
    // 记录ViewModel接收时间（用于数据记录）
    QDateTime receiveTime = QDateTime::currentDateTime();
    if (m_dataLogger) {
        m_dataLogger->logViewModelReceived(motorId, receiveTime);
    }
    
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
                // 注意：第一次更新时（m_lastAppliedPositions中没有该电机ID），应该强制更新
                // 另外：如果超过强制更新间隔，即使变化小也更新（避免缓慢运动时长期不更新）
                // 但是：如果位置完全没有变化（差值=0），即使强制更新也不更新（避免无意义的高亮）
                bool isFirstUpdate = !m_lastAppliedPositions.contains(motorId);
                double lastApplied = m_lastAppliedPositions.value(motorId, position);
                double positionDelta = qAbs(position - lastApplied);
                
                QDateTime now = QDateTime::currentDateTime();
                QDateTime lastUpdate = m_lastUpdateTime.value(motorId);
                bool shouldForceUpdate = !lastUpdate.isValid() || 
                                        lastUpdate.msecsTo(now) >= FORCE_UPDATE_INTERVAL_MS;
                
                // 如果位置完全没有变化（差值小于死区阈值），即使强制更新也不更新
                if (!isFirstUpdate && positionDelta < POSITION_DEADBAND) {
                    // 位置没变，只更新时间戳（避免频繁强制更新），但不更新模型和高亮
                    if (shouldForceUpdate) {
                        m_lastUpdateTime[motorId] = now;
                    }
                    continue;
                }
                
                if (!isFirstUpdate && !shouldForceUpdate && positionDelta < POSITION_DEADBAND) {
                    // 变化太小，跳过更新（但第一次更新或超过强制更新间隔时必须执行）
                    continue;
                }
                
                // 从配置映射中获取节点信息
                if (m_motorNodeMappings.contains(motorId)) {
                    const auto &mapping = m_motorNodeMappings[motorId];
                    double value = position * mapping.scale + mapping.offset;
                    
                    // 根据 transform_type 决定调用旋转还是平移
                    if (mapping.transformType == "translation") {
                        m_assimpLoader->setNodeTranslation(mapping.nodeName, mapping.axis, value);
                    } else {
                        // 默认是 rotation
                        m_assimpLoader->setNodeRotation(mapping.nodeName, mapping.axis, value);
                    }
                    
                    // 应用高亮（提示用户该部件在运动）
                    // 但是：如果是第一次更新且位置是0或接近0（在死区内），不应用高亮（避免初始化时无意义的高亮）
                    bool shouldHighlight = true;
                    if (isFirstUpdate) {
                        // 第一次更新时，如果位置接近0（在死区内），不应用高亮
                        if (qAbs(position) < POSITION_DEADBAND) {
                            shouldHighlight = false;
                        }
                    } else {
                        // 非第一次更新时，只有在位置有实际变化时才高亮
                        shouldHighlight = (positionDelta >= POSITION_DEADBAND);
                    }
                    
                    if (shouldHighlight) {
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
                    }
                    
                    // 记录已应用的位置和更新时间（只有在真正更新模型后才更新）
                    m_lastAppliedPositions[motorId] = position;
                    m_lastUpdateTime[motorId] = now;
                    
                    // 记录数据（用于论文实验）
                    if (m_dataLogger) {
                        m_dataLogger->logModelUpdate(motorId, position, mapping.nodeName,
                                                     mapping.transformType, mapping.axis,
                                                     mapping.scale, mapping.offset, value,
                                                     false, shouldForceUpdate, now);
                    }
                } else {
                    qWarning() << "[ThreeDViewModel] 电机" << motorId << "没有映射配置，跳过更新";
                }
            }
            m_pendingMotorPositions.clear();
        }
        return;
    }
    
    // 否则使用原有的 SceneAdapter（仅电机）
    if (!m_sceneAdapter) {
        qWarning() << "[ThreeDViewModel] SceneAdapter 为空，无法更新";
        return;
    }
    if (!m_pendingMotorPositions.isEmpty()) {
        for (auto it = m_pendingMotorPositions.begin(); it != m_pendingMotorPositions.end(); ++it) {
            int motorId = it.key();
            double position = it.value();
            
            // 死区检查：如果位置变化小于死区阈值，跳过更新
            // 注意：第一次更新时（m_lastAppliedPositions中没有该电机ID），应该强制更新
            // 另外：如果超过强制更新间隔，即使变化小也更新（避免缓慢运动时长期不更新）
            // 但是：如果位置完全没有变化（差值=0），即使强制更新也不更新（避免无意义的高亮）
            bool isFirstUpdate = !m_lastAppliedPositions.contains(motorId);
            double lastApplied = m_lastAppliedPositions.value(motorId, position);
            double positionDelta = qAbs(position - lastApplied);
            
            QDateTime now = QDateTime::currentDateTime();
            QDateTime lastUpdate = m_lastUpdateTime.value(motorId);
            bool shouldForceUpdate = !lastUpdate.isValid() || 
                                    lastUpdate.msecsTo(now) >= FORCE_UPDATE_INTERVAL_MS;
            
            // 如果位置完全没有变化（差值小于死区阈值），即使强制更新也不更新
            if (!isFirstUpdate && positionDelta < POSITION_DEADBAND) {
                // 位置没变，只更新时间戳（避免频繁强制更新），但不更新模型
                if (shouldForceUpdate) {
                    m_lastUpdateTime[motorId] = now;
                }
                continue;
            }
            
            if (!isFirstUpdate && !shouldForceUpdate && positionDelta < POSITION_DEADBAND) {
                // 变化太小，跳过更新（但第一次更新或超过强制更新间隔时必须执行）
                continue;
            }
            
            m_sceneAdapter->updateMotorPosition(motorId, position);
            // 记录已应用的位置和更新时间（只有在真正更新模型后才更新）
            m_lastAppliedPositions[motorId] = position;
            m_lastUpdateTime[motorId] = now;
            
            // 记录数据（用于论文实验，非Assimp模式）
            if (m_dataLogger) {
                // 非Assimp模式没有节点映射信息，使用默认值
                m_dataLogger->logModelUpdate(motorId, position, QString("Motor%1").arg(motorId),
                                             "rotation", "z", 1.0, 0.0, position,
                                             false, shouldForceUpdate, now);
            }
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
        
        m_motorNodeMappings[motorId] = mapping;
    }
    return true;
}

bool ThreeDViewModel::loadModelWithAssimp(const QString &modelPath, Qt3DCore::QEntity *parentEntity)
{
    if (!m_assimpLoader) {
        qWarning() << "[ThreeDViewModel] AssimpModelLoader 未初始化";
        return false;
    }
    
    bool success = m_assimpLoader->loadModel(modelPath, parentEntity);
    
    if (success) {
        // 模型加载成功后，自动加载电机-节点映射配置
        loadMotorNodeMappings("config/3d_mapping.json");
        
        // 同步初始状态，确保offset被应用到初始位置
        // 这样即使电机反馈是0度，模型也会显示offset的值（比如90度）
        syncAllFromState();
        
        // 即使没有电机反馈数据，也要应用offset作为初始位置
        // 这样即使MotorService中没有数据，模型也会显示offset的值
        if (m_useAssimp && m_assimpLoader) {
            for (auto it = m_motorNodeMappings.begin(); it != m_motorNodeMappings.end(); ++it) {
                int motorId = it.key();
                const auto &mapping = it.value();
                
                // 如果这个电机还没有在pending中（说明syncAllFromState没有获取到数据）
                // 需要应用offset作为初始位置
                // 这样offset后的位置就是新的0度基准，后续变化都基于这个基准
                if (!m_pendingMotorPositions.contains(motorId)) {
                    // 使用0度作为默认电机反馈位置，然后应用offset
                    // 这样：电机反馈0度 -> 模型显示offset值（这是新的0度基准）
                    double defaultPosition = 0.0;
                    double value = defaultPosition * mapping.scale + mapping.offset;
                    
                    // 应用初始位置（带offset）
                    if (mapping.transformType == "translation") {
                        m_assimpLoader->setNodeTranslation(mapping.nodeName, mapping.axis, value);
                    } else {
                        m_assimpLoader->setNodeRotation(mapping.nodeName, mapping.axis, value);
                    }
                    
                    // 记录已应用的电机反馈位置（0度）
                    // 注意：模型实际显示的是offset值，但这里记录的是电机反馈值
                    // 这样后续变化计算时：value = position * scale + offset，会正确基于offset后的基准
                    m_lastAppliedPositions[motorId] = defaultPosition;
                }
            }
        }
    }
    
    return success;
}

void ThreeDViewModel::setNodeRotation(const QString &nodeName, const QString &axis, float angle)
{
    if (m_useAssimp && m_assimpLoader) {
        m_assimpLoader->setNodeRotation(nodeName, axis, angle);
        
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

void ThreeDViewModel::setDataLoggingEnabled(bool enable, const QString& filePath)
{
    if (m_dataLogger) {
        m_dataLogger->setDataLoggingEnabled(enable, filePath);
        
        // 如果启用数据记录，确保MotorService的回调已设置
        if (enable && m_motorService) {
            m_motorService->setDataLoggingCallback([this](quint8 motorId, const MotorInfo& info, 
                                                           const QDateTime& receiveTime, 
                                                           const QDateTime& emitTime) {
                if (m_dataLogger) {
                    m_dataLogger->logMotorDataReceived(motorId, info, receiveTime);
                    m_dataLogger->logSignalEmitted(motorId, emitTime);
                }
            });
        } else if (!enable && m_motorService) {
            // 禁用时清除回调
            m_motorService->setDataLoggingCallback(nullptr);
        }
    }
}

int ThreeDViewModel::getLoggedDataCount() const
{
    if (m_dataLogger) {
        return m_dataLogger->getLoggedDataCount();
    }
    return 0;
}

void ThreeDViewModel::saveLoggedData()
{
    if (m_dataLogger) {
        m_dataLogger->saveDataToCSV();
    }
}

} // namespace RCS
