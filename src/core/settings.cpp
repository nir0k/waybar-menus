#include "core/settings.h"

#include "core/stored_enum.h"

#include <QSettings>
#include <QStandardPaths>

namespace settings {
namespace {

// Stored names, indexed by the enumerator they describe.
const QStringList kPositions{"top-right", "top-left", "top-center", "bottom-right", "bottom-left"};
const QStringList kBarIcons{"current", "design-system"};
const QStringList kThemes{"system", "light", "dark"};
const QStringList kLanguages{"system", "en", "ru"};

}  // namespace

/// Returns the configuration directory of the application.
QString configDirectory()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/waybar-menus");
}

/// Returns the path of the settings file.
QString filePath()
{
    return configDirectory() + QStringLiteral("/settings.ini");
}

/// Reads the appearance; missing or unknown values fall back to the defaults.
Appearance load()
{
    const QSettings file(filePath(), QSettings::IniFormat);
    return {readEnum<Position>(file, "appearance/popup-position", kPositions),
            readEnum<BarIcons>(file, "appearance/bar-icons", kBarIcons),
            readEnum<ThemeMode>(file, "appearance/theme", kThemes),
            file.value("appearance/palette", QStringLiteral("warm")).toString(),
            readEnum<Language>(file, "appearance/language", kLanguages)};
}

/// Writes the appearance to the settings file.
void save(const Appearance &appearance)
{
    QSettings file(filePath(), QSettings::IniFormat);
    file.setValue("appearance/popup-position", kPositions[static_cast<int>(appearance.position)]);
    file.setValue("appearance/bar-icons", kBarIcons[static_cast<int>(appearance.barIcons)]);
    file.setValue("appearance/theme", kThemes[static_cast<int>(appearance.theme)]);
    file.setValue("appearance/palette", appearance.palette);
    file.setValue("appearance/language", kLanguages[static_cast<int>(appearance.language)]);
}

}  // namespace settings
