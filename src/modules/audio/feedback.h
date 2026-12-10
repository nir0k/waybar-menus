#pragma once

#include <QString>

namespace audio {

/// Plays the desktop theme's "volume changed" sound on the output with the sound server name,
/// replacing one that is still playing. Does nothing if no sound can be played.
void playVolumeFeedback(const QString &sink);

}  // namespace audio
