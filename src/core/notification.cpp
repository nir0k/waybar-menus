#include "core/notification.h"

#include <QDBusConnection>
#include <QDBusError>
#include <QDBusMessage>
#include <QStringList>
#include <QVariantMap>

namespace desktop {
namespace {

/// Longest wait for the service; a running one answers within milliseconds.
constexpr int kReplyWaitMs = 300;

}  // namespace

/// Calls Notify of the freedesktop notification service, activating it if it is not running.
bool notify(const Notification &notification)
{
    const QVariantMap hints{{QStringLiteral("value"), notification.value},
                            {QStringLiteral("urgency"), QVariant::fromValue<uchar>(0)},
                            {QStringLiteral("transient"), true},
                            {QStringLiteral("x-dunst-stack-tag"), notification.tag},
                            {QStringLiteral("x-canonical-private-synchronous"), notification.tag}};

    QDBusMessage call = QDBusMessage::createMethodCall(
        QStringLiteral("org.freedesktop.Notifications"), QStringLiteral("/org/freedesktop/Notifications"),
        QStringLiteral("org.freedesktop.Notifications"), QStringLiteral("Notify"));
    call << QStringLiteral("waybar-menus") << quint32(0) << notification.iconPath << notification.summary
         << notification.body.toHtmlEscaped() << QStringList() << hints << notification.timeoutMs;

    const QDBusMessage reply = QDBusConnection::sessionBus().call(call, QDBus::Block, kReplyWaitMs);
    return reply.type() == QDBusMessage::ReplyMessage
           || QDBusError(reply).type() == QDBusError::NoReply;
}

}  // namespace desktop
