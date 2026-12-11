#pragma once

#include "core/settings_window.h"

namespace sys {

/// Returns the "System" section of the settings window: processor, GPU, memory and disks.
ui::SettingsTab settingsTab();
/// Returns the "Temperatures" section; it is hidden without a processor or GPU sensor.
ui::SettingsTab temperatureSettingsTab();

}  // namespace sys
