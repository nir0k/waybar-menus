#pragma once

#include "modules/audio/audio_service.h"

namespace osd {

/// Shows the level as a desktop notification that replaces the previous one. Returns false if
/// no notification service could take it. A service that is slow to answer counts as taken.
bool sendNotification(audio::Direction direction, audio::Level level, const QString &device);

}  // namespace osd
