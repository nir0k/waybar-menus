#pragma once

#include "modules/bluetooth/preferences.h"
#include "modules/bluetooth/state.h"

#include <QJsonObject>

namespace bt {

/// Builds the waybar JSON object of the state; `design` takes the picture from the style sheet.
QJsonObject barStatus(const Snapshot &snapshot, const RadioBlock &block, const Preferences &preferences, bool design);
/// Prints one waybar JSON line now and after every change.
int followStatus();
/// Renders the built-in bar glyphs to SVG files. Returns false if any file cannot be written.
bool exportBarIcons();

}  // namespace bt
