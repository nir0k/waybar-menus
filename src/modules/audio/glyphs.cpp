#include "modules/audio/glyphs.h"

namespace audio {

/// Returns the glyph name of a speaker level.
QString speakerGlyph(audio::Level level)
{
    switch (audio::strength(level)) {
    case audio::Strength::Muted: return QStringLiteral("VolumeMuted");
    case audio::Strength::Low: return QStringLiteral("VolumeLow");
    case audio::Strength::Medium: return QStringLiteral("VolumeMedium");
    case audio::Strength::High: return QStringLiteral("VolumeHigh");
    }
    Q_UNREACHABLE_RETURN(QString());
}

/// Returns the glyph name of a microphone state.
QString microphoneGlyph(audio::Level level)
{
    return level.muted || level.percent <= 0 ? QStringLiteral("MicrophoneMuted") : QStringLiteral("Microphone");
}

}  // namespace audio
