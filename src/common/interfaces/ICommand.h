#pragma once

#include <QObject>
#include <QString>
#include <QVariantMap>
#include <QDateTime>
#include <memory>
#include <functional>

namespace RCS {

/**
 * @brief 命令接口
 */
class ICommand {
public:
    virtual ~ICommand() = default;
    
    /**
     * @brief 获取命令类型
     * @return 命令类型字符串
     */
    virtual QString getType() const = 0;
    
    /**
     * @brief 获取目标ID
     * @return 目标设备/模块ID（可选）
     */
    virtual QString getTargetId() const = 0;
    
    /**
     * @brief 获取命令载荷
     * @return 命令携带的数据
     */
    virtual QVariantMap getPayload() const = 0;
    
    /**
     * @brief 获取命令优先级
     * @return 优先级（数值越大优先级越高）
     */
    virtual int getPriority() const { return 0; }
    
    /**
     * @brief 获取命令时间戳
     * @return 命令创建时间
     */
    virtual QDateTime getTimestamp() const = 0;
    
    /**
     * @brief 检查命令是否有效
     * @return 如果命令有效返回true
     */
    virtual bool isValid() const { return true; }
};

/**
 * @brief 命令处理器接口
 */
class ICommandHandler {
public:
    virtual ~ICommandHandler() = default;
    
    /**
     * @brief 处理命令
     * @param command 要处理的命令
     * @return 处理是否成功
     */
    virtual bool handle(std::shared_ptr<ICommand> command) = 0;
    
    /**
     * @brief 检查是否可以处理指定类型的命令
     * @param commandType 命令类型
     * @return 如果可以处理返回true
     */
    virtual bool canHandle(const QString& commandType) const = 0;
    
    /**
     * @brief 获取处理器名称
     * @return 处理器名称
     */
    virtual QString getName() const = 0;
};

/**
 * @brief 命令总线接口
 */
class ICommandBus : public QObject {
    Q_OBJECT
    
public:
    explicit ICommandBus(QObject* parent = nullptr) : QObject(parent) {}
    virtual ~ICommandBus() = default;
    
    /**
     * @brief 执行命令
     * @param command 要执行的命令
     */
    virtual void execute(std::shared_ptr<ICommand> command) = 0;
    
    /**
     * @brief 注册命令处理器
     * @param commandType 命令类型
     * @param handler 命令处理器
     */
    virtual void registerHandler(const QString& commandType, std::shared_ptr<ICommandHandler> handler) = 0;
    
    /**
     * @brief 注销命令处理器
     * @param commandType 命令类型
     */
    virtual void unregisterHandler(const QString& commandType) = 0;
    
    /**
     * @brief 检查是否有处理器可以处理指定命令
     * @param commandType 命令类型
     * @return 如果有处理器可以处理返回true
     */
    virtual bool hasHandler(const QString& commandType) const = 0;
    
    /**
     * @brief 清空命令队列
     */
    virtual void clearQueue() = 0;
    
    /**
     * @brief 立即执行命令（同步）
     * @param command 要执行的命令
     */
    virtual void executeImmediate(std::shared_ptr<ICommand> command) = 0;

signals:
    /**
     * @brief 命令执行完成信号
     * @param commandType 命令类型
     * @param success 是否成功
     * @param message 执行消息
     */
    void commandExecuted(const QString& commandType, bool success, const QString& message);
    
    /**
     * @brief 命令执行失败信号
     * @param commandType 命令类型
     * @param error 错误信息
     */
    void commandFailed(const QString& commandType, const QString& error);
};

} // namespace RCS