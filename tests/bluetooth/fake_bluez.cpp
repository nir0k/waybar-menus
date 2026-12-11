#include "fake_bluez.h"

#include <QDBusArgument>
#include <QDBusConnectionInterface>
#include <QDBusMetaType>
#include <QDBusPendingCallWatcher>
#include <QDBusServiceWatcher>
#include <QDBusVariant>
#include <QDir>
#include <QFile>

using InterfaceMap = QMap<QString, QVariantMap>;
using ManagedObjects = QMap<QDBusObjectPath, InterfaceMap>;

const QString FakeBluez::kAdapter = QStringLiteral("/org/bluez/hci0");

namespace {

const QString kProperties = QStringLiteral("org.freedesktop.DBus.Properties");
const QString kObjectManager = QStringLiteral("org.freedesktop.DBus.ObjectManager");

/// Writes a short file.
void write(const QString &path, const QByteArray &value)
{
    QFile file(path);
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        file.write(value);
}

}  // namespace

/// Registers the types of the object manager and follows leaving clients.
FakeBluez::FakeBluez(const QDBusConnection &bus, QObject *parent) : QDBusVirtualObject(parent), m_bus(bus)
{
    qDBusRegisterMetaType<InterfaceMap>();
    qDBusRegisterMetaType<ManagedObjects>();
    connect(&m_rfkillTimer, &QTimer::timeout, this, &FakeBluez::readRfkill);
}

/// Takes the name and serves everything below the root.
bool FakeBluez::start()
{
    if (!m_bus.registerVirtualObject(QStringLiteral("/"), this, QDBusConnection::SubPath))
        return false;
    return m_bus.registerService(bt::kService);
}

/// Leaves the bus name, forgetting the agent.
void FakeBluez::stop()
{
    m_bus.unregisterService(bt::kService);
    m_bus.unregisterObject(QStringLiteral("/"), QDBusConnection::UnregisterTree);
    agentPath.clear();
    m_discovering.clear();
    m_holding = false;
}

/// Creates the files the program is pointed at.
void FakeBluez::createRfkill(const QString &directory)
{
    const QString entry = directory + QStringLiteral("/sysfs/rfkill0");
    QDir().mkpath(entry);
    write(entry + QStringLiteral("/type"), "bluetooth\n");
    m_rfkill = directory;
    write(directory + QStringLiteral("/device"), {});
    m_rfkillRead = 0;
    setBlock(false, false);
    m_rfkillTimer.start(20);
}

/// Writes the sysfs files and powers the adapter down when blocked.
void FakeBluez::setBlock(bool soft, bool hard)
{
    m_soft = soft;
    m_hard = hard;
    write(m_rfkill + QStringLiteral("/sysfs/rfkill0/soft"), soft ? "1\n" : "0\n");
    write(m_rfkill + QStringLiteral("/sysfs/rfkill0/hard"), hard ? "1\n" : "0\n");
    if ((!soft && !hard) || !has(kAdapter))
        return;
    const QStringList paths = m_objects.keys();
    for (const QString &path : paths) {
        if (m_objects[path].contains(bt::kDeviceInterface) && device(path, QStringLiteral("Connected")).toBool())
            change(path, bt::kDeviceInterface, QStringLiteral("Connected"), false);
    }
    change(kAdapter, bt::kAdapterInterface, QStringLiteral("Powered"), false);
}

/// The last event written wins.
void FakeBluez::readRfkill()
{
    QFile file(m_rfkill + QStringLiteral("/device"));
    if (!file.open(QIODevice::ReadOnly) || file.size() <= m_rfkillRead)
        return;
    const QByteArray data = file.readAll();
    m_rfkillRead = data.size();
    // struct rfkill_event: index, type, operation, soft, hard.
    if (data.size() >= 8)
        setBlock(data.at(data.size() - 2) != 0, m_hard);
}

