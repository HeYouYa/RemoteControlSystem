#include "UdpConnectionInstance.h"
#include <QMetaObject>
#include <QTimer>
#include <QDebug>

Q_LOGGING_CATEGORY(udpConnection, "RCS.UdpConnection")

namespace RCS {

UdpConnectionInstance::UdpConnectionInstance(const ConnectionConfig& config, QObject* parent)
    : QObject(parent), m_config(config)
{
    qCDebug(udpConnection) << "创建 UDP 连接实例:" << config.connectionId;
    
    // 创建工作线程
    m_workerThread = new QThread(this);
    m_workerThread->setObjectName(QString("UdpWorker[%1]").arg(config.connectionId));
    
    // 创建 UDP 管理器（迁移到工作线程）
    m_udpManager = new UdpManager();
    m_udpManager->moveToThread(m_workerThread);
    
    // ========== 接收链 ==========
    // UDP 管理器 → 连接实例（跨线程，QueuedConnection）
    QObject::connect(m_udpManager, &UdpManager::datagramReceived,
            this, &UdpConnectionInstance::onDatagramReceived,
            Qt::QueuedConnection);
    
    // ========== 发送链 ==========
    // 连接实例 → UDP 管理器（跨线程，QueuedConnection）
    QObject::connect(this, &UdpConnectionInstance::sendDatagramRequested,
            m_udpManager, &UdpManager::onSendDatagram,
            Qt::QueuedConnection);
    
    // UDP 管理器 → 连接实例（跨线程，QueuedConnection）
    QObject::connect(m_udpManager, &UdpManager::datagramSent,
            this, &UdpConnectionInstance::onDatagramSent,
            Qt::QueuedConnection);
    
    // ========== 连接链 ==========
    // 连接实例 → UDP 管理器（跨线程，QueuedConnection）
    QObject::connect(this, &UdpConnectionInstance::bindRequested,
            m_udpManager, &UdpManager::bindSocket,
            Qt::QueuedConnection);
    
    // UDP 管理器 → 连接实例（跨线程，QueuedConnection）
    QObject::connect(m_udpManager, &UdpManager::socketBound,
            this, &UdpConnectionInstance::onSocketBound,
            Qt::QueuedConnection);
    
    // ========== 错误和状态信号 ==========
    QObject::connect(m_udpManager, &UdpManager::errorOccurred,
            this, &UdpConnectionInstance::onSocketError,
            Qt::QueuedConnection);
    QObject::connect(m_udpManager, &UdpManager::socketStatusChanged,
            this, &UdpConnectionInstance::onSocketStatusChanged,
            Qt::QueuedConnection);
    
    // 在工作线程中初始化 UdpManager，创建 QUdpSocket 对象
    QMetaObject::invokeMethod(m_udpManager, "initialize", Qt::QueuedConnection);
    
    // 启动工作线程
    m_workerThread->start();
    
    qCDebug(udpConnection) << "UDP 连接实例创建完成:" << config.connectionId;
}

UdpConnectionInstance::~UdpConnectionInstance()
{
    disconnect();
    qCDebug(udpConnection) << "销毁 UDP 连接实例:" << m_config.connectionId;
    if (m_workerThread) {
        m_workerThread->quit();
        m_workerThread->wait(2000);
    }
}

bool UdpConnectionInstance::connect()
{
    qCDebug(udpConnection) << "开始异步绑定 UDP 端口:" << m_config.connectionId;
    
    // 检查当前状态
    {
        QMutexLocker locker(&m_mutex);
        
        if (m_state == ConnectionState::Connected) {
            qCWarning(udpConnection) << "连接已存在:" << m_config.connectionId;
            return false;
        }
    }
    
    // 创建 UDP 配置
    UdpConfig udpConfig = createUdpConfig();
    
    // 保存远程地址
    m_remoteAddress = QHostAddress(udpConfig.remoteAddress);
    m_remotePort = udpConfig.remotePort;
    
    // 发射异步绑定请求信号
    emit bindRequested(udpConfig);
    
    qCDebug(udpConnection) << "异步绑定请求已发送:" << m_config.connectionId;
    
    // 立即返回 true，表示请求已提交
    // 实际绑定结果会通过 onSocketBound 槽函数处理
    return true;
}

void UdpConnectionInstance::onSocketBound(bool success, const QString& errorMessage)
{
    qCDebug(udpConnection) << "收到绑定结果:" << m_config.connectionId
                          << "成功:" << success << "错误:" << errorMessage;
    
    if (success) {
        // 绑定成功
        QMutexLocker locker(&m_mutex);
        
        setState(ConnectionState::Connected);
        
        locker.unlock();
        
        qCDebug(udpConnection) << "UDP 绑定成功:" << m_config.connectionId;
    } else {
        // 绑定失败
        QMutexLocker locker(&m_mutex);
        
        setState(ConnectionState::Disconnected);
        
        QString error = QString("UDP 绑定失败: %1").arg(errorMessage);
        qCWarning(udpConnection) << error;
        
        locker.unlock();
        
        emit errorOccurred(error);
    }
}

void UdpConnectionInstance::disconnect()
{
    qCDebug(udpConnection) << "断开 UDP 连接:" << m_config.connectionId;
    
    bool shouldDisconnect = false;
    
    {
        QMutexLocker locker(&m_mutex);
        
        if (m_state == ConnectionState::Disconnected) {
            return;
        }
        
        shouldDisconnect = true;
        
        // 设置状态为 Disconnected
        setState(ConnectionState::Disconnected);
    } // mutex 锁在这里释放
    
    // 在锁释放后关闭套接字，避免死锁
    if (shouldDisconnect && m_udpManager) {
        QMetaObject::invokeMethod(m_udpManager, [this]() {
            m_udpManager->closeSocket();
        }, Qt::BlockingQueuedConnection);
    }
}

bool UdpConnectionInstance::sendMessage(const CommunicationMessage& message)
{
    // 检查连接状态
    {
        QMutexLocker locker(&m_mutex);
        
        if (m_state != ConnectionState::Connected) {
            qCWarning(udpConnection) << "连接未建立，无法发送消息:" << m_config.connectionId;
            
            // 异步发射失败信号
            QTimer::singleShot(0, this, [this, message]() {
                emit messageSent(message.messageId, message.payload, false);
                emit errorOccurred("连接未建立，无法发送消息");
            });
            
            return false;
        }
    }
    
    // 异步发送：发射信号，立即返回
    // 实际的发送会在工作线程中完成
    emit sendDatagramRequested(message.payload, m_remoteAddress, m_remotePort, message.messageId);
    
    qCDebug(udpConnection) << "消息发送请求已提交:" << message.messageId;
    
    // 注意：这里返回 true 只表示请求已提交，不表示实际发送成功
    // 实际发送结果通过 messageSent 信号反馈
    return true;
}

void UdpConnectionInstance::setMessageFilter(std::function<bool(const CommunicationMessage&)> filter)
{
    QMutexLocker locker(&m_mutex);
    m_messageFilter = filter;
    qCDebug(udpConnection) << "设置消息过滤器:" << m_config.connectionId;
}

void UdpConnectionInstance::onDatagramReceived(const QByteArray& data, const QHostAddress& senderAddress, quint16 senderPort)
{
    QMutexLocker locker(&m_mutex);
    
    // 创建消息
    CommunicationMessage msg;
    msg.messageId = QString::number(QDateTime::currentMSecsSinceEpoch());
    msg.payload = data;
    
    // 应用消息过滤器
    if (m_messageFilter && !m_messageFilter(msg)) {
        qCDebug(udpConnection) << "消息被过滤器拒绝:" << msg.messageId;
        return;
    }
    
    locker.unlock();
    
    emit messageReceived(msg);
}

void UdpConnectionInstance::onDatagramSent(const QString& messageId, const QByteArray& data, bool success)
{
    emit messageSent(messageId, data, success);
    
    if (!success) {
        emit errorOccurred("UDP 发送失败");
    }
}

void UdpConnectionInstance::onSocketError(QAbstractSocket::SocketError error)
{
    QString errorMsg;
    
    {
        QMutexLocker locker(&m_mutex);
        
        errorMsg = QString("UDP 套接字错误: %1").arg(static_cast<int>(error));
        
        qCWarning(udpConnection) << errorMsg << "连接:" << m_config.connectionId;
    } // mutex 锁在这里释放
    
    // 在锁释放后发射信号，避免死锁
    emit errorOccurred(errorMsg);
}

void UdpConnectionInstance::onSocketStatusChanged(bool isBound)
{
    QMutexLocker locker(&m_mutex);
    
    if (isBound) {
        if (m_state != ConnectionState::Connected) {
            setState(ConnectionState::Connected);
        }
    } else {
        if (m_state != ConnectionState::Disconnected) {
            setState(ConnectionState::Disconnected);
        }
    }
}

void UdpConnectionInstance::setState(ConnectionState newState)
{
    if (m_state != newState) {
        ConnectionState oldState = m_state;
        m_state = newState;
        
        qCDebug(udpConnection) << "连接状态变化:" << m_config.connectionId
                              << stateToString(oldState) << "->" << stateToString(newState);
        
        // 使用定时器延迟发射信号，避免在同一调用栈中的死锁
        QTimer::singleShot(0, this, [this, newState]() {
            emit stateChanged(newState);
        });
    }
}

UdpConfig UdpConnectionInstance::createUdpConfig() const
{
    UdpConfig config;
    
    // 从连接配置中提取 UDP 参数
    QVariantMap params = m_config.parameters;
    
    config.localAddress = params.value("localAddress", "0.0.0.0").toString();
    config.localPort = static_cast<quint16>(params.value("localPort", 0).toInt());
    config.remoteAddress = params.value("remoteAddress").toString();
    config.remotePort = static_cast<quint16>(params.value("remotePort", 0).toInt());
    
    return config;
}

QString UdpConnectionInstance::stateToString(ConnectionState state) const
{
    switch (state) {
    case ConnectionState::Disconnected: return "Disconnected";
    case ConnectionState::Connected: return "Connected";
    default: return "Unknown";
    }
}

} // namespace RCS
