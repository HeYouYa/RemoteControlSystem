#pragma once

#include <QObject>
#include <QUdpSocket>
#include <QHostAddress>
#include <QMutex>
#include <QLoggingCategory>

Q_DECLARE_LOGGING_CATEGORY(udpManager)

namespace RCS {

/**
 * @brief UDP 配置
 */
struct UdpConfig {
    QString localAddress = "0.0.0.0";   // 本地地址
    quint16 localPort = 0;              // 本地端口
    QString remoteAddress;              // 远程地址
    quint16 remotePort = 0;             // 远程端口
    
    UdpConfig() = default;
    UdpConfig(const QString& local, quint16 lPort, const QString& remote, quint16 rPort)
        : localAddress(local), localPort(lPort), remoteAddress(remote), remotePort(rPort) {}
};

/**
 * @brief UDP 管理器
 * 
 * 提供 UDP 的底层操作和管理功能
 */
class UdpManager : public QObject
{
    Q_OBJECT

public:
    explicit UdpManager(QObject* parent = nullptr);
    ~UdpManager() override;

    /**
     * @brief 初始化 UDP 管理器（必须在 moveToThread 后调用）
     * @details 在工作线程中创建 QUdpSocket 对象，确保线程安全
     */
    Q_INVOKABLE void initialize();

    /**
     * @brief 绑定 UDP 端口（异步方式）
     * @param config UDP 配置
     * @details 绑定结果通过 socketBound 信号返回
     */
    Q_INVOKABLE void bindSocket(const UdpConfig& config);

    /**
     * @brief 关闭 UDP 套接字
     */
    void closeSocket();

    /**
     * @brief 检查套接字是否已绑定
     * @return 是否已绑定
     */
    bool isBound() const;

    /**
     * @brief 发送数据报（同步方式，保留用于兼容）
     * @param data 要发送的数据
     * @param address 目标地址
     * @param port 目标端口
     * @return 实际发送的字节数，-1 表示失败
     */
    qint64 sendDatagram(const QByteArray& data, const QHostAddress& address, quint16 port);

public slots:
    /**
     * @brief 发送数据报（槽函数，用于信号连接）
     * @param data 要发送的数据
     * @param address 目标地址
     * @param port 目标端口
     * @param messageId 消息ID（用于反馈）
     */
    void onSendDatagram(const QByteArray& data, const QHostAddress& address, quint16 port, const QString& messageId);

    /**
     * @brief 获取当前配置
     * @return UDP 配置
     */
    UdpConfig getCurrentConfig() const { return m_config; }

    /**
     * @brief 获取最后的错误信息
     * @return 错误信息
     */
    QString getLastError() const { return m_lastError; }

signals:
    /**
     * @brief 数据接收信号（在工作线程中发射，自动跨线程传递）
     * @param data 接收到的数据
     * @param senderAddress 发送者地址
     * @param senderPort 发送者端口
     */
    void datagramReceived(const QByteArray& data, const QHostAddress& senderAddress, quint16 senderPort);

    /**
     * @brief 错误发生信号
     * @param error 错误类型
     */
    void errorOccurred(QAbstractSocket::SocketError error);

    /**
     * @brief 套接字状态变化信号
     * @param isBound 是否已绑定
     */
    void socketStatusChanged(bool isBound);

    /**
     * @brief 异步绑定结果信号
     * @param success 是否成功
     * @param errorMessage 错误信息（成功时为空）
     */
    void socketBound(bool success, const QString& errorMessage);

    /**
     * @brief 数据报发送完成信号
     * @param messageId 消息ID
     * @param data 发送的数据
     * @param success 是否成功
     */
    void datagramSent(const QString& messageId, const QByteArray& data, bool success);

private slots:
    void onReadyRead();
    void onSocketError(QAbstractSocket::SocketError error);

private:
    QUdpSocket* m_socket = nullptr;
    UdpConfig m_config;
    QString m_lastError;
    mutable QMutex m_mutex;

    QString errorToString(QAbstractSocket::SocketError error) const;
};

} // namespace RCS