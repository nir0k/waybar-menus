#include "settings/settings.h"

#include <QSettings>
#include <QStandardPaths>
#include <QStringList>

namespace settings {
namespace {

// Stored names, indexed by the enumerator they describe.
const QStringList kPositions{"top-right", "top-left", "top-center", "bottom-right", "bottom-left"};
const QStringList kSpeakers{"icon-percent", "icon"};
const QStringList kBarIcons{"current", "design-system"};
const QStringList kThemes{"system", "light", "dark"};

/// Reads one enumerated value stored by name; unknown names give the first enumerator.
template <typename Enum>
Enum read(const QSettings &file, const char *key, const QStringList &names)
{
    return static_cast<Enum>(qMax(0, names.indexOf(file.value(QLatin1String(key)).toString())));
}

}  // namespace

/// Returns the configuration directory of the application.
QString configDirectory()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/audio-control");
}

/// Returns the path of the settings file.
QString filePath()
{
    return configDirectory() + QStringLiteral("/settings.ini");
}

/// Reads the preferences; missing or unknown values fall back to the defaults.
Preferences load()
{
    const QSettings file(filePath(), QSettings::IniFormat);
    return {read<Position>(file, "popup/position", kPositions), read<SpeakerStyle>(file, "bar/speaker", kSpeakers),
            read<BarIcons>(file, "bar/icons", kBarIcons), read<ThemeMode>(file, "popup/theme", kThemes),
            file.value("popup/palette", QStringLiteral("warm")).toString(),
            file.value("osd/enabled", true).toBool(), file.value("sound/feedback", true).toBool()};
}

/// Writes the preferences to the settings file.
void save(const Preferences &preferences)
{
    QSettings file(filePath(), QSettings::IniFormat);
    file.setValue("popup/position", kPositions[static_cast<int>(preferences.position)]);
    file.setValue("bar/speaker", kSpeakers[static_cast<int>(preferences.speaker)]);
    file.setValue("bar/icons", kBarIcons[static_cast<int>(preferences.barIcons)]);
    file.setValue("popup/theme", kThemes[static_cast<int>(preferences.theme)]);
    file.setValue("popup/palette", preferences.palette);
    file.setValue("osd/enabled", preferences.osd);
    file.setValue("sound/feedback", preferences.feedback);
}

}  // namespace settings
