#pragma once

#include "SecurityPolicy.h"
#include "AccessControl.h"
#include "../../core/event/EventBus.h"
#include "../../core/state/StateStore.h"
#include <QObject>
#include <QString>
#include <QMutex>
#include <QTimer>
#include <QQueue>
#include <QLoggingCategory>
#include <memory>

Q_DECLARE_LOGGING_CATEGORY(securityManager)

namespace RCS {

// 前向声明
class IEventBus;
class IStateStore;

/**
 * @brief 安全管理器配置
 */
struct SecurityManagerConfig {
    SecurityPolicyConfig policy;            // 安全策略配置
    bool enableEventLogging = true;         // 启用事件日志
    bool enableAuditTrail = true;           // 启用审计跟踪
    bool enableIntrusionDetection = true;   // 启用入侵检测
    int eventProcessingInterval = 1000;     // 事件处理间隔(ms)
    int auditReportInterval = 3600000;      // 审计报告间隔(ms) - 1小时
    int maxEventHistory = 10000;            // 最大事件历史记录数
    QString encryptionKey;                  // 加密密钥
    
    SecurityManagerConfig() = default;
};

/**
 * @brief 安全管理器
 * 
 * 负责应用程序安全的统一管理，包括用户认证、访问控制、安全审计、入侵检测等
 */
class SecurityManager : public QObject {
    Q_OBJECT
    
public:
    explicit SecurityManager(QObject* parent = nullptr);
    virtual ~SecurityManager();
    
    /**
     * @brief 初始化安全管理器
     * @param config 安全管理器配置
     * @return 初始化是否成功
     */
    bool initialize(const SecurityManagerConfig& config = SecurityManagerConfig());
    
    /**
     * @brief 关闭安全管理器
     */
    void shutdown();
    
    /**
     * @brief 设置配置
     * @param config 安全管理器配置
     */
    void setConfig(const SecurityManagerConfig& config);
    
    /**
     * @brief 获取配置
     * @return 安全管理器配置
     */
    SecurityManagerConfig getConfig() const { return m_config; }
    
    /**
     * @brief 获取访问控制器
     * @return 访问控制器指针
     */
    AccessController* getAccessController() const { return m_accessController.get(); }
    
    /**
     * @brief 用户认证
     * @param username 用户名
     * @param password 密码
     * @param clientIP 客户端IP
     * @param userAgent 用户代理
     * @return 认证成功返回会话信息，失败返回空
     */
    SessionInfo authenticate(const QString& username, const QString& password, 
                           const QString& clientIP = QString(), const QString& userAgent = QString());
    
    /**
     * @brief 用户登出
     * @param sessionId 会话ID
     * @return 登出是否成功
     */
    bool logout(const QString& sessionId);
    
    /**
     * @brief 检查访问权限
     * @param userId 用户ID
     * @param resource 资源
     * @param action 操作
     * @param permission 权限
     * @param sessionId 会话ID
     * @param clientIP 客户端IP
     * @return 访问结果
     */
    AccessResult checkAccess(const QString& userId, const QString& resource, const QString& action,
                           Permission permission, const QString& sessionId = QString(), 
                           const QString& clientIP = QString());
    
    /**
     * @brief 创建用户
     * @param userInfo 用户信息
     * @param password 密码
     * @return 创建是否成功
     */
    bool createUser(const UserInfo& userInfo, const QString& password);
    
    /**
     * @brief 更新用户
     * @param userInfo 用户信息
     * @return 更新是否成功
     */
    bool updateUser(const UserInfo& userInfo);
    
    /**
     * @brief 删除用户
     * @param userId 用户ID
     * @return 删除是否成功
     */
    bool deleteUser(const QString& userId);
    
    /**
     * @brief 更改密码
     * @param userId 用户ID
     * @param oldPassword 旧密码
     * @param newPassword 新密码
     * @return 更改是否成功
     */
    bool changePassword(const QString& userId, const QString& oldPassword, const QString& newPassword);
    
    /**
     * @brief 重置密码
     * @param userId 用户ID
     * @param newPassword 新密码
     * @return 重置是否成功
     */
    bool resetPassword(const QString& userId, const QString& newPassword);
    
    /**
     * @brief 锁定用户
     * @param userId 用户ID
     * @param reason 锁定原因
     * @return 锁定是否成功
     */
    bool lockUser(const QString& userId, const QString& reason = QString());
    
    /**
     * @brief 解锁用户
     * @param userId 用户ID
     * @return 解锁是否成功
     */
    bool unlockUser(const QString& userId);
    
    /**
     * @brief 记录安全事件
     * @param event 安全事件
     */
    void recordSecurityEvent(const SecurityEvent& event);
    
    /**
     * @brief 记录安全事件
     * @param type 事件类型
     * @param userId 用户ID
     * @param description 事件描述
     * @param sessionId 会话ID
     * @param sourceIP 源IP地址
     * @param resource 涉及资源
     * @param details 事件详情
     */
    void recordSecurityEvent(SecurityEventType type, const QString& userId, const QString& description,
                           const QString& sessionId = QString(), const QString& sourceIP = QString(),
                           const QString& resource = QString(), const QVariantMap& details = QVariantMap());
    
    /**
     * @brief 获取安全事件历史
     * @param maxCount 最大记录数
     * @return 安全事件列表
     */
    QList<SecurityEvent> getSecurityEventHistory(int maxCount = -1) const;
    
    /**
     * @brief 清空安全事件历史
     */
    void clearSecurityEventHistory();
    
