#pragma once

#include <QByteArray>

namespace sys {

/// Writes the module's glyphs for waybar's style sheet. Returns false if a file cannot be written.
bool exportBarIcons();
/// Prints one waybar JSON line for "cpu", "memory" or "disk" every interval in which it changes.
int followStatus(const QByteArray &resource);

}  // namespace sys