/// Adds the adapter.
void FakeBluez::addAdapter(bool powered)
{
    const QVariantMap properties{{"Address", "00:11:22:33:44:55"}, {"Alias", "workstation"}, {"Powered", powered},
                                 {"Discoverable", false}, {"Pairable", false}, {"Discovering", false}};
    m_objects[kAdapter] = {{bt::kAdapterInterface, properties}};
    signal(QStringLiteral("/"), kObjectManager, QStringLiteral("InterfacesAdded"),
           {QVariant::fromValue(QDBusObjectPath(kAdapter)), QVariant::fromValue(m_objects[kAdapter])});
}

/// Removes the devices before the adapter, as bluetoothd does.
void FakeBluez::removeAdapter()
{
    const QStringList paths = m_objects.keys();
    for (const QString &path : paths) {
        if (path.startsWith(kAdapter + QLatin1Char('/')))
            removeObject(path);
    }
    removeObject(kAdapter);
}

/// Adds a device with its battery interface when it has a charge.
QString FakeBluez::addDevice(const Spec &spec)
{
    QString address = spec.address;
    const QString path = kAdapter + QStringLiteral("/dev_") + address.replace(QLatin1Char(':'), QLatin1Char('_'));
    QVariantMap properties{{"Address", spec.address},
                           {"Alias", spec.name.isEmpty() ? QString(spec.address).replace(QLatin1Char(':'), QLatin1Char('-')) : spec.name},
                           {"Adapter", QVariant::fromValue(QDBusObjectPath(kAdapter))},
                           {"Paired", spec.paired},
                           {"Connected", spec.connected},
                           {"Trusted", spec.paired}};
    if (!spec.name.isEmpty())
        properties.insert(QStringLiteral("Name"), spec.name);
    if (!spec.icon.isEmpty())
        properties.insert(QStringLiteral("Icon"), spec.icon);
    if (spec.classOfDevice)
        properties.insert(QStringLiteral("Class"), spec.classOfDevice);
    if (!spec.paired)
        properties.insert(QStringLiteral("RSSI"), QVariant::fromValue(static_cast<short>(-60)));
    InterfaceMap interfaces{{bt::kDeviceInterface, properties}};
    if (spec.battery >= 0)
        interfaces.insert(bt::kBatteryInterface, {{"Percentage", QVariant::fromValue(static_cast<uchar>(spec.battery))}});
    m_objects[path] = interfaces;
    signal(QStringLiteral("/"), kObjectManager, QStringLiteral("InterfacesAdded"),
           {QVariant::fromValue(QDBusObjectPath(path)), QVariant::fromValue(interfaces)});
    return path;
}

/// Removes an object and signals it.
void FakeBluez::removeObject(const QString &path)
{
    if (!has(path))
        return;
    const QStringList interfaces = m_objects.take(path).keys();
    signal(QStringLiteral("/"), kObjectManager, QStringLiteral("InterfacesRemoved"),
           {QVariant::fromValue(QDBusObjectPath(path)), interfaces});
}

/// Changes a property.
void FakeBluez::change(const QString &path, const QString &interface, const QString &name, const QVariant &value)
{
    if (!has(path) || m_objects[path].value(interface).value(name) == value)
        return;
    m_objects[path][interface].insert(name, value);
    signal(path, kProperties, QStringLiteral("PropertiesChanged"),
           {interface, QVariantMap{{name, value}}, QStringList()});
}

/// Returns a property.
QVariant FakeBluez::value(const QString &path, const QString &interface, const QString &name) const
{
    return m_objects.value(path).value(interface).value(name);
}

/// Returns a property of the adapter.
QVariant FakeBluez::adapter(const QString &name) const
{
    return value(kAdapter, bt::kAdapterInterface, name);
}

/// Returns a property of a device.
QVariant FakeBluez::device(const QString &path, const QString &name) const
{
    return value(path, bt::kDeviceInterface, name);
}

/// Sends a signal.
void FakeBluez::signal(const QString &path, const QString &interface, const QString &name, const QVariantList &arguments)
{
    auto message = QDBusMessage::createSignal(path, interface, name);
    message.setArguments(arguments);
    m_bus.send(message);
}

/// Replies with success.
void FakeBluez::reply(const QDBusMessage &message, const QVariantList &values)
{
    QDBusMessage answer = message.createReply();
    answer.setArguments(values);
    m_bus.send(answer);
}

