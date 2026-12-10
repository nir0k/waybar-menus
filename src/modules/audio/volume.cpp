#include "modules/audio/volume.h"

#include <algorithm>

namespace audio {

/// Converts a PulseAudio volume value to a rounded percentage.
int toPercent(qint64 volume)
{
    return static_cast<int>((volume * 100 + kNormalVolume / 2) / kNormalVolume);
}

/// Converts a percentage to a PulseAudio volume value.
qint64 fromPercent(int percent)
{
    return (static_cast<qint64>(percent) * kNormalVolume + 50) / 100;
}

/// Returns the level one step louder and unmuted; a level already above the limit is kept.
Level stepUp(Level level)
{
    const int percent = level.percent >= kMaxPercent ? level.percent : std::min(level.percent + kStep, kMaxPercent);
    return {percent, false};
}

/// Returns the level one step quieter; reaching zero mutes it.
Level stepDown(Level level)
{
    const int percent = std::max(level.percent - kStep, 0);
    return {percent, level.muted || percent == 0};
}

/// Returns the level set by a slider: clamped to the limit, muted at zero and unmuted otherwise.
Level setPercent(int percent)
{
    const int clamped = std::clamp(percent, 0, kMaxPercent);
    return {clamped, clamped == 0};
}

/// Returns the level with the mute flag flipped; unmuting a silent level raises it by one step.
Level toggleMute(Level level)
{
    level.muted = !level.muted;
    if (!level.muted && level.percent == 0)
        level.percent = kStep;
    return level;
}

/// Returns the icon strength of the level.
Strength strength(Level level)
{
    if (level.muted || level.percent <= 0)
        return Strength::Muted;
    if (level.percent < 34)
        return Strength::Low;
    return level.percent < 67 ? Strength::Medium : Strength::High;
}

}  // namespace audio
