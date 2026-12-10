#pragma once

#include <QByteArray>

namespace sys {

/// Runs one system command: popup, status or export-bar-icons. Returns the exit status; 2 means
/// the command is unknown.
int run(int argc, char **argv, const QByteArray &command, const QByteArray &argument);

}  // namespace sys