    /**
     * @brief 加密数据
     * @param data 原始数据
     * @return 加密后的数据
     */
    QByteArray encryptData(const QByteArray& data);
    
    /**
     * @brief 解密数据
     * @param encryptedData 加密的数据
     * @return 解密后的数据
     */
    QByteArray decryptData(const QByteArray& encryptedData);
    
    /**
     * @brief 生成密码哈希
     * @param password 密码
     * @param salt 盐值
     * @return 密码哈希
     */
    QString generatePasswordHash(const QString& password, const QString& salt = QString());
    
    /**
     * @brief 验证密码
     * @param password 密码
     * @param hash 密码哈希
     * @param salt 盐值
     * @return 验证是否通过
     */
    bool verifyPassword(const QString& password, const QString& hash, const QString& salt = QString());
    
    /**
     * @brief 生成随机盐值
     * @return 盐值
     */
    QString generateSalt();
    
    /**
     * @brief 检查密码强度
     * @param password 密码
     * @param errorMessage 错误信息输出
     * @return 密码是否符合要求
     */
    bool validatePassword(const QString& password, QString& errorMessage);
    
    /**
     * @brief 启用或禁用安全功能
     * @param enabled 是否启用
     */
    void setSecurityEnabled(bool enabled);
    
    /**
     * @brief 检查是否已初始化
     * @return 如果已初始化返回true
     */
    bool isInitialized() const { return m_isInitialized; }
    
    /**
     * @brief 检查安全功能是否启用
     * @return 如果启用返回true
     */
    bool isSecurityEnabled() const { return m_securityEnabled; }
    
    /**
     * @brief 获取单例实例
     * @return 安全管理器实例
     */
    static SecurityManager* instance();
    
    /**
     * @brief 设置事件总线（依赖注入）
     * @param eventBus 事件总线
     */
    void setEventBus(IEventBus* eventBus);
    
    /**
     * @brief 设置状态存储（依赖注入）
     * @param stateStore 状态存储
     */
    void setStateStore(IStateStore* stateStore);

signals:
    /**
     * @brief 用户认证成功信号
     * @param sessionInfo 会话信息
     */
    void userAuthenticated(const SessionInfo& sessionInfo);
    
    /**
     * @brief 用户认证失败信号
     * @param username 用户名
     * @param reason 失败原因
     */
    void authenticationFailed(const QString& username, const QString& reason);
    
    /**
     * @brief 用户登出信号
     * @param sessionId 会话ID
     */
    void userLoggedOut(const QString& sessionId);
    
    /**
     * @brief 访问被拒绝信号
     * @param userId 用户ID
     * @param resource 资源
     * @param reason 拒绝原因
     */
    void accessDenied(const QString& userId, const QString& resource, const QString& reason);
    
    /**
     * @brief 安全事件信号
     * @param event 安全事件
     */
    void securityEventOccurred(const SecurityEvent& event);
    
    /**
     * @brief 入侵检测信号
     * @param sourceIP 源IP地址
     * @param description 检测描述
     */
    void intrusionDetected(const QString& sourceIP, const QString& description);
    
    /**
     * @brief 审计报告信号
     * @param reportData 报告数据
     */
    void auditReport(const QVariantMap& reportData);

private slots:
    void processSecurityEvents();
    void generateAuditReport();
    void onAccessDenied(const AccessRequest& request, AccessResult result);
    void onUserLocked(const QString& userId, const QString& reason);

private:
    // 初始化方法
    void setupTimers();
    void setupConnections();
    void loadUserCredentials();
    void saveUserCredentials();
    
    // 认证相关
    bool authenticateUser(const QString& username, const QString& password);
    UserInfo findUserByUsername(const QString& username) const;
    
    // 事件处理
    void processSecurityEvent(const SecurityEvent& event);
    void detectIntrusion(const SecurityEvent& event);
    void addToEventHistory(const SecurityEvent& event);
    void trimEventHistory();
    
    // 加密相关
    QByteArray getEncryptionKey() const;
    
    // 审计相关
    QVariantMap generateAuditData() const;
    
    // 配置和状态
    SecurityManagerConfig m_config;
    bool m_isInitialized = false;
    bool m_securityEnabled = true;
    
    // 组件
    std::unique_ptr<AccessController> m_accessController;
    
    // 用户凭据存储
    QMap<QString, QString> m_userPasswords;  // username -> password hash
    QMap<QString, QString> m_userSalts;      // username -> salt
    
    // 事件队列和历史
    QQueue<SecurityEvent> m_eventQueue;
    QList<SecurityEvent> m_eventHistory;
    
    // 定时器
    QTimer* m_eventProcessingTimer = nullptr;
    QTimer* m_auditReportTimer = nullptr;
    
    // 线程安全
    mutable QMutex m_mutex;
    
    // 核心架构依赖
    IEventBus* m_eventBus = nullptr;
    IStateStore* m_stateStore = nullptr;
    
    // 辅助方法
    void publishLoginEvent(const SessionInfo& session);
    void publishLogoutEvent(const QString& username, const QString& userId);
    void publishLoginFailedEvent(const QString& username, const QString& reason);
    void publishAuditEvent(const QString& event, const QString& userId, const QString& details);
    void updateStateStore();
    
    // 单例
    static SecurityManager* s_instance;
    static QMutex s_instanceMutex;
};

} // namespace RCS

Q_DECLARE_METATYPE(RCS::SecurityManagerConfig)
