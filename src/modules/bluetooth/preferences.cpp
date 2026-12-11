#include "modules/bluetooth/preferences.h"

#include "core/settings.h"

#include <QSettings>

namespace bt {

/// Reads the preferences.
Preferences loadPreferences()
{
    const QSettings file(settings::filePath(), QSettings::IniFormat);
    const Preferences d;
    return {file.value("bluetooth/bar", d.bar).toBool(), file.value("bluetooth/bar-battery", d.barBattery).toBool(),
            file.value("bluetooth/audio-switch", d.audioSwitch).toBool()};
}

/// Writes the preferences.
void savePreferences(const Preferences &preferences)
{
    QSettings file(settings::filePath(), QSettings::IniFormat);
    file.setValue("bluetooth/bar", preferences.bar);
    file.setValue("bluetooth/bar-battery", preferences.barBattery);
    file.setValue("bluetooth/audio-switch", preferences.audioSwitch);
}

}  // namespace bt
