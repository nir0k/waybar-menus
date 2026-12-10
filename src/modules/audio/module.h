#pragma once

#include <QByteArray>

namespace audio {

/// Runs one audio command: popup, mixer, status, volume, mute, export-bar-icons or the internal
/// osd. Returns the exit status; 2 means the command is unknown.
int run(int argc, char **argv, const QByteArray &command, const QByteArray &argument);

}  // namespace audio
