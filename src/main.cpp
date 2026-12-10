#include "audio/audio_service.h"
#include "bar/bar_commands.h"
#include "bar/bar_icons.h"
#include "mixer/mixer_window.h"
#include "osd/osd.h"
#include "popup/popup_window.h"

#include <QApplication>
#include <QLocalServer>
#include <QLocalSocket>
#include <QLockFile>
#include <QProcess>
#include <QStandardPaths>
#include <QTextStream>
#include <QTranslator>

#include <csignal>

namespace {

/// Prints the command line help and returns the usage error status.
int usage()
{
    QTextStream(stderr) << "Usage: audio-control popup\n"
                           "       audio-control mixer\n"
                           "       audio-control status output|input\n"
                           "       audio-control volume up|down\n"
                           "       audio-control mute output|input\n"
                           "       audio-control export-bar-icons\n";
    return 2;
}

/// Loads the translation of the system language; English is built in.
void installTranslation(QTranslator &translator)
{
    if (translator.load(QLocale::system(), QStringLiteral("audio-control"), QStringLiteral("_"), QStringLiteral(":/i18n")))
        QCoreApplication::installTranslator(&translator);
}

/// Opens the popup, or closes the one that is already open.
int runPopup(int argc, char **argv)
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("audio-control"));
    QTranslator translator;
    installTranslation(translator);

    const QString address = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) + "/audio-control-popup";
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
    popup::PopupWindow window(app, audio);
    QObject::connect(&server, &QLocalServer::newConnection, &window, &QWidget::close);
    window.show();
    window.setFocus();
    return app.exec();
}

/// Opens the sound settings window, or brings the open one to the front.
int runMixer(int argc, char **argv)
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("audio-control"));
    // The Wayland application id, which window rules match.
    QGuiApplication::setDesktopFileName(QStringLiteral("audio-control-mixer"));
    QTranslator translator;
    installTranslation(translator);

    const QString address = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) + "/audio-control-mixer";
    QLocalSocket running;
    running.connectToServer(address);
    if (running.waitForConnected(200)) {
        // A Wayland client cannot raise another one, so the compositor is asked to.
        QProcess::execute(QStringLiteral("swaymsg"), {QStringLiteral("-q"), QStringLiteral("[app_id=audio-control-mixer] focus")});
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

/// Runs the command named by the arguments.
int main(int argc, char **argv)
{
    // A bar that stops reading must end its status process quietly.
    std::signal(SIGPIPE, SIG_DFL);

    const QByteArray command = argc > 1 ? argv[1] : "";
    const QByteArray argument = argc > 2 ? argv[2] : "";
    if (command == "popup")
        return runPopup(argc, argv);
    if (command == "mixer")
        return runMixer(argc, argv);
    // Started by the volume and mute commands, not meant to be run by hand.
    if (command == "osd")
        return osd::run(argc, argv, argument == "input" ? audio::Direction::Input : audio::Direction::Output);

    QCoreApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("audio-control"));
    QTranslator translator;
    installTranslation(translator);

    if (command == "export-bar-icons")
        return bar::exportBarIcons() ? 0 : 1;
    const bool input = argument == "input";
    const auto direction = input ? audio::Direction::Input : audio::Direction::Output;
    if (command == "status" && (input || argument == "output"))
        return bar::followStatus(direction);
    if (command == "mute" && (input || argument == "output"))
        return bar::act(direction, bar::Action::ToggleMute);
    if (command == "volume" && (argument == "up" || argument == "down"))
        return bar::act(audio::Direction::Output, argument == "up" ? bar::Action::Up : bar::Action::Down);
    return usage();
}
