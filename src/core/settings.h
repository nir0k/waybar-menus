#pragma once

#include <QString>

namespace settings {

/// Place of the popup on the focused output.
enum class Position { TopRight, TopLeft, TopCenter, BottomRight, BottomLeft };
/// Source of the glyphs in the bar.
enum class BarIcons { Current, DesignSystem };
/// Colour mode of the popup.
enum class ThemeMode { System, Light, Dark };
/// Language of the interface; System follows the locale of the session.
enum class Language { System, English, Russian };

/// Appearance shared by all modules.
struct Appearance {
    Position position = Position::TopRight;
    BarIcons barIcons = BarIcons::Current;
    ThemeMode theme = ThemeMode::System;
    /// Stable id of a palette.
    QString palette = QStringLiteral("warm");
    Language language = Language::System;
};

/// Returns the configuration directory of the application.
QString configDirectory();
/// Returns the path of the settings file; modules keep their own groups in it.
QString filePath();
/// Reads the appearance; missing or unknown values fall back to the defaults.
Appearance load();
/// Writes the appearance to the settings file.
void save(const Appearance &appearance);

}  // namespace settings
