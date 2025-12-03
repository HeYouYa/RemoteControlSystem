#ifndef RCS_COMMUNICATION_STATUS_VIEWMODEL_H
#define RCS_COMMUNICATION_STATUS_VIEWMODEL_H

#include "../base/BaseViewModel.h"
#include "../../common/types/CoreTypes.h"
#include <QVariantList>
#include <QVariantMap>

namespace RCS {

class CommunicationService;

/**
 * @brief 通信状态总览 ViewModel
 * 
 * 继承 BaseViewModel，提供所有通信连接的状态总览。
 * 适用于操作界面状态栏显示，提供串口和 UDP 的连接状态便捷属性。
 * 
 * Requirements: 1.1, 1.3, 1.4
 */
class CommunicationStatusViewModel : public BaseViewModel
{
    Q_OBJECT
    
    // ========== 所有连接列表 ==========
    Q_PROPERTY(QVariantList allConnections READ allConnections NOTIFY allConnectionsChanged)
    Q_PROPERTY(int totalConnections READ totalConnections NOTIFY totalConnectionsChanged)
    Q_PROPERTY(int totalConnectedCount READ totalConnectedCount NOTIFY totalConnectedCountChanged)
    Q_PROPERTY(int totalErrorCount READ totalErrorCount NOTIFY totalErrorCountChanged)
    
    // ========== 串口状态（多连接）==========
    Q_PROPERTY(QVariantList serialConnections READ serialConnections NOTIFY serialConnectionsChanged)
    Q_PROPERTY(int serialCount READ serialCount NOTIFY serialCountChanged)
    Q_PROPERTY(int serialConnectedCount READ serialConnectedCount NOTIFY serialConnectedCountChanged)
    Q_PROPERTY(bool serialConnected READ serialConnected NOTIFY serialConnectedChanged)
    Q_PROPERTY(QString serialStatus READ serialStatus NOTIFY serialStatusChanged)
    
    // ========== UDP 状态（多连接）==========
    Q_PROPERTY(QVariantList udpConnections READ udpConnections NOTIFY udpConnectionsChanged)
    Q_PROPERTY(int udpCount READ udpCount NOTIFY udpCountChanged)
    Q_PROPERTY(int udpConnectedCount READ udpConnectedCount NOTIFY udpConnectedCountChanged)
    Q_PROPERTY(bool udpConnected READ udpConnected NOTIFY udpConnectedChanged)
    Q_PROPERTY(QString udpStatus READ udpStatus NOTIFY udpStatusChanged)
    
    // ========== 全局统计 ==========
    Q_PROPERTY(qint64 totalBytesSent READ totalBytesSent NOTIFY totalBytesSentChanged)
    Q_PROPERTY(qint64 totalBytesReceived READ totalBytesReceived NOTIFY totalBytesReceivedChanged)
    
    // ========== 兼容旧属性（已废弃，保留向后兼容）==========
    Q_PROPERTY(QVariantList connections READ allConnections NOTIFY allConnectionsChanged)
    Q_PROPERTY(int connectedCount READ totalConnectedCount NOTIFY totalConnectedCountChanged)
    Q_PROPERTY(int errorCount READ totalErrorCount NOTIFY totalErrorCountChanged)
    
public:
    explicit CommunicationStatusViewModel(QObject* parent = nullptr);
    ~CommunicationStatusViewModel() override;
    
    // ========== 依赖注入 ==========
    
    /**
     * @brief 设置通信服务
     * @param service 通信服务实例
     */
    void setCommunicationService(CommunicationService* service);

    // ========== 属性访问器 ==========
    
    // ========== 所有连接 ==========
    
    /**
     * @brief 获取所有连接列表
     * @return 连接信息列表（QVariantList）
     */
    QVariantList allConnections() const;
    
    /**
     * @brief 获取总连接数
     */
    int totalConnections() const { return m_totalConnections; }
    
    /**
     * @brief 获取已连接数
     */
    int totalConnectedCount() const { return m_totalConnectedCount; }
    
    /**
     * @brief 获取错误连接数
     */
    int totalErrorCount() const { return m_totalErrorCount; }
    
    // ========== 串口连接 ==========
    
    /**
     * @brief 获取所有串口连接列表
     * @return 串口连接信息列表（QVariantList）
     */
    QVariantList serialConnections() const;
    
    /**
     * @brief 获取串口总数
     */
    int serialCount() const { return m_serialCount; }
    
    /**
     * @brief 获取已连接的串口数
     */
    int serialConnectedCount() const { return m_serialConnectedCount; }
    
    /**
     * @brief 是否有任意串口已连接
     */
    bool serialConnected() const { return m_serialConnectedCount > 0; }
    
    /**
     * @brief 获取串口状态文本
     * @return "已连接 (2/3)" / "未连接" / "错误"
     */
    QString serialStatus() const { return m_serialStatus; }
    
    // ========== UDP 连接 ==========
    
