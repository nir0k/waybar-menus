#include "modules/bluetooth/client.h"

#include <QDBusArgument>
#include <QDBusConnectionInterface>
#include <QDBusPendingCallWatcher>
#include <QDBusServiceWatcher>
#include <QDBusVariant>
#include <QEventLoop>

namespace bt {
namespace {

const QString kProperties = QStringLiteral("org.freedesktop.DBus.Properties");
const QString kObjectManager = QStringLiteral("org.freedesktop.DBus.ObjectManager");

/// Unwraps the D-Bus containers a property value may arrive in.
QVariant plain(const QVariant &value)
{
    if (value.userType() == qMetaTypeId<QDBusVariant>())
        return plain(value.value<QDBusVariant>().variant());
    if (value.userType() == qMetaTypeId<QDBusObjectPath>())
        return value.value<QDBusObjectPath>().path();
    return value;
}

/// Reads an a{sv} dictionary.
QVariantMap readProperties(const QDBusArgument &argument)
{
    QVariantMap result;
    argument.beginMap();
    while (!argument.atEnd()) {
        QString name;
        QDBusVariant value;
        argument.beginMapEntry();
        argument >> name >> value;
        argument.endMapEntry();
        result.insert(name, plain(value.variant()));
    }
    argument.endMap();
    return result;
}

/// Reads an a{sa{sv}} dictionary of interfaces.
Interfaces readInterfaces(const QDBusArgument &argument)
{
    Interfaces result;
    argument.beginMap();
    while (!argument.atEnd()) {
        QString name;
        argument.beginMapEntry();
        argument >> name;
        result.insert(name, readProperties(argument));
        argument.endMapEntry();
    }
    argument.endMap();
    return result;
}

}  // namespace

/// Subscribes before asking for the owner, so no change is missed in between.
Client::Client(const QDBusConnection &bus, QObject *parent) : QObject(parent), m_bus(bus)
{
    m_notify.setSingleShot(true);
    m_notify.setInterval(0);
    connect(&m_notify, &QTimer::timeout, this, &Client::changed);

    if (!m_bus.isConnected()) {
        QMetaObject::invokeMethod(this, &Client::finishLoading, Qt::QueuedConnection);
        return;
    }
    m_bus.connect(kService, QString(), kObjectManager, QStringLiteral("InterfacesAdded"), this,
                  SLOT(interfacesAdded(QDBusMessage)));
    m_bus.connect(kService, QString(), kObjectManager, QStringLiteral("InterfacesRemoved"), this,
                  SLOT(interfacesRemoved(QDBusMessage)));
    m_bus.connect(kService, QString(), kProperties, QStringLiteral("PropertiesChanged"), this,
                  SLOT(propertiesChanged(QDBusMessage)));
    auto *watcher = new QDBusServiceWatcher(kService, m_bus, QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(watcher, &QDBusServiceWatcher::serviceOwnerChanged, this,
            [this](const QString &, const QString &, const QString &owner) { setOwner(owner); });

    auto query = QDBusMessage::createMethodCall(QStringLiteral("org.freedesktop.DBus"), QStringLiteral("/org/freedesktop/DBus"),
                                                QStringLiteral("org.freedesktop.DBus"), QStringLiteral("GetNameOwner"));
    query << kService;
    auto *pending = new QDBusPendingCallWatcher(m_bus.asyncCall(query), this);
    connect(pending, &QDBusPendingCallWatcher::finished, this, [this, pending] {
        pending->deleteLater();
        const QDBusMessage reply = pending->reply();
        if (reply.type() == QDBusMessage::ReplyMessage)
            setOwner(reply.arguments().value(0).toString());
        else if (m_owner.isEmpty())
            finishLoading();
    });
}

/// Returns the current state.
Snapshot Client::snapshot() const
{
    return parseObjects(!m_owner.isEmpty(), m_objects);
}

/// Processes events until the first answer arrived.
void Client::waitUntilReady(int milliseconds)
{
    if (m_ready)
        return;
    QEventLoop loop;
    connect(this, &Client::ready, &loop, &QEventLoop::quit);
    QTimer::singleShot(milliseconds, &loop, &QEventLoop::quit);
    loop.exec();
}

/// Starts over with a new owner.
void Client::setOwner(const QString &owner)
{
    if (owner == m_owner)
        return;
    m_owner = owner;
    m_objects.clear();
    if (owner.isEmpty())
        finishLoading();
    else
        load();
    touch();
}

/// Reads all objects; signals sent before the answer arrive before it, so it replaces them.
void Client::load()
{
    const auto query = QDBusMessage::createMethodCall(kService, QStringLiteral("/"), kObjectManager,
                                                      QStringLiteral("GetManagedObjects"));
    const QString asked = m_owner;
    auto *pending = new QDBusPendingCallWatcher(m_bus.asyncCall(query), this);
    connect(pending, &QDBusPendingCallWatcher::finished, this, [this, pending, asked] {
        pending->deleteLater();
        // The answer of a service that has gone since says nothing about the new one.
        if (asked != m_owner)
            return;
        const QDBusMessage reply = pending->reply();
        if (reply.type() == QDBusMessage::ReplyMessage && !reply.arguments().isEmpty()) {
            Objects objects;
            const auto argument = reply.arguments().constFirst().value<QDBusArgument>();
            argument.beginMap();
            while (!argument.atEnd()) {
                QDBusObjectPath path;
                argument.beginMapEntry();
                argument >> path;
                objects.insert(path.path(), readInterfaces(argument));
                argument.endMapEntry();
            }
            argument.endMap();
            m_objects = objects;
        } else {
            qWarning("Cannot read the objects of org.bluez: %s", qPrintable(reply.errorMessage()));
        }
        touch();
        finishLoading();
    });
}

/// Reports the first state once.
void Client::finishLoading()
{
    if (m_ready)
        return;
    m_ready = true;
    emit ready();
}

/// Reports a change on the next turn of the event loop.
void Client::touch()
{
    if (!m_notify.isActive())
        m_notify.start();
}

/// Adds the interfaces of a new object.
void Client::interfacesAdded(const QDBusMessage &message)
{
    if (message.arguments().size() < 2)
        return;
    const QString path = message.arguments().at(0).value<QDBusObjectPath>().path();
    const Interfaces added = readInterfaces(message.arguments().at(1).value<QDBusArgument>());
    for (auto it = added.begin(); it != added.end(); ++it)
        m_objects[path].insert(it.key(), it.value());
    touch();
}

/// Drops the interfaces an object lost.
void Client::interfacesRemoved(const QDBusMessage &message)
{
    if (message.arguments().size() < 2)
        return;
    const QString path = message.arguments().at(0).value<QDBusObjectPath>().path();
    auto object = m_objects.find(path);
    if (object == m_objects.end())
        return;
    for (const QString &name : message.arguments().at(1).toStringList())
        object->remove(name);
    if (object->isEmpty())
        m_objects.erase(object);
    touch();
}

/// Merges changed properties and forgets the invalidated ones.
void Client::propertiesChanged(const QDBusMessage &message)
{
    if (message.arguments().size() < 3)
        return;
    auto object = m_objects.find(message.path());
    if (object == m_objects.end())
        return;
    auto properties = object->find(message.arguments().at(0).toString());
    if (properties == object->end())
        return;
    const QVariantMap changed = readProperties(message.arguments().at(1).value<QDBusArgument>());
    for (auto it = changed.begin(); it != changed.end(); ++it)
        properties->insert(it.key(), it.value());
    for (const QString &name : message.arguments().at(2).toStringList())
        properties->remove(name);
    touch();
}

/// Calls a method of the service.
void Client::call(const QString &path, const QString &interface, const QString &method, const QVariantList &arguments,
                  const QObject *context, Reply reply, int timeoutMs)
{
    auto message = QDBusMessage::createMethodCall(kService, path, interface, method);
    message.setArguments(arguments);
    // Never starts a stopped service.
    message.setAutoStartService(false);
    auto *pending = new QDBusPendingCallWatcher(m_bus.asyncCall(message, timeoutMs), this);
    connect(pending, &QDBusPendingCallWatcher::finished, pending, &QObject::deleteLater);
    if (!reply)
        return;
    connect(pending, &QDBusPendingCallWatcher::finished, context, [pending, reply, method] {
        const QDBusMessage answer = pending->reply();
        if (answer.type() == QDBusMessage::ErrorMessage) {
            qWarning("org.bluez %s failed: %s %s", qPrintable(method), qPrintable(answer.errorName()),
                     qPrintable(answer.errorMessage()));
            reply(answer.errorName(), answer.errorMessage());
        } else {
            reply(QString(), QString());
        }
    });
}

/// Sets a property through the standard interface.
void Client::set(const QString &path, const QString &interface, const QString &property, const QVariant &value,
                 const QObject *context, Reply reply)
{
    call(path, kProperties, QStringLiteral("Set"), {interface, property, QVariant::fromValue(QDBusVariant(value))}, context,
         std::move(reply));
}

}  // namespace bt
