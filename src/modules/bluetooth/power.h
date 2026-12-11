#pragma once

#include "modules/bluetooth/client.h"
#include "modules/bluetooth/rfkill.h"

#include <QDeadlineTimer>

#include <optional>

namespace bt {

/// Switches the radio. Off is a soft block, which survives a reboot, together with the adapter
/// powered down; on lifts the block and powers the adapter up, which may need a moment.
class PowerControl : public QObject {
    Q_OBJECT

public:
    /// Uses the client and the switches it is given.
    PowerControl(Client &client, Rfkill &rfkill, QObject *parent = nullptr);

    /// Turns the radio on or off.
    void set(bool on);
    /// Whether turning on is still under way.
    bool isTurningOn() const { return m_deadline.has_value(); }
    /// Returns why the last switch did not fully work.
    QString error() const { return m_error; }

signals:
    /// Progress or error changed.
    void changed();

private:
    /// Powers the adapter up, again until it is up or the time is over.
    void attempt();
    /// Ends the attempt to turn on.
    void finish(const QString &error);

    Client &m_client;
    Rfkill &m_rfkill;
    QTimer m_retry;
    std::optional<QDeadlineTimer> m_deadline;
    QString m_error;
    QString m_lastFailure;
    bool m_calling = false;
};

}  // namespace bt
