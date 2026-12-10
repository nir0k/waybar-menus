#pragma once

#include "modules/audio/audio_service.h"

namespace osd {

/// Reports the level of the default device of the direction by a desktop notification. Without
/// a notification service the own hint is shown, started if needed. Does nothing while the popup
/// is open or when the hint is switched off.
void notify(audio::Direction direction, audio::Level level, const QString &device);
/// Hides a visible hint.
void hide();
/// Runs the hint process: shows the direction and later requests until it has been idle.
int run(int argc, char **argv, audio::Direction direction);

/// Returns the lock file held while the popup is open.
QString popupLockPath();

}  // namespace osd
