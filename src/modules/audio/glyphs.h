#pragma once

#include "modules/audio/volume.h"

#include <QString>

namespace audio {

/// Returns the glyph name of a speaker level.
QString speakerGlyph(Level level);
/// Returns the glyph name of a microphone state.
QString microphoneGlyph(Level level);

}  // namespace audio
