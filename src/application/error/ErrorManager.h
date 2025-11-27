#pragma once

#include "ErrorCode.h"
#include <QObject>
#include <QString>
#include <QMutex>
#include <QLoggingCategory>

Q_DECLARE_LOGGING_CATEGORY(errorManager)

namespace RCS {

// 前向声明
class LogManager;

/**
 * @brief 错误管理器配置
 */
struct ErrorManagerConfig {
    bool enableErrorLogging = true;         // 启用错误日志
    int maxErrorHistory = 100;              // 最大错误历史记录数（用于调试）
    
    ErrorManagerConfig() = default;
};

/**
 * @brief 错误管理器
 * 
 * 负责应用程序错误的统一管理：
 * - 记录错误日志
 * - 统计错误信息
 * - 保存错误历史
 * - 发送错误信号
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
     * @brief 获取错误历史记录（用于调试）
     * @param maxCount 最大记录数
     * @return 错误历史记录列表
     */
    QList<ErrorInfo> getErrorHistory(int maxCount = -1) const;
    
    /**
     * @brief 清空错误历史记录
     */
    void clearErrorHistory();
    
    /**
     * @brief 获取错误统计
     */
    struct ErrorStatistics {
        int totalErrors = 0;
        QMap<ErrorCategory, int> errorsByCategory;
        QMap<ErrorLevel, int> errorsByLevel;
        
        void reset() {
            totalErrors = 0;
            errorsByCategory.clear();
            errorsByLevel.clear();
        }
    };
    
    ErrorStatistics getStatistics() const;
    
    /**
     * @brief 重置错误统计
     */
    void resetStatistics();
    
    /**
     * @brief 检查是否已初始化
     * @return 如果已初始化返回true
     */
    bool isInitialized() const { return m_isInitialized; }
    
    /**
     * @brief 设置日志管理器（用于记录错误日志）
     * @param logManager 日志管理器实例
     */
    void setLogManager(LogManager* logManager);

signals:
    /**
     * @brief 错误发生信号（用于QML）
     * @param errorData 错误信息（QVariantMap格式，QML可直接访问）
     */
    void errorOccurred(const QVariantMap& errorData);
    
    /**
     * @brief 错误报告信号（用于C++）
     * @param errorInfo 错误信息
     */
    void errorReported(const ErrorInfo& errorInfo);

private:
    // 辅助方法
    void logError(const ErrorInfo& errorInfo);
    void updateErrorStatistics(const ErrorInfo& errorInfo);
    void addToHistory(const ErrorInfo& errorInfo);
    void trimHistory();
    
    // 配置和状态
    ErrorManagerConfig m_config;
    bool m_isInitialized = false;
    
    // 错误历史（用于调试，保留最近的错误）
    QList<ErrorInfo> m_errorHistory;
    
    // 错误统计
    ErrorStatistics m_statistics;
    
    // 依赖注入
    LogManager* m_logManager = nullptr;
    
    // 线程安全
    mutable QMutex m_mutex;
};

} // namespace RCS

Q_DECLARE_METATYPE(RCS::ErrorManagerConfig)
Q_DECLARE_METATYPE(RCS::ErrorManager::ErrorStatistics)
