#pragma once

#include "../common/interfaces/ICommand.h"
#include "../common/interfaces/ICommunicationService.h"
#include "../core/event/EventBus.h"
#include <QObject>
#include <QLoggingCategory>
#include <memory>

Q_DECLARE_LOGGING_CATEGORY(udpCommandHandler)

namespace RCS {

/**
 * @brief UDP命令处理器
 * 
 * 负责处理UDP相关的命令：
 * - CONNECT_UDP: 创建UDP连接
 * - DISCONNECT_UDP: 断开UDP连接
 * - SEND_UDP_DATA: 发送UDP数据
 */
class UdpCommandHandler : public ICommandHandler
{
public:
    explicit UdpCommandHandler(ICommunicationService* commService,
                              IEventBus* eventBus);
    
    // ICommandHandler interface
    bool canHandle(const QString& commandType) const override;
    bool handle(std::shared_ptr<ICommand> command) override;
    QString getName() const override { return "UdpCommandHandler"; }
    
private:
    /**
     * @brief 处理UDP连接命令
     */
    bool handleConnectUdp(std::shared_ptr<ICommand> command);
    
    /**
     * @brief 处理UDP断开命令
     */
    bool handleDisconnectUdp(std::shared_ptr<ICommand> command);
    
    /**
     * @brief 处理UDP发送数据命令
     */
    bool handleSendUdpData(std::shared_ptr<ICommand> command);
    
private:
    ICommunicationService* m_commService;
    IEventBus* m_eventBus;
};

} // namespace RCS