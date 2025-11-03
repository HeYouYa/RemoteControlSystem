#include "UdpConnectionInstance.h"
#include <QMetaObject>

Q_LOGGING_CATEGORY(udpConnection, "RCS.UdpConnection")

namespace RCS {

UdpConnectionInstance::UdpConnectionInstance(const ConnectionConfig& config, QObject* parent)
    : QObject(parent), m_config(config)
{
    m_workerThread = new QThread(this);
    m_workerThread->setObjectName(QString("UdpWorker[%1]").arg(config.connectionId));
    m_workerThread->start();

    m_socket = new QUdpSocket();
    m_socket->moveToThread(m_workerThread);
    QObject::connect(m_socket, &QUdpSocket::readyRead, this, &UdpConnectionInstance::onReadyRead);
    
    // Qt5.15+ 使用 errorOccurred 替代废弃的 error 信号
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
    QObject::connect(m_socket, &QUdpSocket::errorOccurred, this, &UdpConnectionInstance::onSocketError);
#else
    QObject::connect(m_socket, qOverload<QAbstractSocket::SocketError>(&QUdpSocket::error), this, &UdpConnectionInstance::onSocketError);
#endif

    m_stats.connectedTime = QDateTime::currentDateTime();
    m_stats.lastActivity = m_stats.connectedTime;
}

UdpConnectionInstance::~UdpConnectionInstance()
{
    disconnect();
    if (m_workerThread) {
        m_workerThread->quit();
        m_workerThread->wait(2000);
    }
}

bool UdpConnectionInstance::connect()
{
    if (m_state == ConnectionState::Connected) return true;
    QVariantMap p = m_config.parameters;
    QString localAddr = p.value("localAddress", "0.0.0.0").toString();
    quint16 localPort = static_cast<quint16>(p.value("localPort", 0).toInt());
    m_remoteAddress = QHostAddress(p.value("remoteAddress").toString());
    m_remotePort = static_cast<quint16>(p.value("remotePort", 0).toInt());

    bool bound = false;
    QMetaObject::invokeMethod(m_socket, [&, localAddr, localPort]() mutable {
        bound = m_socket->bind(QHostAddress(localAddr), localPort, QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint);
    }, Qt::BlockingQueuedConnection);

    if (!bound) {
        emit errorOccurred(QString("UDP 绑定失败: %1:%2").arg(localAddr).arg(localPort));
        setState(ConnectionState::Error);
        return false;
    }
    setState(ConnectionState::Connected);
    return true;
}

void UdpConnectionInstance::disconnect()
{
    if (!m_socket) return;
    QMetaObject::invokeMethod(m_socket, [this]() {
        if (m_socket->state() != QAbstractSocket::UnconnectedState) m_socket->close();
    }, Qt::BlockingQueuedConnection);
    setState(ConnectionState::Disconnected);
}

bool UdpConnectionInstance::sendMessage(const CommunicationMessage& message)
{
    if (m_state != ConnectionState::Connected) {
        emit errorOccurred("UDP 未连接");
        return false;
    }
    QByteArray payload = message.payload;
    qint64 written = -1;
    QMetaObject::invokeMethod(m_socket, [this, &payload, &written]() {
        written = m_socket->writeDatagram(payload, m_remoteAddress, m_remotePort);
    }, Qt::BlockingQueuedConnection);

    bool ok = written >= 0;
    {
        QMutexLocker locker(&m_mutex);
        if (ok) { m_stats.messagesSent++; m_stats.bytesSent += written; }
        else { m_stats.errorCount++; }
        m_stats.lastActivity = QDateTime::currentDateTime();
    }
    emit messageSent(message.messageId, payload, ok);
    if (!ok) emit errorOccurred("UDP 发送失败");
    return ok;
}

QVariantMap UdpConnectionInstance::getStatistics() const
{
    QMutexLocker locker(&m_mutex);
    QVariantMap s;
    s["connectionId"] = m_config.connectionId;
    s["state"] = static_cast<int>(m_state);
    s["messagesSent"] = m_stats.messagesSent;
    s["messagesReceived"] = m_stats.messagesReceived;
    s["bytesSent"] = m_stats.bytesSent;
    s["bytesReceived"] = m_stats.bytesReceived;
    s["errorCount"] = m_stats.errorCount;
    s["connectedTime"] = m_stats.connectedTime;
    s["lastActivity"] = m_stats.lastActivity;
    return s;
}

void UdpConnectionInstance::setMessageFilter(std::function<bool(const CommunicationMessage&)> filter)
{
    QMutexLocker locker(&m_mutex);
    m_messageFilter = filter;
}

void UdpConnectionInstance::onReadyRead()
{
    for (;;) {
        QByteArray datagram;
        datagram.resize(static_cast<int>(m_socket->pendingDatagramSize()));
        if (datagram.isEmpty()) break;
        QHostAddress addr; quint16 port = 0;
        qint64 n = m_socket->readDatagram(datagram.data(), datagram.size(), &addr, &port);
        if (n <= 0) break;
        {
            QMutexLocker locker(&m_mutex);
            m_stats.messagesReceived++;
            m_stats.bytesReceived += n;
            m_stats.lastActivity = QDateTime::currentDateTime();
        }
        CommunicationMessage msg;
        msg.messageId = QString::number(QDateTime::currentMSecsSinceEpoch());
        msg.payload = datagram;
        // 过滤
        bool drop = false;
        {
            QMutexLocker locker(&m_mutex);
            if (m_messageFilter) drop = !m_messageFilter(msg);
        }
        if (!drop) emit messageReceived(msg);
    }
}

void UdpConnectionInstance::onSocketError(QAbstractSocket::SocketError error)
{
    Q_UNUSED(error)
    {
        QMutexLocker locker(&m_mutex);
        m_stats.errorCount++;
    }
    emit errorOccurred("UDP 套接字错误");
}

void UdpConnectionInstance::setState(ConnectionState s)
{
    if (m_state == s) return;
    m_state = s;
    emit stateChanged(s);
}

} // namespace RCS


