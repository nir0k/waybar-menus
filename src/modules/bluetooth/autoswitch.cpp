#include "modules/bluetooth/autoswitch.h"

#include <QFile>
#include <QSaveFile>

#include <utility>

namespace bt {
namespace {

/// Start of the names of Bluetooth cards; the address with underscores follows.
const QLatin1String kCardPrefix("bluez_card.");

/// Returns the first node of the headset that is not a monitor, or an empty string. PipeWire
/// writes the address with underscores in output names and with colons in input names.
QString findNode(const QStringList &nodes, QLatin1String prefix, const QString &card)
{
    const QString start = prefix + card.mid(kCardPrefix.size());
    for (const QString &name : nodes) {
        QString key = name;
        key.replace(QLatin1Char(':'), QLatin1Char('_'));
        if (key.startsWith(start) && !name.endsWith(QLatin1String(".monitor")))
            return name;
    }
    return {};
}

/// Moves the pending cards whose node exists into `found` and drops the expired ones.
void resolve(QHash<QString, qint64> &pending, const QStringList &nodes, QLatin1String prefix, qint64 now,
             QStringList &found)
{
    for (auto it = pending.begin(); it != pending.end();) {
        const QString node = now > it.value() ? QString() : findNode(nodes, prefix, it.key());
        if (!node.isEmpty())
            found.append(node);
        if (!node.isEmpty() || now > it.value())
            it = pending.erase(it);
        else
            ++it;
    }
}

}  // namespace

/// Reads the handled cards of this login session from the file, if it exists.
AutoSwitch::AutoSwitch(QString stateFile) : m_stateFile(std::move(stateFile))
{
    QFile file(m_stateFile);
    if (!file.open(QIODevice::ReadOnly))
        return;
    const QList<QByteArray> lines = file.readAll().split('\n');
    for (const QByteArray &line : lines) {
        if (!line.isEmpty())
            m_handled.insert(QString::fromUtf8(line));
    }
}

/// Forgets a card that was removed.
void AutoSwitch::forget(const QString &card)
{
    m_pendingSink.remove(card);
    m_pendingSource.remove(card);
    if (m_handled.remove(card))
        store();
}

/// Records newly connected headsets and returns the defaults that can be applied.
SwitchPlan AutoSwitch::update(const QStringList &cards, const QStringList &sinks, const QStringList &sources,
                              bool enabled, qint64 now)
{
    QSet<QString> present;
    for (const QString &card : cards) {
        if (card.startsWith(kCardPrefix))
            present.insert(card);
    }
    for (const QString &card : std::as_const(present)) {
        if (!m_handled.contains(card)) {
            m_pendingSink.insert(card, now + kWaitLimitMs);
            m_pendingSource.insert(card, now + kWaitLimitMs);
        }
    }
    // A card that disappeared while nobody watched is forgotten here.
    const auto gone = [&present](const auto &it) { return !present.contains(it.key()); };
    m_pendingSink.removeIf(gone);
    m_pendingSource.removeIf(gone);
    if (m_handled != present) {
        m_handled = present;
        store();
    }

    SwitchPlan plan;
    if (!enabled) {
        m_pendingSink.clear();
        m_pendingSource.clear();
        return plan;
    }
    resolve(m_pendingSink, sinks, QLatin1String("bluez_output."), now, plan.sinks);
    resolve(m_pendingSource, sources, QLatin1String("bluez_input."), now, plan.sources);
    return plan;
}

/// Writes the handled cards, one per line.
void AutoSwitch::store() const
{
    QSaveFile file(m_stateFile);
    if (!file.open(QIODevice::WriteOnly))
        return;
    for (const QString &card : m_handled)
        file.write(card.toUtf8() + '\n');
    file.commit();
}

}  // namespace bt
