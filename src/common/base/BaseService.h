#pragma once

#include <QObject>
#include <QString>
#include <QVariantMap>

namespace RCS {

// 前向声明
class IEventBus;
class LogManager;
class ErrorManager;
class ConfigurationManager;
class ErrorCode;

/**
 * @brief 服务基类
 * 
 * 提供所有服务的通用功能：
 * - 完整的生命周期管理（initialize/start/stop/shutdown）
 * - 状态查询（isInitialized/isRunning）
 * - 依赖注入（EventBus, LogManager, ErrorManager, ConfigurationManager）
 * - 日志记录辅助方法
 * - 错误报告辅助方法
 * - 标准信号（statusChanged/errorOccurred）
 */
class BaseService : public QObject
{
    Q_OBJECT
    
public:
    explicit BaseService(const QString& serviceName, QObject* parent = nullptr);
    virtual ~BaseService();
    
    // ========== 生命周期管理 ==========
    /**
     * @brief 初始化服务（程序启动时调用）
     * 子类应该重写 doInitialize() 而不是这个方法
     */
    bool initialize();
    
    /**
     * @brief 启动服务（登录后调用）
     * 子类应该重写 doStart() 而不是这个方法
     */
    bool start();
    
    /**
     * @brief 停止服务（登出时调用）
     * 子类应该重写 doStop() 而不是这个方法
     */
    void stop();
    
    /**
     * @brief 关闭服务（程序退出时调用）
     * 子类应该重写 doShutdown() 而不是这个方法
     */
    void shutdown();
    
    // ========== 状态查询 ==========
    /**
     * @brief 检查是否已初始化
     */
    bool isInitialized() const { return m_isInitialized; }
    
    /**
     * @brief 检查服务是否正在运行
     */
    bool isRunning() const { return m_isRunning; }
    
    /**
     * @brief 获取服务名称
     */
    QString getName() const { return m_serviceName; }
    
    /**
     * @brief 获取服务版本（子类可重写）
     */
    virtual QString getVersion() const { return "1.0.0"; }
    
    /**
     * @brief 获取服务状态信息
     */
    QVariantMap getStatus() const;
    
    // ========== 依赖注入 ==========
    virtual void setEventBus(IEventBus* eventBus);
    virtual void setLogManager(LogManager* logManager);
    virtual void setErrorManager(ErrorManager* errorManager);
    virtual void setConfigurationManager(ConfigurationManager* configManager);
    
signals:
    /**
     * @brief 服务状态变化信号
     * @param serviceName 服务名称
     * @param status 新的状态信息
     */
    void statusChanged(const QString& serviceName, const QVariantMap& status);
    
    /**
     * @brief 服务错误信号
     * @param serviceName 服务名称
     * @param error 错误信息
     */
    void errorOccurred(const QString& serviceName, const QString& error);
    
protected:
    // ========== 子类需要实现的方法 ==========
    /**
     * @brief 子类实现具体的初始化逻辑
     * 在程序启动时调用，只初始化不连接设备
     */
    virtual bool doInitialize() = 0;
    
    /**
     * @brief 子类实现具体的启动逻辑
     * 在登录成功后调用，连接设备并开始工作
     * @return 启动是否成功
     */
    virtual bool doStart() { return true; }  // 默认实现，子类可选择性重写
    
    /**
     * @brief 子类实现具体的停止逻辑
     * 在登出时调用，断开设备但保留服务状态
     */
    virtual void doStop() {}  // 默认实现，子类可选择性重写
    
    /**
     * @brief 子类实现具体的关闭逻辑
     * 在程序退出时调用，完全清理资源
     */
    virtual void doShutdown() = 0;
    
    // ========== 日志记录辅助方法 ==========
    /**
     * @brief 记录信息日志
     */
    void logInfo(const QString& message, const QString& details = QString());
    
    /**
     * @brief 记录警告日志
     */
    void logWarning(const QString& message, const QString& details = QString());
    
    /**
     * @brief 记录错误日志
     */
    void logError(const QString& message, const QString& details = QString());
    
    /**
     * @brief 记录调试日志
     */
    void logDebug(const QString& message, const QString& details = QString());
    
    // ========== 错误报告辅助方法 ==========
    /**
     * @brief 报告错误
     */
    void reportError(const ErrorCode& errorCode, const QString& message);
    
    // ========== 访问依赖项 ==========
    IEventBus* eventBus() const { return m_eventBus; }
    LogManager* logManager() const { return m_logManager; }
    ErrorManager* errorManager() const { return m_errorManager; }
    ConfigurationManager* configManager() const { return m_configManager; }
    
private:
    QString m_serviceName;
    bool m_isInitialized;
    bool m_isRunning;
    
    // 依赖项
    IEventBus* m_eventBus;
    LogManager* m_logManager;
    ErrorManager* m_errorManager;
    ConfigurationManager* m_configManager;
};

} // namespace RCS