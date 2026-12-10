#include "modules/audio/glyphs.h"
#include "modules/audio/notification.h"

#include "core/notification.h"
#include "core/icons.h"
#include "core/theme.h"

#include <QCoreApplication>
#include <QFile>
#include <QSaveFile>
#include <QStandardPaths>

namespace osd {
namespace {

/// How long the notification stays, in milliseconds.
constexpr int kTimeoutMs = 1500;
/// Returns the path of the glyph rendered for the notification, writing it once per session.
/// The colour is the primary of the dark Warm palette, which the notification service is set to.
QString iconFile(const QString &name)
{
    const QString path = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation)
                         + QStringLiteral("/waybar-menus-glyph-%1.png").arg(name);
    if (!QFile::exists(path)) {
        QSaveFile file(path);
        if (!file.open(QIODevice::WriteOnly) || !ui::glyphImage(name, QColor::fromRgb(ui::palette(QStringLiteral("warm")).dark->primary), 48).save(&file, "PNG")
            || !file.commit())
            return {};
    }
    return path;
}

}  // namespace

/// Words the level and sends it to the notification service.
bool sendNotification(audio::Direction direction, audio::Level level, const QString &device)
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

    return desktop::notify({QStringLiteral("waybar-menus-audio"), iconFile(output ? audio::speakerGlyph(level) : audio::microphoneGlyph(level)),
                            summary, device, level.muted ? 0 : level.percent, kTimeoutMs});
}

}  // namespace osd
