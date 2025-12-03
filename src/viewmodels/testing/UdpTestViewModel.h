#pragma once

#include <QObject>
#include <QStringList>
#include <QVariantList>
#include <QLoggingCategory>
#include "../../services/communication/CommunicationService.h"

Q_DECLARE_LOGGING_CATEGORY(udpTestVM)

namespace RCS {

class UdpTestViewModel : public QObject {
    Q_OBJECT
    Q_PROPERTY(QStringList connections READ connections NOTIFY connectionsChanged)
public:
    explicit UdpTestViewModel(QObject* parent=nullptr) : QObject(parent) {}

    void setCommunicationService(CommunicationService* svc) { m_comm = svc; refresh(); }

    QStringList connections() const { return m_connIds; }

    Q_INVOKABLE QString createConnection(const QString& connectionId,
                                         const QString& localAddress, int localPort,
                                         const QString& remoteAddress, int remotePort) {
        if (!m_comm) return QString();
        ConnectionConfig cfg;
        cfg.connectionId = connectionId;
        cfg.type = CommunicationType::UDP;
        cfg.name = connectionId;
        cfg.parameters["localAddress"] = localAddress;
        cfg.parameters["localPort"] = localPort;
        cfg.parameters["remoteAddress"] = remoteAddress;
        cfg.parameters["remotePort"] = remotePort;
        auto id = m_comm->createConnection(cfg);
        refresh();
        return id;
    }

    Q_INVOKABLE bool closeConnection(const QString& connectionId) {
        if (!m_comm) return false;
        bool ok = m_comm->closeConnection(connectionId);
        refresh();
        return ok;
    }

    Q_INVOKABLE bool sendText(const QString& connectionId, const QString& text) {
        if (!m_comm) return false;
        CommunicationMessage msg;
        msg.messageId = QString::number(QDateTime::currentMSecsSinceEpoch());
        msg.payload = text.toUtf8();
        return m_comm->sendMessage(connectionId, msg);
    }

    Q_INVOKABLE QVariantMap getStats(const QString& connectionId) const {
        Q_UNUSED(connectionId)
        // TODO: Implement statistics gathering
        return QVariantMap();
    }

signals:
    void connectionsChanged();

public slots:
    void refresh() {
        m_connIds.clear();
        if (m_comm) {
            auto list = m_comm->getAllConnections();
            for (const auto& info : list) {
                if (info.type == CommunicationType::UDP) m_connIds << info.id;
            }
        }
        emit connectionsChanged();
    }

private:
    CommunicationService* m_comm = nullptr;
    QStringList m_connIds;
};

} // namespace RCS


