#include "modules/audio/module.h"

#include "core/application.h"
#include "core/popup_window.h"
#include "modules/audio/bar_commands.h"
#include "modules/audio/bar_icons.h"
#include "modules/audio/mixer_window.h"
#include "modules/audio/osd.h"
#include "modules/audio/preferences.h"
#include "modules/audio/settings_section.h"
#include "modules/audio/sound_view.h"

#include <QApplication>
#include <QLocalServer>
#include <QLocalSocket>
#include <QLockFile>
#include <QProcess>
#include <QStandardPaths>

namespace audio {
namespace {

/// Opens the popup, or closes the one that is already open.
int runPopup(int argc, char **argv)
{
    QApplication app(argc, argv);
    core::setUpApplication(app);
    core::Translation translation;

    const QString address = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) + "/waybar-menus-audio-popup";
    QLocalSocket running;
    running.connectToServer(address);
    // Any connection asks the running popup to close.
    if (running.waitForConnected(200))
        return 0;
    QLocalServer::removeServer(address);
    QLocalServer server;
    if (!server.listen(address))
        return 1;

    // While the popup is open it shows the levels itself, so no hint appears.
    QLockFile open(osd::popupLockPath());
    open.setStaleLockTime(0);
    open.tryLock(0);
    osd::hide();

    audio::AudioService audio;
    audio.waitUntilReady(700);
    popup::PopupWindow window(app, {QCoreApplication::translate("popup::PopupWindow", "Sound"),
                                    [&audio](const ui::Roles &roles, QWidget *parent) -> popup::Page * {
                                        return new popup::SoundView(audio, roles, parent);
                                    },
                                    addSettingsSection});
    QObject::connect(&server, &QLocalServer::newConnection, &window, &QWidget::close);
    window.show();
    window.setFocus();
    return app.exec();
}

/// Opens the sound settings window, or brings the open one to the front.
int runMixer(int argc, char **argv)
{
    QApplication app(argc, argv);
    core::setUpApplication(app);
    // The Wayland application id, which window rules match.
    QGuiApplication::setDesktopFileName(QStringLiteral("waybar-menus-mixer"));
    core::Translation translation;

    const QString address = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) + "/waybar-menus-audio-mixer";
    QLocalSocket running;
    running.connectToServer(address);
    if (running.waitForConnected(200)) {
        // A Wayland client cannot raise another one, so the compositor is asked to.
        QProcess::execute(QStringLiteral("swaymsg"), {QStringLiteral("-q"), QStringLiteral("[app_id=waybar-menus-mixer] focus")});
        return 0;
    }
    QLocalServer::removeServer(address);
    QLocalServer server;
    if (!server.listen(address))
        return 1;

    audio::AudioService audio;
    audio.waitUntilReady(1500);
    mixer::MixerWindow window(app, audio);
    window.show();
    window.setFocus();
    return app.exec();
}

}  // namespace

/// Runs one audio command.
int run(int argc, char **argv, const QByteArray &command, const QByteArray &argument)
{
    // Needs no application object; every command may be the first one after the upgrade.
    migrateLegacySettings();

    if (command == "popup")
        return runPopup(argc, argv);
    if (command == "mixer")
        return runMixer(argc, argv);
    const bool input = argument == "input";
    const auto direction = input ? Direction::Input : Direction::Output;
    // Started by the volume and mute commands, not meant to be run by hand.
    if (command == "osd")
        return osd::run(argc, argv, direction);

    QCoreApplication app(argc, argv);
    core::setUpApplication(app);
    core::Translation translation;

    if (command == "export-bar-icons")
        return bar::exportBarIcons() ? 0 : 1;
    if (command == "status" && (input || argument == "output"))
        return bar::followStatus(direction);
    if (command == "mute" && (input || argument == "output"))
        return bar::act(direction, bar::Action::ToggleMute);
    if (command == "volume" && (argument == "up" || argument == "down"))
        return bar::act(Direction::Output, argument == "up" ? bar::Action::Up : bar::Action::Down);
    return 2;
}

}  // namespace audio
