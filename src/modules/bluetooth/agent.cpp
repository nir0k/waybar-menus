#include "modules/bluetooth/agent.h"

#include <QDBusObjectPath>
#include <QRegularExpression>

#include <utility>

namespace bt {
namespace {

const QString kManager = QStringLiteral("org.bluez.AgentManager1");
const QString kManagerPath = QStringLiteral("/org/bluez");
const QString kRejected = QStringLiteral("org.bluez.Error.Rejected");
const QString kCanceled = QStringLiteral("org.bluez.Error.Canceled");

}  // namespace

/// Creates an unregistered agent.
Agent::Agent(Client &client, QObject *parent) : QDBusVirtualObject(parent), m_client(client)
{
}

/// Withdraws the object; stop() is the orderly way.
Agent::~Agent()
{
    if (m_active)
        m_client.bus().unregisterObject(kAgentPath);
}

/// Registers with the keyboard and display capability.
void Agent::start()
{
    if (m_active || !m_client.bus().registerVirtualObject(kAgentPath, this))
        return;
    m_active = true;
    const QVariant path = QVariant::fromValue(QDBusObjectPath(kAgentPath));
    m_client.call(kManagerPath, kManager, QStringLiteral("RegisterAgent"), {path, QStringLiteral("KeyboardDisplay")}, this);
    // Sent at once, in order; lets the agent answer pairing started by a phone.
    m_client.call(kManagerPath, kManager, QStringLiteral("RequestDefaultAgent"), {path}, this,
                  [](const QString &, const QString &) {});
}

/// Unregisters and forgets every approval.
void Agent::stop(std::function<void()> done)
{
    reject();
    dismiss();
    m_approved.clear();
    if (!m_active) {
        if (done)
            done();
        return;
    }
    m_active = false;
    m_client.call(kManagerPath, kManager, QStringLiteral("UnregisterAgent"),
                  {QVariant::fromValue(QDBusObjectPath(kAgentPath))}, this,
                  [done = std::move(done)](const QString &, const QString &) {
                      if (done)
                          done();
                  });
    m_client.bus().unregisterObject(kAgentPath);
}

/// The limits of org.bluez.Agent1.
bool Agent::acceptable(Prompt::Type type, const QString &input)
{
    static const QRegularExpression digits(QStringLiteral("^[0-9]{1,6}$"));
    if (type == Prompt::Type::EnterPin)
        return !input.isEmpty() && input.size() <= 16;
    return type != Prompt::Type::EnterPasskey || digits.match(input).hasMatch();
}

/// Sends the answer the waiting call expects.
bool Agent::accept(const QString &input)
{
    if (!m_waiting || !acceptable(m_prompt.type, input))
        return false;
    QDBusMessage reply = m_pending.createReply();
    if (m_prompt.type == Prompt::Type::EnterPin) {
        reply << input;
    } else if (m_prompt.type == Prompt::Type::EnterPasskey) {
        reply << static_cast<uint>(input.toUInt());
    }
    m_client.bus().send(reply);
    m_waiting = false;
    m_prompt = {};
    emit promptChanged();
    return true;
}

/// Refuses a waiting call; a shown code is only dropped.
void Agent::reject()
{
    if (m_waiting)
        fail(kRejected, QStringLiteral("Rejected by the user"));
}

/// Drops the question or code.
void Agent::dismiss()
{
    if (m_waiting)
        fail(kCanceled, QStringLiteral("The pairing ended"));
    if (m_prompt.type == Prompt::Type::None)
        return;
    m_prompt = {};
    emit promptChanged();
}

/// Replies with an error.
void Agent::fail(const QString &error, const QString &text)
{
    m_client.bus().send(m_pending.createErrorReply(error, text));
    m_waiting = false;
    m_prompt = {};
    emit promptChanged();
}

/// Delays the reply until the reader answers.
void Agent::ask(const QDBusMessage &message, const Prompt &prompt)
{
    message.setDelayedReply(true);
    if (m_waiting) {
        m_client.bus().send(message.createErrorReply(kRejected, QStringLiteral("Another request is open")));
        return;
    }
    m_pending = message;
    m_waiting = true;
    m_prompt = prompt;
    emit promptChanged();
}

/// Replies at once and keeps the code on screen.
void Agent::show(const Prompt &prompt)
{
    if (m_waiting)
        return;
    m_prompt = prompt;
    emit promptChanged();
}

/// Dispatches one call of bluetoothd.
bool Agent::handleMessage(const QDBusMessage &message, const QDBusConnection &connection)
{
    if (!message.interface().isEmpty() && message.interface() != QLatin1String("org.bluez.Agent1"))
        return false;
    // Any program on the bus could otherwise raise prompts or learn what is typed.
    if (message.service().isEmpty() || message.service() != m_client.owner()) {
        connection.send(message.createErrorReply(QStringLiteral("org.freedesktop.DBus.Error.AccessDenied"),
                                                 QStringLiteral("Only org.bluez may call the agent")));
        return true;
    }
    const QString method = message.member();
    const QVariantList arguments = message.arguments();
    const QString device = arguments.isEmpty() ? QString() : arguments.constFirst().value<QDBusObjectPath>().path();
    const auto done = [&] { connection.send(message.createReply()); };

    if (method == QLatin1String("Release")) {
        dismiss();
        done();
    } else if (method == QLatin1String("Cancel")) {
        if (m_waiting) {
            fail(kCanceled, QStringLiteral("Cancelled by org.bluez"));
        } else if (m_prompt.type != Prompt::Type::None) {
            m_prompt = {};
            emit promptChanged();
        }
        done();
    } else if (method == QLatin1String("RequestPinCode")) {
        ask(message, {Prompt::Type::EnterPin, device, {}});
    } else if (method == QLatin1String("RequestPasskey")) {
        ask(message, {Prompt::Type::EnterPasskey, device, {}});
    } else if (method == QLatin1String("DisplayPinCode") && arguments.size() >= 2) {
        show({Prompt::Type::ShowPin, device, arguments.at(1).toString()});
        done();
    } else if (method == QLatin1String("DisplayPasskey") && arguments.size() >= 2) {
        // Repeated for every digit typed on the device.
        show({Prompt::Type::ShowPasskey, device, passkeyText(arguments.at(1).toUInt())});
        done();
    } else if (method == QLatin1String("RequestConfirmation") && arguments.size() >= 2) {
        ask(message, {Prompt::Type::Confirm, device, passkeyText(arguments.at(1).toUInt())});
    } else if (method == QLatin1String("RequestAuthorization")) {
        if (m_approved.contains(device))
            done();
        else
            ask(message, {Prompt::Type::Authorize, device, {}});
    } else if (method == QLatin1String("AuthorizeService")) {
        if (m_approved.contains(device))
            done();
        else
            ask(message, {Prompt::Type::AuthorizeService, device, {}});
    } else {
        return false;
    }
    return true;
}

/// Returns nothing.
QString Agent::introspect(const QString &) const
{
    return {};
}

}  // namespace bt
