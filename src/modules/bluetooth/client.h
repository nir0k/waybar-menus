#pragma once

#include "modules/bluetooth/state.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QObject>
#include <QTimer>

#include <functional>

class QDBusServiceWatcher;

namespace bt {

/// Receives the outcome of a call; an empty error name means success.
using Reply = std::function<void(const QString &errorName, const QString &errorMessage)>;

/// Time a call to the service may take, unless a longer one is given.
inline constexpr int kCallTimeoutMs = 25000;

/// A mirror of the objects of org.bluez, kept current by its signals, and asynchronous calls to
/// it. It never starts the service and picks it up when it appears.
class Client : public QObject {
    Q_OBJECT

public:
    /// Watches the service on the given bus, which is the system bus outside tests.
    explicit Client(const QDBusConnection &bus, QObject *parent = nullptr);

    /// Returns the current state.
    Snapshot snapshot() const;
    /// Whether the first answer about the service and its objects has arrived.
    bool isReady() const { return m_ready; }
    /// Processes events until the first answer arrived or the time is up.
    void waitUntilReady(int milliseconds);
    /// Returns the unique bus name of bluetoothd, empty while it is absent.
    QString owner() const { return m_owner; }
    /// Returns the bus the client talks on.
    QDBusConnection bus() const { return m_bus; }

    /// Calls a method of the service. The reply handler is dropped with `context`.
    void call(const QString &path, const QString &interface, const QString &method, const QVariantList &arguments,
              const QObject *context, Reply reply = {}, int timeoutMs = kCallTimeoutMs);
    /// Sets a property of an object of the service.
    void set(const QString &path, const QString &interface, const QString &property, const QVariant &value,
             const QObject *context, Reply reply = {});

signals:
    /// The state changed; several changes in a row are reported once.
    void changed();
    /// The first state is known.
    void ready();

private slots:
    /// Adds the interfaces of a new object.
    void interfacesAdded(const QDBusMessage &message);
    /// Drops the interfaces an object lost.
    void interfacesRemoved(const QDBusMessage &message);
    /// Merges changed properties.
    void propertiesChanged(const QDBusMessage &message);

private:
    /// Follows the service appearing, disappearing or restarting.
    void setOwner(const QString &owner);
    /// Reads all objects of the service.
    void load();
    /// Reports a change on the next turn of the event loop.
    void touch();
    /// Marks the first state as known.
    void finishLoading();

    QDBusConnection m_bus;
    QString m_owner;
    Objects m_objects;
    QTimer m_notify;
    bool m_ready = false;
};

}  // namespace bt
