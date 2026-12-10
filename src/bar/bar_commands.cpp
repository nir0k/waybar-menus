#include "bar/bar_commands.h"

#include "bar/bar_icons.h"
#include "osd/osd.h"
#include "settings/settings.h"
#include "ui/icons.h"

#include <PulseAudioQt/Device>
#include <PulseAudioQt/Profile>

#include <QCoreApplication>
#include <QDeadlineTimer>
#include <QDir>
#include <QEventLoop>
#include <QFileSystemWatcher>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QStandardPaths>
#include <QTextStream>
#include <QThread>
#include <QTimer>

namespace bar {
namespace {

/// Returns the Nerd Font glyph of the state, matching the other modules of the bar.
QString fontGlyph(audio::Direction direction, core::Level level)
{
    if (direction == audio::Direction::Input)
        return level.muted || level.percent <= 0 ? QStringLiteral("") : QStringLiteral("");
    switch (core::strength(level)) {
    case core::Strength::Muted: return QString::fromUcs4(U"\U000f075f");
    case core::Strength::Low: return QString::fromUcs4(U"\U000f057f");
    case core::Strength::Medium: return QString::fromUcs4(U"\U000f0580");
    case core::Strength::High: return QString::fromUcs4(U"\U000f057e");
    }
    Q_UNREACHABLE_RETURN(QString());
}

/// Builds the waybar JSON object of the direction.
QJsonObject status(const audio::AudioService &service, audio::Direction direction)
{
    const bool output = direction == audio::Direction::Output;
    const auto preferences = settings::load();
    const auto *device = service.defaultDevice(direction);
    const core::Level level = device ? audio::AudioService::level(device) : core::Level{0, true};
    const bool design = preferences.barIcons == settings::BarIcons::DesignSystem;
    const bool percent = output && preferences.speaker == settings::SpeakerStyle::IconAndPercent;

    QStringList parts;
    QJsonArray classes{level.muted || level.percent <= 0 ? "muted" : "active"};
    if (design) {
        // The picture comes from the style sheet; a hair space keeps an icon-only module visible.
        const QString glyph = output ? ui::speakerGlyph(level) : ui::microphoneGlyph(level);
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
    QByteArray last;
    QTextStream out(stdout);
    // Nothing is printed until the devices are known, so the bar never flashes "no device".
    bool ready = false;
    const auto print = [&] {
        if (!ready)
            return;
        const QByteArray line = QJsonDocument(status(service, direction)).toJson(QJsonDocument::Compact);
        if (line == last)
            return;
        last = line;
        out << QString::fromUtf8(line) << Qt::endl;
        if (out.status() != QTextStream::Ok)
            QCoreApplication::quit();
    };
    QObject::connect(&service, &audio::AudioService::changed, qApp, print);

    // The settings file is replaced on save, so its directory is watched.
    QDir().mkpath(settings::configDirectory());
    QFileSystemWatcher watcher({settings::configDirectory()});
    QObject::connect(&watcher, &QFileSystemWatcher::directoryChanged, qApp, print);

    service.waitUntilReady(2000);
    ready = true;
    print();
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
    QLockFile lock(QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) + "/audio-control-action.lock");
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

    const core::Level current = audio::AudioService::level(device);
    core::Level target = current;
    switch (action) {
    case Action::Up: target = core::stepUp(current); break;
    case Action::Down: target = core::stepDown(current); break;
    case Action::ToggleMute: target = core::toggleMute(current); break;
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
