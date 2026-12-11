#include "core/settings_window.h"
#include "modules/audio/module.h"
#include "modules/audio/preferences.h"
#include "modules/audio/settings_section.h"
#include "modules/bluetooth/module.h"
#include "modules/bluetooth/settings_section.h"
#include "modules/system/module.h"
#include "modules/system/settings_section.h"
#include "modules/time/module.h"
#include "modules/time/settings_section.h"

#include <QByteArray>
#include <QCoreApplication>
#include <QString>
#include <QTextStream>

#include <csignal>

namespace {

/// Name under which the program keeps the command line of audio-control.
const QByteArray kLegacyName = "audio-control";

/// Prints the command line help for the name the program was started with.
int usage(bool legacy)
{
    const QString prefix = legacy ? QStringLiteral("audio-control ") : QStringLiteral("waybar-menus audio ");
    QTextStream out(stderr);
    const char *lead = "Usage: ";
    for (const char *command : {"popup", "mixer", "status output|input", "volume up|down", "mute output|input", "export-bar-icons"}) {
        out << lead << prefix << command << '\n';
        lead = "       ";
    }
    if (!legacy) {
        for (const char *command : {"popup", "temperatures", "status cpu|gpu|memory|disk|temperature", "export-bar-icons"})
            out << lead << "waybar-menus system " << command << '\n';
        for (const char *command : {"calendar", "status local|second"})
            out << lead << "waybar-menus time " << command << '\n';
        for (const char *command : {"popup", "status", "export-bar-icons"})
            out << lead << "waybar-menus bluetooth " << command << '\n';
        out << lead << "waybar-menus settings [general|audio|system|temperature|time|bluetooth]\n";
    }
    return 2;
}

}  // namespace

/// Passes the command to its module.
int main(int argc, char **argv)
{
    // A bar that stops reading must end its status process quietly.
    std::signal(SIGPIPE, SIG_DFL);

    const QByteArray path = argc > 0 ? argv[0] : "";
    // The package links the old name to this program, whose commands are all audio ones.
    const bool legacy = path.mid(path.lastIndexOf('/') + 1) == kLegacyName;
    const int first = legacy ? 1 : 2;
    const QByteArray module = legacy ? QByteArray("audio") : QByteArray(argc > 1 ? argv[1] : "");
    const QByteArray command = argc > first ? argv[first] : "";
    const QByteArray argument = argc > first + 1 ? argv[first + 1] : "";

    // One window holds the settings of every module; a new module adds its section here.
    if (module == "settings") {
        audio::migrateLegacySettings();
        const QList<ui::SettingsTab> tabs{
            {"general", [] { return QCoreApplication::translate("ui::General", "General"); }, ui::addGeneralSettings,
             QStringLiteral("Settings")},
            audio::settingsTab(), sys::settingsTab(), sys::temperatureSettingsTab(), clk::settingsTab(),
            bt::settingsTab()};
        const QByteArray tab = argc > 2 ? argv[2] : "";
        const int status = ui::runSettings(argc, argv, tab, tabs);
        return status == 2 ? usage(legacy) : status;
    }
    if (module != "audio" && module != "system" && module != "time" && module != "bluetooth")
        return usage(legacy);
    const auto run = module == "audio" ? audio::run : module == "time" ? clk::run : module == "system" ? sys::run : bt::run;
    const int status = run(argc, argv, command, argument);
    return status == 2 ? usage(legacy) : status;
}
