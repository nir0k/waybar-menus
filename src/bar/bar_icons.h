#pragma once

#include <QString>

namespace bar {

/// Returns the directory that holds the bar's glyphs.
QString barIconDirectory();
/// Renders the built-in glyphs of the bar to SVG files that waybar's style sheet refers to.
/// Returns false if any file cannot be written.
bool exportBarIcons();

}  // namespace bar
