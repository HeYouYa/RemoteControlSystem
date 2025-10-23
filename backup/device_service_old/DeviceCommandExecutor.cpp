#include "DeviceCommandExecutor.h"
#include <QDebug>
#include <QtConcurrent>

Q_LOGGING_CATEGORY(deviceCommandExecutor, "RCS.DeviceCommandExecutor")

namespace RCS {

DeviceCommandExecutor::DeviceCommandExecutor(QObject* parent)
    : QObject(parent)
{
    qCDebug(deviceCommandExecutor) << "创建设备命令执行器";
    
    // 创建处理定时器
    m_processTimer = new QTimer(this);
    m_processTimer->setSingleShot(false);
    QObject::connect(m_processTimer, &QTimer::timeout, this, &DeviceCommandExecutor::processCommandQueue);
    
    // 创建超时定时器
    m_timeoutTimer = new QTimer(this);
    m_timeoutTimer->setSingleShot(true);
    QObject::connect(m_timeoutTimer, &QTimer::timeout, this, &DeviceCommandExecutor::onCommandTimeout);
}

DeviceCommandExecutor::~DeviceCommandExecutor()
{
    stop();
    qCDebug(deviceCommandExecutor) << "销毁设备命令执行器";
}

bool DeviceCommandExecutor::enqueueCommand(const DeviceCommand& command)
{
    QMutexLocker locker(&m_queueMutex);
    
    // 检查命令ID是否已存在
    for (const auto& queuedCmd : m_commandQueue) {
        if (queuedCmd.command.commandId == command.commandId) {
            qCWarning(deviceCommandExecutor) << "命令ID已存在:" << command.commandId;
            return false;
        }
    }
    
    // 使用命令自带的超时时间，如果没有则使用默认值
    int timeout = command.timeout > 0 ? command.timeout : m_defaultTimeout;
    
    // 添加到队列
    QueuedCommand queuedCommand(command, timeout);
    m_commandQueue.enqueue(queuedCommand);
    m_totalCommands++;
    
    qCDebug(deviceCommandExecutor) << "命令入队:" << command.commandId 
                                  << "类型:" << command.commandType
                                  << "优先级:" << command.priority
                                  << "队列大小:" << m_commandQueue.size();
    
    emit queueStatusChanged(m_commandQueue.size());
    
    return true;
}

bool DeviceCommandExecutor::cancelCommand(const QString& commandId)
{
    QMutexLocker locker(&m_queueMutex);
    
    // 检查是否是当前正在执行的命令
    if (m_isExecuting && m_currentCommandId == commandId) {
        qCDebug(deviceCommandExecutor) << "取消当前执行命令:" << commandId;
        
        // 停止超时定时器
        m_timeoutTimer->stop();
        
        // 完成当前命令（标记为取消）
        DeviceOperationResult result(false, "命令被取消");
        completeCurrentCommand(result);
        
        m_cancelledCommands++;
        return true;
    }
    
    // 在队列中查找并移除命令
    for (int i = 0; i < m_commandQueue.size(); ++i) {
        if (m_commandQueue[i].command.commandId == commandId) {
            m_commandQueue.removeAt(i);
            m_cancelledCommands++;
            
            qCDebug(deviceCommandExecutor) << "从队列中取消命令:" << commandId;
            emit queueStatusChanged(m_commandQueue.size());
            
            return true;
        }
    }
    
    qCWarning(deviceCommandExecutor) << "未找到要取消的命令:" << commandId;
    return false;
}

void DeviceCommandExecutor::clearQueue()
{
    QMutexLocker locker(&m_queueMutex);
    
    int clearedCount = m_commandQueue.size();
    m_commandQueue.clear();
    m_cancelledCommands += clearedCount;
    
    qCDebug(deviceCommandExecutor) << "清空命令队列，取消了" << clearedCount << "个命令";
    
    emit queueStatusChanged(0);
}

int DeviceCommandExecutor::getQueueSize() const
{
    QMutexLocker locker(&m_queueMutex);
    return m_commandQueue.size();
}

QString DeviceCommandExecutor::getCurrentCommandId() const
{
    return m_currentCommandId;
}

void DeviceCommandExecutor::start()
{
    if (m_isRunning) {
        return;
    }
    
    m_isRunning = true;
    m_processTimer->start(m_processInterval);
    
    qCDebug(deviceCommandExecutor) << "启动命令执行器";
}

void DeviceCommandExecutor::stop()
{
    if (!m_isRunning) {
        return;
    }
    
    m_isRunning = false;
    m_processTimer->stop();
    m_timeoutTimer->stop();
    
    // 清空队列
    clearQueue();
    
    // 如果有正在执行的命令，标记为取消
    if (m_isExecuting) {
        DeviceOperationResult result(false, "执行器已停止");
        completeCurrentCommand(result);
    }
    
    qCDebug(deviceCommandExecutor) << "停止命令执行器";
}

void DeviceCommandExecutor::processCommandQueue()
{
    if (!m_isRunning || m_isExecuting) {
        return;
    }
    
    if (!hasCommands()) {
        return;
    }
    
    executeNextCommand();
}

void DeviceCommandExecutor::executeNextCommand()
{
    QueuedCommand queuedCommand = getNextCommand();
    if (queuedCommand.command.commandId.isEmpty()) {
        return;
    }
    
    m_isExecuting = true;
    m_currentCommandId = queuedCommand.command.commandId;
    m_currentCommandStartTime = QDateTime::currentDateTime();
    
    // 启动超时定时器
    m_timeoutTimer->start(queuedCommand.timeoutMs);
    
    qCDebug(deviceCommandExecutor) << "开始执行命令:" << m_currentCommandId
                                  << "类型:" << queuedCommand.command.commandType
                                  << "超时:" << queuedCommand.timeoutMs << "ms";
    
    // 使用 QtConcurrent 异步执行命令
    QtConcurrent::run([this, queuedCommand]() {
        // 模拟命令执行
        // 在实际实现中，这里应该调用具体的设备执行逻辑
        
        QThread::msleep(100 + (qrand() % 500)); // 模拟执行时间
        
        // 模拟执行结果
        bool success = (qrand() % 10) > 1; // 90% 成功率
        QString message = success ? "命令执行成功" : "命令执行失败";
        
        DeviceOperationResult result(success, message);
        result.data["executionTime"] = m_currentCommandStartTime.msecsTo(QDateTime::currentDateTime());
        result.data["commandType"] = queuedCommand.command.commandType;
        
        // 通过信号返回结果（线程安全）
        QTimer::singleShot(0, [this, result]() {
            if (m_isExecuting) { // 检查是否还在执行状态（可能已被取消或超时）
                completeCurrentCommand(result);
            }
        });
    });
}

void DeviceCommandExecutor::completeCurrentCommand(const DeviceOperationResult& result)
{
    if (!m_isExecuting) {
        return;
    }
    
    // 停止超时定时器
    m_timeoutTimer->stop();
    
    QString commandId = m_currentCommandId;
    
    // 重置执行状态
    m_isExecuting = false;
    m_currentCommandId.clear();
    
    // 更新统计
    if (result.success) {
        m_completedCommands++;
        updateStatistics("completed");
    } else {
        updateStatistics("failed");
    }
    
    qCDebug(deviceCommandExecutor) << "命令执行完成:" << commandId 
                                  << "结果:" << (result.success ? "成功" : "失败")
                                  << "消息:" << result.errorMessage;
    
    // 发送完成信号
    emit commandCompleted(commandId, result);
    
    // 继续处理下一个命令
    if (m_isRunning && hasCommands()) {
        QTimer::singleShot(0, this, &DeviceCommandExecutor::executeNextCommand);
    }
}

void DeviceCommandExecutor::onCommandTimeout()
{
    if (!m_isExecuting) {
        return;
    }
    
    QString commandId = m_currentCommandId;
    
    qCWarning(deviceCommandExecutor) << "命令执行超时:" << commandId;
    
    // 创建超时结果
    DeviceOperationResult result(false, "命令执行超时");
    result.errorCode = -1;
    
    // 更新统计
    m_timeoutCommands++;
    updateStatistics("timeout");
    
    // 发送超时信号
    emit commandTimeout(commandId);
    
    // 完成当前命令
    completeCurrentCommand(result);
}

DeviceCommandExecutor::QueuedCommand DeviceCommandExecutor::getNextCommand()
{
    QMutexLocker locker(&m_queueMutex);
    
    if (m_commandQueue.isEmpty()) {
        return QueuedCommand(DeviceCommand());
    }
    
    // 简单的FIFO队列，实际实现中可以根据优先级排序
    QueuedCommand command = m_commandQueue.dequeue();
    
    emit queueStatusChanged(m_commandQueue.size());
    
    return command;
}

bool DeviceCommandExecutor::hasCommands() const
{
    QMutexLocker locker(&m_queueMutex);
    return !m_commandQueue.isEmpty();
}

void DeviceCommandExecutor::updateStatistics(const QString& operation)
{
    qCDebug(deviceCommandExecutor) << "统计更新:" << operation
                                  << "总计:" << m_totalCommands
                                  << "完成:" << m_completedCommands
                                  << "超时:" << m_timeoutCommands
                                  << "取消:" << m_cancelledCommands;
}

} // namespace RCS
