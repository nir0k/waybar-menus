#pragma once

namespace audio {

/// Content of the speaker module in the bar.
enum class SpeakerStyle { IconAndPercent, IconOnly };

/// Preferences of the audio module.
struct Preferences {
    SpeakerStyle speaker = SpeakerStyle::IconAndPercent;
    /// Whether a volume hint appears after a change made from the bar or the media keys.
    bool osd = true;
    /// Whether moving a speaker slider plays the volume change sound.
    bool feedback = true;
};

/// Reads the preferences; missing or unknown values fall back to the defaults.
Preferences loadPreferences();
/// Writes the preferences to the settings file.
void savePreferences(const Preferences &preferences);
/// Takes over the settings and custom icons of audio-control, once: only while no settings file
/// of this program exists. The old files are left untouched.
void migrateLegacySettings();

}  // namespace audio
