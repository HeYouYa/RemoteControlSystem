#pragma once

#include <QObject>
#include <QQueue>
#include <QTimer>
#include <QMutex>
#include <QLoggingCategory>
#include "common/types/CoreTypes.h"

Q_DECLARE_LOGGING_CATEGORY(deviceCommandExecutor)

namespace RCS {

/**
 * @brief 设备命令执行器
 * 
 * 负责管理和执行设备命令队列，支持优先级、超时处理等功能
 */
class DeviceCommandExecutor : public QObject
{
    Q_OBJECT

public:
    explicit DeviceCommandExecutor(QObject* parent = nullptr);
    ~DeviceCommandExecutor() override;

    /**
     * @brief 添加命令到执行队列
     * @param command 要执行的命令
     * @return 是否成功添加
     */
    bool enqueueCommand(const DeviceCommand& command);

    /**
     * @brief 取消指定命令
     * @param commandId 命令ID
     * @return 是否成功取消
     */
    bool cancelCommand(const QString& commandId);

    /**
     * @brief 清空命令队列
     */
    void clearQueue();

    /**
     * @brief 获取队列中的命令数量
     * @return 命令数量
     */
    int getQueueSize() const;

    /**
     * @brief 获取当前执行的命令ID
     * @return 命令ID，如果没有正在执行的命令则返回空字符串
     */
    QString getCurrentCommandId() const;

    /**
     * @brief 设置命令执行超时时间
     * @param timeout 超时时间（毫秒）
     */
    void setCommandTimeout(int timeout) { m_defaultTimeout = timeout; }

    /**
     * @brief 获取命令执行超时时间
     * @return 超时时间（毫秒）
     */
    int getCommandTimeout() const { return m_defaultTimeout; }

    /**
     * @brief 启动命令执行器
     */
    void start();

    /**
     * @brief 停止命令执行器
     */
    void stop();

    /**
     * @brief 检查执行器是否正在运行
     * @return 是否运行中
     */
    bool isRunning() const { return m_isRunning; }

signals:
    /**
     * @brief 命令执行完成信号
     * @param commandId 命令ID
     * @param result 执行结果
     */
    void commandCompleted(const QString& commandId, const DeviceOperationResult& result);

    /**
     * @brief 命令执行超时信号
     * @param commandId 命令ID
     */
    void commandTimeout(const QString& commandId);

    /**
     * @brief 命令队列状态变化信号
     * @param queueSize 当前队列大小
     */
    void queueStatusChanged(int queueSize);

private slots:
    void processCommandQueue();
    void onCommandTimeout();

private:
    struct QueuedCommand {
        DeviceCommand command;
        QDateTime enqueueTime;
        int timeoutMs;
        
        QueuedCommand(const DeviceCommand& cmd, int timeout = 5000)
            : command(cmd), enqueueTime(QDateTime::currentDateTime()), timeoutMs(timeout) {}
        
        // 优先级比较（优先级高的排在前面）
        bool operator<(const QueuedCommand& other) const {
            return command.priority < other.command.priority;
        }
    };

    // 命令队列管理
    QQueue<QueuedCommand> m_commandQueue;
    mutable QMutex m_queueMutex;
    
    // 当前执行状态
    bool m_isRunning = false;
    bool m_isExecuting = false;
    QString m_currentCommandId;
    QDateTime m_currentCommandStartTime;
    
    // 定时器
    QTimer* m_processTimer = nullptr;
    QTimer* m_timeoutTimer = nullptr;
    
    // 配置
    int m_defaultTimeout = 5000;  // 默认超时时间（毫秒）
    int m_processInterval = 100;  // 处理间隔（毫秒）
    
    // 统计信息
    int m_totalCommands = 0;
    int m_completedCommands = 0;
    int m_timeoutCommands = 0;
    int m_cancelledCommands = 0;
    
    // 辅助方法
    void executeNextCommand();
    void completeCurrentCommand(const DeviceOperationResult& result);
    void timeoutCurrentCommand();
    QueuedCommand getNextCommand();
    bool hasCommands() const;
    void updateStatistics(const QString& operation);
};

} // namespace RCS
