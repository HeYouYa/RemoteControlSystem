#pragma once

#include "../common/interfaces/ICommand.h"
#include "../common/interfaces/ICommunicationService.h"
#include "../core/event/EventBus.h"
#include <QObject>
#include <QString>
#include <QLoggingCategory>
#include <memory>

Q_DECLARE_LOGGING_CATEGORY(serialCommandHandler)

namespace RCS {

class SerialCommandHandler : public ICommandHandler
{
public:
    explicit SerialCommandHandler(ICommunicationService* commService,
                                IEventBus* eventBus);
    
    // ICommandHandler interface
    bool canHandle(const QString& commandType) const override;
    bool handle(std::shared_ptr<ICommand> command) override;
    QString getName() const override { return "SerialCommandHandler"; }
    
private:
    bool handleConnectSerial(std::shared_ptr<ICommand> command);
    bool handleDisconnectSerial(std::shared_ptr<ICommand> command);
    bool handleSendSerialData(std::shared_ptr<ICommand> command);
    
    ICommunicationService* m_commService;
    IEventBus* m_eventBus;
    
    // 存储连接状态，用于事件发布
    QMap<QString, ConnectionState> m_connectionStates;
};

} // namespace RCS
