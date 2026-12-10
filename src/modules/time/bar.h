#pragma once

#include <QByteArray>

namespace clk {

/// Prints the waybar JSON of the "local" or "second" clock until the bar stops reading. The
/// second clock is empty, which hides the module, while no zone is chosen or it is switched off.
int followClock(const QByteArray &clock);

}  // namespace clk
