#include "modules/audio/settings_section.h"

#include "modules/audio/preferences.h"

#include <QCoreApplication>
#include <QVBoxLayout>

namespace audio {

namespace {

/// Fills the form with the audio preferences.
void build(ui::SettingsForm &view)
{
    const Preferences stored = loadPreferences();
    QVBoxLayout *section = view.addSection();
    view.addChoice(section, QCoreApplication::translate("audio::Settings", "Speaker in the bar"),
                   {QCoreApplication::translate("audio::Settings", "Icon and percent"),
                    QCoreApplication::translate("audio::Settings", "Icon only")},
                   static_cast<int>(stored.speaker), [](int i) {
                       Preferences p = loadPreferences();
                       p.speaker = static_cast<SpeakerStyle>(i);
                       savePreferences(p);
                   });
    view.addChoice(section, QCoreApplication::translate("audio::Settings", "Volume notification"),
                   {QCoreApplication::translate("audio::Settings", "On"), QCoreApplication::translate("audio::Settings", "Off")},
                   stored.osd ? 0 : 1, [](int i) {
                       Preferences p = loadPreferences();
                       p.osd = i == 0;
                       savePreferences(p);
                   });
    view.addNote(section, QCoreApplication::translate("audio::Settings", "The notification service decides where it appears."));
    view.addChoice(section, QCoreApplication::translate("audio::Settings", "Slider volume sound"),
                   {QCoreApplication::translate("audio::Settings", "On"), QCoreApplication::translate("audio::Settings", "Off")},
                   stored.feedback ? 0 : 1, [](int i) {
                       Preferences p = loadPreferences();
                       p.feedback = i == 0;
                       savePreferences(p);
                   });
}

}  // namespace

/// Returns the "Sound" section.
ui::SettingsTab settingsTab()
{
    return {"audio", [] { return QCoreApplication::translate("audio::Settings", "Sound"); }, build, QStringLiteral("VolumeHigh")};
}

}  // namespace audio
