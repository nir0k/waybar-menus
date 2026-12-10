#include "modules/audio/module.h"
#include "modules/system/module.h"

#include <QByteArray>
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
        for (const char *command : {"popup", "status cpu|memory|disk", "export-bar-icons"})
            out << lead << "waybar-menus system " << command << '\n';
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

    if (module != "audio" && module != "system")
        return usage(legacy);
    const int status = module == "audio" ? audio::run(argc, argv, command, argument) : sys::run(argc, argv, command, argument);
    return status == 2 ? usage(legacy) : status;
}
