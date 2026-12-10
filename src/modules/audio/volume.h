#pragma once

#include <QtGlobal>

namespace audio {

/// Volume step of one scroll notch or media key press, in percent.
constexpr int kStep = 5;
/// Highest volume the controls of this application can set, in percent.
constexpr int kMaxPercent = 100;
/// PulseAudio volume value that corresponds to 100 percent.
constexpr qint64 kNormalVolume = 65536;

/// Volume level and mute flag of one device or stream.
struct Level {
    int percent = 0;
    bool muted = false;
    bool operator==(const Level &) const = default;
};

/// Strength of the level shown by an icon.
enum class Strength { Muted, Low, Medium, High };

/// Level an application starts with and is reset to.
constexpr Level kDefaultLevel{kMaxPercent, false};

/// Converts a PulseAudio volume value to a rounded percentage.
int toPercent(qint64 volume);
/// Converts a percentage to a PulseAudio volume value.
qint64 fromPercent(int percent);
/// Returns the level one step louder and unmuted; a level already above the limit is kept.
Level stepUp(Level level);
/// Returns the level one step quieter; reaching zero mutes it.
Level stepDown(Level level);
/// Returns the level set by a slider: clamped to the limit, muted at zero and unmuted otherwise.
Level setPercent(int percent);
/// Returns the level with the mute flag flipped; unmuting a silent level raises it by one step.
Level toggleMute(Level level);
/// Returns the icon strength of the level.
Strength strength(Level level);

}  // namespace audio