/// Replies with an error.
void FakeBluez::error(const QDBusMessage &message, const QString &name)
{
    m_bus.send(message.createErrorReply(name, QStringLiteral("injected failure")));
}

/// Remembers the failure for the next calls.
void FakeBluez::failNext(const QString &method, const QString &error, int times)
{
    m_failures.insert(method, {error, times});
}

/// Calls the agent where it registered.
QDBusPendingCall FakeBluez::callAgent(const QString &method, const QVariantList &arguments)
{
    auto message = QDBusMessage::createMethodCall(m_agentOwner, agentPath, QStringLiteral("org.bluez.Agent1"), method);
    message.setArguments(arguments);
    return m_bus.asyncCall(message, 60000);
}

/// Answers every method the program uses.
bool FakeBluez::handleMessage(const QDBusMessage &message, const QDBusConnection &)
{
    message.setDelayedReply(true);
    const QString method = message.member();
    const QString path = message.path();
    const QVariantList arguments = message.arguments();
    QString entry = method + QLatin1Char(' ') + path;
    if (method == QLatin1String("Set"))
        entry += QLatin1Char(' ') + arguments.value(1).toString() + QLatin1Char('=')
                 + arguments.value(2).value<QDBusVariant>().variant().toString();
    else if (method == QLatin1String("RemoveDevice"))
        entry += QLatin1Char(' ') + arguments.value(0).value<QDBusObjectPath>().path();
    calls.append(entry);

    if (auto failure = m_failures.find(method); failure != m_failures.end()) {
        error(message, failure->first);
        if (--failure->second <= 0)
            m_failures.erase(failure);
        return true;
    }

    // Controls of the demo, called by hand.
    if (message.interface() == QLatin1String("waybarmenus.FakeBluez")) {
        if (method == QLatin1String("Incoming")) {
            const QString phone = addDevice({"CC:00:00:00:00:01", "Neighbour Phone", "phone", 0x5a020c, false, false, -1});
            if (!agentPath.isEmpty()) {
                auto *watcher = new QDBusPendingCallWatcher(
                    callAgent(QStringLiteral("RequestConfirmation"),
                              {QVariant::fromValue(QDBusObjectPath(phone)), 583201u}),
                    this);
                connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, phone] {
                    watcher->deleteLater();
                    if (!watcher->isError())
                        change(phone, bt::kDeviceInterface, QStringLiteral("Paired"), true);
                });
            }
        } else if (method == QLatin1String("HardBlock")) {
            setBlock(m_soft, !m_hard);
        } else if (method == QLatin1String("RemoveAdapter")) {
            removeAdapter();
        } else {
            return false;
        }
        reply(message);
        return true;
    }

    if (method == QLatin1String("GetManagedObjects")) {
        ManagedObjects objects;
        for (auto it = m_objects.begin(); it != m_objects.end(); ++it)
            objects.insert(QDBusObjectPath(it.key()), it.value());
        reply(message, {QVariant::fromValue(objects)});
    } else if (method == QLatin1String("Set") && arguments.size() == 3) {
        const QString interface = arguments.at(0).toString();
        const QString name = arguments.at(1).toString();
        const QVariant value = arguments.at(2).value<QDBusVariant>().variant();
        if (!has(path)) {
            error(message, QStringLiteral("org.freedesktop.DBus.Error.UnknownObject"));
        } else if (name == QLatin1String("Powered") && value.toBool() && (m_soft || m_hard)) {
            error(message, QStringLiteral("org.bluez.Error.Blocked"));
        } else {
            change(path, interface, name, value);
            reply(message);
        }
    } else if (method == QLatin1String("RegisterAgent")) {
        m_agentOwner = message.service();
        agentPath = arguments.value(0).value<QDBusObjectPath>().path();
        capability = arguments.value(1).toString();
        // A client that leaves takes its agent and its discovery with it.
        auto *watcher = new QDBusServiceWatcher(m_agentOwner, m_bus, QDBusServiceWatcher::WatchForUnregistration, this);
        connect(watcher, &QDBusServiceWatcher::serviceUnregistered, this, [this, watcher](const QString &owner) {
            if (owner == m_agentOwner) {
                agentPath.clear();
                defaultAgent = false;
                m_discovering.remove(owner);
                change(kAdapter, bt::kAdapterInterface, QStringLiteral("Discovering"), !m_discovering.isEmpty());
            }
            watcher->deleteLater();
        });
        reply(message);
    } else if (method == QLatin1String("RequestDefaultAgent")) {
        defaultAgent = true;
        reply(message);
    } else if (method == QLatin1String("UnregisterAgent")) {
        agentPath.clear();
        defaultAgent = false;
        reply(message);
    } else if (method == QLatin1String("StartDiscovery")) {
        m_discovering.insert(message.service());
        change(path, bt::kAdapterInterface, QStringLiteral("Discovering"), true);
        reply(message);
        const auto hidden = m_hidden;
        for (const auto &[spec, pairing] : hidden)
            m_pairing.insert(addDevice(spec), pairing);
        m_hidden.clear();
    } else if (method == QLatin1String("StopDiscovery")) {
        m_discovering.remove(message.service());
        change(path, bt::kAdapterInterface, QStringLiteral("Discovering"), !m_discovering.isEmpty());
        reply(message);
    } else if (method == QLatin1String("RemoveDevice")) {
        const QString target = arguments.value(0).value<QDBusObjectPath>().path();
        if (!has(target)) {
            error(message, QStringLiteral("org.bluez.Error.DoesNotExist"));
        } else {
            reply(message);
            removeObject(target);
        }
    } else {
        return deviceCall(message, path, method);
    }
    return true;
}

