#pragma once

#include "modules/bluetooth/autoswitch.h"

#include <QObject>
#include <QStringList>
#include <QTimer>

#include <optional>

struct pa_operation;

namespace bt {

/// Applies AutoSwitch to the sound server. Every bar starts its own status process, so only the
/// one holding the lock of the login session switches; the others wait and take over when it
/// ends.
class AutoSwitchService : public QObject {
    Q_OBJECT

public:
    /// Starts trying to take the lock; nothing connects to the sound server without it.
    explicit AutoSwitchService(QObject *parent = nullptr);
    /// Releases the lock.
    ~AutoSwitchService() override;

private:
    /// Takes the lock if it is free and starts watching the sound server.
    void claim();
    /// Reacts to a connected or lost sound server.
    void serverStateChanged();
    /// Asks the server a question whose answer marks the end of the initial object lists.
    void synchronize();
    /// Compares the current cards and devices with the handled ones and switches.
    void apply();

    int m_lock = -1;
    QTimer m_retry;
    QTimer m_update;
    std::optional<AutoSwitch> m_switch;
    /// Cards removed since the last evaluation.
    QStringList m_removed;
    pa_operation *m_barrier = nullptr;
    /// True while the object lists of the server are complete.
    bool m_synced = false;
};

}  // namespace bt
