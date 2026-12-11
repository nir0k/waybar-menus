#pragma once

#include "modules/bluetooth/client.h"

#include <QDBusMessage>
#include <QDBusVirtualObject>
#include <QSet>

namespace bt {

/// What the pairing agent asks of, or tells, the reader.
struct Prompt {
    enum class Type {
        None,
        /// A PIN is to be typed here.
        EnterPin,
        /// A number is to be typed here.
        EnterPasskey,
        /// A PIN is to be typed on the device.
        ShowPin,
        /// A number is to be typed on the device.
        ShowPasskey,
        /// Both sides show a number that has to match.
        Confirm,
        /// A device asks to pair.
        Authorize,
        /// A device that is not trusted asks to use a service.
        AuthorizeService,
    };
    Type type = Type::None;
    /// Object path of the device.
    QString device;
    /// PIN or passkey to show or compare.
    QString code;
};

/// The org.bluez.Agent1 of the popup. It is registered as the default agent only between start()
/// and stop(), answers only to bluetoothd, and keeps one question open at a time.
class Agent : public QDBusVirtualObject {
    Q_OBJECT

public:
    /// Creates an unregistered agent that talks through the client's bus.
    explicit Agent(Client &client, QObject *parent = nullptr);
    /// Withdraws the object from the bus.
    ~Agent() override;

    /// Registers the agent and asks to be the default one.
    void start();
    /// Rejects the open question and unregisters; `done` runs when bluetoothd answered.
    void stop(std::function<void()> done = {});
    /// Whether the agent is registered or being registered.
    bool isActive() const { return m_active; }

    /// Returns the open question.
    const Prompt &prompt() const { return m_prompt; }
    /// Answers the open question; `input` is the PIN or passkey asked for. Returns false for an
    /// input that cannot be sent, leaving the question open.
    bool accept(const QString &input = {});
    /// Whether the input answers a question of the type: a PIN of 1 to 16 characters, a passkey of
    /// 1 to 6 digits, anything for a question that takes none.
    static bool acceptable(Prompt::Type type, const QString &input);
    /// Refuses the open question.
    void reject();
    /// Drops the open question or code of a device whose pairing ended.
    void dismiss();
    /// Names a device the reader chose to pair: its authorisations are granted without asking.
    void approve(const QString &device) { m_approved.insert(device); }

    /// Handles the calls of bluetoothd.
    bool handleMessage(const QDBusMessage &message, const QDBusConnection &connection) override;
    /// The service needs no introspection data.
    QString introspect(const QString &path) const override;

signals:
    /// The question changed.
    void promptChanged();

private:
    /// Keeps a call waiting for the reader, refusing it when another one already waits.
    void ask(const QDBusMessage &message, const Prompt &prompt);
    /// Shows a code that needs no answer.
    void show(const Prompt &prompt);
    /// Answers the waiting call with an error and forgets it.
    void fail(const QString &error, const QString &text);

    Client &m_client;
    Prompt m_prompt;
    /// The call waiting for the reader.
    QDBusMessage m_pending;
    bool m_waiting = false;
    bool m_active = false;
    QSet<QString> m_approved;
};

/// Object path of the agent.
inline const QString kAgentPath = QStringLiteral("/org/waybar_menus/agent");

}  // namespace bt
