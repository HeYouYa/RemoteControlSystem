#pragma once

#include "ErrorCode.h"
#include "ErrorHandler.h"
#include "../../core/event/EventBus.h"
#include "../../core/state/StateStore.h"
#include <QObject>
#include <QString>
#include <QMutex>
#include <QTimer>
#include <QQueue>
#include <QLoggingCategory>
#include <memory>
#include <vector>

Q_DECLARE_LOGGING_CATEGORY(errorManager)

namespace RCS {

// 前向声明
class IEventBus;
class IStateStore;

/**
 * @brief 错误统计信息
 */
struct ErrorStatistics {
    int totalErrors = 0;                    // 总错误数
    int resolvedErrors = 0;                 // 已解决错误数
    int unresolvedErrors = 0;               // 未解决错误数
    QMap<ErrorCategory, int> errorsByCategory;  // 按类别统计
    QMap<ErrorLevel, int> errorsByLevel;        // 按级别统计
    QDateTime lastErrorTime;                // 最后错误时间
    QDateTime statisticsStartTime;          // 统计开始时间
    
    ErrorStatistics() : statisticsStartTime(QDateTime::currentDateTime()) {}
    
    // 重置统计
    void reset();
    
    // 转换为字符串
    QString toString() const;
    
    // 转换为JSON
    QVariantMap toVariantMap() const;
};

/**
 * @brief 错误管理器配置
 */
struct ErrorManagerConfig {
    bool enableAutoRecovery = true;         // 启用自动恢复
    bool enableErrorLogging = true;         // 启用错误日志
    bool enableStatistics = true;           // 启用错误统计
    int maxErrorHistory = 1000;             // 最大错误历史记录数
    int errorProcessingInterval = 100;      // 错误处理间隔(ms)
    int statisticsReportInterval = 60000;   // 统计报告间隔(ms)
    bool enableCircuitBreaker = true;       // 启用熔断器
    int circuitBreakerThreshold = 10;       // 熔断器阈值
    int circuitBreakerTimeout = 30000;      // 熔断器超时(ms)
    
    ErrorManagerConfig() = default;
};

/**
 * @brief 错误管理器
 * 
 * 负责应用程序错误的统一管理，包括错误收集、分类、处理、恢复和统计
 */
class ErrorManager : public QObject {
    Q_OBJECT
    
public:
    explicit ErrorManager(QObject* parent = nullptr);
    virtual ~ErrorManager();
    
    /**
     * @brief 初始化错误管理器
     * @param config 错误管理器配置
     * @return 初始化是否成功
     */
    bool initialize(const ErrorManagerConfig& config = ErrorManagerConfig());
    
    /**
     * @brief 关闭错误管理器
     */
    void shutdown();
    
    /**
     * @brief 设置配置
     * @param config 错误管理器配置
     */
    void setConfig(const ErrorManagerConfig& config);
    
    /**
     * @brief 获取配置
     * @return 错误管理器配置
     */
    ErrorManagerConfig getConfig() const { return m_config; }
    
    /**
     * @brief 报告错误
     * @param errorCode 错误代码
     * @param message 错误消息
     * @param context 错误上下文
     * @param file 文件名
     * @param line 行号
     * @param function 函数名
     * @param additionalData 附加数据
     */
    void reportError(const ErrorCode& errorCode, const QString& message, 
                    const QString& context = QString(),
                    const QString& file = QString(), int line = 0, 
                    const QString& function = QString(),
                    const QVariantMap& additionalData = QVariantMap());
    
    /**
     * @brief 报告错误信息
     * @param errorInfo 错误信息
     */
    void reportError(const ErrorInfo& errorInfo);
    
    /**
     * @brief 注册错误处理器
     * @param handler 错误处理器
     */
    void registerHandler(std::shared_ptr<IErrorHandler> handler);
    
    /**
     * @brief 注销错误处理器
     * @param handlerName 处理器名称
     */
    void unregisterHandler(const QString& handlerName);
    
    /**
     * @brief 获取错误处理器
     * @param handlerName 处理器名称
     * @return 错误处理器指针
     */
    std::shared_ptr<IErrorHandler> getHandler(const QString& handlerName) const;
    
    /**
     * @brief 获取所有错误处理器
     * @return 错误处理器列表
     */
    std::vector<std::shared_ptr<IErrorHandler>> getAllHandlers() const;
    
    /**
     * @brief 处理错误
     * @param errorInfo 错误信息
     * @return 处理是否成功
     */
    bool handleError(ErrorInfo& errorInfo);
    
    /**
     * @brief 获取错误统计信息
     * @return 错误统计信息
     */
    ErrorStatistics getStatistics() const;
    
    /**
     * @brief 重置错误统计
     */
    void resetStatistics();
    
    /**
     * @brief 获取错误历史记录
     * @param maxCount 最大记录数
     * @return 错误历史记录列表
     */
    QList<ErrorInfo> getErrorHistory(int maxCount = -1) const;
    
    /**
     * @brief 清空错误历史记录
     */
    void clearErrorHistory();
    
