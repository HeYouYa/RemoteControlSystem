#include "CommandBus.h"
#include <algorithm>

namespace RCS {

CommandBus::CommandBus(QObject* parent)
    : ICommandBus(parent)
    , m_processTimer(new QTimer(this))
{
    qDebug() << "创建命令总线";
    
    // 设置处理定时器
    m_processTimer->setInterval(10); // 100Hz处理频率
    m_processTimer->setSingleShot(false);
    connect(m_processTimer, &QTimer::timeout, this, &CommandBus::processCommandQueue);
    m_processTimer->start();
}

CommandBus::~CommandBus()
{
    qDebug() << "销毁命令总线";
    qDebug() << "执行统计 - 成功:" << m_executedCount << "失败:" << m_failedCount;
}

void CommandBus::execute(std::shared_ptr<ICommand> command)
{
    if (!command) {
        qWarning() << "尝试执行空命令";
        return;
    }
    
    if (!command->isValid()) {
        qWarning() << "尝试执行无效命令:" << command->getType();
        emit commandFailed(command->getType(), "命令无效");
        return;
    }
    
    qDebug() << "接收命令:" << command->getType() << "优先级:" << command->getPriority();
    
    if (m_asyncMode) {
        // 异步模式：添加到队列
        QMutexLocker locker(&m_queueMutex);
        
        QueuedCommand queuedCmd;
        queuedCmd.command = command;
        queuedCmd.queueTime = QDateTime::currentDateTime();
        
        m_commandQueue.enqueue(queuedCmd);
        
        qDebug() << "命令已加入队列，当前队列长度:" << m_commandQueue.size();
    } else {
        // 同步模式：立即执行
        executeImmediate(command);
    }
}

void CommandBus::registerHandler(const QString& commandType, std::shared_ptr<ICommandHandler> handler)
{
    if (!handler) {
        qWarning() << "尝试注册空处理器:" << commandType;
        return;
    }
    
    QMutexLocker locker(&m_handlerMutex);
    
    if (m_handlers.contains(commandType)) {
        qWarning() << "命令处理器已存在，将被替换:" << commandType;
    }
    
    m_handlers[commandType] = handler;
    qDebug() << "注册命令处理器:" << commandType << "处理器名称:" << handler->getName();
}

void CommandBus::unregisterHandler(const QString& commandType)
{
    QMutexLocker locker(&m_handlerMutex);
    
    if (m_handlers.remove(commandType) > 0) {
        qDebug() << "注销命令处理器:" << commandType;
    } else {
        qWarning() << "尝试注销不存在的处理器:" << commandType;
    }
}

bool CommandBus::hasHandler(const QString& commandType) const
{
    QMutexLocker locker(&m_handlerMutex);
    return m_handlers.contains(commandType);
}

void CommandBus::setAsyncMode(bool async)
{
    if (m_asyncMode != async) {
        m_asyncMode = async;
        qDebug() << "设置命令执行模式:" << (async ? "异步" : "同步");
    }
}

int CommandBus::getPendingCommandCount() const
{
    QMutexLocker locker(&m_queueMutex);
    return m_commandQueue.size();
}

void CommandBus::clearQueue()
{
    QMutexLocker locker(&m_queueMutex);
    int count = m_commandQueue.size();
    m_commandQueue.clear();
    qDebug() << "清空命令队列，清除命令数量:" << count;
}

void CommandBus::pause()
{
    if (!m_isPaused) {
        m_isPaused = true;
        qDebug() << "暂停命令处理";
    }
}

void CommandBus::resume()
{
    if (m_isPaused) {
        m_isPaused = false;
        qDebug() << "恢复命令处理";
    }
}

bool CommandBus::isPaused() const
{
    return m_isPaused;
}

void CommandBus::executeImmediate(std::shared_ptr<ICommand> command)
{
    if (!command) {
        qWarning() << "尝试立即执行空命令";
        return;
    }
    
    qDebug() << "立即执行命令:" << command->getType();
    
    bool success = executeCommand(command);
    recordStatistics(success);
    
    if (success) {
        emit commandExecuted(command->getType(), true, "命令执行成功");
    } else {
        emit commandFailed(command->getType(), "命令执行失败");
    }
}

void CommandBus::processCommandQueue()
{
    if (m_isPaused || m_isProcessing) {
        return;
    }
    
    QueuedCommand queuedCmd;
    bool hasCommand = false;
    
    {
        QMutexLocker locker(&m_queueMutex);
        if (!m_commandQueue.isEmpty()) {
            queuedCmd = m_commandQueue.dequeue();
            hasCommand = true;
        }
    }
    
    if (!hasCommand) {
        return;
    }
    
    m_isProcessing = true;
    
    // 检查命令是否超时
    QDateTime now = QDateTime::currentDateTime();
    qint64 waitTime = queuedCmd.queueTime.msecsTo(now);
    
    if (waitTime > 5000) { // 5秒超时
        qWarning() << "命令等待超时:" << queuedCmd.command->getType() << "等待时间:" << waitTime << "ms";
        handleCommandFailure(queuedCmd.command, "命令等待超时");
        m_isProcessing = false;
        return;
    }
    
    // 执行命令
    bool success = executeCommand(queuedCmd.command);
    recordStatistics(success);
    
    if (success) {
        qDebug() << "命令执行成功:" << queuedCmd.command->getType() << "等待时间:" << waitTime << "ms";
        emit commandExecuted(queuedCmd.command->getType(), true, "命令执行成功");
    } else {
        qWarning() << "命令执行失败:" << queuedCmd.command->getType();
        
        // 重试逻辑
        const int MAX_RETRY = 3;
        if (queuedCmd.retryCount < MAX_RETRY) {
            queuedCmd.retryCount++;
            qDebug() << "命令重试:" << queuedCmd.command->getType() << "重试次数:" << queuedCmd.retryCount;
            
            QMutexLocker locker(&m_queueMutex);
            m_commandQueue.enqueue(queuedCmd);
        } else {
            handleCommandFailure(queuedCmd.command, "命令执行失败，已达到最大重试次数");
        }
    }
    
    m_isProcessing = false;
}

bool CommandBus::executeCommand(std::shared_ptr<ICommand> command)
{
    if (!command) {
        return false;
    }
    
    // 查找处理器
    auto handler = findHandler(command->getType());
    if (!handler) {
        qWarning() << "未找到命令处理器:" << command->getType();
        return false;
    }
    
    try {
        // 执行命令
        bool result = handler->handle(command);
        
        if (result) {
            qDebug() << "命令处理成功:" << command->getType() << "处理器:" << handler->getName();
        } else {
            qWarning() << "命令处理失败:" << command->getType() << "处理器:" << handler->getName();
        }
        
        return result;
    } catch (const std::exception& e) {
        qCritical() << "命令处理异常:" << command->getType() << "异常:" << e.what();
        return false;
    } catch (...) {
        qCritical() << "命令处理未知异常:" << command->getType();
        return false;
    }
}

std::shared_ptr<ICommandHandler> CommandBus::findHandler(const QString& commandType) const
{
    QMutexLocker locker(&m_handlerMutex);
    
    auto it = m_handlers.find(commandType);
    if (it != m_handlers.end()) {
        return it.value();
    }
    
    // 尝试查找通配符处理器
    for (auto handlerIt = m_handlers.begin(); handlerIt != m_handlers.end(); ++handlerIt) {
        if (handlerIt.value() && handlerIt.value()->canHandle(commandType)) {
            return handlerIt.value();
        }
    }
    
    return nullptr;
}

void CommandBus::handleCommandFailure(std::shared_ptr<ICommand> command, const QString& error)
{
    if (!command) {
        return;
    }
    
    qWarning() << "命令失败处理:" << command->getType() << "错误:" << error;
    
    // 发送失败信号
    emit commandFailed(command->getType(), error);
    
    // 记录失败统计
    recordStatistics(false);
}

void CommandBus::recordStatistics(bool success)
{
    if (success) {
        m_executedCount++;
    } else {
        m_failedCount++;
    }
    
    // 每100次执行输出一次统计
    if ((m_executedCount + m_failedCount) % 100 == 0) {
        qDebug() << "命令执行统计 - 成功:" << m_executedCount << "失败:" << m_failedCount 
                 << "成功率:" << QString::number(100.0 * m_executedCount / (m_executedCount + m_failedCount), 'f', 1) << "%";
    }
}

} // namespace RCS

