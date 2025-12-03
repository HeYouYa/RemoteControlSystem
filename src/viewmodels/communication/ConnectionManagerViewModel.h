#ifndef RCS_CONNECTION_MANAGER_VIEWMODEL_H
#define RCS_CONNECTION_MANAGER_VIEWMODEL_H

#include "../base/BaseViewModel.h"
#include <QStringList>
#include <QVariantMap>

namespace RCS {

class CommunicationService;

/**
 * @brief 连接管理 ViewModel
 * 
 * 继承 BaseViewModel，提供多个连接的创建和删除管理。
 * 负责连接的生命周期管理，与具体连接控制 ViewModel 配合使用。
 * 支持多个串口和多个 UDP 连接的管理。
 * 
 * Requirements: 3.4, 3.5, 6.4, 6.5
 */
class ConnectionManagerViewModel : public BaseViewModel
{
    Q_OBJECT
    
    // ========== 可用端口 ==========
    Q_PROPERTY(QStringList availablePorts READ availablePorts NOTIFY availablePortsChanged)
    
    // ========== 连接 ID 列表 ==========
    Q_PROPERTY(QStringList serialConnectionIds READ serialConnectionIds NOTIFY serialConnectionIdsChanged)
    Q_PROPERTY(QStringList udpConnectionIds READ udpConnectionIds NOTIFY udpConnectionIdsChanged)
    Q_PROPERTY(QStringList allConnectionIds READ allConnectionIds NOTIFY allConnectionIdsChanged)
    
    // ========== 连接数量 ==========
    Q_PROPERTY(int serialConnectionCount READ serialConnectionCount NOTIFY serialConnectionCountChanged)
    Q_PROPERTY(int udpConnectionCount READ udpConnectionCount NOTIFY udpConnectionCountChanged)
    Q_PROPERTY(int totalConnectionCount READ totalConnectionCount NOTIFY totalConnectionCountChanged)
    
public:
    explicit ConnectionManagerViewModel(QObject* parent = nullptr);
    ~ConnectionManagerViewModel() override;
    
    // ========== 依赖注入 ==========
    
    /**
     * @brief 设置通信服务
     * @param service 通信服务实例
     */
    void setCommunicationService(CommunicationService* service);
    
    // ========== 属性访问器 ==========
    
    /**
     * @brief 获取可用串口列表
     * @return 可用串口名称列表
     */
    QStringList availablePorts() const { return m_availablePorts; }
    
    /**
     * @brief 获取串口连接 ID 列表
     * @return 串口连接 ID 列表
     */
    QStringList serialConnectionIds() const { return m_serialConnectionIds; }
    
    /**
     * @brief 获取 UDP 连接 ID 列表
     * @return UDP 连接 ID 列表
     */
    QStringList udpConnectionIds() const { return m_udpConnectionIds; }
    
    /**
     * @brief 获取所有连接 ID 列表
     * @return 所有连接 ID 列表（串口 + UDP）
     */
    QStringList allConnectionIds() const;
    
    /**
     * @brief 获取串口连接数量
     * @return 串口连接数量
     */
    int serialConnectionCount() const { return m_serialConnectionIds.size(); }
    
    /**
     * @brief 获取 UDP 连接数量
     * @return UDP 连接数量
     */
    int udpConnectionCount() const { return m_udpConnectionIds.size(); }
    
    /**
     * @brief 获取总连接数量
     * @return 总连接数量
     */
    int totalConnectionCount() const;
    
public slots:
    // ========== 串口连接管理 ==========
    
    /**
     * @brief 创建串口连接
     * @param portName 端口名称（如 "COM3" 或 "/dev/ttyUSB0"）
     * @param baudRate 波特率
     * @return 连接ID，失败返回空字符串
     */
    QString createSerialConnection(const QString& portName, int baudRate);
    
