#pragma once

#include "modules/bluetooth/state.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCall>
#include <QDBusVirtualObject>
#include <QSet>
#include <QStringList>
#include <QTimer>

/// A stand-in for bluetoothd with invented devices, for a private bus. It also plays the kernel
/// side of rfkill on files in a directory of its own.
class FakeBluez : public QDBusVirtualObject {
    Q_OBJECT

public:
    /// What Pair() does.
    enum class Pairing { Succeed, Hold, Confirm, Pin, Passkey };

    /// A device to create.
    struct Spec {
        QString address;
        QString name;
        QString icon;
        quint32 classOfDevice = 0;
        bool paired = false;
        bool connected = false;
        int battery = -1;
    };

    /// Serves on the given connection once start() is called.
    explicit FakeBluez(const QDBusConnection &bus, QObject *parent = nullptr);

    /// Takes the name org.bluez.
    bool start();
    /// Gives the name up, as a stopped service does.
    void stop();
    /// Creates the rfkill device file and sysfs entry below the directory and follows writes.
    void createRfkill(const QString &directory);
    /// Sets the block as the kernel would, with its effect on the adapter.
    void setBlock(bool soft, bool hard);

    /// Adds the adapter.
    void addAdapter(bool powered);
    /// Removes the adapter and its devices.
    void removeAdapter();
    /// Adds a device and returns its path.
    QString addDevice(const Spec &spec);
    /// Removes one object with all its interfaces.
    void removeObject(const QString &path);
    /// Changes a property and signals it.
    void change(const QString &path, const QString &interface, const QString &name, const QVariant &value);
    /// Returns a property.
    QVariant value(const QString &path, const QString &interface, const QString &name) const;
    /// Returns a property of the adapter.
    QVariant adapter(const QString &name) const;
    /// Returns a property of a device.
    QVariant device(const QString &path, const QString &name) const;
    /// Returns whether the object exists.
    bool has(const QString &path) const { return m_objects.contains(path); }

    /// Makes a device appear when discovery runs.
    void hide(const Spec &spec, Pairing pairing = Pairing::Succeed) { m_hidden.append({spec, pairing}); }
    /// Sets what Pair() does for a device.
    void setPairing(const QString &path, Pairing pairing) { m_pairing.insert(path, pairing); }
    /// Answers a held Pair(); an empty error means success.
    void finishPair(const QString &error = {});
    /// Makes the next calls of a method fail with the error.
    void failNext(const QString &method, const QString &error, int times = 1);
    /// Calls the registered agent.
    QDBusPendingCall callAgent(const QString &method, const QVariantList &arguments);

    /// Calls received, as "Method path argument".
    QStringList calls;
    /// Path of the registered agent, empty without one.
    QString agentPath;
    /// Whether the agent was made the default one.
    bool defaultAgent = false;
    /// Capability the agent registered with.
    QString capability;

    /// Handles every call below the root.
    bool handleMessage(const QDBusMessage &message, const QDBusConnection &connection) override;
    /// No introspection data.
    QString introspect(const QString &path) const override;

    static const QString kAdapter;

private:
    /// Handles a call of a device.
    bool deviceCall(const QDBusMessage &message, const QString &path, const QString &method);
    /// Marks a device as paired and answers the Pair() call.
    void completePair(const QString &path, const QDBusMessage &message, const QString &error);
    /// Reads events written to the rfkill device file.
    void readRfkill();
    /// Replies with success.
    void reply(const QDBusMessage &message, const QVariantList &values = {});
    /// Replies with an error.
    void error(const QDBusMessage &message, const QString &name);
    /// Sends a signal.
    void signal(const QString &path, const QString &interface, const QString &name, const QVariantList &arguments);

    QDBusConnection m_bus;
    bt::Objects m_objects;
    QList<std::pair<Spec, Pairing>> m_hidden;
    QMap<QString, Pairing> m_pairing;
    QMap<QString, std::pair<QString, int>> m_failures;
    QDBusMessage m_heldPair;
    QString m_heldDevice;
    bool m_holding = false;
    QString m_agentOwner;
    /// Clients that run discovery.
    QSet<QString> m_discovering;
    QString m_rfkill;
    qint64 m_rfkillRead = 0;
    bool m_soft = false;
    bool m_hard = false;
    QTimer m_rfkillTimer;
};
