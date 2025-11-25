#include "UdpCommandHandler.h"
#include "../commands/UdpCommands.h"
#include "../events/UdpEvents.h"
#include <QDebug>
#include <QUuid>
#include <QDateTime>

Q_LOGGING_CATEGORY(udpCommandHandler, "RCS.Handler.UdpCommand")

namespace RCS {

UdpCommandHandler::UdpCommandHandler(ICommunicationService* commService,
                                     IEventBus* eventBus)
    : m_commService(commService)
    , m_eventBus(eventBus)
{
    qCDebug(udpCommandHandler) << "创建UDP命令处理器";
}

bool UdpCommandHandler::canHandle(const QString& commandType) const
{
    return commandType == "CONNECT_UDP" ||
           commandType == "DISCONNECT_UDP" ||
           commandType == "SEND_UDP_DATA";
}

bool UdpCommandHandler::handle(std::shared_ptr<ICommand> command)
{
    if (!command) {
        qCWarning(udpCommandHandler) << "命令为空";
        return false;
    }
    
    QString cmdType = command->getType();
    qCDebug(udpCommandHandler) << "处理命令:" << cmdType;
    
    if (cmdType == "CONNECT_UDP") {
        return handleConnectUdp(command);
    } else if (cmdType == "DISCONNECT_UDP") {
        return handleDisconnectUdp(command);
    } else if (cmdType == "SEND_UDP_DATA") {
        return handleSendUdpData(command);
    }
    
    qCWarning(udpCommandHandler) << "未知命令类型:" << cmdType;
    return false;
}

bool UdpCommandHandler::handleConnectUdp(std::shared_ptr<ICommand> command)
{
    auto cmd = std::dynamic_pointer_cast<ConnectUdpCommand>(command);
    if (!cmd) {
        qCWarning(udpCommandHandler) << "命令类型转换失败";
        return false;
    }
    
    if (!m_commService) {
        qCCritical(udpCommandHandler) << "通信服务未初始化";
        return false;
    }
    
    qCDebug(udpCommandHandler) << "连接UDP:" << cmd->remoteAddress() 
                               << ":" << cmd->remotePort()
                               << "连接ID:" << cmd->connectionId();
    
    // 创建连接配置，使用命令中提供的 connectionId
    ConnectionConfig config;
    config.connectionId = cmd->connectionId();  // 使用命令中的 connectionId
    config.type = CommunicationType::UDP;
    config.autoReconnect = false;  // UDP通常不需要自动重连
    
    // UDP特定参数
    config.parameters["remoteAddress"] = cmd->remoteAddress();
    config.parameters["remotePort"] = cmd->remotePort();
    config.parameters["localAddress"] = "0.0.0.0";
    config.parameters["localPort"] = cmd->localPort();  // 0表示自动分配
    
    // 创建连接
    QString connectionId = m_commService->createConnection(config);
    
    if (connectionId.isEmpty()) {
        qCWarning(udpCommandHandler) << "创建UDP连接失败";
        return false;
    }
    
    qCDebug(udpCommandHandler) << "UDP连接创建成功:" << connectionId;
    return true;
}

bool UdpCommandHandler::handleDisconnectUdp(std::shared_ptr<ICommand> command)
{
    auto cmd = std::dynamic_pointer_cast<DisconnectUdpCommand>(command);
    if (!cmd) {
        qCWarning(udpCommandHandler) << "命令类型转换失败";
        return false;
    }
    
    if (!m_commService) {
        qCCritical(udpCommandHandler) << "通信服务未初始化";
        return false;
    }
    
    qCDebug(udpCommandHandler) << "断开UDP连接:" << cmd->connectionId();
    
    bool success = m_commService->closeConnection(cmd->connectionId());
    
    if (success) {
        qCDebug(udpCommandHandler) << "UDP连接断开成功:" << cmd->connectionId();
    } else {
        qCWarning(udpCommandHandler) << "UDP连接断开失败:" << cmd->connectionId();
    }
    
    return success;
}

bool UdpCommandHandler::handleSendUdpData(std::shared_ptr<ICommand> command)
{
    auto cmd = std::dynamic_pointer_cast<SendUdpDataCommand>(command);
    if (!cmd) {
        qCWarning(udpCommandHandler) << "命令类型转换失败";
        return false;
    }
    
    if (!m_commService) {
        qCCritical(udpCommandHandler) << "通信服务未初始化";
        return false;
    }
    
    qCDebug(udpCommandHandler) << "发送UDP数据:" << cmd->connectionId() 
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
        qCDebug(udpCommandHandler) << "UDP数据发送成功:" << message.messageId;
    } else {
        qCWarning(udpCommandHandler) << "UDP数据发送失败";
    }
    
    // 发布UDP数据发送事件（无论成功失败）
    if (m_eventBus) {
        auto event = std::make_shared<UdpDataSentEvent>(
            cmd->connectionId(),
            cmd->data(),
            success
        );
        m_eventBus->publish(event);
    }
    
    return success;
}

} // namespace RCS