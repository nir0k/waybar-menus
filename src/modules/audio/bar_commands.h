#pragma once

#include "modules/audio/audio_service.h"

namespace bar {

/// Change requested by a scroll notch, a media key or a keyboard shortcut.
enum class Action { Up, Down, ToggleMute };

/// Prints one waybar JSON line for the direction now and after every change; never returns
/// until the application quits.
int followStatus(audio::Direction direction);
/// Applies one action to the default device of the direction and waits until the server took it.
int act(audio::Direction direction, Action action);

}  // namespace bar
