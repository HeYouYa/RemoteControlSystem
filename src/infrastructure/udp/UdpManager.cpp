#include "UdpManager.h"
#include <QDebug>
#include <QThread>

Q_LOGGING_CATEGORY(udpManager, "RCS.UdpManager")

namespace RCS {

UdpManager::UdpManager(QObject* parent)
    : QObject(parent)
{
    qCDebug(udpManager) << "创建 UDP 管理器";
}

UdpManager::~UdpManager()
{
    closeSocket();
    qCDebug(udpManager) << "销毁 UDP 管理器";
}

void UdpManager::initialize()
{
    qCDebug(udpManager) << "初始化 UDP 管理器（在工作线程中）";
    
    // 确保对象从创建到使用都在同一线程，避免跨线程信号槽问题
    if (!m_socket) {
        m_socket = new QUdpSocket(this);
        
        // 在同一线程中连接信号，确保线程安全
        connect(m_socket, &QUdpSocket::readyRead,
                this, &UdpManager::onReadyRead);
        
        // Qt5.15+ 使用 errorOccurred 替代废弃的 error 信号
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
        connect(m_socket, &QUdpSocket::errorOccurred,
                this, &UdpManager::onSocketError);
#else
        connect(m_socket, qOverload<QAbstractSocket::SocketError>(&QUdpSocket::error),
                this, &UdpManager::onSocketError);
#endif
        
        qCDebug(udpManager) << "QUdpSocket 对象已在工作线程中创建";
    }
}

void UdpManager::bindSocket(const UdpConfig& config)
{
    bool success = false;
    QString errorMessage;
    
    {
        QMutexLocker locker(&m_mutex);
        
        // 确保已初始化
        if (!m_socket) {
            errorMessage = "UDP 管理器未初始化，请先调用 initialize()";
            qCWarning(udpManager) << errorMessage;
            emit socketBound(false, errorMessage);
            return;
        }
        
        if (m_socket->state() != QAbstractSocket::UnconnectedState) {
            errorMessage = QString("UDP 套接字已绑定: %1:%2")
                .arg(m_socket->localAddress().toString())
                .arg(m_socket->localPort());
            qCWarning(udpManager) << errorMessage;
            emit socketBound(false, errorMessage);
            return;
        }
        
        // 尝试绑定端口
        QHostAddress localAddr(config.localAddress);
        bool bound = m_socket->bind(localAddr, config.localPort,
                                    QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint);
        
        if (!bound) {
            errorMessage = QString("无法绑定 UDP 端口 %1:%2: %3")
                .arg(config.localAddress)
                .arg(config.localPort)
                .arg(m_socket->errorString());
            m_lastError = errorMessage;
            qCWarning(udpManager) << errorMessage;
        } else {
            qCDebug(udpManager) << "UDP 绑定成功:" << config.localAddress << ":" << config.localPort;
            
            // 保存配置
            m_config = config;
            
            success = true;
        }
    } // mutex 锁在这里释放
    
    // 在锁释放后发射信号，避免死锁
    if (success) {
        emit socketStatusChanged(true);
        emit socketBound(true, QString());
    } else {
        emit socketBound(false, errorMessage);
    }
}

void UdpManager::closeSocket()
{
    bool wasClosed = false;
    
    {
        QMutexLocker locker(&m_mutex);
        
        if (m_socket && m_socket->state() != QAbstractSocket::UnconnectedState) {
            QString localAddr = m_socket->localAddress().toString();
            quint16 localPort = m_socket->localPort();
            m_socket->close();
            
            qCDebug(udpManager) << "UDP 套接字关闭:" << localAddr << ":" << localPort;
            wasClosed = true;
        }
    } // mutex 锁在这里释放
    
    // 在锁释放后发射信号，避免死锁
    if (wasClosed) {
        emit socketStatusChanged(false);
    }
}

bool UdpManager::isBound() const
{
    QMutexLocker locker(&m_mutex);
    return m_socket && m_socket->state() != QAbstractSocket::UnconnectedState;
}

qint64 UdpManager::sendDatagram(const QByteArray& data, const QHostAddress& address, quint16 port)
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_socket) {
        m_lastError = "UDP 套接字未初始化";
        return -1;
    }
    
    // 不检查绑定状态，让Qt自动处理（与V1版本一致）
    // writeDatagram() 会自动绑定到随机本地端口
    qint64 bytesWritten = m_socket->writeDatagram(data, address, port);
    if (bytesWritten == -1) {
        m_lastError = QString("发送数据报失败: %1").arg(m_socket->errorString());
        qCWarning(udpManager) << m_lastError;
    } else {
        qCDebug(udpManager) << "发送数据报:" << bytesWritten << "字节 ->" << address.toString() << ":" << port;
    }
    
    return bytesWritten;
}

