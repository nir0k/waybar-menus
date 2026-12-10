#include "modules/audio/glyphs.h"
#include "modules/audio/bar_commands.h"

#include "modules/audio/bar_icons.h"
#include "modules/audio/osd.h"
#include "core/settings.h"
#include "core/waybar.h"
#include "modules/audio/preferences.h"
#include "core/icons.h"

#include <PulseAudioQt/Device>
#include <PulseAudioQt/Profile>

#include <QCoreApplication>
#include <QDeadlineTimer>
#include <QEventLoop>
#include <QJsonArray>
#include <QJsonObject>
#include <QLockFile>
#include <QStandardPaths>
#include <QThread>
#include <QTimer>

namespace bar {
namespace {

/// Returns the Nerd Font glyph of the state, matching the other modules of the bar.
QString fontGlyph(audio::Direction direction, audio::Level level)
{
    if (direction == audio::Direction::Input)
        return level.muted || level.percent <= 0 ? QStringLiteral("") : QStringLiteral("");
    switch (audio::strength(level)) {
    case audio::Strength::Muted: return QString::fromUcs4(U"\U000f075f");
    case audio::Strength::Low: return QString::fromUcs4(U"\U000f057f");
    case audio::Strength::Medium: return QString::fromUcs4(U"\U000f0580");
    case audio::Strength::High: return QString::fromUcs4(U"\U000f057e");
    }
    Q_UNREACHABLE_RETURN(QString());
}

/// Builds the waybar JSON object of the direction.
QJsonObject status(const audio::AudioService &service, audio::Direction direction)
{
    const bool output = direction == audio::Direction::Output;
    const auto appearance = settings::load();
    const auto preferences = audio::loadPreferences();
    const auto *device = service.defaultDevice(direction);
    const audio::Level level = device ? audio::AudioService::level(device) : audio::Level{0, true};
    const bool design = appearance.barIcons == settings::BarIcons::DesignSystem;
    const bool percent = output && preferences.speaker == audio::SpeakerStyle::IconAndPercent;

    QStringList parts;
    QJsonArray classes{level.muted || level.percent <= 0 ? "muted" : "active"};
    if (design) {
        // The picture comes from the style sheet; a hair space keeps an icon-only module visible.
        const QString glyph = output ? audio::speakerGlyph(level) : audio::microphoneGlyph(level);
        classes.append(QStringLiteral("design"));
        classes.append(glyph);
        parts.append(percent ? QStringLiteral("%1%").arg(level.percent) : QStringLiteral(" "));
    } else {
        parts.append(fontGlyph(direction, level));
        if (percent)
            parts.append(QStringLiteral("%1%").arg(level.percent));
    }

    // Lets the style sheet drop the room kept for the percentage.
    if (output && !percent)
        classes.append(QStringLiteral("icon-only"));

    const QString name = device ? device->description().toHtmlEscaped() : QCoreApplication::translate("Bar", "No device");
    QString state = QCoreApplication::translate("Bar", "%1%").arg(level.percent);
    if (level.muted)
        state = QCoreApplication::translate("Bar", "off (%1%)").arg(level.percent);
    const QString title = output ? QCoreApplication::translate("Bar", "Speaker: %1")
                                 : QCoreApplication::translate("Bar", "Microphone: %1");

    return {{"text", parts.join(QLatin1Char(' '))},
            {"tooltip", title.arg(state) + QLatin1Char('\n') + name},
            {"class", classes}};
}

}  // namespace

/// Prints one waybar JSON line for the direction now and after every change.
int followStatus(audio::Direction direction)
{
    exportBarIcons();
    audio::AudioService service;
    waybar::StatusOutput output([&service, direction] { return status(service, direction); });
    QObject::connect(&service, &audio::AudioService::changed, &output, &waybar::StatusOutput::update);
    service.waitUntilReady(2000);
    output.start();
    return QCoreApplication::exec();
}

/// Returns the short name shown in the notification: the active port of a device that has
/// several, otherwise the device itself.
QString notificationName(const PulseAudioQt::Device *device)
{
    const auto ports = device->ports();
    const auto active = static_cast<qsizetype>(device->activePortIndex());
    return ports.size() > 1 && active < ports.size() ? ports[active]->description() : device->description();
}

/// Applies one action to the default device of the direction and waits until the server took it.
int act(audio::Direction direction, Action action)
{
    // Fast scrolling starts several processes; each must see the result of the previous one.
    QLockFile lock(QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) + "/waybar-menus-audio-action.lock");
    // Polled in short steps: QLockFile's own wait backs off far enough to be felt while scrolling.
    QDeadlineTimer deadline(2000);
    while (!lock.tryLock(0)) {
        if (deadline.hasExpired())
            return 1;
        QThread::msleep(5);
    }

    audio::AudioService service;
    service.waitUntilReady(1500);
    auto *device = service.defaultDevice(direction);
    if (!device)
        return 1;

    const audio::Level current = audio::AudioService::level(device);
    audio::Level target = current;
    switch (action) {
    case Action::Up: target = audio::stepUp(current); break;
    case Action::Down: target = audio::stepDown(current); break;
    case Action::ToggleMute: target = audio::toggleMute(current); break;
    }
    // A press at the limit changes nothing but still deserves an answer on screen.
    if (target == current) {
        osd::notify(direction, target, notificationName(device));
        return 0;
    }

    QEventLoop loop;
    QObject::connect(&service, &audio::AudioService::changed, &loop, [&] {
        auto *now = service.defaultDevice(direction);
        if (!now || audio::AudioService::level(now) == target)
            loop.quit();
    });
    QTimer::singleShot(500, &loop, &QEventLoop::quit);
    audio::AudioService::apply(device, target);
    // The target level is reported without waiting for the server to answer.
    osd::notify(direction, target, notificationName(device));
    loop.exec();
    return 0;
}

}  // namespace bar