    /**
     * @brief 启用或禁用自动恢复
     * @param enabled 是否启用
     */
    void setAutoRecoveryEnabled(bool enabled);
    
    /**
     * @brief 检查是否已初始化
     * @return 如果已初始化返回true
     */
    bool isInitialized() const { return m_isInitialized; }
    
    /**
     * @brief 检查自动恢复是否启用
     * @return 如果启用返回true
     */
    bool isAutoRecoveryEnabled() const { return m_config.enableAutoRecovery; }
    
    /**
     * @brief 启用或禁用熔断器
     * @param enabled 是否启用
     */
    void setCircuitBreakerEnabled(bool enabled);
    
    /**
     * @brief 检查熔断器是否启用
     * @return 如果启用返回true
     */
    bool isCircuitBreakerEnabled() const { return m_config.enableCircuitBreaker; }
    
    /**
     * @brief 检查熔断器是否打开
     * @return 如果熔断器打开返回true
     */
    bool isCircuitBreakerOpen() const { return m_circuitBreakerOpen; }
    
    /**
     * @brief 重置熔断器
     */
    void resetCircuitBreaker();
    
    /**
     * @brief 获取单例实例
     * @return 错误管理器实例
     */
    static ErrorManager* instance();
    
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
     * @brief 错误发生信号（用于QML）
     * @param errorData 错误信息（QVariantMap格式，QML可直接访问）
     */
    void errorOccurred(const QVariantMap& errorData);
    
    /**
     * @brief 错误报告信号
     * @param errorInfo 错误信息
     */
    void errorReported(const ErrorInfo& errorInfo);
    
    /**
     * @brief 错误处理完成信号
     * @param errorInfo 错误信息
     * @param handled 是否成功处理
     */
    void errorHandled(const ErrorInfo& errorInfo, bool handled);
    
    /**
     * @brief 错误恢复信号
     * @param errorInfo 错误信息
     * @param recovered 是否成功恢复
     */
    void errorRecovered(const ErrorInfo& errorInfo, bool recovered);
    
    /**
     * @brief 统计报告信号
     * @param statistics 统计信息
     */
    void statisticsReport(const ErrorStatistics& statistics);
    
    /**
     * @brief 熔断器状态变化信号
     * @param open 熔断器是否打开
     */
    void circuitBreakerStateChanged(bool open);

private slots:
    void processErrorQueue();
    void generateStatisticsReport();
    void checkCircuitBreaker();

private:
    // 初始化方法
    void setupDefaultHandlers();
    void setupTimers();
    
    // 错误处理
    bool processError(ErrorInfo& errorInfo);
    std::vector<std::shared_ptr<IErrorHandler>> findHandlers(const ErrorCode& errorCode) const;
    
    // 统计更新
    void updateStatistics(const ErrorInfo& errorInfo, bool handled);
    
    // 熔断器管理
    void updateCircuitBreaker(bool success);
    void openCircuitBreaker();
    void closeCircuitBreaker();
    
    // 辅助方法
    void addToHistory(const ErrorInfo& errorInfo);
    void trimHistory();
    
    // 配置和状态
    ErrorManagerConfig m_config;
    bool m_isInitialized = false;
    
    // 错误处理器
    std::vector<std::shared_ptr<IErrorHandler>> m_handlers;
    
    // 错误队列
    QQueue<ErrorInfo> m_errorQueue;
    QTimer* m_processingTimer = nullptr;
    
    // 统计信息
    ErrorStatistics m_statistics;
    QTimer* m_statisticsTimer = nullptr;
    
    // 错误历史
    QList<ErrorInfo> m_errorHistory;
    
    // 熔断器
    bool m_circuitBreakerOpen = false;
    int m_circuitBreakerFailureCount = 0;
    QDateTime m_circuitBreakerOpenTime;
    QTimer* m_circuitBreakerTimer = nullptr;
    
    // 线程安全
    mutable QMutex m_mutex;
    
    // 核心架构依赖
    IEventBus* m_eventBus = nullptr;
    IStateStore* m_stateStore = nullptr;
    
    // 辅助方法
    void publishErrorEvent(const ErrorInfo& errorInfo);
    void publishRecoveryEvent(const ErrorInfo& errorInfo, const QString& method);
    void updateStateStore();
    
    // 单例
    static ErrorManager* s_instance;
    static QMutex s_instanceMutex;
};

// 便利宏定义
#define REPORT_ERROR(errorCode, message) \
    RCS::ErrorManager::instance()->reportError(errorCode, message, QString(), __FILE__, __LINE__, Q_FUNC_INFO)

#define REPORT_ERROR_WITH_CONTEXT(errorCode, message, context) \
    RCS::ErrorManager::instance()->reportError(errorCode, message, context, __FILE__, __LINE__, Q_FUNC_INFO)

#define REPORT_ERROR_WITH_DATA(errorCode, message, context, data) \
    RCS::ErrorManager::instance()->reportError(errorCode, message, context, __FILE__, __LINE__, Q_FUNC_INFO, data)

} // namespace RCS

Q_DECLARE_METATYPE(RCS::ErrorStatistics)
Q_DECLARE_METATYPE(RCS::ErrorManagerConfig)
