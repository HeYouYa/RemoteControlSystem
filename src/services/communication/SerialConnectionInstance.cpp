#include "SerialConnectionInstance.h"
#include <QDebug>
#include <QUuid>
#include <QCoreApplication>
#include <QMetaObject>
#include <QTimer>

Q_LOGGING_CATEGORY(serialConnection, "RCS.SerialConnection")

namespace RCS {

SerialConnectionInstance::SerialConnectionInstance(const ConnectionConfig& config, QObject* parent)
    : QObject(parent)
    , m_config(config)
{
    qCDebug(serialConnection) << "创建串口连接实例:" << config.connectionId;
    // 创建工作线程
    m_workerThread = new QThread(this);
    m_workerThread->setObjectName(QString("SerialWorker[%1]").arg(config.connectionId));

    // 创建串口管理器（迁移到工作线程）
    m_serialManager = new SerialPortManager();
    m_serialManager->moveToThread(m_workerThread);

    // 创建协议处理器（迁移到工作线程，以在同一线程中编解码）
    m_protocol = new MessageProtocol();
    m_protocol->moveToThread(m_workerThread);
    
    // ========== 接收链 ==========
    // 1. 串口 → 协议（同线程，DirectConnection）
    QObject::connect(m_serialManager, &SerialPortManager::dataReceived,
            m_protocol, &MessageProtocol::onRawDataReceived,
            Qt::DirectConnection);
    
    // 2. 协议 → 连接实例（跨线程，QueuedConnection）
    QObject::connect(m_protocol, &MessageProtocol::messageDecoded,
            this, &SerialConnectionInstance::onMessageDecoded,
            Qt::QueuedConnection);
    
    // 3. 原始数据转发（跨线程，QueuedConnection）
    QObject::connect(m_serialManager, &SerialPortManager::dataReceived,
            this, &SerialConnectionInstance::rawDataReceived,
            Qt::QueuedConnection);
    
    // ========== 发送链 ==========
    // 1. 连接实例 → 协议（跨线程，QueuedConnection）
    QObject::connect(this, &SerialConnectionInstance::sendMessageRequested,
            m_protocol, &MessageProtocol::onSendMessage,
            Qt::QueuedConnection);
    
    // 2. 协议 → 串口（同线程，DirectConnection）
    QObject::connect(m_protocol, &MessageProtocol::sendDataRequested,
            m_serialManager, &SerialPortManager::writeData,
            Qt::DirectConnection);
    
    // ========== 连接链 ==========
    // 1. 连接实例 → 串口管理器（跨线程，QueuedConnection）
    QObject::connect(this, &SerialConnectionInstance::connectRequested,
            m_serialManager, &SerialPortManager::openPortAsync,
            Qt::QueuedConnection);
    
    // 2. 串口管理器 → 连接实例（跨线程，QueuedConnection）
    QObject::connect(m_serialManager, &SerialPortManager::portOpened,
            this, &SerialConnectionInstance::onPortOpened,
            Qt::QueuedConnection);
    
    // ========== 错误和状态信号 ==========
    QObject::connect(m_serialManager, &SerialPortManager::errorOccurred,
            this, &SerialConnectionInstance::onSerialErrorOccurred,
            Qt::QueuedConnection);
    QObject::connect(m_serialManager, &SerialPortManager::portStatusChanged,
            this, &SerialConnectionInstance::onSerialPortStatusChanged,
            Qt::QueuedConnection);
    QObject::connect(m_protocol, &MessageProtocol::protocolError,
            this, &SerialConnectionInstance::onProtocolError,
            Qt::QueuedConnection);
    
    // ========== 连接设备数据信号（新增）==========
    // 转发 MessageProtocol 的设备数据信号到 CommunicationService
    QObject::connect(m_protocol, &MessageProtocol::motorDataUnitsDecoded,
            this, [this](const QString&, const QList<ProtocolDataUnit>& units) {
                emit motorDataUnitsDecoded(m_config.connectionId, units);
            }, Qt::QueuedConnection);
    
    QObject::connect(m_protocol, &MessageProtocol::cylinderDataUnitsDecoded,
            this, [this](const QString&, const QList<ProtocolDataUnit>& units) {
                emit cylinderDataUnitsDecoded(m_config.connectionId, units);
            }, Qt::QueuedConnection);
    
    // 轨迹反馈信号转发
    QObject::connect(m_protocol, &MessageProtocol::trajectoryFeedbackReceived,
            this, &SerialConnectionInstance::trajectoryFeedbackReceived,
            Qt::QueuedConnection);
    
    // 在工作线程中初始化SerialPortManager，创建QSerialPort对象
    QMetaObject::invokeMethod(m_serialManager, "initialize", Qt::QueuedConnection);
    
    // 启用工作线程
    m_workerThread->start();

    // 创建重连定时器
    m_reconnectTimer = new QTimer(this);
    m_reconnectTimer->setSingleShot(true);
    QObject::connect(m_reconnectTimer, &QTimer::timeout,
                     this, &SerialConnectionInstance::onReconnectTimer);
}

SerialConnectionInstance::~SerialConnectionInstance()
{
    disconnect();
    qCDebug(serialConnection) << "销毁串口连接实例:" << m_config.connectionId;
    if (m_workerThread) {
        m_workerThread->quit();
        m_workerThread->wait(2000);
    }
}

bool SerialConnectionInstance::connect()
{
    qCDebug(serialConnection) << "开始异步连接串口:" << m_config.connectionId;
    
    // 检查当前状态
    {
        QMutexLocker locker(&m_mutex);
        
        if (m_state == ConnectionState::Connected) {
            qCWarning(serialConnection) << "连接已存在:" << m_config.connectionId;
            return false;
        }
    }
    
    // 创建串口配置
    SerialPortConfig serialConfig = createSerialConfig();
    qCDebug(serialConnection) << "串口配置:" << serialConfig.portName << serialConfig.baudRate;
    
    // 发射异步连接请求信号
    emit connectRequested(serialConfig);
    
    qCDebug(serialConnection) << "异步连接请求已发送:" << m_config.connectionId;
    
    // 立即返回 true，表示请求已提交
    // 实际连接结果会通过 onPortOpened 槽函数处理
    return true;
}

void SerialConnectionInstance::onPortOpened(bool success, const QString& errorMessage)
{
    qCInfo(serialConnection) << "收到连接结果:" << m_config.connectionId
                              << "成功:" << success << "错误:" << errorMessage;
    
    if (success) {
        // 连接成功
        QMutexLocker locker(&m_mutex);
        
        setState(ConnectionState::Connected);
        m_reconnectAttempts = 0;
        // 连接成功后，如果启用了自动重连，设置标志以便断开时能自动重连
        if (m_config.autoReconnect) {
            m_shouldReconnect = true;
        }
        
        locker.unlock();
        
        qCInfo(serialConnection) << "✓ 串口连接成功:" << m_config.connectionId;
    } else {
        // 连接失败
        QMutexLocker locker(&m_mutex);
        
        setState(ConnectionState::Disconnected);
        
        QString error = QString("串口连接失败: %1").arg(errorMessage);
        qCCritical(serialConnection) << "❌" << error;
        
        locker.unlock();
        
        emit errorOccurred(error);
        
        // 如果启用自动重连，开始重连
        if (m_config.autoReconnect) {
            startReconnect();
        }
    }
}

void SerialConnectionInstance::disconnect()
{
    qCDebug(serialConnection) << "断开串口连接:" << m_config.connectionId;
    
    bool shouldDisconnect = false;
    
    {
        QMutexLocker locker(&m_mutex);
        
        if (m_state == ConnectionState::Disconnected) {
            return;
        }
        
        shouldDisconnect = true;
        m_shouldReconnect = false;
        
        // 停止重连定时器
        stopReconnect();
        
        // 清空协议缓冲区
        if (m_protocol) {
            m_protocol->clearReceiveBuffer();
        }
        
        // 设置状态为 Disconnected
        setState(ConnectionState::Disconnected);
    } // mutex 锁在这里释放
    
    // 在锁释放后关闭串口，避免死锁
    if (shouldDisconnect && m_serialManager) {
        QMetaObject::invokeMethod(m_serialManager, [this]() {
            m_serialManager->closePort();
        }, Qt::BlockingQueuedConnection);
    }
}

bool SerialConnectionInstance::sendMessage(const CommunicationMessage& message)
{
    // 检查连接状态
    {
        QMutexLocker locker(&m_mutex);
        
        if (m_state != ConnectionState::Connected) {
            qCWarning(serialConnection) << "连接未建立，无法发送消息:" << m_config.connectionId;
            
            // 异步发射失败信号
            QTimer::singleShot(0, this, [this, message]() {
                emit messageSent(message.messageId, message.payload, false);
                emit errorOccurred("连接未建立，无法发送消息");
            });
            
            return false;
        }
    }
    
    // 异步发送：发射信号，立即返回
    // 实际的编码和发送会在工作线程中完成
    emit sendMessageRequested(message);
    
    qCDebug(serialConnection) << "消息发送请求已提交:" << message.messageId;
    
    // 注意：这里返回 true 只表示请求已提交，不表示实际发送成功
    // 实际发送结果需要通过其他机制反馈（如果需要的话）
    return true;
}

void SerialConnectionInstance::onSerialErrorOccurred(QSerialPort::SerialPortError error)
{
    QString errorMsg;
    bool shouldReconnect = false;
    
    {
        QMutexLocker locker(&m_mutex);
        
        errorMsg = QString("串口错误: %1").arg(static_cast<int>(error));
        
        qCWarning(serialConnection) << "❌" << errorMsg << "连接:" << m_config.connectionId;
        
        // 如果是严重错误，断开连接并尝试重连
        if (error != QSerialPort::NoError && error != QSerialPort::TimeoutError) {
            qCInfo(serialConnection) << "串口断开，设置状态为 Disconnected:" << m_config.connectionId;
            setState(ConnectionState::Disconnected);
            
            if (m_config.autoReconnect) {
                qCInfo(serialConnection) << "启用了自动重连，将尝试重连:" << m_config.connectionId;
                shouldReconnect = true;
            }
        }
    } // mutex 锁在这里释放
    
    // 在锁释放后发射信号，避免死锁
    emit errorOccurred(errorMsg);
    
    if (shouldReconnect) {
        startReconnect();
    }
}

void SerialConnectionInstance::onSerialPortStatusChanged(bool isOpen)
{
    QMutexLocker locker(&m_mutex);
    
    if (isOpen) {
        if (m_state != ConnectionState::Connected) {
            setState(ConnectionState::Connected);
        }
    } else {
        if (m_state != ConnectionState::Disconnected) {
            setState(ConnectionState::Disconnected);
            
            if (m_config.autoReconnect && m_shouldReconnect) {
                startReconnect();
            }
        }
    }
}

void SerialConnectionInstance::onMessageDecoded(const CommunicationMessage& message)
{
    QMutexLocker locker(&m_mutex);
    locker.unlock();
    emit messageReceived(message);
}

void SerialConnectionInstance::onProtocolError(const QString& error)
{
    QString errorMsg;
    
    {
        QMutexLocker locker(&m_mutex);
        
        errorMsg = QString("协议错误: %1").arg(error);
        
        qCWarning(serialConnection) << errorMsg << "连接:" << m_config.connectionId;
    } // mutex 锁在这里释放
    
    // 在锁释放后发射信号，避免死锁
    emit errorOccurred(errorMsg);
}

void SerialConnectionInstance::onReconnectTimer()
{
    QMutexLocker locker(&m_mutex);
    
    if (m_state == ConnectionState::Connected) {
        return; // 已经连接，无需重连
    }
    
    m_reconnectAttempts++;
    
    if (m_reconnectAttempts > m_config.maxReconnectAttempts) {
        qCWarning(serialConnection) << "重连次数超限，停止重连:" << m_config.connectionId;
        m_shouldReconnect = false;
        return;
    }
    
    qCInfo(serialConnection) << "🔄 尝试重连:" << m_config.connectionId
                             << "第" << m_reconnectAttempts << "/" << m_config.maxReconnectAttempts << "次";
    
    locker.unlock();
    
    // 尝试重连
    if (connect()) {
        stopReconnect();
    } else {
        // 继续重连
        m_reconnectTimer->start(m_config.reconnectInterval);
    }
}

void SerialConnectionInstance::setState(ConnectionState newState)
{
    if (m_state != newState) {
        ConnectionState oldState = m_state;
        m_state = newState;
        
        qCDebug(serialConnection) << "连接状态变化:" << m_config.connectionId
                                 << stateToString(oldState) << "->" << stateToString(newState);
        
        // 使用定时器延迟发射信号，避免在同一调用栈中的死锁
        QTimer::singleShot(0, this, [this, newState]() {
            emit stateChanged(newState);
        });
    }
}

void SerialConnectionInstance::startReconnect()
{
    if (m_config.autoReconnect && !m_reconnectTimer->isActive()) {
        m_shouldReconnect = true;
        m_reconnectTimer->start(m_config.reconnectInterval);
        qCInfo(serialConnection) << "🔄 启动重连定时器:" << m_config.connectionId 
                                 << "间隔:" << m_config.reconnectInterval << "ms";
    }
}

void SerialConnectionInstance::stopReconnect()
{
    if (m_reconnectTimer->isActive()) {
        m_reconnectTimer->stop();
        m_shouldReconnect = false;
        qCDebug(serialConnection) << "停止重连定时器:" << m_config.connectionId;
    }
}

SerialPortConfig SerialConnectionInstance::createSerialConfig() const
{
    SerialPortConfig config;
    
    // 从连接配置中提取串口参数
    QVariantMap params = m_config.parameters;
    
    config.portName = params.value("portName").toString();
    config.baudRate = static_cast<QSerialPort::BaudRate>(params.value("baudRate", QSerialPort::Baud9600).toInt());
    config.dataBits = static_cast<QSerialPort::DataBits>(params.value("dataBits", QSerialPort::Data8).toInt());
    config.parity = static_cast<QSerialPort::Parity>(params.value("parity", QSerialPort::NoParity).toInt());
    config.stopBits = static_cast<QSerialPort::StopBits>(params.value("stopBits", QSerialPort::OneStop).toInt());
    config.flowControl = static_cast<QSerialPort::FlowControl>(params.value("flowControl", QSerialPort::NoFlowControl).toInt());
    config.readTimeout = params.value("readTimeout", 1000).toInt();
    config.writeTimeout = params.value("writeTimeout", 1000).toInt();
    
    return config;
}

QString SerialConnectionInstance::stateToString(ConnectionState state) const
{
    switch (state) {
    case ConnectionState::Disconnected: return "Disconnected";
    case ConnectionState::Connected: return "Connected";
    default: return "Unknown";
    }
}

} // namespace RCS
