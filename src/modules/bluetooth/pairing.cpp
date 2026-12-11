#include "modules/bluetooth/pairing.h"

#include <QCoreApplication>
#include <QDeadlineTimer>
#include <QEventLoop>

namespace bt {
namespace {

/// Pairing waits for the reader on both sides.
constexpr int kPairTimeoutMs = 120000;
constexpr int kConnectTimeoutMs = 60000;

}  // namespace

/// Follows the agent and the device list.
Pairing::Pairing(Client &client, QObject *parent) : QObject(parent), m_client(client), m_agent(client)
{
    connect(&m_agent, &Agent::promptChanged, this, [this] {
        // An earlier failure must not seem to belong to a new request.
        if (m_agent.prompt().type != Prompt::Type::None)
            m_error.clear();
        emit changed();
    });
    connect(&m_client, &Client::changed, this, &Pairing::followIncoming);
}

/// Remembers what it turns on.
void Pairing::start()
{
    if (m_active)
        return;
    const Snapshot snapshot = m_client.snapshot();
    if (snapshot.adapter.path.isEmpty())
        return;
    m_active = true;
    m_adapter = snapshot.adapter.path;
    m_error.clear();
    m_agent.start();
    // A restore still on its way counts as off, or its value would be mistaken for the previous one.
    if (!snapshot.adapter.pairable || m_pairableRestoring) {
        m_pairableSet = true;
        m_client.set(m_adapter, kAdapterInterface, QStringLiteral("Pairable"), true, this);
    }
    if (!snapshot.adapter.discoverable || m_discoverableRestoring) {
        m_discoverableSet = true;
        m_client.set(m_adapter, kAdapterInterface, QStringLiteral("Discoverable"), true, this);
    }
    m_client.call(m_adapter, kAdapterInterface, QStringLiteral("StartDiscovery"), {}, this,
                  [this](const QString &name, const QString &message) {
                      if (!name.isEmpty() && m_active) {
                          m_error = errorText(name, message);
                          emit changed();
                      }
                  });
}

/// Returns a handler that counts one answer awaited by shutdown().
Reply Pairing::counted()
{
    ++m_leaving;
    return [this](const QString &, const QString &) { --m_leaving; };
}

/// Undoes start() in reverse.
void Pairing::stop()
{
    if (!m_active)
        return;
    cancel();
    m_active = false;
    m_incoming.clear();
    m_error.clear();
    m_client.call(m_adapter, kAdapterInterface, QStringLiteral("StopDiscovery"), {}, this, counted());
    if (m_discoverableSet) {
        m_discoverableSet = false;
        m_discoverableRestoring = true;
        const Reply count = counted();
        m_client.set(m_adapter, kAdapterInterface, QStringLiteral("Discoverable"), false, this,
                     [this, count](const QString &name, const QString &message) {
                         m_discoverableRestoring = false;
                         count(name, message);
                     });
    }
    if (m_pairableSet) {
        m_pairableSet = false;
        m_pairableRestoring = true;
        const Reply count = counted();
        m_client.set(m_adapter, kAdapterInterface, QStringLiteral("Pairable"), false, this,
                     [this, count](const QString &name, const QString &message) {
                         m_pairableRestoring = false;
                         count(name, message);
                     });
    }
    ++m_leaving;
    m_agent.stop([this] { --m_leaving; });
}

/// Keeps the event loop running until the calls are answered.
void Pairing::shutdown(int milliseconds)
{
    stop();
    const QDeadlineTimer deadline(milliseconds);
    while (m_leaving > 0 && !deadline.hasExpired())
        QCoreApplication::processEvents(QEventLoop::WaitForMoreEvents | QEventLoop::AllEvents, 50);
}

/// Starts with Pair; the rest follows its answer.
void Pairing::pair(const QString &device)
{
    if (!m_active || m_stage != Stage::Idle)
        return;
    m_device = device;
    m_name = device;
    for (const Device &found : m_client.snapshot().devices) {
        if (found.path == device)
            m_name = found.name;
    }
    m_error.clear();
    m_stage = Stage::Pairing;
    m_agent.approve(device);
    const quint64 attempt = ++m_attempt;
    m_client.call(
        device, kDeviceInterface, QStringLiteral("Pair"), {}, this,
        [this, attempt](const QString &name, const QString &message) {
            if (attempt != m_attempt)
                return;
            if (name.isEmpty() || name.endsWith(QLatin1String(".AlreadyExists"))) {
                connectDevice(attempt);
                return;
            }
            // Without an answer bluetoothd may still be pairing.
            if (name.endsWith(QLatin1String(".NoReply")))
                m_client.call(m_device, kDeviceInterface, QStringLiteral("CancelPairing"), {}, this);
            m_stage = Stage::Idle;
            m_agent.dismiss();
            m_error = tr("Could not pair with “%1”. %2").arg(m_name, deviceErrorText(name, message));
            emit changed();
        },
        kPairTimeoutMs);
    emit changed();
}

/// Trust comes first, so the connection needs no further authorisation.
void Pairing::connectDevice(quint64 attempt)
{
    m_agent.dismiss();
    m_stage = Stage::Connecting;
    m_client.set(m_device, kDeviceInterface, QStringLiteral("Trusted"), true, this);
    m_client.call(
        m_device, kDeviceInterface, QStringLiteral("Connect"), {}, this,
        [this, attempt](const QString &name, const QString &message) {
            if (attempt != m_attempt)
                return;
            m_stage = Stage::Idle;
            const QString error = name.isEmpty() ? QString() : deviceErrorText(name, message);
            emit changed();
            emit finished(m_device, error);
        },
        kConnectTimeoutMs);
    emit changed();
}

/// Answers the question, remembering an accepted pairing request that was not started here.
bool Pairing::accept(const QString &input)
{
    const Prompt prompt = m_agent.prompt();
    if (!m_agent.accept(input))
        return false;
    // Allowing one service must not trust the device for good.
    if (prompt.type == Prompt::Type::AuthorizeService || (m_stage != Stage::Idle && prompt.device == m_device))
        return true;
    for (const Device &device : m_client.snapshot().devices) {
        if (device.path == prompt.device && !device.paired) {
            m_incoming.insert(device.path);
            m_agent.approve(device.path);
        }
    }
    return true;
}

/// Answers no.
void Pairing::refuse()
{
    m_agent.reject();
    m_agent.dismiss();
}

/// Cancels what bluetoothd is doing for the chosen device.
void Pairing::cancel()
{
    refuse();
    if (m_stage == Stage::Idle)
        return;
    ++m_attempt;
    const QString method = m_stage == Stage::Pairing ? QStringLiteral("CancelPairing") : QStringLiteral("Disconnect");
    m_stage = Stage::Idle;
    m_client.call(m_device, kDeviceInterface, method, {}, this, counted());
    emit changed();
}

/// A device that paired on its own request is trusted like one paired from here; it connects itself.
void Pairing::followIncoming()
{
    if (!m_active || m_incoming.isEmpty())
        return;
    for (const Device &device : m_client.snapshot().devices) {
        if (!device.paired || !m_incoming.remove(device.path))
            continue;
        m_client.set(device.path, kDeviceInterface, QStringLiteral("Trusted"), true, this);
        emit finished(device.path, QString());
        return;
    }
}

}  // namespace bt
