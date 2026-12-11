#pragma once

#include "modules/bluetooth/state.h"

#include <QObject>
#include <QString>

namespace bt {

/// The radio block switches of the kernel. The state is read from sysfs, changes are written to
/// the rfkill device, which systemd-rfkill saves across reboots, and its events report changes
/// made elsewhere. WAYBAR_MENUS_RFKILL_DEVICE and WAYBAR_MENUS_RFKILL_SYSFS replace the two
/// locations, for tests that must not touch the real radio.
class Rfkill : public QObject {
    Q_OBJECT

public:
    /// Takes the locations from the environment, or the system ones.
    explicit Rfkill(QObject *parent = nullptr);
    /// Closes the event descriptor.
    ~Rfkill() override;

    /// Returns the combined block of every Bluetooth switch.
    RadioBlock block() const;
    /// Soft blocks or unblocks every Bluetooth radio. Returns false if the device cannot be written.
    bool setSoftBlocked(bool blocked);
    /// Starts emitting changed() when the kernel reports a switch event.
    void watch();

signals:
    /// A switch may have changed.
    void changed();

private:
    QString m_device;
    QString m_sysfs;
    int m_events = -1;
};

}  // namespace bt
