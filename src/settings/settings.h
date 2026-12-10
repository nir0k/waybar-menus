#pragma once

#include <QString>

namespace settings {

/// Place of the popup on the focused output.
enum class Position { TopRight, TopLeft, TopCenter, BottomRight, BottomLeft };
/// Content of the speaker module in the bar.
enum class SpeakerStyle { IconAndPercent, IconOnly };
/// Source of the glyphs in the bar.
enum class BarIcons { Current, DesignSystem };
/// Colour mode of the popup.
enum class ThemeMode { System, Light, Dark };

/// All user preferences.
struct Preferences {
    Position position = Position::TopRight;
    SpeakerStyle speaker = SpeakerStyle::IconAndPercent;
    BarIcons barIcons = BarIcons::Current;
    ThemeMode theme = ThemeMode::System;
    /// Stable id of a palette.
    QString palette = QStringLiteral("warm");
    /// Whether a volume hint appears after a change made from the bar or the media keys.
    bool osd = true;
    /// Whether moving a speaker slider plays the volume change sound.
    bool feedback = true;
};

/// Returns the configuration directory of the application.
QString configDirectory();
/// Returns the path of the settings file.
QString filePath();
/// Reads the preferences; missing or unknown values fall back to the defaults.
Preferences load();
/// Writes the preferences to the settings file.
void save(const Preferences &preferences);

}  // namespace settings
