#include "modules/audio/bar_icons.h"

#include "core/icons.h"

#include <QDir>
#include <QSaveFile>
#include <QStandardPaths>

namespace bar {

/// Returns the directory that holds the bar's glyphs.
QString barIconDirectory()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/waybar-menus/bar-icons");
}

/// Renders the built-in glyphs of the bar to SVG files that waybar's style sheet refers to.
bool exportBarIcons()
{
    if (!QDir().mkpath(barIconDirectory()))
        return false;
    QStringList directories{barIconDirectory()};
    const QString legacy = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
                           + QStringLiteral("/audio-control/bar-icons");
    if (QDir(legacy).exists())
        directories.append(legacy);
    // The text colour of the audio segment in the bar.
    const QColor ink(0x28, 0x28, 0x28);
    bool ok = true;
    for (const char *name : {"VolumeMuted", "VolumeLow", "VolumeMedium", "VolumeHigh", "Microphone", "MicrophoneMuted"}) {
        const QByteArray data = ui::glyphSvg(QLatin1String(name), ink, 16);
        for (const QString &directory : std::as_const(directories)) {
            QSaveFile file(directory + QStringLiteral("/%1.svg").arg(QLatin1String(name)));
            ok = !data.isEmpty() && file.open(QIODevice::WriteOnly) && file.write(data) == data.size() && file.commit() && ok;
        }
    }
    return ok;
}

}  // namespace bar
