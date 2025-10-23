#include "SerialCommandHandler.h"
#include "../commands/SerialCommands.h"
#include "../events/SerialEvents.h"
#include <QDebug>
#include <QUuid>
#include <QDateTime>

Q_LOGGING_CATEGORY(serialCommandHandler, "RCS.Handler.SerialCommand")

namespace RCS {

SerialCommandHandler::SerialCommandHandler(ICommunicationService* commService,
                                         IEventBus* eventBus)
    : m_commService(commService)
    , m_eventBus(eventBus)
{
    qCDebug(serialCommandHandler) << "创建串口命令处理器";
}

bool SerialCommandHandler::canHandle(const QString& commandType) const
{
    return commandType == "CONNECT_SERIAL" ||
           commandType == "DISCONNECT_SERIAL" ||
           commandType == "SEND_SERIAL_DATA";
}

bool SerialCommandHandler::handle(std::shared_ptr<ICommand> command)
{
    if (!command) {
        qCWarning(serialCommandHandler) << "命令为空";
        return false;
    }
    
    QString cmdType = command->getType();
    qCDebug(serialCommandHandler) << "处理命令:" << cmdType;
    
    if (cmdType == "CONNECT_SERIAL") {
        return handleConnectSerial(command);
    } else if (cmdType == "DISCONNECT_SERIAL") {
        return handleDisconnectSerial(command);
    } else if (cmdType == "SEND_SERIAL_DATA") {
        return handleSendSerialData(command);
    }
    
    qCWarning(serialCommandHandler) << "未知命令类型:" << cmdType;
    return false;
}

bool SerialCommandHandler::handleConnectSerial(std::shared_ptr<ICommand> command)
{
    auto cmd = std::dynamic_pointer_cast<ConnectSerialCommand>(command);
    if (!cmd) {
        qCWarning(serialCommandHandler) << "命令类型转换失败";
        return false;
    }
    
    if (!m_commService) {
        qCCritical(serialCommandHandler) << "通信服务未初始化";
        return false;
    }
    
    qCDebug(serialCommandHandler) << "连接串口:" << cmd->portName() 
                                  << "波特率:" << cmd->baudRate()
                                  << "连接ID:" << cmd->connectionId();
    
    // 创建连接配置，使用命令中提供的 connectionId
    ConnectionConfig config;
    config.connectionId = cmd->connectionId();  // 使用命令中的 connectionId
    config.type = CommunicationType::SerialPort;
    config.autoReconnect = true;
    config.reconnectInterval = 3000;
    config.maxReconnectAttempts = 3;
    
    // 串口特定参数
    config.parameters["portName"] = cmd->portName();
    config.parameters["baudRate"] = cmd->baudRate();
    config.parameters["dataBits"] = 8;
    config.parameters["parity"] = "None";
    config.parameters["stopBits"] = 1;
    config.parameters["flowControl"] = "None";
    
    // 创建连接
    QString connectionId = m_commService->createConnection(config);
    
    if (connectionId.isEmpty()) {
        qCWarning(serialCommandHandler) << "创建串口连接失败";
        return false;
    }
    
    qCDebug(serialCommandHandler) << "串口连接创建成功:" << connectionId;
    return true;
}

bool SerialCommandHandler::handleDisconnectSerial(std::shared_ptr<ICommand> command)
{
    auto cmd = std::dynamic_pointer_cast<DisconnectSerialCommand>(command);
    if (!cmd) {
        qCWarning(serialCommandHandler) << "命令类型转换失败";
        return false;
    }
    
    if (!m_commService) {
        qCCritical(serialCommandHandler) << "通信服务未初始化";
        return false;
    }
    
    qCDebug(serialCommandHandler) << "断开串口连接:" << cmd->connectionId();
    
    bool success = m_commService->closeConnection(cmd->connectionId());
    
    if (success) {
        qCDebug(serialCommandHandler) << "串口连接断开成功:" << cmd->connectionId();
    } else {
        qCWarning(serialCommandHandler) << "串口连接断开失败:" << cmd->connectionId();
    }
    
    return success;
}

bool SerialCommandHandler::handleSendSerialData(std::shared_ptr<ICommand> command)
{
    auto cmd = std::dynamic_pointer_cast<SendSerialDataCommand>(command);
    if (!cmd) {
        qCWarning(serialCommandHandler) << "命令类型转换失败";
        return false;
    }
    
    if (!m_commService) {
        qCCritical(serialCommandHandler) << "通信服务未初始化";
        return false;
    }
    
    qCDebug(serialCommandHandler) << "发送串口数据:" << cmd->connectionId() 
                                  << "数据长度:" << cmd->data().size();
    
    // 创建通信消息
    CommunicationMessage message;
    message.messageId = QUuid::createUuid().toString();
    message.type = MessageType::Data;
    message.payload = cmd->data();
    message.timestamp = QDateTime::currentDateTime();
    message.priority = MessagePriority::Normal;
    
    bool success = m_commService->sendMessage(cmd->connectionId(), message);
    
    if (success) {
        qCDebug(serialCommandHandler) << "串口数据发送成功:" << message.messageId;
    } else {
        qCWarning(serialCommandHandler) << "串口数据发送失败";
    }
    
    return success;
}

} // namespace RCS

