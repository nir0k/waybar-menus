#pragma once

namespace bt {

/// Preferences of the Bluetooth module.
struct Preferences {
    /// Whether the module appears in the bar.
    bool bar = true;
    /// Whether the bar shows the charge of a single connected device.
    bool barBattery = true;
    /// Whether a newly connected headset becomes the default output and input.
    bool audioSwitch = true;
};

/// Reads the preferences; missing values fall back to the defaults.
Preferences loadPreferences();
/// Writes the preferences to the settings file.
void savePreferences(const Preferences &preferences);

}  // namespace bt
