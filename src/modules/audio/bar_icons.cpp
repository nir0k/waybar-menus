#include "modules/audio/bar_icons.h"

#include "core/icons.h"

#include <QDir>
#include <QStandardPaths>

namespace bar {

/// Writes the speaker and microphone glyphs.
bool exportBarIcons()
{
    QStringList directories{ui::barIconDirectory()};
    const QString legacy = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
                           + QStringLiteral("/audio-control/bar-icons");
    if (QDir(legacy).exists())
        directories.append(legacy);
    // The text colour of the audio segment in the bar.
    return ui::writeBarIcons({QStringLiteral("VolumeMuted"), QStringLiteral("VolumeLow"), QStringLiteral("VolumeMedium"),
                              QStringLiteral("VolumeHigh"), QStringLiteral("Microphone"), QStringLiteral("MicrophoneMuted")},
                             QColor(0x28, 0x28, 0x28), directories);
}

}  // namespace bar
