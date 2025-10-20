#pragma once

#include "ErrorCode.h"
#include <QObject>
#include <QString>
#include <QDateTime>
#include <QVariantMap>
#include <functional>

namespace RCS {

/**
 * @brief 错误信息结构
 */
struct ErrorInfo {
    ErrorCode errorCode;                    // 错误代码
    QString message;                        // 错误消息
    QString context;                        // 错误上下文
    QString file;                          // 发生错误的文件
    int line = 0;                          // 发生错误的行号
    QString function;                      // 发生错误的函数
    QDateTime timestamp;                   // 错误发生时间
    QVariantMap additionalData;            // 附加数据
    int retryCount = 0;                    // 重试次数
    
    ErrorInfo() : timestamp(QDateTime::currentDateTime()) {}
    
    ErrorInfo(const ErrorCode& code, const QString& msg, const QString& ctx = QString())
        : errorCode(code), message(msg), context(ctx), timestamp(QDateTime::currentDateTime()) {}
    
    // 转换为字符串
    QString toString() const;
    
    // 转换为JSON
    QVariantMap toVariantMap() const;
    
    // 从JSON创建
    static ErrorInfo fromVariantMap(const QVariantMap& map);
};

/**
 * @brief 错误处理器接口
 */
class IErrorHandler {
public:
    virtual ~IErrorHandler() = default;
    
    /**
     * @brief 处理错误
     * @param errorInfo 错误信息
     * @return 处理是否成功
     */
    virtual bool handleError(const ErrorInfo& errorInfo) = 0;
    
    /**
     * @brief 检查是否可以处理指定错误
     * @param errorCode 错误代码
     * @return 如果可以处理返回true
     */
    virtual bool canHandle(const ErrorCode& errorCode) const = 0;
    
    /**
     * @brief 获取处理器名称
     * @return 处理器名称
     */
    virtual QString getName() const = 0;
    
    /**
     * @brief 获取处理器优先级
     * @return 优先级（数值越大优先级越高）
     */
    virtual int getPriority() const = 0;
};

/**
 * @brief 重试错误处理器
 */
class RetryErrorHandler : public IErrorHandler {
public:
    explicit RetryErrorHandler(int maxRetries = 3, int retryInterval = 1000);
    
    bool handleError(const ErrorInfo& errorInfo) override;
    bool canHandle(const ErrorCode& errorCode) const override;
    QString getName() const override { return "RetryErrorHandler"; }
    int getPriority() const override { return 100; }
    
    void setMaxRetries(int maxRetries) { m_maxRetries = maxRetries; }
    void setRetryInterval(int interval) { m_retryInterval = interval; }
    
    // 设置重试回调函数
    void setRetryCallback(std::function<bool()> callback) { m_retryCallback = callback; }

private:
    int m_maxRetries;
    int m_retryInterval;
    std::function<bool()> m_retryCallback;
};

/**
 * @brief 重启错误处理器
 */
class RestartErrorHandler : public IErrorHandler {
public:
    explicit RestartErrorHandler();
    
    bool handleError(const ErrorInfo& errorInfo) override;
    bool canHandle(const ErrorCode& errorCode) const override;
    QString getName() const override { return "RestartErrorHandler"; }
    int getPriority() const override { return 200; }
    
    // 设置重启回调函数
    void setRestartCallback(std::function<bool()> callback) { m_restartCallback = callback; }

private:
    std::function<bool()> m_restartCallback;
};

/**
 * @brief 降级错误处理器
 */
class FallbackErrorHandler : public IErrorHandler {
public:
    explicit FallbackErrorHandler();
    
    bool handleError(const ErrorInfo& errorInfo) override;
    bool canHandle(const ErrorCode& errorCode) const override;
    QString getName() const override { return "FallbackErrorHandler"; }
    int getPriority() const override { return 50; }
    
    // 设置降级回调函数
    void setFallbackCallback(std::function<bool()> callback) { m_fallbackCallback = callback; }

private:
    std::function<bool()> m_fallbackCallback;
};

/**
 * @brief 忽略错误处理器
 */
class IgnoreErrorHandler : public IErrorHandler {
public:
    explicit IgnoreErrorHandler();
    
    bool handleError(const ErrorInfo& errorInfo) override;
    bool canHandle(const ErrorCode& errorCode) const override;
    QString getName() const override { return "IgnoreErrorHandler"; }
    int getPriority() const override { return 10; }
};

/**
 * @brief 用户操作错误处理器
 */
class UserActionErrorHandler : public IErrorHandler {
public:
    explicit UserActionErrorHandler();
    
    bool handleError(const ErrorInfo& errorInfo) override;
    bool canHandle(const ErrorCode& errorCode) const override;
    QString getName() const override { return "UserActionErrorHandler"; }
    int getPriority() const override { return 150; }
    
    // 设置用户操作回调函数
    void setUserActionCallback(std::function<bool(const ErrorInfo&)> callback) { m_userActionCallback = callback; }

private:
    std::function<bool(const ErrorInfo&)> m_userActionCallback;
};

/**
 * @brief 系统重启错误处理器
 */
class SystemRestartErrorHandler : public IErrorHandler {
public:
    explicit SystemRestartErrorHandler();
    
    bool handleError(const ErrorInfo& errorInfo) override;
    bool canHandle(const ErrorCode& errorCode) const override;
    QString getName() const override { return "SystemRestartErrorHandler"; }
    int getPriority() const override { return 300; }
    
    // 设置系统重启回调函数
    void setSystemRestartCallback(std::function<bool()> callback) { m_systemRestartCallback = callback; }

private:
    std::function<bool()> m_systemRestartCallback;
};

/**
 * @brief 日志错误处理器
 */
class LogErrorHandler : public IErrorHandler {
public:
    explicit LogErrorHandler();
    
    bool handleError(const ErrorInfo& errorInfo) override;
    bool canHandle(const ErrorCode& errorCode) const override;
    QString getName() const override { return "LogErrorHandler"; }
    int getPriority() const override { return 1; }
};

} // namespace RCS

Q_DECLARE_METATYPE(RCS::ErrorInfo)
