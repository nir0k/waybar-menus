#include "osd/notification.h"

#include "ui/icons.h"
#include "ui/theme.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusError>
#include <QDBusMessage>
#include <QFile>
#include <QSaveFile>
#include <QStandardPaths>

namespace osd {
namespace {

/// How long the notification stays, in milliseconds.
constexpr int kTimeoutMs = 1500;
/// Longest wait for the service; a running one answers within milliseconds.
constexpr int kReplyWaitMs = 300;

/// Returns the path of the glyph rendered for the notification, writing it once per session.
/// The colour is the primary of the dark Warm palette, which the notification service is set to.
QString iconFile(const QString &name)
{
    const QString path = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation)
                         + QStringLiteral("/audio-control-glyph-%1.png").arg(name);
    if (!QFile::exists(path)) {
        QSaveFile file(path);
        if (!file.open(QIODevice::WriteOnly) || !ui::glyphImage(name, QColor::fromRgb(ui::palette(QStringLiteral("warm")).dark->primary), 48).save(&file, "PNG")
            || !file.commit())
            return {};
    }
    return path;
}

}  // namespace

/// Calls Notify of the freedesktop notification service, activating it if it is not running.
bool sendNotification(audio::Direction direction, core::Level level, const QString &device)
{
    const bool output = direction == audio::Direction::Output;
    QString summary;
    if (level.muted) {
        summary = output ? QCoreApplication::translate("osd::Notification", "Sound off")
                         : QCoreApplication::translate("osd::Notification", "Microphone off");
    } else {
        summary = (output ? QCoreApplication::translate("osd::Notification", "Sound: %1%")
                          : QCoreApplication::translate("osd::Notification", "Microphone: %1%"))
                      .arg(level.percent);
    }

    // The tags make the service update one notification, whichever process sends it.
    const QString tag = QStringLiteral("audio-control");
    const QVariantMap hints{{QStringLiteral("value"), level.muted ? 0 : level.percent},
                            {QStringLiteral("urgency"), QVariant::fromValue<uchar>(0)},
                            {QStringLiteral("transient"), true},
                            {QStringLiteral("x-dunst-stack-tag"), tag},
                            {QStringLiteral("x-canonical-private-synchronous"), tag}};

    QDBusMessage call = QDBusMessage::createMethodCall(
        QStringLiteral("org.freedesktop.Notifications"), QStringLiteral("/org/freedesktop/Notifications"),
        QStringLiteral("org.freedesktop.Notifications"), QStringLiteral("Notify"));
    call << QStringLiteral("audio-control") << quint32(0)
         << iconFile(output ? ui::speakerGlyph(level) : ui::microphoneGlyph(level)) << summary
         << device.toHtmlEscaped() << QStringList() << hints << kTimeoutMs;

    const QDBusMessage reply = QDBusConnection::sessionBus().call(call, QDBus::Block, kReplyWaitMs);
    return reply.type() == QDBusMessage::ReplyMessage
           || QDBusError(reply).type() == QDBusError::NoReply;
}

}  // namespace osd
