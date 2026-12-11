#include "modules/bluetooth/settings_section.h"

#include "core/widgets.h"
#include "modules/bluetooth/preferences.h"

#include <QCoreApplication>
#include <QVBoxLayout>

namespace bt {
namespace {

/// Adds a check box bound to one preference.
void toggle(ui::SettingsForm &view, QVBoxLayout *section, const QString &name, bool Preferences::*field)
{
    auto *box = new ui::CheckBox(view.roles(), name, section->parentWidget());
    box->setChecked(loadPreferences().*field);
    section->addWidget(box);
    QObject::connect(box, &QCheckBox::clicked, &view, [&view, field](bool checked) {
        Preferences preferences = loadPreferences();
        preferences.*field = checked;
        savePreferences(preferences);
        emit view.preferencesChanged();
    });
}

/// Fills the form with what the bar shows and what a connected headset does.
void build(ui::SettingsForm &view)
{
    QVBoxLayout *section = view.addSection(QCoreApplication::translate("bt::Settings", "Show in the bar"));
    toggle(view, section, QCoreApplication::translate("bt::Settings", "Bluetooth"), &Preferences::bar);
    toggle(view, section, QCoreApplication::translate("bt::Settings", "Battery of the connected device"),
           &Preferences::barBattery);
    view.addNote(section, QCoreApplication::translate("bt::Settings",
                                                      "The charge is shown while exactly one device is connected."));

    section = view.addSection(QCoreApplication::translate("bt::Settings", "Sound"));
    toggle(view, section, QCoreApplication::translate("bt::Settings", "Switch sound to a connected headset"),
           &Preferences::audioSwitch);
    view.addNote(section, QCoreApplication::translate("bt::Settings",
                                                      "A headset becomes the default output and input once, when it "
                                                      "connects. A device you choose afterwards is kept."));
}

}  // namespace

/// Returns the "Bluetooth" section.
ui::SettingsTab settingsTab()
{
    return {"bluetooth", [] { return QCoreApplication::translate("bt::Settings", "Bluetooth"); }, build,
            QStringLiteral("Bluetooth")};
}

}  // namespace bt
