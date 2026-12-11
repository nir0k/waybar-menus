#pragma once

#include <QHash>
#include <QSet>
#include <QString>
#include <QStringList>

namespace bt {

/// The devices that should become the defaults now.
struct SwitchPlan {
    QStringList sinks;
    QStringList sources;
};

/// Decides when a Bluetooth headset becomes the default output and input: once per connection.
/// A headset counts as connected while its card exists, so a change between the music and the
/// headset profile is not a new connection. The handled cards are kept in a file, so a restart
/// of the process does not switch again.
class AutoSwitch {
public:
    /// How long the devices of a newly connected card are waited for.
    static constexpr qint64 kWaitLimitMs = 15000;

    /// Reads the handled cards of this login session from the file, if it exists.
    explicit AutoSwitch(QString stateFile);

    /// Forgets a card that was removed, so that its next appearance is a new connection.
    void forget(const QString &card);
    /// Takes the complete current lists of card, sink and source names and returns the defaults
    /// to set. While `enabled` is false connected cards are only recorded, so switching the
    /// feature on does not move the sound to a headset that was connected before. `now` is a
    /// monotonic time in milliseconds.
    SwitchPlan update(const QStringList &cards, const QStringList &sinks, const QStringList &sources, bool enabled,
                      qint64 now);

private:
    /// Writes the handled cards to the file.
    void store() const;

    QString m_stateFile;
    QSet<QString> m_handled;
    /// Deadlines of the cards whose output or input has not appeared yet.
    QHash<QString, qint64> m_pendingSink;
    QHash<QString, qint64> m_pendingSource;
};

}  // namespace bt
