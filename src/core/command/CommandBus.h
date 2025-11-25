#pragma once

#include <QObject>
#include <QQueue>
#include <QMutex>
#include <QTimer>
#include <QThread>
#include <QDebug>
#include <memory>
#include "../../common/interfaces/ICommand.h"

namespace RCS {

/**
 * @brief 命令总线实现
 * 
 * 提供命令的异步执行、优先级队列和错误处理
 */
class CommandBus : public ICommandBus {
    Q_OBJECT
    
public:
    explicit CommandBus(QObject* parent = nullptr);
    virtual ~CommandBus();
    
    // ICommandBus接口实现
    void execute(std::shared_ptr<ICommand> command) override;
    void registerHandler(const QString& commandType, std::shared_ptr<ICommandHandler> handler) override;
    void unregisterHandler(const QString& commandType) override;
    bool hasHandler(const QString& commandType) const override;
    
    /**
     * @brief 设置命令执行模式
     * @param async 是否异步执行
     */
    void setAsyncMode(bool async);
    
    /**
     * @brief 获取待处理命令数量
     * @return 队列中的命令数量
     */
    int getPendingCommandCount() const;
    
    /**
     * @brief 清空命令队列
     */
    void clearQueue();
    
    /**
     * @brief 暂停命令处理
     */
    void pause();
    
    /**
     * @brief 恢复命令处理
     */
    void resume();
    
    /**
     * @brief 检查是否已暂停
     * @return 如果已暂停返回true
     */
    bool isPaused() const;

public slots:
    /**
     * @brief 立即执行命令（同步）
     * @param command 要执行的命令
     */
    void executeImmediate(std::shared_ptr<ICommand> command);

private slots:
    void processCommandQueue();

private:
    // 命令队列管理
    struct QueuedCommand {
        std::shared_ptr<ICommand> command;
        QDateTime queueTime;
        int retryCount = 0;
        
        bool operator<(const QueuedCommand& other) const {
            // 优先级高的排在前面
            return command->getPriority() < other.command->getPriority();
        }
    };
    
    mutable QMutex m_queueMutex;
    QQueue<QueuedCommand> m_commandQueue;
    QTimer* m_processTimer;
    bool m_isProcessing = false;
    bool m_isPaused = false;
    bool m_asyncMode = false;  // 改为同步模式，避免命令排队延迟
    
    // 处理器管理
    mutable QMutex m_handlerMutex;
    QMap<QString, std::shared_ptr<ICommandHandler>> m_handlers;
    
    // 统计信息
    int m_executedCount = 0;
    int m_failedCount = 0;
    
    /**
     * @brief 执行单个命令
     * @param command 要执行的命令
     * @return 执行是否成功
     */
    bool executeCommand(std::shared_ptr<ICommand> command);
    
    /**
     * @brief 查找命令处理器
     * @param commandType 命令类型
     * @return 处理器实例，如果不存在返回nullptr
     */
    std::shared_ptr<ICommandHandler> findHandler(const QString& commandType) const;
    
    /**
     * @brief 处理命令执行失败
     * @param command 失败的命令
     * @param error 错误信息
     */
    void handleCommandFailure(std::shared_ptr<ICommand> command, const QString& error);
    
    /**
     * @brief 记录命令执行统计
     * @param success 是否成功
     */
    void recordStatistics(bool success);
};

} // namespace RCS