    /**
     * @brief 创建串口连接（使用配置对象）
     * @param config 配置对象，包含 portName, baudRate, dataBits, stopBits, parity 等
     * @return 连接ID，失败返回空字符串
     */
    QString createSerialConnection(const QVariantMap& config);
    
    // ========== UDP 连接管理 ==========
    
    /**
     * @brief 创建 UDP 连接
     * @param localAddress 本地地址
     * @param localPort 本地端口
     * @param remoteAddress 远程地址
     * @param remotePort 远程端口
     * @return 连接ID，失败返回空字符串
     */
    QString createUdpConnection(const QString& localAddress, int localPort,
                                const QString& remoteAddress, int remotePort);
    
    /**
     * @brief 创建 UDP 连接（使用配置对象）
     * @param config 配置对象，包含 localAddress, localPort, remoteAddress, remotePort 等
     * @return 连接ID，失败返回空字符串
     */
    QString createUdpConnection(const QVariantMap& config);
    
    // ========== 通用连接管理 ==========
    
    /**
     * @brief 删除连接
     * 先断开连接再从 CommunicationService 移除
     * @param connectionId 连接ID
     * @return 删除是否成功
     */
    bool deleteConnection(const QString& connectionId);
    
    /**
     * @brief 删除所有串口连接
     * @return 删除是否成功
     */
    bool deleteAllSerialConnections();
    
    /**
     * @brief 删除所有 UDP 连接
     * @return 删除是否成功
     */
    bool deleteAllUdpConnections();
    
    /**
     * @brief 删除所有连接
     * @return 删除是否成功
     */
    bool deleteAllConnections();
    
    /**
     * @brief 检查连接是否存在
     * @param connectionId 连接ID
     * @return 连接是否存在
     */
    bool hasConnection(const QString& connectionId) const;
    
    /**
     * @brief 获取连接类型
     * @param connectionId 连接ID
     * @return 连接类型（"serial" 或 "udp"），不存在返回空字符串
     */
    QString getConnectionType(const QString& connectionId) const;
    
    // ========== 端口扫描 ==========
    
    /**
     * @brief 刷新可用串口列表
     */
    void refreshAvailablePorts();
    
signals:
    // ========== 属性变化信号 ==========
    void availablePortsChanged();
    void serialConnectionIdsChanged();
    void udpConnectionIdsChanged();
    void allConnectionIdsChanged();
    void serialConnectionCountChanged();
    void udpConnectionCountChanged();
    void totalConnectionCountChanged();
    
    /**
     * @brief 连接创建成功信号
     * @param connectionId 连接ID
     * @param type 连接类型（"serial" 或 "udp"）
     */
    void connectionCreated(const QString& connectionId, const QString& type);
    
    /**
     * @brief 连接删除成功信号
     * @param connectionId 连接ID
     */
    void connectionDeleted(const QString& connectionId);
    
    /**
     * @brief 连接操作错误信号
     * @param error 错误信息
     */
    void connectionError(const QString& error);
    
private:
    // ========== 辅助方法 ==========
    
    /**
     * @brief 更新连接列表
     * 从 CommunicationService 同步连接列表
     */
    void updateConnectionLists();
    
    /**
     * @brief 添加串口连接 ID 到列表
     * @param connectionId 连接ID
     */
    void addSerialConnectionId(const QString& connectionId);
    
    /**
     * @brief 添加 UDP 连接 ID 到列表
     * @param connectionId 连接ID
     */
    void addUdpConnectionId(const QString& connectionId);
    
    /**
     * @brief 从列表移除连接 ID
     * @param connectionId 连接ID
     * @return 是否成功移除
     */
    bool removeConnectionId(const QString& connectionId);
    
    // ========== 成员变量 ==========
    CommunicationService* m_communicationService = nullptr;
    
    // 可用串口列表
    QStringList m_availablePorts;
    
    // 连接 ID 列表
    QStringList m_serialConnectionIds;
    QStringList m_udpConnectionIds;
};

} // namespace RCS

#endif // RCS_CONNECTION_MANAGER_VIEWMODEL_H