/// Connects, disconnects and pairs.
bool FakeBluez::deviceCall(const QDBusMessage &message, const QString &path, const QString &method)
{
    if (!has(path)) {
        error(message, QStringLiteral("org.freedesktop.DBus.Error.UnknownObject"));
        return true;
    }
    if (method == QLatin1String("Connect") || method == QLatin1String("Disconnect")) {
        change(path, bt::kDeviceInterface, QStringLiteral("Connected"), method == QLatin1String("Connect"));
        reply(message);
        return true;
    }
    if (method == QLatin1String("CancelPairing")) {
        reply(message);
        if (m_holding && m_heldDevice == path)
            finishPair(QStringLiteral("org.bluez.Error.AuthenticationCanceled"));
        return true;
    }
    if (method != QLatin1String("Pair"))
        return false;

    const Pairing pairing = m_pairing.value(path, Pairing::Succeed);
    if (pairing == Pairing::Succeed) {
        completePair(path, message, {});
        return true;
    }
    m_heldPair = message;
    m_heldDevice = path;
    m_holding = true;
    if (pairing == Pairing::Hold || agentPath.isEmpty())
        return true;

    const QVariant device = QVariant::fromValue(QDBusObjectPath(path));
    if (pairing == Pairing::Passkey) {
        callAgent(QStringLiteral("DisplayPasskey"), {device, 42137u, QVariant::fromValue(static_cast<ushort>(0))});
        return true;
    }
    const bool confirm = pairing == Pairing::Confirm;
    auto *watcher = new QDBusPendingCallWatcher(
        callAgent(confirm ? QStringLiteral("RequestConfirmation") : QStringLiteral("RequestPinCode"),
                  confirm ? QVariantList{device, 42137u} : QVariantList{device}),
        this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
        watcher->deleteLater();
        if (m_holding)
            finishPair(watcher->isError() ? QStringLiteral("org.bluez.Error.AuthenticationRejected") : QString());
    });
    return true;
}

/// Answers the held call.
void FakeBluez::finishPair(const QString &errorName)
{
    if (!m_holding)
        return;
    m_holding = false;
    completePair(m_heldDevice, m_heldPair, errorName);
}

/// Marks the device paired.
void FakeBluez::completePair(const QString &path, const QDBusMessage &message, const QString &errorName)
{
    if (!errorName.isEmpty()) {
        error(message, errorName);
        return;
    }
    change(path, bt::kDeviceInterface, QStringLiteral("Paired"), true);
    reply(message);
}

/// Returns nothing.
QString FakeBluez::introspect(const QString &) const
{
    return {};
}
