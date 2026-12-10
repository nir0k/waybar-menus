#include "modules/audio/preferences.h"

#include "core/settings.h"
#include "core/stored_enum.h"

#include <QDir>
#include <QFile>
#include <QLockFile>
#include <QSettings>
#include <QStandardPaths>

namespace audio {
namespace {

// Stored names, indexed by the enumerator they describe.
const QStringList kSpeakers{"icon-percent", "icon"};

/// Keys of audio-control and the keys that replace them.
constexpr struct {
    const char *old;
    const char *current;
} kLegacyKeys[] = {
    {"popup/position", "appearance/popup-position"},
    {"popup/theme", "appearance/theme"},
    {"popup/palette", "appearance/palette"},
    {"bar/icons", "appearance/bar-icons"},
    {"bar/speaker", "audio/speaker"},
    {"osd/enabled", "audio/notification"},
    {"sound/feedback", "audio/feedback"},
};

}  // namespace

/// Reads the preferences; missing or unknown values fall back to the defaults.
Preferences loadPreferences()
{
    const QSettings file(settings::filePath(), QSettings::IniFormat);
    return {settings::readEnum<SpeakerStyle>(file, "audio/speaker", kSpeakers),
            file.value("audio/notification", true).toBool(), file.value("audio/feedback", true).toBool()};
}

/// Writes the preferences to the settings file.
void savePreferences(const Preferences &preferences)
{
    QSettings file(settings::filePath(), QSettings::IniFormat);
    file.setValue("audio/speaker", kSpeakers[static_cast<int>(preferences.speaker)]);
    file.setValue("audio/notification", preferences.osd);
    file.setValue("audio/feedback", preferences.feedback);
}

/// Copies the custom icons and then the settings; the settings file marks the migration as done.
void migrateLegacySettings()
{
    const QString old = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/audio-control");
    const QString oldFile = old + QStringLiteral("/settings.ini");
    const QDir oldIcons(old + QStringLiteral("/icons"));
    if (QFile::exists(settings::filePath()) || (!QFile::exists(oldFile) && !oldIcons.exists()))
        return;

    // Waybar starts several processes at once.
    QLockFile lock(QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) + "/waybar-menus-migration.lock");
    if (!lock.tryLock(3000) || QFile::exists(settings::filePath()))
        return;
    const QString icons = settings::configDirectory() + QStringLiteral("/icons");
    if (!QDir().mkpath(oldIcons.exists() ? icons : settings::configDirectory()))
        return;
    for (const QString &name : oldIcons.entryList({QStringLiteral("*.svg")}, QDir::Files))
        QFile::copy(oldIcons.filePath(name), icons + QLatin1Char('/') + name);

    const QSettings source(oldFile, QSettings::IniFormat);
    QSettings target(settings::filePath(), QSettings::IniFormat);
    for (const auto &key : kLegacyKeys) {
        if (source.contains(QLatin1String(key.old)))
            target.setValue(QLatin1String(key.current), source.value(QLatin1String(key.old)));
    }
    // Without a stored value nothing would be written and the migration would run again.
    if (target.allKeys().isEmpty())
        target.setValue("audio/notification", true);
}

}  // namespace audio