void UdpManager::onSendDatagram(const QByteArray& data, const QHostAddress& address, quint16 port, const QString& messageId)
{
    // 调用同步发送方法
    qint64 bytesWritten = sendDatagram(data, address, port);
    
    // 发射发送完成信号
    bool success = bytesWritten >= 0;
    emit datagramSent(messageId, data, success);
    
    if (!success) {
        emit errorOccurred(QAbstractSocket::UnknownSocketError);
    }
}

void UdpManager::onReadyRead()
{
    // 读取所有可用的数据报
    while (m_socket->hasPendingDatagrams()) {
        QByteArray datagram;
        datagram.resize(static_cast<int>(m_socket->pendingDatagramSize()));
        
        QHostAddress senderAddress;
        quint16 senderPort = 0;
        
        qint64 bytesRead = m_socket->readDatagram(datagram.data(), datagram.size(),
                                                  &senderAddress, &senderPort);
        
        if (bytesRead > 0) {
            // 调整数据大小（如果实际读取的字节数小于预分配的大小）
            if (bytesRead < datagram.size()) {
                datagram.resize(static_cast<int>(bytesRead));
            }
            
            qCDebug(udpManager) << "接收数据报:" << bytesRead << "字节 <-" 
                               << senderAddress.toString() << ":" << senderPort;
            
            // 发射信号
            emit datagramReceived(datagram, senderAddress, senderPort);
        }
    }
}

void UdpManager::onSocketError(QAbstractSocket::SocketError error)
{
    if (error == QAbstractSocket::SocketError::SocketTimeoutError) {
        // 超时错误很常见，不需要记录
        return;
    }
    
    QString errorMsg;
    {
        QMutexLocker locker(&m_mutex);
        m_lastError = errorToString(error);
        errorMsg = m_lastError;
    } // mutex 锁在这里释放
    
    qCWarning(udpManager) << "UDP 套接字错误:" << errorMsg;
    
    // 在锁释放后发射信号，避免死锁
    emit errorOccurred(error);
}

QString UdpManager::errorToString(QAbstractSocket::SocketError error) const
{
    switch (error) {
    case QAbstractSocket::ConnectionRefusedError:
        return "连接被拒绝";
    case QAbstractSocket::RemoteHostClosedError:
        return "远程主机关闭连接";
    case QAbstractSocket::HostNotFoundError:
        return "主机未找到";
    case QAbstractSocket::SocketAccessError:
        return "套接字访问错误";
    case QAbstractSocket::SocketResourceError:
        return "套接字资源错误";
    case QAbstractSocket::SocketTimeoutError:
        return "套接字超时";
    case QAbstractSocket::DatagramTooLargeError:
        return "数据报过大";
    case QAbstractSocket::NetworkError:
        return "网络错误";
    case QAbstractSocket::AddressInUseError:
        return "地址已被使用";
    case QAbstractSocket::SocketAddressNotAvailableError:
        return "套接字地址不可用";
    case QAbstractSocket::UnsupportedSocketOperationError:
        return "不支持的套接字操作";
    case QAbstractSocket::UnfinishedSocketOperationError:
        return "未完成的套接字操作";
    case QAbstractSocket::ProxyAuthenticationRequiredError:
        return "代理需要身份验证";
    case QAbstractSocket::SslHandshakeFailedError:
        return "SSL 握手失败";
    case QAbstractSocket::ProxyConnectionRefusedError:
        return "代理连接被拒绝";
    case QAbstractSocket::ProxyConnectionClosedError:
        return "代理连接关闭";
    case QAbstractSocket::ProxyConnectionTimeoutError:
        return "代理连接超时";
    case QAbstractSocket::ProxyNotFoundError:
        return "代理未找到";
    case QAbstractSocket::ProxyProtocolError:
        return "代理协议错误";
    case QAbstractSocket::OperationError:
        return "操作错误";
    case QAbstractSocket::SslInternalError:
        return "SSL 内部错误";
    case QAbstractSocket::SslInvalidUserDataError:
        return "SSL 无效用户数据";
    case QAbstractSocket::TemporaryError:
        return "临时错误";
    case QAbstractSocket::UnknownSocketError:
    default:
        return QString("未知错误 (%1)").arg(static_cast<int>(error));
    }
}

} // namespace RCS