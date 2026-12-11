#include "modules/bluetooth/power.h"

#include <QCoreApplication>

namespace bt {
namespace {

/// How long the adapter may take to come up and how often it is asked.
constexpr int kTurnOnMs = 8000;
constexpr int kRetryMs = 300;

}  // namespace

/// Retries only while turning on.
PowerControl::PowerControl(Client &client, Rfkill &rfkill, QObject *parent)
    : QObject(parent), m_client(client), m_rfkill(rfkill)
{
    m_retry.setInterval(kRetryMs);
    connect(&m_retry, &QTimer::timeout, this, &PowerControl::attempt);
    connect(&m_client, &Client::changed, this, [this] {
        if (m_deadline && m_client.snapshot().adapter.powered && !m_rfkill.block().soft)
            finish(QString());
    });
}

/// Writes the block first when turning off, so it holds even if the popup closes right away.
void PowerControl::set(bool on)
{
    m_error.clear();
    m_lastFailure.clear();
    if (on) {
        const RadioBlock block = m_rfkill.block();
        if (block.hard)
            return;
        if (block.soft && !m_rfkill.setSoftBlocked(false)) {
            finish(tr("The software block cannot be removed: no access to the radio switch."));
            return;
        }
        m_deadline = QDeadlineTimer(kTurnOnMs);
        m_retry.start();
        attempt();
        emit changed();
        return;
    }
    m_deadline.reset();
    m_retry.stop();
    if (!m_rfkill.setSoftBlocked(true))
        m_error = tr("Bluetooth will be on again after a restart: no access to the radio switch.");
    const QString adapter = m_client.snapshot().adapter.path;
    if (!adapter.isEmpty()) {
        m_client.set(adapter, kAdapterInterface, QStringLiteral("Powered"), false, this,
                     [this](const QString &name, const QString &message) {
                         // A blocked adapter is already off and may refuse.
                         if (!name.isEmpty() && !m_rfkill.block().soft) {
                             m_error = errorText(name, message);
                             emit changed();
                         }
                     });
    }
    emit changed();
}

/// The adapter may be absent or busy for a moment after the block is lifted.
void PowerControl::attempt()
{
    if (!m_deadline)
        return;
    const Adapter adapter = m_client.snapshot().adapter;
    if (adapter.powered && !m_rfkill.block().soft) {
        finish(QString());
        return;
    }
    if (m_deadline->hasExpired()) {
        finish(m_lastFailure.isEmpty() ? tr("Bluetooth did not turn on.")
                                       : tr("Bluetooth did not turn on. %1").arg(m_lastFailure));
        return;
    }
    if (adapter.path.isEmpty() || adapter.powered || m_calling)
        return;
    m_calling = true;
    m_client.set(adapter.path, kAdapterInterface, QStringLiteral("Powered"), true, this,
                 [this](const QString &name, const QString &message) {
                     m_calling = false;
                     if (!name.isEmpty())
                         m_lastFailure = errorText(name, message);
                 });
}

/// Reports the outcome.
void PowerControl::finish(const QString &error)
{
    m_deadline.reset();
    m_retry.stop();
    m_error = error;
    emit changed();
}

}  // namespace bt