    /**
     * @brief 获取所有 UDP 连接列表
     * @return UDP 连接信息列表（QVariantList）
     */
    QVariantList udpConnections() const;
    
    /**
     * @brief 获取 UDP 总数
     */
    int udpCount() const { return m_udpCount; }
    
    /**
     * @brief 获取已连接的 UDP 数
     */
    int udpConnectedCount() const { return m_udpConnectedCount; }
    
    /**
     * @brief 是否有任意 UDP 已连接
     */
    bool udpConnected() const { return m_udpConnectedCount > 0; }
    
    /**
     * @brief 获取 UDP 状态文本
     * @return "已连接 (1/2)" / "未连接" / "错误"
     */
    QString udpStatus() const { return m_udpStatus; }
    
    // ========== 全局统计 ==========
    
    /**
     * @brief 获取总发送字节数
     */
    qint64 totalBytesSent() const { return m_totalBytesSent; }
    
    /**
     * @brief 获取总接收字节数
     */
    qint64 totalBytesReceived() const { return m_totalBytesReceived; }
    
public slots:
    /**
     * @brief 刷新所有状态
     * 从 CommunicationService 重新获取所有连接状态
     */
    void refresh();
    
    /**
     * @brief 获取指定连接的详细信息
     * @param connectionId 连接ID
     * @return 连接信息（QVariantMap）
     */
    QVariantMap getConnectionInfo(const QString& connectionId) const;
    
    /**
     * @brief 获取指定索引的串口连接信息
     * @param index 串口索引
     * @return 连接信息（QVariantMap）
     */
    QVariantMap getSerialConnectionInfo(int index) const;
    
    /**
     * @brief 获取指定索引的 UDP 连接信息
     * @param index UDP 索引
     * @return 连接信息（QVariantMap）
     */
    QVariantMap getUdpConnectionInfo(int index) const;
    
signals:
    // ========== 所有连接信号 ==========
    void allConnectionsChanged();
    void totalConnectionsChanged();
    void totalConnectedCountChanged();
    void totalErrorCountChanged();
    
    // ========== 串口连接信号 ==========
    void serialConnectionsChanged();
    void serialCountChanged();
    void serialConnectedCountChanged();
    void serialConnectedChanged();
    void serialStatusChanged();
    
    // ========== UDP 连接信号 ==========
    void udpConnectionsChanged();
    void udpCountChanged();
    void udpConnectedCountChanged();
    void udpConnectedChanged();
    void udpStatusChanged();
    
    // ========== 全局统计信号 ==========
    void totalBytesSentChanged();
    void totalBytesReceivedChanged();
    
    /**
     * @brief 连接状态变化信号
     * @param connectionId 连接ID
     * @param state 新状态
     */
    void connectionStateChanged(const QString& connectionId, int state);
    
private slots:
    /**
     * @brief 处理连接状态变化
     * @param connectionId 连接ID
     * @param state 新状态
     */
    void onConnectionStateChanged(const QString& connectionId, int state);
    
    /**
     * @brief 处理连接错误
     * @param connectionId 连接ID
     * @param error 错误信息
     */
    void onConnectionError(const QString& connectionId, const QString& error);
    
private:
    // ========== 辅助方法 ==========
    
    /**
     * @brief 更新所有统计
     */
    void updateAllStats();
    
    /**
     * @brief 更新串口状态
     */
    void updateSerialStatus();
    
    /**
     * @brief 更新 UDP 状态
     */
    void updateUdpStatus();
    
    /**
     * @brief 生成状态文本
     * @param connectedCount 已连接数
     * @param totalCount 总数
     * @param hasError 是否有错误
     * @return 状态文本，如 "已连接 (2/3)"
     */
    QString generateStatusText(int connectedCount, int totalCount, bool hasError) const;
    
    /**
     * @brief 获取连接状态文本
     * @param state 连接状态
     * @return 状态文本
     */
    QString getStateText(ConnectionState state) const;
    
    // ========== 成员变量 ==========
    CommunicationService* m_communicationService = nullptr;
    
    // 连接列表缓存
    QVariantList m_allConnections;
    QVariantList m_serialConnections;
    QVariantList m_udpConnections;
    
    // 总连接统计
    int m_totalConnections = 0;
    int m_totalConnectedCount = 0;
    int m_totalErrorCount = 0;
    
    // 串口统计
    int m_serialCount = 0;
    int m_serialConnectedCount = 0;
    bool m_serialHasError = false;
    QString m_serialStatus = "未连接";
    
    // UDP 统计
    int m_udpCount = 0;
    int m_udpConnectedCount = 0;
    bool m_udpHasError = false;
    QString m_udpStatus = "未连接";
    
    // 全局统计
    qint64 m_totalBytesSent = 0;
    qint64 m_totalBytesReceived = 0;
};

} // namespace RCS

#endif // RCS_COMMUNICATION_STATUS_VIEWMODEL_H
